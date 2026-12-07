#pragma once

#include <cstdint>
#include <string>

// The reader's link to a BookOrbit server, beyond downloading books over OPDS: progress, finished
// status, ratings and reading time go through BookOrbit's e-reader API (/api/v1/koreader, the API
// BookOrbit labels "KOReader"). It reuses the OPDS login saved on the reader. Syncing is on only
// when that same username and password also sign in to the e-reader API, which happens once the
// person has their own BookOrbit user with a matching e-reader login. Otherwise the reader stays
// download-only, so nothing is ever written into another person's account.
namespace BookOrbitLink {

struct Account {
  std::string origin;    // "https://books.example.com", no trailing slash
  std::string username;  // the OPDS login
  std::string password;
};

enum class State : uint8_t {
  NoAccount,     // no saved OPDS server that points at BookOrbit (/api/v1/opds)
  Unchecked,     // never checked online yet
  DownloadOnly,  // the login does not work on the e-reader API: download only
  Syncing,       // the login works on the e-reader API: sync is on
};

// The first saved OPDS server whose URL contains "/api/v1/opds". False when there is none.
bool account(Account& out);

// origin + "/api/v1/koreader"
std::string apiBase(const Account& account);

// The x-auth-key header value: lowercase hex MD5 of the password (what KOReader sends).
std::string authKey(const Account& account);

// Last checked state, kept on the SD card across restarts. No network.
State state();

// Re-checks online (GET <apiBase>/users/auth with x-auth-user / x-auth-key) and stores the
// result. Wi-Fi must already be up. Network failure keeps the previous state.
State refresh();

inline bool syncAllowed() { return state() == State::Syncing; }

}  // namespace BookOrbitLink
