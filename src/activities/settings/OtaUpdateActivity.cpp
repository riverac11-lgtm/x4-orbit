#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/NetworkMemoryTrim.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/OtaUpdater.h"

#if CP_ORBIT_PROFILE
namespace {
// Centred lines, wrapped to the content width. Returns the y below the last line.
int drawCenteredWrapped(const GfxRenderer& renderer, int y, int width, const char* text,
                        EpdFontFamily::Style style = EpdFontFamily::REGULAR) {
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
  for (const auto& line : renderer.wrappedText(UI_10_FONT_ID, text, width, 3, style)) {
    renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str(), true, style);
    y += lineHeight;
  }
  return y;
}

// What went wrong, in words for the person holding the reader.
const char* orbitFailureText(OtaUpdater::OtaUpdaterError reason, bool downloading) {
  switch (reason) {
    case OtaUpdater::NO_INTERNET_ERROR:
      return tr(STR_ORBIT_NO_INTERNET);
    case OtaUpdater::CHECKSUM_ERROR:
      return tr(STR_ORBIT_DOWNLOAD_DAMAGED);
    case OtaUpdater::WRONG_DEVICE_ERROR:
      return tr(STR_FIRMWARE_WRONG_DEVICE);
    case OtaUpdater::HTTP_ERROR:
      return downloading ? tr(STR_ORBIT_DOWNLOAD_STOPPED) : tr(STR_ORBIT_SERVER_UNREACHABLE);
    case OtaUpdater::INTERNAL_UPDATE_ERROR:
    case OtaUpdater::VALIDATE_FAILED:
    case OtaUpdater::UPDATE_OLDER_ERROR:
    case OtaUpdater::OOM_ERROR:
      return tr(STR_ORBIT_INSTALL_FAILED);
    default:
      return tr(STR_ORBIT_SERVER_UNREACHABLE);
  }
}
}  // namespace

void OtaUpdateActivity::renderOrbit() {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect contentRect = UITheme::getContentRect(renderer, true, false);
  const int width = contentRect.width - metrics.contentSidePadding * 2;
  const int height = renderer.getLineHeight(UI_10_FONT_ID);
  const int top = contentRect.y + (contentRect.height - height) / 2;

  int percent = 0;
  if (state == UPDATE_IN_PROGRESS) {
    const size_t total = updater.getTotalSize();
    percent = total > 0 ? static_cast<int>(static_cast<uint64_t>(updater.getProcessedSize()) * 100 / total) : 0;
    // E-ink: redraw on a whole new percent only.
    if (static_cast<unsigned int>(percent) == lastUpdaterPercentage) return;
    lastUpdaterPercentage = percent;
  }

  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{contentRect.x, metrics.topPadding, contentRect.width, metrics.headerHeight},
                 tr(STR_CHECK_UPDATES));

  const char* backLabel = nullptr;
  if (state == CHECKING_FOR_UPDATE) {
    drawCenteredWrapped(renderer, top, width, tr(STR_ORBIT_CHECKING_UPDATES));
  } else if (state == UPDATE_IN_PROGRESS) {
    int y = drawCenteredWrapped(renderer, top, width, tr(STR_ORBIT_INSTALLING)) + metrics.verticalSpacing;
    y = GUI.drawProgressBar(renderer,
                            Rect{contentRect.x + metrics.contentSidePadding, y, width, metrics.progressBarHeight},
                            percent, 100) +
        metrics.verticalSpacing;
    // The bar already prints the percentage; under it, how much of the file has arrived.
    char amount[40];
    const unsigned done = static_cast<unsigned>(updater.getProcessedSize() / 104858);  // tenths of a MB
    const unsigned all = static_cast<unsigned>(updater.getTotalSize() / 104858);
    snprintf(amount, sizeof(amount), "%u.%u of %u.%u MB", done / 10, done % 10, all / 10, all % 10);
    renderer.drawCenteredText(UI_10_FONT_ID, y, amount);
    backLabel = tr(STR_CANCEL);
  } else if (state == NO_UPDATE) {
    char text[64];
    snprintf(text, sizeof(text), tr(STR_ORBIT_UP_TO_DATE), CROSSPOINT_VERSION);
    drawCenteredWrapped(renderer, top, width, text, EpdFontFamily::BOLD);
    backLabel = tr(STR_BACK);
  } else if (state == FAILED) {
    int y = drawCenteredWrapped(renderer, top, width, tr(STR_UPDATE_FAILED), EpdFontFamily::BOLD);
    y = drawCenteredWrapped(renderer, y + metrics.verticalSpacing, width,
                            orbitFailureText(failureReason, downloadStarted));
    // For whoever helps: the file on the card says where it failed (OtaUpdater::saveFailureLog()).
    if (failureLogSaved) {
      renderer.drawCenteredText(SMALL_FONT_ID, y + metrics.verticalSpacing, tr(STR_ORBIT_UPDATE_LOG_SAVED));
    }
    backLabel = tr(STR_BACK);
  } else if (state == FINISHED) {
    drawCenteredWrapped(renderer, top, width, tr(STR_ORBIT_UPDATE_INSTALLED), EpdFontFamily::BOLD);
  }
  if (backLabel != nullptr) {
    const auto labels = mappedInput.mapLabels(backLabel, "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }

  renderer.displayBuffer();
  if (state == FINISHED) state = SHUTTING_DOWN;
}
#endif

void OtaUpdateActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_ERR("OTA", "WiFi connection failed, exiting");
    finish();
    return;
  }

  LOG_DBG("OTA", "WiFi connected, checking for update");

  {
    RenderLock lock(*this);
    state = CHECKING_FOR_UPDATE;
  }
  requestUpdateAndWait();

  // Re-trim: the status screens rendered since onEnter can have repopulated the
  // font cache. Idempotent - the secondary buffer is already gone by now.
  releaseMemoryForDownload(renderer, "OTA");

#if CP_ORBIT_PROFILE
  // A name lookup tells "this Wi-Fi has no internet" apart from "the update server did not answer".
  IPAddress serverIp;
  if (!WiFi.hostByName("api.github.com", serverIp)) {
    LOG_ERR("OTA", "DNS lookup failed: no internet");
    failureLogSaved = updater.saveFailureLog(OtaUpdater::NO_INTERNET_ERROR);
    {
      RenderLock lock(*this);
      failureReason = OtaUpdater::NO_INTERNET_ERROR;
      state = FAILED;
    }
    requestUpdate();
    return;
  }
#endif

  const auto res = updater.checkForUpdate();
#if CP_ORBIT_PROFILE
  // No firmware in the releases that could be read: nothing to offer, so the reader is up to date.
  if (res == OtaUpdater::NO_UPDATE) {
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    requestUpdate();
    return;
  }
#endif
  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update check failed: %d", res);
    failureLogSaved = updater.saveFailureLog(res);
    {
      RenderLock lock(*this);
      failureReason = res;
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  if (!updater.isUpdateNewer()) {
    LOG_DBG("OTA", "No new update available (latest=%s, current=%s)", updater.getLatestVersion().c_str(),
            CROSSPOINT_VERSION);
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = WAITING_CONFIRMATION;
  }
  askToUpdate();
}

void OtaUpdateActivity::askToUpdate() {
  ConfirmationActivity::Question question;
#if CP_ORBIT_PROFILE
  // The version, what happens to the reader's things, then the opening lines of the notes: the
  // dialog drops message lines from the end when the panel would not fit, so the notes go first.
  char headline[64];
  snprintf(headline, sizeof(headline), tr(STR_ORBIT_VERSION_AVAILABLE), updater.getLatestVersion().c_str());
  question.title = std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION;
  question.headline = headline;
  question.message = tr(STR_ORBIT_UPDATE_QUESTION);
  if (!updater.getReleaseNotes().empty()) {
    question.message += "\n\n" + updater.getReleaseNotes();
  }
  question.messageMaxLines = 9;
  question.acceptLabel = StrId::STR_ORBIT_INSTALL;
#else
  // With a release title, that is the headline and "New update" its caption; without one, the
  // dialog reads as it always has.
  if (updater.getReleaseName().empty()) {
    question.headline = tr(STR_NEW_UPDATE);
  } else {
    question.title = tr(STR_NEW_UPDATE);
    question.headline = updater.getReleaseName();
    question.headlineMaxLines = 2;
  }
  // Several lines in one slot: FUI's layoutText() breaks on \n explicitly and keeps a blank
  // line (FreeInkUICore.h), so the two versions and, below a gap, the opening lines of the
  // release notes each start their own line without needing more text slots.
  question.message = std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION + "\n" +
                     std::string(tr(STR_NEW_VERSION)) + updater.getLatestVersion();
  if (!updater.getReleaseNotes().empty()) {
    question.message += "\n\n" + updater.getReleaseNotes();
  }
  // Two version lines, the gap, and up to five lines of notes; ConfirmDialog takes lines back
  // if the panel would not fit the screen.
  question.messageMaxLines = 8;
  question.acceptLabel = StrId::STR_UPDATE;
#endif

  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, std::move(question)),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             finish();
                             return;
                           }
                           startUpdate();
                         });
}

void OtaUpdateActivity::onEnter() {
  Activity::onEnter();

  // Free the heap the WiFi stack needs before it is brought up, not after -
  // association itself is the allocation-heavy step, well ahead of TLS. That
  // includes the per-category SettingInfo vectors of the SettingsActivity below
  // us, which fragment the heap; onExit() reboots, so they are never needed again.
  // WifiSelectionActivity sets WIFI_STA itself, so no radio work happens here.
  releaseMemoryForDownload(renderer, "OTA");

  if (WiFi.status() == WL_CONNECTED) {
    onWifiSelectionComplete(true);
    return;
  }

  // Launch WiFi selection subactivity
  LOG_DBG("OTA", "Launching WifiSelectionActivity...");
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OtaUpdateActivity::onExit() {
  Activity::onExit();

  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void OtaUpdateActivity::render(RenderLock&&) {
  // Nothing of our own while asking: the question is the ConfirmationActivity above.
  if (state == WAITING_CONFIRMATION) return;
#if CP_ORBIT_PROFILE
  renderOrbit();
  return;
#endif

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect contentRect = UITheme::getContentRect(renderer, true, false);

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{contentRect.x, metrics.topPadding, contentRect.width, metrics.headerHeight},
                 tr(STR_UPDATE));
  const auto height = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = contentRect.y + (contentRect.height - height) / 2;

  float updaterProgress = 0;
  if (state == UPDATE_IN_PROGRESS) {
    LOG_DBG("OTA", "Update progress: %d / %d", updater.getProcessedSize(), updater.getTotalSize());
    updaterProgress = static_cast<float>(updater.getProcessedSize()) / static_cast<float>(updater.getTotalSize());
    // Only update every 2% at the most
    if (static_cast<int>(updaterProgress * 50) == lastUpdaterPercentage / 2) {
      return;
    }
    lastUpdaterPercentage = static_cast<int>(updaterProgress * 100);
  }

  if (state == CHECKING_FOR_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_CHECKING_UPDATE));
  } else if (state == UPDATE_IN_PROGRESS) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_UPDATING));

    int y = top + height + metrics.verticalSpacing;
    y = GUI.drawProgressBar(renderer,
                            Rect{contentRect.x + metrics.contentSidePadding, y,
                                 contentRect.width - metrics.contentSidePadding * 2, metrics.progressBarHeight},
                            static_cast<int>(updaterProgress * 100), 100) +
        metrics.verticalSpacing;
    renderer.drawCenteredText(
        UI_10_FONT_ID, y,
        (std::to_string(updater.getProcessedSize()) + " / " + std::to_string(updater.getTotalSize())).c_str());
  } else if (state == NO_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_NO_UPDATE), true, EpdFontFamily::BOLD);
    const int textWidth = contentRect.width - metrics.contentSidePadding * 2;
    const std::string current = std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION;
    const std::string latest = std::string(tr(STR_NEW_VERSION)) + updater.getLatestVersion();
    renderer.drawText(UI_10_FONT_ID, contentRect.x + metrics.contentSidePadding, top + height + metrics.verticalSpacing,
                      renderer.truncatedText(UI_10_FONT_ID, current.c_str(), textWidth).c_str());
    renderer.drawText(UI_10_FONT_ID, contentRect.x + metrics.contentSidePadding,
                      top + height * 2 + metrics.verticalSpacing * 2,
                      renderer.truncatedText(UI_10_FONT_ID, latest.c_str(), textWidth).c_str());
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FAILED) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_UPDATE_FAILED), true, EpdFontFamily::BOLD);
    const char* reason = "";
    switch (failureReason) {
      case OtaUpdater::HTTP_ERROR:
        reason = "Network error (HTTP request failed)";
        break;
      case OtaUpdater::JSON_PARSE_ERROR:
        reason = "Could not parse release info";
        break;
      case OtaUpdater::UPDATE_OLDER_ERROR:
        reason = "Available version is not newer";
        break;
      case OtaUpdater::OOM_ERROR:
        reason = "Out of memory";
        break;
      case OtaUpdater::METADATA_TOO_LARGE_ERROR:
        reason = tr(STR_RELEASE_METADATA_TOO_LARGE);
        break;
      case OtaUpdater::INTERNAL_UPDATE_ERROR:
        reason = "Internal update error";
        break;
      case OtaUpdater::NO_UPDATE:
        reason = "No firmware asset found";
        break;
      case OtaUpdater::VALIDATE_FAILED:
        reason = "Bootloader incompatible - reflash via USB with PlatformIO";
        break;
      case OtaUpdater::WRONG_DEVICE_ERROR:
        reason = tr(STR_FIRMWARE_WRONG_DEVICE);
        break;
      case OtaUpdater::CHECKSUM_ERROR:
        reason = "Download corrupted (checksum mismatch)";
        break;
      default:
        break;
    }
    if (reason[0] != '\0') {
      renderer.drawCenteredText(SMALL_FONT_ID, top + height + metrics.verticalSpacing, reason);
    }
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FINISHED) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_UPDATE_COMPLETE), true, EpdFontFamily::BOLD);
    const int hintWidth = contentRect.width - 2 * metrics.contentSidePadding;
    const auto hintLines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_POWER_ON_HINT), hintWidth, 4);
    int hintY = top + height + metrics.verticalSpacing;
    for (const auto& line : hintLines) {
      renderer.drawCenteredText(UI_10_FONT_ID, hintY, line.c_str());
      hintY += height;
    }
  }

  renderer.displayBuffer();

  if (state == FINISHED) {
    state = SHUTTING_DOWN;
  }
}

void OtaUpdateActivity::startUpdate() {
  LOG_DBG("OTA", "New update available, starting download...");
  downloadStarted = true;
  // The question drew since the check: give its glyph caches back before the transfer.
  releaseMemoryForDownload(renderer, "OTA");
  // The install now streams in one blocking call; drive the progress bar and
  // Back-to-cancel from inside the download via this callback. Throttle state
  // is a member (the callback outlives this stack frame).
  lastOtaDrawMs = 0;
  updater.setInstallProgressCallback([this](size_t, size_t) -> bool {
    mappedInput.update();
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      return false;  // abort the install
    }
    const uint32_t now = millis();
    if (now - lastOtaDrawMs >= 1000) {  // throttle e-ink redraws
      lastOtaDrawMs = now;
      requestUpdate(true);
    }
    return true;
  });
  const auto beginResult = updater.beginInstallUpdate();
  if (beginResult != OtaUpdater::UPDATE_IN_PROGRESS) {
    LOG_DBG("OTA", "Update begin failed: %d", beginResult);
    failureLogSaved = updater.saveFailureLog(beginResult);
    {
      RenderLock lock(*this);
      failureReason = beginResult;
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = UPDATE_IN_PROGRESS;
  }
  requestUpdate();
  return;
}

void OtaUpdateActivity::loop() {
  // TODO @ngxson : refactor this logic later
  if (updater.getRender()) {
    requestUpdate();
    updater.clearRender();
  }

  if (state == UPDATE_IN_PROGRESS) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      updater.cancelUpdate();
      finish();
      return;
    }

    const auto res = updater.performInstallUpdateStep();
    if (res == OtaUpdater::UPDATE_IN_PROGRESS) {
      if (updater.getRender()) {
        requestUpdate();
        updater.clearRender();
      }
      return;
    }

    if (res == OtaUpdater::OK) {
      {
        RenderLock lock(*this);
        state = FINISHED;
      }
      requestUpdate();
      return;
    }

    if (res == OtaUpdater::UPDATE_CANCELLED) {
      finish();
      return;
    }

    LOG_DBG("OTA", "Update failed: %d", res);
    failureLogSaved = updater.saveFailureLog(res);
    {
      RenderLock lock(*this);
      failureReason = res;
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  if (state == FAILED) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    }
    return;
  }

  if (state == NO_UPDATE) {
    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    }
    return;
  }

  if (state == SHUTTING_DOWN) {
    ESP.restart();
  }
}
