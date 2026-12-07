#include "LibraryPhoneSetupActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <algorithm>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "WifiSelectionActivity.h"
#include "activities/ActivityManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/QrUtils.h"

namespace {
constexpr int kMaxQrSize = 198;  // File Transfer's size
}

void LibraryPhoneSetupActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
  if (WiFi.status() == WL_CONNECTED) {
    ip = WiFi.localIP().toString().c_str();
    ssid = WiFi.SSID().c_str();
    startServer();
    return;
  }
  // BEFORE the radio: bringing up the Wi-Fi stack is itself allocation-heavy (CalibreConnectActivity).
  session.prepareRadio();
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             leave();
                             return;
                           }
                           const auto& wifi = std::get<WifiResult>(result.data);
                           ip = wifi.ip;
                           ssid = wifi.ssid;
                           startServer();
                         });
}

void LibraryPhoneSetupActivity::onExit() {
  Activity::onExit();
  // With Wi-Fi up this restarts, and does not return, onto the account screen, which tests the
  // login straight away. Without it (Wi-Fi was never joined) the replace in leave() goes ahead.
  session.end(silentRestartToBookOrbitAccount);
}

void LibraryPhoneSetupActivity::startServer() {
  // Again: the screens drawn since the join have refilled the glyph cache (CalibreConnectActivity).
  session.prepareRadio();
  const bool ok = session.start(false);
  if (ok) seenSaves = session.webServer()->libraryLoginSaves();
  {
    RenderLock lock(*this);
    state = ok ? State::Running : State::Failed;
  }
  requestUpdate();
}

void LibraryPhoneSetupActivity::leave() { activityManager.goToBookOrbitAccount(/*testNow=*/false); }

void LibraryPhoneSetupActivity::loop() {
  // Few rounds per pass: the screen repaints when the login arrives.
  if (!session.serve(80)) {
    leave();
    return;
  }
  if (!session.running()) return;
  if (session.link(ip) == WifiLinkWatch::Link::Gone) {
    leave();
    return;
  }
  const uint8_t saves = session.webServer()->libraryLoginSaves();
  if (saves != seenSaves) {
    seenSaves = saves;
    {
      RenderLock lock(*this);
      saved = true;
    }
    requestUpdate();
  }
}

void LibraryPhoneSetupActivity::render(RenderLock&&) {
  // The last refresh is collected first: on the X3 it reads the frame buffer, and this screen has
  // only the one (CalibreConnectActivity::render()).
  if (renderer.isRefreshPending()) renderer.completeDisplay();
  renderer.clearScreen();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect body = UITheme::getBodyRect(renderer, true, false);
  GUI.drawHeader(renderer, UITheme::getHeaderRect(renderer, true, false), tr(STR_SETUP_FROM_PHONE));

  const int small = renderer.getLineHeight(UI_10_FONT_ID);
  const int large = renderer.getLineHeight(UI_12_FONT_ID);
  const int width = body.width - metrics.contentSidePadding * 2;
  const int left = body.x + metrics.contentSidePadding;

  if (state != State::Running) {
    const char* text = state == State::Failed ? tr(STR_PHONE_FAILED) : tr(STR_CONNECTING);
    renderer.drawCenteredText(UI_10_FONT_ID, body.y + (body.height - small) / 2, text, true, EpdFontFamily::BOLD);
  } else {
    const std::string url = "http://" + ip + "/library";
    const int gap = metrics.verticalSpacing;
    int y = body.y + gap;

    renderer.drawText(UI_10_FONT_ID, left, y, tr(STR_PHONE_STEP_WIFI));
    y += small;
    renderer.drawCenteredText(UI_12_FONT_ID, y,
                              renderer.truncatedText(UI_12_FONT_ID, ssid.c_str(), width, EpdFontFamily::BOLD).c_str(),
                              true, EpdFontFamily::BOLD);
    y += large + gap * 2;

    renderer.drawText(UI_10_FONT_ID, left, y, tr(STR_PHONE_STEP_OPEN));
    y += small;
    // The address someone has to type: large, never cut short (smaller only if it would not fit).
    const int urlFont =
        renderer.getTextWidth(UI_12_FONT_ID, url.c_str(), EpdFontFamily::BOLD) <= width ? UI_12_FONT_ID : UI_10_FONT_ID;
    renderer.drawCenteredText(urlFont, y, url.c_str(), true, EpdFontFamily::BOLD);
    y += large + gap;

    // What is left under the code: the third step (two lines at most) and the status line.
    const int below = 3 * small + gap * 3;
    const int code = std::max(0, std::min({kMaxQrSize, width, body.y + body.height - y - below}));
    if (code > 0) {
      QrUtils::drawQrCode(renderer, Rect{body.x + (body.width - code) / 2, y, code, code}, url);
      y += code + gap;
    }

    for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, tr(STR_PHONE_STEP_TYPE), width, 2)) {
      renderer.drawText(UI_10_FONT_ID, left, y, line.c_str());
      y += small;
    }
    y += gap * 2;
    renderer.drawCenteredText(UI_10_FONT_ID, y, saved ? tr(STR_PHONE_SAVED) : tr(STR_PHONE_WAITING), true,
                              EpdFontFamily::BOLD);
  }

  const auto labels = mappedInput.mapLabels(saved ? tr(STR_DONE) : tr(STR_BACK), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
