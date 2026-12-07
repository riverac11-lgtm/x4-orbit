#include "BookOrbitLink.h"

#include <MD5Builder.h>

#include "OpdsServerStore.h"

// Shared contract for the v3.3 BookOrbit work. state()/refresh() are stubs here (always
// Unchecked, so nothing syncs); the orbit-sync branch replaces them with the real check.

namespace BookOrbitLink {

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
  return account(a) ? State::Unchecked : State::NoAccount;
}

State refresh() { return state(); }

}  // namespace BookOrbitLink
