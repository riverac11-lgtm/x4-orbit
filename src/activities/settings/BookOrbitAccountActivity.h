#pragma once

#include <cstdint>
#include <string>

#include "activities/MenuListActivity.h"
#include "util/BookOrbitLink.h"

// Settings > "BookOrbit account": the library login in plain words, for people who are not
// technical. It shows the library address, the username, whether the login works and whether
// syncing is on, and lets them test it, change the login one field per screen, or type it on a
// phone. With no library yet, the same screen sets one up. The login is the BookOrbit entry in
// OpdsServerStore (LibraryLogin.h); the detailed server list stays under System > Network.
class BookOrbitAccountActivity final : public MenuListActivity {
 public:
  // `testNow`: test the saved login on arrival. `isRoot`: opened after a restart with nothing
  // below it, so Back opens Settings instead of popping.
  BookOrbitAccountActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool testNow = false,
                           bool isRoot = false);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  // A test brings Wi-Fi up; onExit() takes it down again.
  bool usesWifi() const override { return true; }

 private:
  enum class Status : uint8_t { NotChecked, Checking, Connected, WrongLogin, NoInternet, CantReach, SaveFailed };
  // The guided keyboard sequences. Cancelling any step drops the whole flow; nothing is saved.
  enum class Flow : uint8_t { FirstSetup, ChangeLogin, ChangeAddress };

  std::string getItemValueString(int index) const override;
  void onActionSelected(int index) override;
  void onBackPressed() override;
  [[nodiscard]] bool isRowSelectable(int index) const override;

  // Re-reads the saved login and rebuilds the rows for it. Loop task only.
  void reload();
  void setStatus(Status next);

  void startFlow(Flow next);
  void askAddress(bool retry);
  void askUsername();
  void askPassword();
  void saveFlow();
  // The keyboard's title: "Step 2 of 3: Username", or the field alone outside a multi-step flow.
  std::string stepTitle(int step, const char* field) const;

  void startTest();
  void runTest();
  void openPhoneSetup();

  bool testNow;
  bool isRoot;
  // Set once a Wi-Fi screen was opened: onExit() restarts to give the heap back.
  bool wifiUsed = false;
  // Loop task: run the test on the next pass, after the "Checking..." frame is on screen.
  bool testPending = false;

  // Read by the render task through getItemValueString(); written under RenderLock.
  bool hasAccount = false;
  std::string origin;
  std::string username;
  Status status = Status::NotChecked;
  BookOrbitLink::State syncState = BookOrbitLink::State::NoAccount;

  // The flow in progress. Loop task only; typedPassword is wiped once saved or dropped.
  Flow flow = Flow::ChangeLogin;
  std::string typedAddress;
  std::string typedUsername;
  std::string typedPassword;
};
