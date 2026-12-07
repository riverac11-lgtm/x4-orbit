#include "BookOrbitAccountActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <WiFi.h>

#include <cstdio>
#include <cstring>

#include "MappedInputManager.h"
#include "OpdsServerStore.h"
#include "SilentRestart.h"
#include "activities/ActivityManager.h"
#include "activities/network/LibraryPhoneSetupActivity.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "util/LibraryAddress.h"
#include "util/LibraryLogin.h"

namespace {
// Rows that only show something: the selection steps over them.
bool isInfoRow(const StrId id) {
  return id == StrId::STR_LIBRARY_ADDRESS || id == StrId::STR_USERNAME || id == StrId::STR_LIB_STATUS ||
         id == StrId::STR_LIB_SYNCING;
}

// The address must leave room for the catalog path the reader adds to it.
constexpr size_t kMaxAddressLength = OpdsServerStore::MAX_URL_LENGTH - sizeof("/api/v1/opds") + 1;
}  // namespace

BookOrbitAccountActivity::BookOrbitAccountActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                   const bool testNow, const bool isRoot)
    : MenuListActivity("BookOrbitAccount", renderer, mappedInput), testNow(testNow), isRoot(isRoot) {}

void BookOrbitAccountActivity::onEnter() {
  reload();
  MenuListActivity::onEnter();
  if (testNow && hasAccount) {
    testNow = false;
    startTest();
  }
}

void BookOrbitAccountActivity::onExit() {
  MenuListActivity::onExit();
  typedPassword.clear();
  // Wi-Fi leaves the heap fragmented: a reboot gives it back (every Wi-Fi screen does this).
  if (wifiUsed && WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestartToSettings();
  }
}

void BookOrbitAccountActivity::reload() {
  const int index = LibraryLogin::findIndex();
  const OpdsServer* server = index >= 0 ? OPDS_STORE.getServer(static_cast<size_t>(index)) : nullptr;
  const BookOrbitLink::State sync = BookOrbitLink::state();  // may read the card: outside the lock

  RenderLock lock(*this);
  hasAccount = server != nullptr;
  origin = server ? LibraryAddress::originOf(server->url) : std::string{};
  username = server ? server->username : std::string{};
  syncState = sync;

  menuItems.clear();
  if (hasAccount) {
    menuItems.reserve(10);
    menuItems.push_back(SettingInfo::Action(StrId::STR_LIBRARY_ADDRESS, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_USERNAME, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_LIB_STATUS, SettingAction::None));
    // Only once known: before the first check it would say nothing true.
    if (syncState == BookOrbitLink::State::Syncing || syncState == BookOrbitLink::State::DownloadOnly) {
      menuItems.push_back(SettingInfo::Action(StrId::STR_LIB_SYNCING, SettingAction::None));
    }
    menuItems.push_back(SettingInfo::Action(StrId::STR_TEST_CONNECTION, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_CHANGE_LOGIN, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_SETUP_FROM_PHONE, SettingAction::None));
    // Most people never need it, so it sits last, under a heading that says when it is for.
    menuItems.push_back(SettingInfo::Separator(StrId::STR_LIB_IF_MOVED));
    menuItems.push_back(SettingInfo::Action(StrId::STR_CHANGE_LIBRARY_ADDRESS, SettingAction::None));
  } else {
    menuItems.reserve(3);
    menuItems.push_back(SettingInfo::Action(StrId::STR_LIB_STATUS, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_SET_UP_LOGIN, SettingAction::None));
    menuItems.push_back(SettingInfo::Action(StrId::STR_SETUP_FROM_PHONE, SettingAction::None));
  }
  // Open on the first thing to press: Test connection, or Set up library login.
  selectedIndex = 0;
  initMenuList();
}

void BookOrbitAccountActivity::setStatus(const Status next) {
  {
    RenderLock lock(*this);
    status = next;
  }
  requestUpdate();
}

bool BookOrbitAccountActivity::isRowSelectable(const int index) const {
  return MenuListActivity::isRowSelectable(index) && !isInfoRow(menuItems[index].nameId);
}

std::string BookOrbitAccountActivity::getItemValueString(const int index) const {
  const StrId id = menuItems[index].nameId;
  if (id == StrId::STR_LIBRARY_ADDRESS) return origin;
  if (id == StrId::STR_USERNAME) return username.empty() ? std::string(tr(STR_NOT_SET)) : username;
  if (id == StrId::STR_LIB_SYNCING) {
    return syncState == BookOrbitLink::State::Syncing ? tr(STR_LIB_SYNC_ON) : tr(STR_LIB_SYNC_OFF);
  }
  if (id != StrId::STR_LIB_STATUS) return {};
  if (!hasAccount) return tr(STR_LIB_NOT_SET_UP);
  switch (status) {
    case Status::Checking:
      return tr(STR_LIB_CHECKING);
    case Status::Connected:
      return tr(STR_LIB_CONNECTED);
    case Status::WrongLogin:
      return tr(STR_LIB_WRONG_LOGIN);
    case Status::NoInternet:
      return tr(STR_LIB_NO_INTERNET);
    case Status::CantReach:
      return tr(STR_LIB_CANT_REACH);
    case Status::SaveFailed:
      return tr(STR_LIB_SAVE_FAILED);
    case Status::NotChecked:
      break;
  }
  return tr(STR_LIB_NOT_CHECKED);
}

void BookOrbitAccountActivity::onActionSelected(const int index) {
  if (status == Status::Checking) return;  // a test is under way
  const StrId id = menuItems[index].nameId;
  if (id == StrId::STR_TEST_CONNECTION) {
    startTest();
  } else if (id == StrId::STR_CHANGE_LOGIN) {
    startFlow(Flow::ChangeLogin);
  } else if (id == StrId::STR_SET_UP_LOGIN) {
    startFlow(Flow::FirstSetup);
  } else if (id == StrId::STR_CHANGE_LIBRARY_ADDRESS) {
    startFlow(Flow::ChangeAddress);
  } else if (id == StrId::STR_SETUP_FROM_PHONE) {
    openPhoneSetup();
  }
}

void BookOrbitAccountActivity::onBackPressed() {
  if (isRoot) {
    activityManager.goToSettings();
  } else {
    finish();
  }
}

// --- Guided login -----------------------------------------------------------------------------

std::string BookOrbitAccountActivity::stepTitle(const int step, const char* field) const {
  const int steps = flow == Flow::FirstSetup ? 3 : flow == Flow::ChangeLogin ? 2 : 1;
  if (steps == 1) return field;
  char title[96];
  snprintf(title, sizeof(title), tr(STR_LIB_STEP), step, steps, field);
  return title;
}

void BookOrbitAccountActivity::startFlow(const Flow next) {
  flow = next;
  typedAddress.clear();
  typedUsername = username;
  typedPassword.clear();
  if (flow == Flow::ChangeLogin) {
    askUsername();
  } else {
    askAddress(/*retry=*/false);
  }
}

void BookOrbitAccountActivity::askAddress(const bool retry) {
  // A first setup starts from "https://", so only the name is left to type.
  const std::string prefill = retry ? typedAddress : origin.empty() ? std::string("https://") : origin;
  const std::string title = retry ? std::string(tr(STR_LIB_ADDRESS_WRONG)) : stepTitle(1, tr(STR_LIBRARY_ADDRESS));
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, title, prefill, kMaxAddressLength, InputType::Url),
      [this](const ActivityResult& result) {
        if (result.isCancelled) return;
        typedAddress = std::get<KeyboardResult>(result.data).text;
        if (LibraryAddress::originFromTyped(typedAddress).empty()) {
          askAddress(/*retry=*/true);
        } else if (flow == Flow::ChangeAddress) {
          saveFlow();
        } else {
          askUsername();
        }
      });
}

void BookOrbitAccountActivity::askUsername() {
  const int step = flow == Flow::FirstSetup ? 2 : 1;
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, stepTitle(step, tr(STR_USERNAME)), typedUsername,
                                              OpdsServerStore::MAX_USERNAME_LENGTH, InputType::Text),
      [this](const ActivityResult& result) {
        if (result.isCancelled) return;
        typedUsername = std::get<KeyboardResult>(result.data).text;
        askPassword();
      });
}

void BookOrbitAccountActivity::askPassword() {
  const int step = flow == Flow::FirstSetup ? 3 : 2;
  // Starts empty: the saved password is never shown, and a new login needs its own.
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, stepTitle(step, tr(STR_PASSWORD)), "",
                                              OpdsServerStore::MAX_PASSWORD_LENGTH, InputType::Password),
      [this](const ActivityResult& result) {
        if (result.isCancelled) return;
        typedPassword = std::get<KeyboardResult>(result.data).text;
        saveFlow();
      });
}

void BookOrbitAccountActivity::saveFlow() {
  LibraryLogin::SaveError error;
  if (flow == Flow::ChangeAddress) {
    // The address alone: username and password stay as saved.
    error = LibraryLogin::save(typedAddress, username, nullptr);
  } else {
    error = LibraryLogin::save(flow == Flow::FirstSetup ? typedAddress : std::string{}, typedUsername, &typedPassword);
  }
  typedPassword.clear();
  reload();
  if (error != LibraryLogin::SaveError::None) {
    LOG_ERR("LIB", "Saving the login failed (%d)", static_cast<int>(error));
    setStatus(Status::SaveFailed);
    return;
  }
  // Saved: say straight away whether it works.
  startTest();
}

// --- Test connection --------------------------------------------------------------------------

void BookOrbitAccountActivity::startTest() {
  if (!hasAccount) return;
  setStatus(Status::Checking);
  if (WiFi.status() == WL_CONNECTED) {
    testPending = true;
    return;
  }
  wifiUsed = true;
  // The picker joins a saved network by itself and asks only when there is none in reach.
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) {
                           if (result.isCancelled) {
                             setStatus(Status::NoInternet);
                             return;
                           }
                           testPending = true;
                         });
}

void BookOrbitAccountActivity::runTest() {
  Status next = Status::CantReach;
  switch (LibraryLogin::test()) {
    case LibraryLogin::TestResult::Connected:
      next = Status::Connected;
      // The login works: ask BookOrbit whether it may also sync (BookOrbitLink owns that check).
      BookOrbitLink::refresh();
      break;
    case LibraryLogin::TestResult::WrongLogin:
      next = Status::WrongLogin;
      break;
    case LibraryLogin::TestResult::NoInternet:
      next = Status::NoInternet;
      break;
    case LibraryLogin::TestResult::NoAccount:
      next = Status::NotChecked;
      break;
    case LibraryLogin::TestResult::CantReach:
      break;
  }
  // The syncing row may appear or go with the new state; the status survives the rebuild.
  reload();
  setStatus(next);
  // Keys pressed during the blocking request are not meant for the result screen.
  mappedInput.update();
}

void BookOrbitAccountActivity::loop() {
  if (testPending) {
    testPending = false;
    requestUpdateAndWait();  // "Checking..." on screen before the request blocks the loop
    runTest();
    return;
  }
  MenuListActivity::loop();
}

// --- Set up from your phone -------------------------------------------------------------------

void BookOrbitAccountActivity::openPhoneSetup() {
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    // A test left Wi-Fi up and the heap in pieces; the web server needs it whole, so start fresh.
    WiFi.disconnect(false);
    delay(30);
    silentRestartToLibraryPhoneSetup();
    return;
  }
  // Replaces Settings too: the web server wants the heap a screen kept underneath would hold.
  activityManager.goToLibraryPhoneSetup();
}

void BookOrbitAccountActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect contentRect = listContentRect();
  GUI.drawHeader(renderer, listHeaderRect(), tr(STR_BOOKORBIT_ACCOUNT));
  const int contentTop = contentRect.y + metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = contentRect.y + contentRect.height - contentTop - metrics.verticalSpacing * 2;
  drawMenuList(Rect{contentRect.x, contentTop, contentRect.width, contentHeight});
  drawListHints();
  renderer.displayBuffer();
}
