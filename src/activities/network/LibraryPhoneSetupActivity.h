#pragma once

#include <cstdint>
#include <string>

#include "ServerSession.h"
#include "activities/Activity.h"

// "Set up from your phone" (Settings > BookOrbit account): joins Wi-Fi, starts the web server and
// shows, in large text, the address to open on a phone. That page (/library) has a three-field
// form that saves the library login (LibraryLogin.h). The screen says when the phone has saved,
// and Back returns to the account screen, which then tests the new login.
//
// Unlike File Transfer it keeps the primary frame buffer (as Calibre does), so it can repaint
// when the login arrives: a person watching the reader learns it worked without the phone.
class LibraryPhoneSetupActivity final : public Activity {
 public:
  explicit LibraryPhoneSetupActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("LibraryPhoneSetup", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool usesWifi() const override { return true; }
  bool skipLoopDelay() override { return session.running(); }
  bool preventAutoSleep() override { return session.running(); }

 private:
  enum class State : uint8_t { Wifi, Running, Failed };

  void startServer();
  void leave();

  ServerSession session{renderer, mappedInput, "LIBWEB"};
  // Read by the render task; the loop task writes them under RenderLock once the server runs.
  State state = State::Wifi;
  std::string ip;
  std::string ssid;
  bool saved = false;
  // The web server's save count when last looked at (CrossPointWebServer::libraryLoginSaves()).
  uint8_t seenSaves = 0;
};
