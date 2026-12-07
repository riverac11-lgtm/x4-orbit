#pragma once

#include <cstdint>
#include <string>

#include "util/BookOrbitQueue.h"

// Finished books (with an optional 1-5 star rating) and reading time, sent to the person's
// BookOrbit account (x4-orbit v3.3). Only while BookOrbitLink::syncAllowed(): otherwise nothing is
// queued and nothing is sent. Both are queued in small files on the card and sent during the
// charging run (ChargeDelivery::runHeadless), so finishing a book or closing it never waits on
// Wi-Fi.
namespace BookOrbitStatus {

inline constexpr char kFinishedPath[] = "/.crosspoint/bookorbit-finished.bin";
inline constexpr char kSessionsPath[] = "/.crosspoint/bookorbit-sessions.bin";

// The book's BookOrbit id (KOReader partial MD5, cached beside the book's cache) when syncing is on;
// empty otherwise, or when the file cannot be read.
std::string hashFor(const std::string& bookPath);

// The clock as it is now, for a queued entry.
BookOrbitQueue::Stamp stampNow();

// Book finished: status "complete", and `rating` (1-5) when one was picked, 0 for none. A second
// finish of the same book while it waits replaces the first (keeping a rating it had).
void queueFinished(const std::string& bookPath, uint8_t rating);

// A reading session of the book `hash` (hashFor()), started at `start`.
void queueSession(const std::string& hash, uint8_t startPercent, uint8_t endPercent, uint32_t seconds,
                  const BookOrbitQueue::Stamp& start);

// ---- The charging run ----
// At boot, before Wi-Fi can sync the clock: what the clock said and its last sync.
BookOrbitQueue::ClockNow clockAtBoot();
// Wi-Fi up, clock refreshed: sends both queues and drops what BookOrbit accepted. Stops between
// requests when keepGoing(ctx) says so. Waits (sends nothing) while the clock is not synced: the
// times would be wrong.
void upload(BookOrbitQueue::ClockNow clock, bool (*keepGoing)(void*), void* ctx);

}  // namespace BookOrbitStatus
