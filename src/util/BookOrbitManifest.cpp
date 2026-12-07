#include "BookOrbitManifest.h"

#include <cstring>

namespace BookOrbitManifest {

namespace {
constexpr char kVersionKey[] = "manifestVersion";

// A version goes into a one-line file: anything outside printable ASCII is not BookOrbit's.
bool plain(const std::string_view text) {
  if (text.empty() || text.size() > kMaxVersion) return false;
  for (const char c : text) {
    if (c <= ' ' || c > '~') return false;
  }
  return true;
}
}  // namespace

VersionReader::VersionReader()
    : parser(JsonCallbacks{this, &VersionReader::onKey, &VersionReader::onString, nullptr, nullptr, nullptr,
                           &VersionReader::onOpen, &VersionReader::onClose, &VersionReader::onOpen,
                           &VersionReader::onClose}) {}

std::string VersionReader::version() const { return parser.hasError() ? std::string{} : found; }

void VersionReader::onKey(void* ctx, const char* key, const size_t len) {
  auto& self = *static_cast<VersionReader*>(ctx);
  self.atVersion = self.depth == 1 && len == sizeof(kVersionKey) - 1 && std::memcmp(key, kVersionKey, len) == 0;
}

void VersionReader::onString(void* ctx, const char* value, const size_t len) {
  auto& self = *static_cast<VersionReader*>(ctx);
  if (!self.atVersion || self.depth != 1) return;
  self.atVersion = false;
  const std::string_view text(value, len);
  if (plain(text)) self.found.assign(text);
}

void VersionReader::onOpen(void* ctx) {
  auto& self = *static_cast<VersionReader*>(ctx);
  self.atVersion = false;  // an object or array value is not the version
  ++self.depth;
}

void VersionReader::onClose(void* ctx) { --static_cast<VersionReader*>(ctx)->depth; }

std::string stamp(const std::string_view username, const std::string_view version) {
  std::string out;
  out.reserve(username.size() + version.size() + 2);
  out.append(version);
  out += '\t';
  out.append(username);
  out += '\n';
  return out;
}

bool upToDate(std::string_view saved, const std::string_view username, const std::string_view version) {
  if (!plain(version)) return false;
  while (!saved.empty() && (saved.back() == '\n' || saved.back() == '\r')) saved.remove_suffix(1);
  const size_t tab = saved.find('\t');
  if (tab == std::string_view::npos) return false;
  return saved.substr(0, tab) == version && saved.substr(tab + 1) == username;
}

}  // namespace BookOrbitManifest
