#include "BookOrbitLink.h"

#include <Arduino.h>
#include <HalStorage.h>
#include <KOReaderCredentialStore.h>
#include <KOReaderSyncClient.h>
#include <Logging.h>
#include <MD5Builder.h>
#include <WiFi.h>

#include "BookOrbitLinkState.h"
#include "BookOrbitSync.h"
#include "BuildFeatures.h"
#include "CrossPointSettings.h"
#include "OpdsServerStore.h"

namespace BookOrbitLink {

namespace {
constexpr char kStatePath[] = "/.crosspoint/bookorbit_link.txt";

// The saved answer, read from the card once; the last check of this boot, so one Wi-Fi session
// checks once. Small: a username and a few words.
struct Cache {
  bool loaded = false;
  bool haveSaved = false;
  BookOrbitLinkState::Saved saved;
  bool checked = false;
  uint32_t lastCheckMs = 0;
  uint32_t lastCheckTag = 0;
};
Cache cache;

void loadSaved() {
  if (cache.loaded) return;
  cache.loaded = true;
  std::string data;
  if (Storage.exists(kStatePath) &&
      Storage.readFileToString("BOL", kStatePath, BookOrbitLinkState::kMaxEncoded, data)) {
    cache.haveSaved = BookOrbitLinkState::decode(data, cache.saved);
  }
}

void writeSaved(const BookOrbitLinkState::Saved& saved) {
  // RAM first: a card that cannot be written still gets the answer for this boot.
  cache.saved = saved;
  cache.haveSaved = true;
  std::string data;
  BookOrbitLinkState::encode(saved, data);
  Storage.mkdir("/.crosspoint");
  HalFile file;
  if (!Storage.openFileForWrite("BOL", kStatePath, file)) return;
  file.write(reinterpret_cast<const uint8_t*>(data.data()), data.size());
  file.close();
}

uint32_t tagOf(const Account& a) { return BookOrbitLinkState::loginTag(a.username, authKey(a)); }

State stateOf(const Account& a, const uint32_t tag) {
  loadSaved();
  return BookOrbitLinkState::stateFor(cache.haveSaved ? &cache.saved : nullptr, a.username, tag);
}

#if CP_ORBIT_PROFILE
// GET <apiBase>/users/auth through the progress-sync client, which already speaks this API (TLS
// heap check, captive-portal screen). Its settings are pointed at this login for the one request
// and put back after. Returns the HTTP status, 0 when nothing usable came back.
int checkLogin(const Account& a) {
  auto& store = KOREADER_STORE;
  const std::string oldUrl = store.getServerUrl();
  const std::string oldUser = store.getUsername();
  const std::string oldPass = store.getPassword();
  store.setServerUrl(apiBase(a));
  store.setCredentials(a.username, a.password);
  KOReaderSyncClient::setSkipTlsValidation(SETTINGS.skipHttpsValidation != 0);
  const auto result = KOReaderSyncClient::authenticate();
  int status = 0;
  switch (result) {
    case KOReaderSyncClient::OK:
      status = 200;
      break;
    case KOReaderSyncClient::AUTH_FAILED:
      status = 401;
      break;
    case KOReaderSyncClient::SERVER_ERROR:
      status = KOReaderSyncClient::lastHttpCode;  // 403 (sync off for this login), 429, 5xx
      break;
    default:
      break;  // no reply, a redirect or a captive portal's page
  }
  store.setServerUrl(oldUrl);
  store.setCredentials(oldUser, oldPass);
  return status;
}
#endif
}  // namespace

bool account(Account& out) {
  for (const auto& server : OPDS_STORE.getServers()) {
    const auto at = server.url.find("/api/v1/opds");
    if (at == std::string::npos) continue;
    out.origin = server.url.substr(0, at);
    while (!out.origin.empty() && out.origin.back() == '/') out.origin.pop_back();
    out.username = server.username;
    out.password = server.password;
    return !out.origin.empty() && !out.username.empty();
  }
  return false;
}

std::string apiBase(const Account& account) { return account.origin + "/api/v1/koreader"; }

std::string authKey(const Account& account) {
  MD5Builder md5;
  md5.begin();
  md5.add(account.password.c_str());
  md5.calculate();
  return md5.toString().c_str();
}

State state() {
  Account a;
  if (!account(a)) return State::NoAccount;
  return stateOf(a, tagOf(a));
}

State refresh() {
  Account a;
  if (!account(a)) return State::NoAccount;
  const uint32_t tag = tagOf(a);
  const State before = stateOf(a, tag);
#if CP_ORBIT_PROFILE
  if (WiFi.status() != WL_CONNECTED) return before;
  const uint32_t now = millis();
  if (!BookOrbitLinkState::checkDue(cache.checked, cache.lastCheckMs, now, cache.lastCheckTag == tag)) return before;
  cache.checked = true;
  cache.lastCheckMs = now;
  cache.lastCheckTag = tag;

  const int status = checkLogin(a);
  const State after = BookOrbitLinkState::afterCheck(before, BookOrbitLinkState::answerFor(status));
  LOG_INF("BOL", "Login check: HTTP %d -> state %d", status, static_cast<int>(after));
  if (after != before) writeSaved({after, a.username, tag});
  BookOrbitSync::apply();
  return after;
#else
  return before;
#endif
}

}  // namespace BookOrbitLink
