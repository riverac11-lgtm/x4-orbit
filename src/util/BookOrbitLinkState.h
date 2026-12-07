#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "BookOrbitLink.h"

// The rules behind BookOrbitLink::state()/refresh(), without hardware or network (host tests:
// test/bookorbit_link). BookOrbitLink.cpp runs them.
namespace BookOrbitLinkState {

using State = BookOrbitLink::State;

// What the server said to the login check (GET <apiBase>/users/auth).
enum class Answer : uint8_t {
  Accepted,  // 2xx: the login works on the e-reader API
  Refused,   // 401/403: no such e-reader login, wrong password, or sync turned off for it
  NoAnswer,  // no reply, a server error, rate limited, a captive portal: tells nothing
};

// 0 stands for "no reply at all".
Answer answerFor(int httpStatus);

// The state after a check. NoAnswer keeps what was known, so a reader offline for a while
// neither starts nor stops syncing because of it.
State afterCheck(State previous, Answer answer);

// What is kept on the card: the last answer and the login it was for.
struct Saved {
  State state = State::Unchecked;
  std::string username;
  uint32_t loginTag = 0;
};

// A short fingerprint of a login (username and password key), so that a changed login is noticed
// without keeping the key itself on the card. Not a secret and not reversible to the password.
uint32_t loginTag(std::string_view username, std::string_view authKey);

// The state for the login in use now: Unchecked when nothing was saved or it was saved for
// another login. `saved` may be null.
State stateFor(const Saved* saved, std::string_view username, uint32_t tag);

constexpr size_t kMaxUsername = 128;
constexpr size_t kMaxEncoded = 32 + kMaxUsername;

void encode(const Saved& saved, std::string& out);
bool decode(std::string_view data, Saved& out);

// At most one check per Wi-Fi session: a check for the same login is not repeated within this
// window. A changed login is checked straight away.
constexpr uint32_t kRecheckMs = 10UL * 60UL * 1000UL;
bool checkDue(bool checkedBefore, uint32_t lastCheckMs, uint32_t nowMs, bool sameLogin);

}  // namespace BookOrbitLinkState
