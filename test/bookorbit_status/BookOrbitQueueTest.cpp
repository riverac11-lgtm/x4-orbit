// Finished books, stars and reading time for BookOrbit: what goes in a request, and when.
#include <gtest/gtest.h>

#include <cstdlib>
#include <ctime>
#include <string>

#include "util/BookOrbitQueue.h"

namespace bq = BookOrbitQueue;

namespace {

constexpr uint32_t kSync = 1764547200;  // 2025-12-01 00:00:00 UTC
constexpr uint32_t kDay = 86400;
const char* const kHash = "0123456789abcdef0123456789abcdef";

bq::Device device() { return bq::Device{"x4-a0b1c2d3e4f5", "Xteink X4", "x4-orbit 3.3-beta"}; }

bq::Stamp stamp(const uint32_t time, const uint32_t anchor, const bool trusted) {
  bq::Stamp s;
  s.time = time;
  s.anchor = anchor;
  s.trusted = trusted ? 1 : 0;
  return s;
}

// Synced on the 1st, then the reader was awake 2 h in all while 10 days went by.
bq::ClockNow tenDaysLater() {
  bq::ClockNow clock;
  clock.anchor = kSync;
  clock.deviceBefore = kSync + 7200;
  clock.now = kSync + 10 * kDay;
  clock.fresh = true;
  return clock;
}

class LocalTime : public ::testing::Test {
 protected:
  void SetUp() override {
    setenv("TZ", "UTC0", 1);
    tzset();
  }
};

}  // namespace

// ---- When ----

TEST(Estimate, ATrustedTimeIsKept) {
  const auto clock = tenDaysLater();
  EXPECT_EQ(bq::estimate(clock, stamp(kSync + 5 * kDay, kSync, true), 600), kSync + 5 * kDay);
}

// The clock stood still while asleep: its 2 h are spread over the 10 real days, in order.
TEST(Estimate, AStoppedClockIsSpreadOverTheRealDays) {
  const auto clock = tenDaysLater();
  EXPECT_EQ(bq::estimate(clock, stamp(kSync, kSync, false), 0), kSync);
  EXPECT_EQ(bq::estimate(clock, stamp(kSync + 3600, kSync, false), 0), kSync + 5 * kDay);
  EXPECT_EQ(bq::estimate(clock, stamp(kSync + 7200, kSync, false), 0), kSync + 10 * kDay);
}

TEST(Estimate, SpreadSessionsKeepTheirOrderAndNeverOverlap) {
  const auto clock = tenDaysLater();
  // Two sessions back to back by the stopped clock: 20 min, then the next one.
  const uint32_t first = bq::estimate(clock, stamp(kSync + 1000, kSync, false), 1200);
  const uint32_t second = bq::estimate(clock, stamp(kSync + 2200, kSync, false), 600);
  EXPECT_GE(second, first + 1200);
}

// A sync came between (the reader went online elsewhere): the lag is unknown, the stamp is a lower bound.
TEST(Estimate, AnotherSyncLeavesTheLowerBound) {
  const auto clock = tenDaysLater();
  EXPECT_EQ(bq::estimate(clock, stamp(kSync - 3 * kDay, kSync - 5 * kDay, false), 0), kSync - 3 * kDay);
}

TEST(Estimate, NeverInTheFuture) {
  auto clock = tenDaysLater();
  EXPECT_EQ(bq::estimate(clock, stamp(clock.now + 500, kSync, true), 600), clock.now - 600);
  // The end of the session, not only its start, is at or before now.
  EXPECT_EQ(bq::estimate(clock, stamp(kSync + 7200, kSync, false), 600), clock.now - 600);
}

TEST(Estimate, NoClockAtAllMeansJustBeforeNow) {
  const auto clock = tenDaysLater();
  EXPECT_EQ(bq::estimate(clock, stamp(0, 0, false), 600), clock.now - 600);
}

TEST(Estimate, AClockThatNeverRanBehindIsNotScaled) {
  bq::ClockNow clock = tenDaysLater();
  clock.deviceBefore = clock.anchor;  // nothing to spread over
  EXPECT_EQ(bq::estimate(clock, stamp(kSync, kSync, false), 0), kSync);
}

// ---- What ----

TEST(Hash, OnlyThirtyTwoLowercaseHexDigits) {
  EXPECT_TRUE(bq::validHash(kHash));
  char upper[33] = "0123456789ABCDEF0123456789abcdef";
  EXPECT_FALSE(bq::validHash(upper));
  char empty[33] = {};
  EXPECT_FALSE(bq::validHash(empty));
  bq::Finished entry;
  bq::setHash(entry.hash, "short");
  EXPECT_FALSE(bq::validHash(entry.hash));
  bq::setHash(entry.hash, kHash);
  EXPECT_TRUE(bq::validHash(entry.hash));
}

TEST(Device, IdFromTheMac) {
  const uint8_t mac[6] = {0xa0, 0xb1, 0xc2, 0xd3, 0xe4, 0xf5};
  EXPECT_EQ(bq::deviceId(mac), "x4-a0b1c2d3e4f5");
}

TEST_F(LocalTime, DateOnly) {
  char date[11];
  bq::localDate(kSync + 3 * kDay + 3600, date);
  EXPECT_STREQ(date, "2025-12-04");
}

TEST(Json, BookStatesWithAndWithoutStars) {
  bq::Finished rated;
  bq::setHash(rated.hash, kHash);
  rated.rating = 4;
  bq::Finished plain = rated;
  plain.rating = 0;
  const char date[11] = "2025-12-04";
  std::string body;
  bq::openBookStates(body, device());
  bq::addBookState(body, true, rated, date);
  bq::addBookState(body, false, plain, date);
  bq::close(body);
  EXPECT_EQ(body,
            "{\"deviceId\":\"x4-a0b1c2d3e4f5\",\"deviceModel\":\"Xteink X4\",\"pluginVersion\":\"x4-orbit "
            "3.3-beta\",\"books\":["
            "{\"hash\":\"0123456789abcdef0123456789abcdef\",\"status\":\"complete\",\"statusModified\":\"2025-12-"
            "04\",\"rating\":4},"
            "{\"hash\":\"0123456789abcdef0123456789abcdef\",\"status\":\"complete\",\"statusModified\":\"2025-12-"
            "04\"}]}");
}

// A session is two page events, so BookOrbit derives one session with its time and its progress.
TEST(Json, PageStatsSessionIsTwoEvents) {
  bq::Session session;
  bq::setHash(session.hash, kHash);
  session.startPercent = 10;
  session.endPercent = 14;
  session.seconds = 1200;
  std::string body;
  bq::openPageStats(body, device());
  bq::addPageStats(body, true, session, kSync);
  bq::close(body);
  EXPECT_EQ(body,
            "{\"deviceId\":\"x4-a0b1c2d3e4f5\",\"deviceModel\":\"Xteink X4\",\"pluginVersion\":\"x4-orbit "
            "3.3-beta\",\"books\":["
            "{\"hash\":\"0123456789abcdef0123456789abcdef\",\"events\":["
            "{\"page\":10,\"startTime\":1764547200,\"durationSeconds\":1199,\"totalPages\":100},"
            "{\"page\":14,\"startTime\":1764548399,\"durationSeconds\":1,\"totalPages\":100}]}]}");
}

// The next session can start on the second this one ended: its first event must not share the
// end event's page and start time (BookOrbit drops such a pair as a duplicate).
TEST(Json, BackToBackSessionsDoNotCollide) {
  bq::Session first;
  bq::setHash(first.hash, kHash);
  first.startPercent = 10;
  first.endPercent = 12;
  first.seconds = 600;
  bq::Session second = first;
  second.startPercent = 12;
  second.endPercent = 15;
  std::string a;
  std::string b;
  bq::addPageStats(a, true, first, kSync);
  bq::addPageStats(b, true, second, kSync + 600);
  EXPECT_NE(a.find("{\"page\":12,\"startTime\":1764547799"), std::string::npos);
  EXPECT_NE(b.find("{\"page\":12,\"startTime\":1764547800"), std::string::npos);
}

TEST(Json, DurationAndPercentAreCapped) {
  bq::Session session;
  bq::setHash(session.hash, kHash);
  session.startPercent = 250;
  session.endPercent = 100;
  session.seconds = 200000;
  std::string body;
  bq::addPageStats(body, true, session, kSync);
  EXPECT_NE(body.find("\"page\":100,\"startTime\":1764547200,\"durationSeconds\":86399"), std::string::npos);
}

TEST(Json, DeviceFieldsStayValid) {
  bq::Device dev{"x4-\"id", "Model\\", "x4-orbit 3.3-beta-with-a-long-suffix"};
  std::string body;
  bq::openBookStates(body, dev);
  bq::close(body);
  EXPECT_EQ(
      body,
      "{\"deviceId\":\"x4-id\",\"deviceModel\":\"Model\",\"pluginVersion\":\"x4-orbit 3.3-beta-wi\",\"books\":[]}");
}

// ---- Keep or drop ----

TEST(Outcome, AcceptedOrRefusedForGoodIsDropped) {
  EXPECT_EQ(bq::outcomeOf(200), bq::Outcome::Done);
  EXPECT_EQ(bq::outcomeOf(201), bq::Outcome::Done);
  EXPECT_EQ(bq::outcomeOf(400), bq::Outcome::Done);
  EXPECT_EQ(bq::outcomeOf(422), bq::Outcome::Done);
}

TEST(Outcome, EverythingElseWaitsForTheNextCharge) {
  EXPECT_EQ(bq::outcomeOf(-2), bq::Outcome::Retry);
  EXPECT_EQ(bq::outcomeOf(401), bq::Outcome::Retry);
  EXPECT_EQ(bq::outcomeOf(404), bq::Outcome::Retry);
  EXPECT_EQ(bq::outcomeOf(429), bq::Outcome::Retry);
  EXPECT_EQ(bq::outcomeOf(500), bq::Outcome::Retry);
  EXPECT_EQ(bq::outcomeOf(503), bq::Outcome::Retry);
}

// The records are written to the card as they are: their size is the file format.
TEST(Records, FixedSizes) {
  EXPECT_EQ(sizeof(bq::Finished), 48u);
  EXPECT_EQ(sizeof(bq::Session), 52u);
}
