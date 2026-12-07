#include "BookOrbitSync.h"

#include "BuildFeatures.h"

#if CP_ORBIT_PROFILE

#include <Epub.h>
#include <FsHelpers.h>
#include <HalPowerManager.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <KOReaderDocumentId.h>
#include <KOReaderSyncClient.h>
#include <LastPushCache.h>
#include <Logging.h>
#include <ProgressComparison.h>
#include <ProgressMapper.h>
#include <WiFi.h>

#include <cstring>
#include <memory>

#include "BookOrbitLink.h"
#include "BookOrbitPushLog.h"
#include "CrossPointSettings.h"
#include "RecentBooksStore.h"
#include "activities/reader/EpubProgressRecord.h"

namespace BookOrbitSync {

namespace {
constexpr char kPushLogPath[] = "/.crosspoint/bookorbit_pushed.txt";
constexpr char kCacheDir[] = "/.crosspoint";

bool stopWanted(bool (*keepGoing)(void*), void* ctx) { return keepGoing != nullptr && !keepGoing(ctx); }

void readPushLog(BookOrbitPushLog::Log& log) {
  std::string data;
  if (Storage.exists(kPushLogPath) &&
      Storage.readFileToString("BOS", kPushLogPath, BookOrbitPushLog::kMaxEncoded, data)) {
    BookOrbitPushLog::decode(data, log);
  }
}

void writePushLog(const BookOrbitPushLog::Log& log) {
  std::string data;
  BookOrbitPushLog::encode(log, data);
  HalFile file;
  if (!Storage.openFileForWrite("BOS", kPushLogPath, file)) return;
  file.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
  file.close();
}

// The close push (KOReaderSyncActivity) already sent this page: its kosync_push.bin names it.
bool closePushSent(const std::string& cachePath, const std::string& hash, const int spine, const int page) {
  std::string data;
  const std::string path = cachePath + "/kosync_push.bin";
  if (!Storage.exists(path.c_str()) || !Storage.readFileToString("BOS", path, LastPush::kMaxEncoded, data)) {
    return false;
  }
  const auto last = LastPush::decode(reinterpret_cast<const uint8_t*>(data.data()), data.size());
  return last && hash == last->documentHash && last->spineIndex == spine && last->page == page;
}

// Maps one book's saved position to an upload. False when there is nothing worth sending.
bool prepareBook(const std::string& path, const BookOrbitPushLog::Log& log, Pending& out) {
  if (!Storage.exists(path.c_str())) return false;
  const std::string cachePath = Epub::cachePathFor(path, kCacheDir);
  std::string data;
  if (!Storage.readFileToString("BOS", cachePath + "/progress.bin", EpubProgressRecord::kMaxSize, data)) return false;
  const auto record = EpubProgressRecord::decode(reinterpret_cast<const uint8_t*>(data.data()), data.size());
  // A page count of 0: unknown (mid-build, a sync restore) or the end-of-book mark.
  if (!record || record->pageCount <= 0 || record->page < 0 || record->page >= record->pageCount) return false;

  const std::string hash = KOReaderDocumentId::calculate(path);
  if (hash.size() != BookOrbitPushLog::kHashLength) return false;
  if (BookOrbitPushLog::contains(log, hash, record->spineIndex, record->page) ||
      closePushSent(cachePath, hash, record->spineIndex, record->page)) {
    return false;
  }

  // Only a book the reader has opened before (its cached metadata): building it here is not
  // worth the time or the memory.
  auto epub = std::make_shared<Epub>(path, kCacheDir);
  if (!epub->load(false, true) || record->spineIndex >= epub->getSpineItemsCount()) return false;
  CrossPointPosition pos{};
  pos.spineIndex = record->spineIndex;
  pos.pageNumber = record->page;
  pos.totalPages = record->pageCount;
  if (record->visibleOffset) {
    pos.visibleTextOffset = *record->visibleOffset;
    pos.hasVisibleTextOffset = true;
  }
  const KOReaderPosition ko = ProgressMapper::toKOReader(epub, pos);
  if (ko.xpath.empty()) return false;
  out.hash = hash;
  out.xpath = ko.xpath;
  out.percentage = ko.percentage;
  out.spine = record->spineIndex;
  out.page = record->page;
  out.spineCount = epub->getSpineItemsCount();
  return true;
}
}  // namespace

void apply() {
  auto& store = KOREADER_STORE;
  BookOrbitLink::Account account;
  if (BookOrbitLink::syncAllowed() && BookOrbitLink::account(account)) {
    const std::string base = BookOrbitLink::apiBase(account);
    if (store.getServerUrl() != base) store.setServerUrl(base);
    if (store.getUsername() != account.username || store.getPassword() != account.password) {
      store.setCredentials(account.username, account.password);
    }
    // BookOrbit knows a book by its file's partial MD5; "furthest wins" without asking.
    store.setMatchMethod(DocumentMatchMethod::BINARY);
    store.setSyncBehavior(KOReaderSyncBehavior::SMART);
    return;
  }
  if (store.hasCredentials()) store.setCredentials("", "");
}

bool followsAccount() { return true; }

void preparePositions(PendingList& out, bool (*keepGoing)(void*), void* ctx) {
  out.count = 0;
  const auto linkState = BookOrbitLink::state();
  if (linkState != BookOrbitLink::State::Syncing && linkState != BookOrbitLink::State::Unchecked) return;

  std::string paths[kMaxRecentBooks];
  size_t pathCount = 0;
  {
    RecentBooksStore::Hold hold;
    for (const auto& book : RECENT_BOOKS.getBooks()) {
      if (pathCount >= kMaxRecentBooks) break;
      if (!FsHelpers::hasEpubExtension(book.path) || book.path.rfind("/COMPLETED/", 0) == 0) continue;
      paths[pathCount++] = book.path;
    }
  }
  if (pathCount == 0) return;

  BookOrbitPushLog::Log log;
  readPushLog(log);
  HalPowerManager::Lock powerLock;  // hashing and the chapter scan are CPU work
  for (size_t i = 0; i < pathCount && !stopWanted(keepGoing, ctx); ++i) {
    if (prepareBook(paths[i], log, out.items[out.count])) {
      LOG_DBG("BOS", "To send: %s spine %d page %d (%.4f)", paths[i].c_str(), out.items[out.count].spine,
              out.items[out.count].page, out.items[out.count].percentage);
      ++out.count;
    }
  }
}

void sendPositions(const PendingList& list, bool (*keepGoing)(void*), void* ctx) {
  if (list.count == 0 || !BookOrbitLink::syncAllowed() || WiFi.status() != WL_CONNECTED) return;
  apply();
  if (!KOREADER_STORE.hasCredentials()) return;

  BookOrbitPushLog::Log log;
  readPushLog(log);
  bool logChanged = false;
  KOReaderSyncClient::setSkipTlsValidation(SETTINGS.skipHttpsValidation != 0);
  KOReaderSyncClient::beginPersistentSession();
  for (size_t i = 0; i < list.count && !stopWanted(keepGoing, ctx); ++i) {
    const Pending& p = list.items[i];
    KOReaderProgress remote;
    const auto got = KOReaderSyncClient::getProgress(p.hash, remote);
    if (got != KOReaderSyncClient::OK && got != KOReaderSyncClient::NOT_FOUND) {
      LOG_INF("BOS", "Positions not sent: %s", KOReaderSyncClient::errorString(got));
      break;  // the next charge tries again
    }
    bool send = true;
    if (got == KOReaderSyncClient::OK) {
      if (remote.progress == p.xpath) {
        send = false;
      } else {
        // As the close push decides (KOReaderSyncActivity::handleAutoPushPreflight): never over a
        // position that is further along, judged by chapter before percentage.
        LocalReadingPosition local;
        local.spineIndex = p.spine;
        local.page = p.page;
        const auto cmp = compareProgress(local, p.percentage,
                                         ProgressMapper::peekRemote({remote.progress, remote.percentage}, p.spineCount),
                                         remote.percentage);
        send = cmp == ProgressComparison::LocalAhead;
      }
    }
    if (send) {
      KOReaderProgress up;
      up.document = p.hash;
      up.progress = p.xpath;
      up.percentage = p.percentage;
      const auto put = KOReaderSyncClient::updateProgress(up);
      if (put != KOReaderSyncClient::OK) {
        LOG_INF("BOS", "Position not sent: %s", KOReaderSyncClient::errorString(put));
        break;
      }
      LOG_INF("BOS", "Position sent: spine %d page %d (%.4f)", p.spine, p.page, p.percentage);
    }
    // Sent, or the server already has this or further: not asked again until the book moves.
    BookOrbitPushLog::remember(log, p.hash, p.spine, p.page);
    logChanged = true;
  }
  KOReaderSyncClient::endPersistentSession();
  if (logChanged) writePushLog(log);
}

}  // namespace BookOrbitSync

#else  // !CP_ORBIT_PROFILE

namespace BookOrbitSync {
void apply() {}
bool followsAccount() { return false; }
void preparePositions(PendingList& out, bool (*)(void*), void*) { out.count = 0; }
void sendPositions(const PendingList&, bool (*)(void*), void*) {}
}  // namespace BookOrbitSync

#endif
