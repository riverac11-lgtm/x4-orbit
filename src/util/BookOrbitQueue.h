#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

// The pure part of sending finished books, ratings and reading time to BookOrbit (BookOrbitStatus
// does the card and the network). Plain data and arithmetic, so the host tests run it.
//
// Two queues on the card, each a magic word followed by fixed-size records: a finished book
// (status "complete", maybe a rating) and a reading session. A record is sent at the charge run and
// dropped once BookOrbit accepted it.
namespace BookOrbitQueue {

inline constexpr size_t kHashChars = 32;                // KOReader partial MD5, lowercase hex
inline constexpr uint32_t kFinishedMagic = 0x31464F42;  // "BOF1" on the card
inline constexpr uint32_t kSessionMagic = 0x31534F42;   // "BOS1"
inline constexpr size_t kMaxFinished = 64;
inline constexpr size_t kMaxSessions = 200;
// BookOrbit drops a session under 10 s; it is not queued.
inline constexpr uint32_t kMinSessionSeconds = 10;
// The server's cap for one page event (KOREADER_MAX_EVENT_DURATION_SECONDS).
inline constexpr uint32_t kMaxEventSeconds = 86400;
// Before 2020: the clock was never set when this was stamped.
inline constexpr uint32_t kMinEpoch = 1577836800;

// When something happened, by the reader's clock. With "Use Clock" off the clock stops while the
// reader sleeps, so between two syncs it runs behind by every sleep. `anchor` is the last sync then
// (HalClock::lastSyncTime()), which lets the charge run spread such times over the real days.
struct Stamp {
  uint32_t time = 0;    // HalClock::now(); 0 when the clock was never set
  uint32_t anchor = 0;  // HalClock::lastSyncTime() at that moment
  uint8_t trusted = 0;  // 1: the clock had been synced and the reader had not slept since
};

struct Finished {
  char hash[kHashChars + 1] = {};
  uint8_t rating = 0;  // 1..5, 0 = not rated
  uint8_t reserved[2] = {};
  Stamp when;
};

struct Session {
  char hash[kHashChars + 1] = {};
  uint8_t startPercent = 0;
  uint8_t endPercent = 0;
  uint8_t reserved = 0;
  uint32_t seconds = 0;
  Stamp start;
};

// The clock at the charge run: `anchor` and `deviceBefore` are read at boot before anything could
// sync (HalClock::lastSyncTime(), HalClock::now()); `now` and `fresh` (synced this boot) at upload.
struct ClockNow {
  uint32_t anchor = 0;
  uint32_t deviceBefore = 0;
  uint32_t now = 0;
  bool fresh = false;
};

// The best estimate of the real time of `stamp`, for something lasting `duration` seconds:
//  - trusted: as stamped;
//  - stamped since the same sync this run started from: spread linearly from [anchor, deviceBefore]
//    (the clock's view) onto [anchor, now] (the real one), which keeps the order and never makes
//    two sessions overlap;
//  - otherwise the stamp, which is a lower bound (a sync came between, so the lag is unknown);
//  - never stamped: now - duration.
// Never later than now - duration. Only meaningful when `clock.fresh`.
uint32_t estimate(const ClockNow& clock, const Stamp& stamp, uint32_t duration);

// A hash as KOReaderDocumentId gives it: 32 lowercase hex digits.
bool validHash(const char* hash);
void setHash(char (&out)[kHashChars + 1], const std::string& hash);

// "2026-12-07" for `epoch` in the reader's time zone (localtime_r).
void localDate(uint32_t epoch, char (&out)[11]);

// The device fields every upload carries (PluginDeviceDto).
struct Device {
  std::string id;       // [A-Za-z0-9_-]{1,100}
  std::string model;    // <= 100 chars
  std::string version;  // <= 20 chars
};
// "x4-" + the 12 hex digits of the MAC.
std::string deviceId(const uint8_t (&mac)[6]);

// Request bodies. Each opens with the device fields; `add*` appends one entry; `close` ends it.
// POST <apiBase>/plugin/book-states (BookStatesUploadDto)
void openBookStates(std::string& out, const Device& device);
void addBookState(std::string& out, bool first, const Finished& entry, const char (&date)[11]);
// POST <apiBase>/plugin/page-stats (PageStatsUploadDto). A session becomes two page events, at its
// start and at its end, so BookOrbit derives one session with its time and its progress. Pages are
// percent of the book (totalPages 100): the reader has no whole-book page numbers.
void openPageStats(std::string& out, const Device& device);
void addPageStats(std::string& out, bool first, const Session& session, uint32_t startTime);
void close(std::string& out);

// What to do with the entries of a request, from its HTTP status (negative: no answer).
enum class Outcome : uint8_t {
  Done,   // accepted (2xx), or refused for good (400, 413, 422): drop them
  Retry,  // no answer, a server error, a login problem: keep them for the next charge
};
Outcome outcomeOf(int status);

}  // namespace BookOrbitQueue
