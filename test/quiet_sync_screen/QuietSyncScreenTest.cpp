// The quiet push on closing a book (util/QuietSyncScreen.h): one "Syncing" screen however many
// states the sync passes through, and a failure notice that leaves on its own or on a button.

#include <gtest/gtest.h>

#include "util/QuietSyncScreen.h"

namespace {

using QuietSyncScreen::failureNoticeOver;
using QuietSyncScreen::kFailureNoticeMs;
using QuietSyncScreen::Screen;
using QuietSyncScreen::toDraw;

// Replays the renders a closing push asks for (mapping, Wi-Fi, clock, hash, upload), as
// KOReaderSyncActivity::render() does: draw what toDraw() returns and remember it.
TEST(QuietSyncScreen, WorkingScreenIsDrawnOnceAcrossTheWholeSync) {
  Screen onPanel = Screen::None;
  int draws = 0;
  for (int step = 0; step < 6; step++) {
    const Screen draw = toDraw(Screen::Working, onPanel);
    if (draw != Screen::None) {
      onPanel = draw;
      draws++;
    }
  }
  EXPECT_EQ(draws, 1);
  EXPECT_EQ(onPanel, Screen::Working);
}

TEST(QuietSyncScreen, FailureReplacesTheWorkingScreenOnce) {
  Screen onPanel = Screen::Working;
  EXPECT_EQ(toDraw(Screen::NoWifi, onPanel), Screen::NoWifi);
  onPanel = Screen::NoWifi;
  EXPECT_EQ(toDraw(Screen::NoWifi, onPanel), Screen::None);
  EXPECT_EQ(toDraw(Screen::NoLibrary, Screen::Working), Screen::NoLibrary);
}

TEST(QuietSyncScreen, StatesWithoutAScreenDrawNothing) {
  EXPECT_EQ(toDraw(Screen::None, Screen::None), Screen::None);
  EXPECT_EQ(toDraw(Screen::None, Screen::Working), Screen::None);
}

TEST(QuietSyncScreen, FailureNoticeStaysUpForItsTime) {
  const uint32_t shown = 10000;
  EXPECT_FALSE(failureNoticeOver(shown, shown, false));
  EXPECT_FALSE(failureNoticeOver(shown, shown + kFailureNoticeMs - 1, false));
  EXPECT_TRUE(failureNoticeOver(shown, shown + kFailureNoticeMs, false));
}

TEST(QuietSyncScreen, AButtonDismissesTheNoticeAtOnce) { EXPECT_TRUE(failureNoticeOver(10000, 10000, true)); }

TEST(QuietSyncScreen, NoticeTimingSurvivesTheMillisWrap) {
  const uint32_t shown = UINT32_MAX - 100;
  EXPECT_FALSE(failureNoticeOver(shown, 50, false));  // 151 ms later
  EXPECT_TRUE(failureNoticeOver(shown, kFailureNoticeMs, false));
}

}  // namespace
