// A session past midnight: each day keeps the reading done on it.
//
// The store files a session under the day it began, so an hour read from 23:30 went to the day before, and the streak
// lost the day it was read on. CrossInk e7760b58 (Julia Nguyen) keeps dated arrays for this; here the session is cut in
// two at the first page turn of the new day.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "Arduino.h"
#include "HalClock.h"
#include "ReadingSessionLog.h"
#include "ReadingSessionTracker.h"
#include "ReadingStats.h"
#include "util/BookOrbitStatus.h"

namespace {

struct Session {
  std::string docId;
  uint32_t seconds;
  uint32_t pages;
  uint8_t progress;
  time_t walltime;
};
std::vector<Session> g_sessions;
std::vector<Session> g_logged;  // what the recent-sessions log was handed

// What went to the BookOrbit queue (BookOrbitStatus), and whether this reader syncs.
struct Queued {
  std::string hash;
  uint8_t startPercent;
  uint8_t endPercent;
  uint32_t seconds;
  uint32_t start;
};
std::vector<Queued> g_queued;
bool g_orbitSync = false;
const std::string kHash = "0123456789abcdef0123456789abcdef";

time_t g_now = 0;
bool g_synced = true;

constexpr time_t kDay = 86400;
constexpr time_t kDayStart = 20463 * kDay;  // any day: the stub store's days are UTC
constexpr time_t kBeforeMidnight = kDayStart + kDay - 120;

}  // namespace

namespace HalClock {
time_t now() { return g_now; }
bool isSynced() { return g_synced; }
}  // namespace HalClock

// The store as a recorder: what the tracker hands it is what the test reads. A day is 86400 s of the epoch.
ReadingStatsStore ReadingStatsStore::instance;
uint16_t localDayIndexFromEpoch(const time_t epoch) { return static_cast<uint16_t>(epoch / kDay); }
ReadingStatsStore::WriteResult ReadingStatsStore::recordSession(const std::string& docId, const std::string&,
                                                                const std::string&, const uint32_t seconds,
                                                                const uint32_t pages, const uint8_t progress,
                                                                const time_t walltime) {
  g_sessions.push_back({docId, seconds, pages, progress, walltime});
  return WriteResult::Done;
}
void ReadingSessionLog::append(const std::string& docId, const uint32_t seconds, const uint32_t pages) {
  g_logged.push_back({docId, seconds, pages, 0, 0});
}
std::string BookOrbitStatus::hashFor(const std::string& bookPath) {
  return g_orbitSync && !bookPath.empty() ? kHash : std::string();
}
BookOrbitQueue::Stamp BookOrbitStatus::stampNow() {
  BookOrbitQueue::Stamp stamp;
  stamp.time = static_cast<uint32_t>(g_now);
  return stamp;
}
void BookOrbitStatus::queueSession(const std::string& hash, const uint8_t startPercent, const uint8_t endPercent,
                                   const uint32_t seconds, const BookOrbitQueue::Stamp& start) {
  g_queued.push_back({hash, startPercent, endPercent, seconds, start.time});
}
ReadingStatsStore::WriteResult ReadingStatsStore::markFinished(const std::string&, const std::string&,
                                                               const std::string&, time_t) {
  return WriteResult::Done;
}

namespace {

class Tracker : public ::testing::Test {
 protected:
  void SetUp() override {
    g_sessions.clear();
    g_logged.clear();
    g_queued.clear();
    g_orbitSync = false;
    host_clock::valueRef() = 1000;
    g_now = kBeforeMidnight;
    g_synced = true;
  }

  // Reading on for `seconds`, then a page turn.
  void readFor(const uint32_t seconds) {
    host_clock::valueRef() += seconds * 1000UL;
    g_now += seconds;
    tracker.onPageTurn();
  }

  ReadingSessionTracker tracker;
};

uint16_t dayOf(const Session& session) { return localDayIndexFromEpoch(session.walltime); }

}  // namespace

TEST_F(Tracker, ASessionWithinOneDayIsOneSession) {
  tracker.begin("doc", "T", "A");
  readFor(30);
  readFor(30);
  tracker.end();
  ASSERT_EQ(g_sessions.size(), 1u);
  EXPECT_EQ(g_sessions[0].seconds, 60u);
  EXPECT_EQ(g_sessions[0].pages, 2u);
}

TEST_F(Tracker, ReadingPastMidnightIsFiledUnderBothDays) {
  tracker.begin("doc", "T", "A");
  readFor(60);  // 23:59:00
  readFor(80);  // 00:00:20: the first turn of the new day
  readFor(40);
  readFor(40);
  tracker.end();
  ASSERT_EQ(g_sessions.size(), 2u);
  EXPECT_EQ(dayOf(g_sessions[0]), localDayIndexFromEpoch(kBeforeMidnight));
  EXPECT_EQ(dayOf(g_sessions[1]), localDayIndexFromEpoch(kBeforeMidnight) + 1);
  EXPECT_EQ(g_sessions[0].seconds, 140u);
  EXPECT_EQ(g_sessions[1].seconds, 80u);
}

TEST_F(Tracker, NoSecondAndNoPageIsLostAtTheCut) {
  tracker.begin("doc", "T", "A");
  readFor(60);
  readFor(80);
  readFor(40);
  tracker.end();
  ASSERT_EQ(g_sessions.size(), 2u);
  EXPECT_EQ(g_sessions[0].seconds + g_sessions[1].seconds, 180u);
  EXPECT_EQ(g_sessions[0].pages + g_sessions[1].pages, 3u);
}

TEST_F(Tracker, TheCutKeepsTheBookAndItsProgress) {
  tracker.begin("doc", "T", "A");
  tracker.updateProgress(42);
  readFor(150);
  EXPECT_TRUE(tracker.isActive());
  EXPECT_EQ(tracker.getDocId(), "doc");
  tracker.end();
  ASSERT_EQ(g_sessions.size(), 2u);
  EXPECT_EQ(g_sessions[0].progress, 42);
  EXPECT_EQ(g_sessions[1].progress, 42);
}

// The reader's "current session" card is one sitting, whichever days it is filed under.
TEST_F(Tracker, TheLiveFiguresRunOnAcrossTheCut) {
  tracker.begin("doc", "T", "A");
  readFor(60);
  readFor(80);
  readFor(40);
  EXPECT_EQ(tracker.getLiveSeconds(), 180u);
  EXPECT_EQ(tracker.getLivePages(), 3u);
}

TEST_F(Tracker, WithoutAClockThereIsNoDayToCutAt) {
  g_synced = false;
  tracker.begin("doc", "T", "A");
  readFor(60);
  readFor(80);
  tracker.end();
  EXPECT_EQ(g_sessions.size(), 1u);
}

// A clock corrected backwards is not a new day of reading.
TEST_F(Tracker, AClockSetBackIsNoCut) {
  tracker.begin("doc", "T", "A");
  g_now -= 2 * kDay;
  readFor(60);
  tracker.end();
  EXPECT_EQ(g_sessions.size(), 1u);
}

// The recent-sessions bars show sittings: one past midnight is one bar, not two.
TEST_F(Tracker, TheSessionLogTakesASittingOnceAndWhole) {
  tracker.begin("doc", "T", "A");
  readFor(60);
  readFor(80);  // cut at midnight here
  readFor(40);
  tracker.end();
  ASSERT_EQ(g_sessions.size(), 2u);
  ASSERT_EQ(g_logged.size(), 1u);
  EXPECT_EQ(g_logged[0].docId, "doc");
  EXPECT_EQ(g_logged[0].seconds, 180u);
  EXPECT_EQ(g_logged[0].pages, 3u);
}

TEST_F(Tracker, EverySittingReachesTheSessionLog) {
  tracker.begin("doc", "T", "A");
  readFor(30);
  tracker.end();
  tracker.begin("other", "T", "A");
  readFor(20);
  tracker.end();
  ASSERT_EQ(g_logged.size(), 2u);  // the log itself leaves out the short ones (ReadingInsightsTest)
  EXPECT_EQ(g_logged[1].docId, "other");
}

// ---- BookOrbit (x4-orbit): reading time goes to the queue only while syncing is on ----

TEST_F(Tracker, NotSyncingQueuesNothing) {
  tracker.begin("doc", "T", "A", "/book.epub");
  readFor(30);
  tracker.end();
  EXPECT_TRUE(g_queued.empty());
}

TEST_F(Tracker, ASessionIsQueuedWithItsStartAndEndProgress) {
  g_orbitSync = true;
  g_now = kDayStart + 3600;
  tracker.begin("doc", "T", "A", "/book.epub");
  tracker.updateProgress(10);
  readFor(30);
  tracker.updateProgress(12);
  readFor(30);
  tracker.updateProgress(14);
  tracker.end();
  ASSERT_EQ(g_queued.size(), 1u);
  EXPECT_EQ(g_queued[0].hash, kHash);
  EXPECT_EQ(g_queued[0].startPercent, 10);
  EXPECT_EQ(g_queued[0].endPercent, 14);
  EXPECT_EQ(g_queued[0].seconds, 60u);
  EXPECT_EQ(g_queued[0].start, static_cast<uint32_t>(kDayStart + 3600));
}

TEST_F(Tracker, WithoutABookPathNothingIsQueued) {
  g_orbitSync = true;
  tracker.begin("doc", "T", "A");
  readFor(30);
  tracker.end();
  EXPECT_TRUE(g_queued.empty());
}

// Each part of a sitting cut at midnight is a session of its own, for the same book.
TEST_F(Tracker, TheCutQueuesBothPartsForTheSameBook) {
  g_orbitSync = true;
  tracker.begin("doc", "T", "A", "/book.epub");
  tracker.updateProgress(40);
  readFor(60);
  tracker.updateProgress(41);
  readFor(80);  // cut here
  tracker.updateProgress(43);
  readFor(40);
  tracker.end();
  ASSERT_EQ(g_queued.size(), 2u);
  EXPECT_EQ(g_queued[0].hash, kHash);
  EXPECT_EQ(g_queued[1].hash, kHash);
  EXPECT_EQ(g_queued[0].startPercent, 40);
  EXPECT_EQ(g_queued[1].startPercent, 41);
  EXPECT_EQ(g_queued[1].endPercent, 43);
  EXPECT_EQ(g_queued[0].seconds + g_queued[1].seconds, 180u);
}
