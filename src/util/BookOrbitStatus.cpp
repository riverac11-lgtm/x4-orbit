#include "BookOrbitStatus.h"

#include <CrossPointRoots.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <KOReaderDocumentId.h>
#include <Logging.h>
#include <SecureHttpClient.h>
#include <TlsPolicy.h>
#include <esp_mac.h>

#include <cstring>

#include "CrossPointSettings.h"
#include "util/BookOrbitLink.h"

namespace BookOrbitStatus {

namespace bq = BookOrbitQueue;

namespace {
constexpr size_t kHeader = sizeof(uint32_t);
// Entries per request: a request body stays near 2 KB.
constexpr size_t kBatch = 10;
constexpr char kTmpSuffix[] = ".tmp";

// Records in `file` after its magic word; -1 when the file is not one of ours (a torn or older
// file is dropped, it is only a queue).
int recordCount(HalFile& file, const uint32_t magic, const size_t recordSize) {
  const size_t size = file.fileSize();
  uint32_t found = 0;
  if (size < kHeader || !file.seekSet(0) || file.read(&found, kHeader) != static_cast<int>(kHeader) || found != magic) {
    return -1;
  }
  return static_cast<int>((size - kHeader) / recordSize);
}

bool readRecord(HalFile& file, const int index, void* record, const size_t recordSize) {
  return file.seekSet(kHeader + static_cast<size_t>(index) * recordSize) &&
         file.read(record, recordSize) == static_cast<int>(recordSize);
}

// Opens the queue for adding: the existing file, or a new one with its magic word. `count` gets the
// records it holds.
bool openForAdding(const char* path, const uint32_t magic, const size_t recordSize, HalFile& file, int& count) {
  Storage.mkdir("/.crosspoint");
  if (Storage.exists(path) && Storage.openFileForUpdate("BOS", path, file)) {
    count = recordCount(file, magic, recordSize);
    if (count >= 0) return true;
    file.close();
  }
  if (!Storage.openFileForWrite("BOS", path, file)) return false;
  count = 0;
  return file.write(&magic, kHeader) == kHeader;
}

// Keeps the records from `from` on (the ones before were sent), or removes the file when none are
// left. Copied record by record into a new file that then replaces the old one.
void dropLeading(const char* path, const uint32_t magic, const size_t recordSize, const int from, const int count) {
  if (from <= 0) return;
  if (from >= count) {
    Storage.remove(path);
    return;
  }
  const std::string tmp = std::string(path) + kTmpSuffix;
  HalFile src;
  HalFile dst;
  if (!Storage.openFileForRead("BOS", path, src)) return;
  if (!Storage.openFileForWrite("BOS", tmp, dst)) {
    src.close();
    return;
  }
  bool ok = dst.write(&magic, kHeader) == kHeader;
  uint8_t record[sizeof(bq::Session) > sizeof(bq::Finished) ? sizeof(bq::Session) : sizeof(bq::Finished)];
  for (int i = from; ok && i < count; ++i) {
    ok = readRecord(src, i, record, recordSize) && dst.write(record, recordSize) == recordSize;
  }
  src.close();
  dst.close();
  // A failed copy leaves the queue as it was: its entries go again, and BookOrbit ignores a status
  // it already has and a page event it already stored.
  if (!ok) {
    Storage.remove(tmp.c_str());
    return;
  }
  Storage.remove(path);
  Storage.rename(tmp.c_str(), path);
}

bq::Device device() {
  uint8_t mac[6] = {};
  esp_efuse_mac_get_default(mac);
  return bq::Device{bq::deviceId(mac), "Xteink X4", "x4-orbit " CROSSPOINT_VERSION};
}

// One POST to the e-reader API with the account's login. The status, or a negative error.
int post(crosspoint::SecureHttpClient& http, const std::string& url, const std::string& body) {
  const int status = http.POST(url, body);
  LOG_INF("BOS", "POST %s (%u bytes) -> %d", url.c_str(), static_cast<unsigned>(body.size()), status);
  return status;
}

void configure(crosspoint::SecureHttpClient& http, const BookOrbitLink::Account& account) {
  // The login goes with every request, so never to a server that could not be verified (unless the
  // person turned the "skip HTTPS validation" setting on for a private certificate).
  const crosspoint::TlsPlan plan =
      crosspoint::planTls(crosspoint::TlsPolicy::Verified, SETTINGS.skipHttpsValidation != 0, true);
  http.setCACert(plan.verify ? CROSSPOINT_ROOTS_PEM : nullptr);
  http.setAllowInsecureFallback(plan.fallbackOnVerifyError);
  http.setAllowCertificateDateErrors(!HalClock::isPlausibleForTls());
  http.setTimeout(15000);
  http.setUserAgent("WitchReader-ESP32-" CROSSPOINT_VERSION);
  http.setMaxBufferedBody(512);  // the reply is not needed, only its status
  http.clearHeaders();
  http.addHeader("Accept", "application/json");
  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-auth-user", account.username);
  http.addHeader("x-auth-key", BookOrbitLink::authKey(account));
}

// Sends the finished books. False when sending stopped on a failure (the rest waits).
bool uploadFinished(crosspoint::SecureHttpClient& http, const std::string& url, const bq::ClockNow& clock,
                    const bq::Device& dev, bool (*keepGoing)(void*), void* ctx) {
  HalFile file;
  if (!Storage.exists(kFinishedPath) || !Storage.openFileForRead("BOS", kFinishedPath, file)) return true;
  const int count = recordCount(file, bq::kFinishedMagic, sizeof(bq::Finished));
  if (count < 0) {
    file.close();
    Storage.remove(kFinishedPath);
    return true;
  }
  int sent = 0;
  bool ok = true;
  std::string body;
  while (sent < count && (!keepGoing || keepGoing(ctx))) {
    bq::openBookStates(body, dev);
    int taken = 0;
    int added = 0;
    bq::Finished entry;
    while (taken < static_cast<int>(kBatch) && sent + taken < count &&
           readRecord(file, sent + taken, &entry, sizeof(entry))) {
      ++taken;
      if (!bq::validHash(entry.hash)) continue;
      char date[11];
      bq::localDate(bq::estimate(clock, entry.when, 0), date);
      bq::addBookState(body, added == 0, entry, date);
      ++added;
    }
    if (taken == 0) break;  // a read error: try again next time
    bq::close(body);
    if (added > 0 && bq::outcomeOf(post(http, url, body)) == bq::Outcome::Retry) {
      ok = false;
      break;
    }
    sent += taken;
  }
  file.close();
  dropLeading(kFinishedPath, bq::kFinishedMagic, sizeof(bq::Finished), sent, count);
  return ok;
}

void uploadSessions(crosspoint::SecureHttpClient& http, const std::string& url, const bq::ClockNow& clock,
                    const bq::Device& dev, bool (*keepGoing)(void*), void* ctx) {
  HalFile file;
  if (!Storage.exists(kSessionsPath) || !Storage.openFileForRead("BOS", kSessionsPath, file)) return;
  const int count = recordCount(file, bq::kSessionMagic, sizeof(bq::Session));
  if (count < 0) {
    file.close();
    Storage.remove(kSessionsPath);
    return;
  }
  int sent = 0;
  std::string body;
  while (sent < count && (!keepGoing || keepGoing(ctx))) {
    bq::openPageStats(body, dev);
    int taken = 0;
    int added = 0;
    bq::Session session;
    while (taken < static_cast<int>(kBatch) && sent + taken < count &&
           readRecord(file, sent + taken, &session, sizeof(session))) {
      ++taken;
      if (!bq::validHash(session.hash) || session.seconds < bq::kMinSessionSeconds) continue;
      bq::addPageStats(body, added == 0, session, bq::estimate(clock, session.start, session.seconds));
      ++added;
    }
    if (taken == 0) break;
    bq::close(body);
    if (added > 0 && bq::outcomeOf(post(http, url, body)) == bq::Outcome::Retry) break;
    sent += taken;
  }
  file.close();
  dropLeading(kSessionsPath, bq::kSessionMagic, sizeof(bq::Session), sent, count);
}
}  // namespace

std::string hashFor(const std::string& bookPath) {
  if (bookPath.empty() || !BookOrbitLink::syncAllowed()) return {};
  std::string hash = KOReaderDocumentId::calculate(bookPath);
  return hash.size() == bq::kHashChars ? hash : std::string();
}

bq::Stamp stampNow() {
  bq::Stamp stamp;
  if (!HalClock::isSynced()) return stamp;
  stamp.time = static_cast<uint32_t>(HalClock::now());
  stamp.anchor = static_cast<uint32_t>(HalClock::lastSyncTime());
  stamp.trusted = !HalClock::isApproximate() && !HalClock::isStaleRestore();
  return stamp;
}

void queueFinished(const std::string& bookPath, const uint8_t rating) {
  const std::string hash = hashFor(bookPath);
  if (hash.empty()) return;
  bq::Finished entry;
  bq::setHash(entry.hash, hash);
  entry.rating = rating <= 5 ? rating : 0;
  entry.when = stampNow();

  HalFile file;
  int count = 0;
  if (!openForAdding(kFinishedPath, bq::kFinishedMagic, sizeof(entry), file, count)) {
    LOG_ERR("BOS", "Finished book not queued");
    return;
  }
  // The same book again (finished twice before a charge): one entry, the newest, with the rating it
  // had unless a new one was picked.
  int at = count;
  bq::Finished existing;
  for (int i = 0; i < count; ++i) {
    if (readRecord(file, i, &existing, sizeof(existing)) && memcmp(existing.hash, entry.hash, bq::kHashChars) == 0) {
      if (entry.rating == 0) entry.rating = existing.rating;
      at = i;
      break;
    }
  }
  if (at == count && count >= static_cast<int>(bq::kMaxFinished)) {
    LOG_ERR("BOS", "Finished-book queue full; not queued");
  } else if (!file.seekSet(kHeader + static_cast<size_t>(at) * sizeof(entry)) ||
             file.write(&entry, sizeof(entry)) != sizeof(entry)) {
    LOG_ERR("BOS", "Finished book not written");
  } else {
    LOG_INF("BOS", "Queued finished book %s, rating %u", entry.hash, entry.rating);
  }
  file.close();
}

void queueSession(const std::string& hash, const uint8_t startPercent, const uint8_t endPercent, const uint32_t seconds,
                  const bq::Stamp& start) {
  if (hash.size() != bq::kHashChars || seconds < bq::kMinSessionSeconds) return;
  bq::Session session;
  bq::setHash(session.hash, hash);
  session.startPercent = startPercent;
  session.endPercent = endPercent;
  session.seconds = seconds;
  session.start = start;

  HalFile file;
  int count = 0;
  if (!openForAdding(kSessionsPath, bq::kSessionMagic, sizeof(session), file, count)) {
    LOG_ERR("BOS", "Session not queued");
    return;
  }
  // Full (months without a charge on Wi-Fi): the oldest are kept, newer ones are not queued.
  if (count >= static_cast<int>(bq::kMaxSessions)) {
    LOG_ERR("BOS", "Session queue full; not queued");
  } else if (!file.seekSet(kHeader + static_cast<size_t>(count) * sizeof(session)) ||
             file.write(&session, sizeof(session)) != sizeof(session)) {
    LOG_ERR("BOS", "Session not written");
  }
  file.close();
}

bq::ClockNow clockAtBoot() {
  bq::ClockNow clock;
  clock.anchor = static_cast<uint32_t>(HalClock::lastSyncTime());
  clock.deviceBefore = HalClock::isSynced() ? static_cast<uint32_t>(HalClock::now()) : 0;
  return clock;
}

void upload(bq::ClockNow clock, bool (*keepGoing)(void*), void* ctx) {
  if (!BookOrbitLink::syncAllowed()) return;
  const bool queued = Storage.exists(kFinishedPath) || Storage.exists(kSessionsPath);
  if (!queued) return;
  BookOrbitLink::Account account;
  if (!BookOrbitLink::account(account)) return;
  clock.fresh = HalClock::isSynced() && !HalClock::isApproximate() && !HalClock::isStaleRestore();
  if (!clock.fresh) {
    LOG_INF("BOS", "Clock not synced; finished books and reading time wait for the next charge");
    return;
  }
  clock.now = static_cast<uint32_t>(HalClock::now());

  crosspoint::SecureHttpClient http;
  configure(http, account);
  const bq::Device dev = device();
  const std::string base = BookOrbitLink::apiBase(account);
  if (uploadFinished(http, base + "/plugin/book-states", clock, dev, keepGoing, ctx)) {
    uploadSessions(http, base + "/plugin/page-stats", clock, dev, keepGoing, ctx);
  }
  http.close();
}

}  // namespace BookOrbitStatus
