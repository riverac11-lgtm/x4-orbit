#include "LibraryLogin.h"

#include <HalPowerManager.h>
#include <Logging.h>
#include <Stream.h>
#include <WiFi.h>

#include "OpdsServerStore.h"
#include "network/HttpDownloader.h"
#include "util/LibraryAddress.h"

namespace LibraryLogin {

namespace {
// The catalog root is only fetched to see whether the login works; its body goes nowhere.
class DiscardStream final : public Stream {
 public:
  int available() override { return 0; }
  int peek() override { return -1; }
  int read() override { return -1; }
  size_t write(uint8_t) override { return 1; }
  size_t write(const uint8_t*, const size_t size) override { return size; }
};

// A space typed after a username on the keyboard is never part of it.
std::string trimmedUsername(const std::string& text) {
  size_t begin = 0;
  size_t end = text.size();
  while (begin < end && text[begin] == ' ') begin++;
  while (end > begin && text[end - 1] == ' ') end--;
  return text.substr(begin, end - begin);
}
}  // namespace

int findIndex() {
  const auto& servers = OPDS_STORE.getServers();
  for (size_t i = 0; i < servers.size(); i++) {
    if (LibraryAddress::isLibraryUrl(servers[i].url)) return static_cast<int>(i);
  }
  return -1;
}

SaveError save(const std::string& address, const std::string& username, const std::string* password) {
  const int index = findIndex();
  OpdsServer entry;
  if (index >= 0) {
    entry = *OPDS_STORE.getServer(static_cast<size_t>(index));
  } else {
    entry.name = "BookOrbit";
  }

  if (!address.empty()) {
    const std::string origin = LibraryAddress::originFromTyped(address);
    if (origin.empty()) return SaveError::BadAddress;
    entry.url = LibraryAddress::catalogUrl(origin);
  } else if (index < 0) {
    return SaveError::BadAddress;
  }
  entry.username = trimmedUsername(username);
  if (password) entry.password = *password;

  if (entry.url.size() > OpdsServerStore::MAX_URL_LENGTH ||
      entry.username.size() > OpdsServerStore::MAX_USERNAME_LENGTH ||
      entry.password.size() > OpdsServerStore::MAX_PASSWORD_LENGTH) {
    return SaveError::TooLong;
  }

  if (index >= 0) {
    return OPDS_STORE.updateServer(static_cast<size_t>(index), entry) ? SaveError::None : SaveError::Card;
  }
  if (OPDS_STORE.getCount() >= OpdsServerStore::MAX_SERVERS) return SaveError::Full;
  return OPDS_STORE.addServer(entry) ? SaveError::None : SaveError::Card;
}

TestResult test() {
  const int index = findIndex();
  if (index < 0) return TestResult::NoAccount;
  if (WiFi.status() != WL_CONNECTED) return TestResult::NoInternet;

  // A copy: the store may change while the request runs (it does not today, but the request is long).
  const OpdsServer server = *OPDS_STORE.getServer(static_cast<size_t>(index));
  DiscardStream sink;
  HttpDownloader::DownloadError error;
  {
    HalPowerManager::Lock cpu;  // TLS handshake: full speed
    // As the catalog walk: a link with a login is never fetched unverified (OrbitCatalogSync).
    error = HttpDownloader::fetchUrl(server.url, sink, server.username, server.password,
                                     server.username.empty() && server.password.empty()
                                         ? HttpDownloader::TlsPolicy::VerifiedThenUnverified
                                         : HttpDownloader::TlsPolicy::Verified);
  }
  LOG_DBG("LIB", "Test connection: %d", static_cast<int>(error));
  switch (error) {
    case HttpDownloader::OK:
      return TestResult::Connected;
    case HttpDownloader::AUTH_ERROR:
      return TestResult::WrongLogin;
    default:
      // The link may have dropped during the request: that is no internet, not a missing library.
      return WiFi.status() == WL_CONNECTED ? TestResult::CantReach : TestResult::NoInternet;
  }
}

}  // namespace LibraryLogin
