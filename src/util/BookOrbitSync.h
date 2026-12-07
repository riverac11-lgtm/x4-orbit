#pragma once

#include <cstddef>
#include <string>

// Reading-position sync with BookOrbit on x4-orbit, built on the existing progress-sync client
// (lib/KOReaderSync, KOReaderSyncActivity). Its own settings screen is not used: the client is
// pointed at the BookOrbit account (BookOrbitLink) and only while BookOrbitLink::syncAllowed().
// On other builds every function here does nothing and the client keeps its own settings.
namespace BookOrbitSync {

// Points the sync client at the BookOrbit account when syncAllowed(), and clears its login
// otherwise, so every existing "has a sync login" check (reader menu, close push, ...) follows the
// account. RAM only: nothing is written to the client's own settings file. Cheap; call it at boot,
// after a login check, and right before a sync starts.
void apply();

// True on x4-orbit, where sync follows the account: a closed book always sends its position (no
// setting), and syncs the reader starts by itself fail quietly.
bool followsAccount();

// ---- The charging run: positions of recently read books ----
// A reader put to sleep in a book never closes it, so the charging run uploads where the recently
// read books are. Mapped from the card before Wi-Fi (the chapter scan is the memory peak), sent
// once Wi-Fi is up. Unchanged positions are not sent again.
constexpr size_t kMaxRecentBooks = 3;
struct Pending {
  std::string hash;  // the book's document id (partial MD5 of the file)
  std::string xpath;
  float percentage = 0.0f;
  int spine = 0;
  int page = 0;
  int spineCount = 0;
};
struct PendingList {
  Pending items[kMaxRecentBooks];
  size_t count = 0;
};
// The card only. `keepGoing(ctx)` false stops early (may be null).
void preparePositions(PendingList& out, bool (*keepGoing)(void*), void* ctx);
// Wi-Fi must be up. Does nothing unless syncAllowed(). A network failure stops quietly; the next
// charge tries again.
void sendPositions(const PendingList& list, bool (*keepGoing)(void*), void* ctx);

}  // namespace BookOrbitSync
