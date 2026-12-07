#include <gtest/gtest.h>

#include <string>

#include "BookOrbitLinkState.h"
#include "BookOrbitPushLog.h"

using BookOrbitLink::State;
using namespace BookOrbitLinkState;

namespace {
const std::string kHashA(32, 'a');
const std::string kHashB(32, 'b');
std::string hashN(const int n) {
  std::string h(32, '0');
  h[31] = static_cast<char>('0' + n);
  return h;
}
}  // namespace

// ---- The login check ----

TEST(BookOrbitLinkState, AnswerFromHttpStatus) {
  EXPECT_EQ(answerFor(200), Answer::Accepted);
  EXPECT_EQ(answerFor(204), Answer::Accepted);
  EXPECT_EQ(answerFor(401), Answer::Refused);
  EXPECT_EQ(answerFor(403), Answer::Refused);   // sync turned off for this login
  EXPECT_EQ(answerFor(0), Answer::NoAnswer);    // no reply
  EXPECT_EQ(answerFor(429), Answer::NoAnswer);  // rate limited: says nothing about the login
  EXPECT_EQ(answerFor(500), Answer::NoAnswer);
  EXPECT_EQ(answerFor(502), Answer::NoAnswer);
  EXPECT_EQ(answerFor(404), Answer::NoAnswer);
  EXPECT_EQ(answerFor(302), Answer::NoAnswer);
}

TEST(BookOrbitLinkState, AcceptedSyncsRefusedDownloadsNoAnswerKeeps) {
  for (const State before : {State::Unchecked, State::DownloadOnly, State::Syncing}) {
    EXPECT_EQ(afterCheck(before, Answer::Accepted), State::Syncing);
    EXPECT_EQ(afterCheck(before, Answer::Refused), State::DownloadOnly);
    EXPECT_EQ(afterCheck(before, Answer::NoAnswer), before);
  }
}

TEST(BookOrbitLinkState, LoginTagFollowsUsernameAndKey) {
  const uint32_t tag = loginTag("anna", "0123456789abcdef0123456789abcdef");
  EXPECT_EQ(tag, loginTag("anna", "0123456789abcdef0123456789abcdef"));
  EXPECT_NE(tag, loginTag("Anna", "0123456789abcdef0123456789abcdef"));
  EXPECT_NE(tag, loginTag("anna", "0123456789abcdef0123456789abcdee"));
  // The separator keeps "ab"+"c" apart from "a"+"bc".
  EXPECT_NE(loginTag("ab", "c"), loginTag("a", "bc"));
}

TEST(BookOrbitLinkState, SavedStateOnlyForTheSameLogin) {
  Saved saved{State::Syncing, "anna", 1234};
  EXPECT_EQ(stateFor(&saved, "anna", 1234), State::Syncing);
  EXPECT_EQ(stateFor(&saved, "ben", 1234), State::Unchecked);    // another username
  EXPECT_EQ(stateFor(&saved, "anna", 999), State::Unchecked);    // a new password
  EXPECT_EQ(stateFor(nullptr, "anna", 1234), State::Unchecked);  // never checked
  saved.state = State::DownloadOnly;
  EXPECT_EQ(stateFor(&saved, "anna", 1234), State::DownloadOnly);
  saved.state = State::NoAccount;  // never stored, but not trusted either
  EXPECT_EQ(stateFor(&saved, "anna", 1234), State::Unchecked);
}

TEST(BookOrbitLinkState, FileRoundTrip) {
  for (const State st : {State::Unchecked, State::DownloadOnly, State::Syncing}) {
    const Saved in{st, "reader.one@example", 0xdeadbeef};
    std::string data;
    encode(in, data);
    Saved out;
    ASSERT_TRUE(decode(data, out)) << data;
    EXPECT_EQ(out.state, in.state);
    EXPECT_EQ(out.username, in.username);
    EXPECT_EQ(out.loginTag, in.loginTag);
  }
  std::string data;
  encode(Saved{State::Syncing, "x", 0}, data);
  EXPECT_EQ(data, "BOL1 3 00000000\nx\n");
}

TEST(BookOrbitLinkState, BadFilesAreRejected) {
  Saved out;
  EXPECT_FALSE(decode("", out));
  EXPECT_FALSE(decode("BOL1 3 00000000\n", out));                                              // no username line
  EXPECT_FALSE(decode("BOL2 3 00000000\nx\n", out));                                           // another version
  EXPECT_FALSE(decode("BOL1 7 00000000\nx\n", out));                                           // no such state
  EXPECT_FALSE(decode("BOL1 3 0000000g\nx\n", out));                                           // not hex
  EXPECT_FALSE(decode("BOL1 3 0000000\nxx\n", out));                                           // 7 hex digits
  EXPECT_FALSE(decode("BOL1 3 00000000\nx\ny\n", out));                                        // extra line
  EXPECT_FALSE(decode("BOL1 3 00000000\nx", out));                                             // cut short
  EXPECT_FALSE(decode(std::string("BOL1 3 00000000\n") + std::string(200, 'u') + "\n", out));  // too long
  EXPECT_EQ(out.state, State::Unchecked);
  EXPECT_TRUE(out.username.empty());
}

TEST(BookOrbitLinkState, OneCheckPerWifiSession) {
  EXPECT_TRUE(checkDue(false, 0, 5, true));                // first check this boot
  EXPECT_FALSE(checkDue(true, 1000, 1000 + 60000, true));  // a minute later, same login
  EXPECT_TRUE(checkDue(true, 1000, 1000 + 60000, false));  // the login changed: check now
  EXPECT_TRUE(checkDue(true, 1000, 1000 + kRecheckMs, true));
  EXPECT_TRUE(checkDue(true, 0xFFFFF000u, 0xFFFFF000u + kRecheckMs, true));  // millis() wrap
  EXPECT_FALSE(checkDue(true, 0xFFFFF000u, 0x00001000u, true));
}

// ---- What the charging run already sent ----

TEST(BookOrbitPushLog, RemembersThePagePerBook) {
  BookOrbitPushLog::Log log;
  EXPECT_FALSE(BookOrbitPushLog::contains(log, kHashA, 3, 10));
  BookOrbitPushLog::remember(log, kHashA, 3, 10);
  EXPECT_TRUE(BookOrbitPushLog::contains(log, kHashA, 3, 10));
  EXPECT_FALSE(BookOrbitPushLog::contains(log, kHashA, 3, 11));  // read on
  EXPECT_FALSE(BookOrbitPushLog::contains(log, kHashA, 4, 10));
  EXPECT_FALSE(BookOrbitPushLog::contains(log, kHashB, 3, 10));
  BookOrbitPushLog::remember(log, kHashA, 3, 11);
  EXPECT_EQ(log.count, 1u);
  EXPECT_TRUE(BookOrbitPushLog::contains(log, kHashA, 3, 11));
  EXPECT_FALSE(BookOrbitPushLog::contains(log, kHashA, 3, 10));
}

TEST(BookOrbitPushLog, NewestFirstAndBounded) {
  BookOrbitPushLog::Log log;
  for (int i = 0; i < 10; ++i) BookOrbitPushLog::remember(log, hashN(i), i, i);
  EXPECT_EQ(log.count, BookOrbitPushLog::kMaxEntries);
  EXPECT_EQ(std::string(log.entries[0].hash), hashN(9));
  EXPECT_FALSE(BookOrbitPushLog::contains(log, hashN(0), 0, 0));  // the oldest two went
  EXPECT_FALSE(BookOrbitPushLog::contains(log, hashN(1), 1, 1));
  EXPECT_TRUE(BookOrbitPushLog::contains(log, hashN(2), 2, 2));
  // A book already listed moves to the front without dropping another.
  BookOrbitPushLog::remember(log, hashN(4), 5, 6);
  EXPECT_EQ(log.count, BookOrbitPushLog::kMaxEntries);
  EXPECT_EQ(std::string(log.entries[0].hash), hashN(4));
  EXPECT_TRUE(BookOrbitPushLog::contains(log, hashN(2), 2, 2));
  EXPECT_TRUE(BookOrbitPushLog::contains(log, hashN(9), 9, 9));
}

TEST(BookOrbitPushLog, IgnoresWhatIsNotABook) {
  BookOrbitPushLog::Log log;
  BookOrbitPushLog::remember(log, "abc", 1, 1);
  BookOrbitPushLog::remember(log, std::string(32, 'z'), 1, 1);
  BookOrbitPushLog::remember(log, kHashA, -1, 1);
  EXPECT_EQ(log.count, 0u);
}

TEST(BookOrbitPushLog, FileRoundTripAndBadLines) {
  BookOrbitPushLog::Log log;
  BookOrbitPushLog::remember(log, kHashA, 3, 10);
  BookOrbitPushLog::remember(log, kHashB, 0, 0);
  std::string data;
  BookOrbitPushLog::encode(log, data);
  EXPECT_EQ(data, kHashB + " 0 0\n" + kHashA + " 3 10\n");
  BookOrbitPushLog::Log back;
  BookOrbitPushLog::decode(data, back);
  ASSERT_EQ(back.count, 2u);
  EXPECT_TRUE(BookOrbitPushLog::contains(back, kHashA, 3, 10));
  EXPECT_TRUE(BookOrbitPushLog::contains(back, kHashB, 0, 0));

  const std::string messy = "junk\n" + kHashA + " x 1\n" + kHashA + " -1 2\n" + kHashB + " 4 5\n" + kHashB + " 6 7\n" +
                            std::string(31, 'c') + " 1 1\n" + kHashA + " 1 2";  // last line unterminated
  BookOrbitPushLog::decode(messy, back);
  ASSERT_EQ(back.count, 2u);
  EXPECT_TRUE(BookOrbitPushLog::contains(back, kHashB, 4, 5));  // the first line for a book wins
  EXPECT_TRUE(BookOrbitPushLog::contains(back, kHashA, 1, 2));

  BookOrbitPushLog::decode("", back);
  EXPECT_EQ(back.count, 0u);
}
