#include "BookOrbitLinkState.h"

#include <cstdio>
#include <cstdlib>

namespace BookOrbitLinkState {

Answer answerFor(const int httpStatus) {
  if (httpStatus >= 200 && httpStatus < 300) return Answer::Accepted;
  if (httpStatus == 401 || httpStatus == 403) return Answer::Refused;
  return Answer::NoAnswer;
}

State afterCheck(const State previous, const Answer answer) {
  switch (answer) {
    case Answer::Accepted:
      return State::Syncing;
    case Answer::Refused:
      return State::DownloadOnly;
    case Answer::NoAnswer:
      break;
  }
  return previous;
}

uint32_t loginTag(const std::string_view username, const std::string_view authKey) {
  // FNV-1a over "username\nkey": cheap, and 32 bits are plenty to notice a change.
  uint32_t h = 2166136261u;
  const auto mix = [&h](const std::string_view s) {
    for (const char c : s) {
      h ^= static_cast<uint8_t>(c);
      h *= 16777619u;
    }
  };
  mix(username);
  mix("\n");
  mix(authKey);
  return h;
}

State stateFor(const Saved* saved, const std::string_view username, const uint32_t tag) {
  if (!saved || saved->username != username || saved->loginTag != tag) return State::Unchecked;
  return saved->state == State::Syncing || saved->state == State::DownloadOnly ? saved->state : State::Unchecked;
}

// "BOL1 <state> <tag hex>\n<username>\n"
void encode(const Saved& saved, std::string& out) {
  char head[32];
  snprintf(head, sizeof(head), "BOL1 %u %08lx\n", static_cast<unsigned>(saved.state),
           static_cast<unsigned long>(saved.loginTag));
  out = head;
  out.append(saved.username.data(), saved.username.size() < kMaxUsername ? saved.username.size() : kMaxUsername);
  out += '\n';
}

bool decode(const std::string_view data, Saved& out) {
  out = Saved{};
  if (data.size() < 17 || data.size() > kMaxEncoded || data.substr(0, 5) != "BOL1 ") return false;
  const size_t lineEnd = data.find('\n');
  if (lineEnd == std::string_view::npos || lineEnd != 15) return false;
  const char stateChar = data[5];
  if (data[6] != ' ' || stateChar < '0' || stateChar > '3') return false;
  char tagHex[9] = {};
  for (size_t i = 0; i < 8; ++i) {
    const char c = data[7 + i];
    const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
    if (!hex) return false;
    tagHex[i] = c;
  }
  const size_t nameEnd = data.find('\n', lineEnd + 1);
  if (nameEnd == std::string_view::npos || nameEnd + 1 != data.size()) return false;
  out.state = static_cast<State>(stateChar - '0');
  out.loginTag = static_cast<uint32_t>(strtoul(tagHex, nullptr, 16));
  out.username.assign(data.substr(lineEnd + 1, nameEnd - lineEnd - 1));
  return true;
}

bool checkDue(const bool checkedBefore, const uint32_t lastCheckMs, const uint32_t nowMs, const bool sameLogin) {
  if (!checkedBefore || !sameLogin) return true;
  return nowMs - lastCheckMs >= kRecheckMs;
}

}  // namespace BookOrbitLinkState
