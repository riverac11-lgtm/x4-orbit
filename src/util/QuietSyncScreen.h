#pragma once

#include <cstdint>

// x4-orbit sends the reading position when a book is closed (KOReaderSyncActivity::quietSync()).
// The reader did not ask for that sync, so it gets one plain "Syncing, please wait..." screen while
// Wi-Fi comes up and the position goes out, and on a failure one short notice before Home. Wi-Fi
// lists, "Connecting to <network>" and result pages are for syncs the reader asked for.
//
// The two decisions behind that, kept out of the activity so the host tests can replay them.
namespace QuietSyncScreen {

enum class Screen : uint8_t {
  None,       // draw nothing (a state with no screen of its own, or one about to leave)
  Working,    // "Syncing, please wait..."
  NoWifi,     // no saved network could be joined
  NoLibrary,  // joined, but the position did not reach the library
};

// What render() should draw now: `wanted`, unless the panel already shows it. The sync moves
// through several states (mapping, Wi-Fi, clock, upload) that each ask for a render; drawing the
// same screen again at each step is the flicker this removes.
constexpr Screen toDraw(const Screen wanted, const Screen onPanel) { return wanted == onPanel ? Screen::None : wanted; }

// How long a failure notice stays up before Home, counted from when it reached the panel.
constexpr uint32_t kFailureNoticeMs = 2500;

// Whether the failure notice has been up long enough, or a button dismissed it. Unsigned
// subtraction keeps it right across the millis() wrap.
constexpr bool failureNoticeOver(const uint32_t shownAtMs, const uint32_t nowMs, const bool buttonPressed) {
  return buttonPressed || nowMs - shownAtMs >= kFailureNoticeMs;
}

}  // namespace QuietSyncScreen
