#pragma once

#include <cstdint>
#include <string>

// The reader's one BookOrbit library login, kept as an entry in OpdsServerStore: the first one whose
// link points at BookOrbit (the BookOrbitLink::account() rule). The on-device account screen and the
// phone page both save through here, so both change the same entry.
namespace LibraryLogin {

// The entry's index in OpdsServerStore, or -1 when there is none yet.
int findIndex();

enum class SaveError : uint8_t {
  None,
  BadAddress,  // not an address, or none given for a first setup
  TooLong,     // address, username or password longer than the store keeps
  Full,        // a first setup, and the store already holds its maximum of servers
  Card,        // the SD card write failed
};

// Saves the login into the library entry, or adds one named "BookOrbit" when there is none.
// `address`: what the person typed (LibraryAddress::originFromTyped()); empty keeps the saved link.
// `password`: nullptr keeps the saved password. The entry's name and every other entry stay.
SaveError save(const std::string& address, const std::string& username, const std::string* password);

enum class TestResult : uint8_t {
  Connected,
  WrongLogin,  // the library answered 401/403
  NoInternet,  // Wi-Fi is not connected
  CantReach,   // anything else: address wrong, server or tunnel down, DNS
  NoAccount,   // nothing saved to test
};

// Fetches the library's catalog root with the saved login. Blocks for the request (seconds over
// TLS); Wi-Fi must already be up. Holds the CPU at full speed while it runs.
TestResult test();

}  // namespace LibraryLogin
