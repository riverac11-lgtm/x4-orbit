#include "OrbitRelease.h"

#include <cstring>

namespace orbit_release {

namespace {

constexpr char ASSET_PREFIX[] = "x4-orbit-v";
constexpr size_t ASSET_PREFIX_LEN = sizeof(ASSET_PREFIX) - 1;
constexpr char ASSET_SUFFIX[] = ".bin";
constexpr size_t ASSET_SUFFIX_LEN = sizeof(ASSET_SUFFIX) - 1;
constexpr char BETA_MARK[] = "-beta.";
constexpr size_t BETA_MARK_LEN = sizeof(BETA_MARK) - 1;

// One to five digits, at most 65535. Advances p past them.
bool readNumber(const char*& p, uint16_t& out) {
  uint32_t value = 0;
  int digits = 0;
  while (*p >= '0' && *p <= '9') {
    if (++digits > 5) return false;
    value = value * 10 + static_cast<uint32_t>(*p - '0');
    ++p;
  }
  if (digits == 0 || value > 0xFFFF) return false;
  out = static_cast<uint16_t>(value);
  return true;
}

}  // namespace

bool parseVersion(const char* text, Version& out) {
  if (text == nullptr) return false;
  Version v;
  const char* p = text;
  if (!readNumber(p, v.major) || *p++ != '.' || !readNumber(p, v.minor)) return false;
  if (*p == '.') {
    ++p;
    if (!readNumber(p, v.patch)) return false;
  }
  if (*p == '-') {
    if (strncmp(p, BETA_MARK, BETA_MARK_LEN) != 0) return false;
    p += BETA_MARK_LEN;
    if (!readNumber(p, v.beta)) return false;
    v.isBeta = true;
  }
  if (*p != '\0') return false;
  out = v;
  return true;
}

int compareVersions(const Version& a, const Version& b) {
  if (a.major != b.major) return a.major < b.major ? -1 : 1;
  if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
  if (a.patch != b.patch) return a.patch < b.patch ? -1 : 1;
  if (a.isBeta != b.isBeta) return a.isBeta ? -1 : 1;
  if (a.beta != b.beta) return a.beta < b.beta ? -1 : 1;
  return 0;
}

bool isNewer(const char* candidate, const char* running) {
  Version c;
  Version r;
  return parseVersion(candidate, c) && parseVersion(running, r) && compareVersions(c, r) > 0;
}

bool isBeta(const char* text) {
  Version v;
  return parseVersion(text, v) && v.isBeta;
}

bool versionFromAssetName(const char* name, char* out, size_t outSize) {
  if (out == nullptr || outSize == 0) return false;
  out[0] = '\0';
  if (name == nullptr) return false;
  const size_t len = strlen(name);
  if (len <= ASSET_PREFIX_LEN + ASSET_SUFFIX_LEN || strncmp(name, ASSET_PREFIX, ASSET_PREFIX_LEN) != 0 ||
      strcmp(name + len - ASSET_SUFFIX_LEN, ASSET_SUFFIX) != 0) {
    return false;
  }
  const size_t versionLen = len - ASSET_PREFIX_LEN - ASSET_SUFFIX_LEN;
  if (versionLen >= outSize) return false;
  memcpy(out, name + ASSET_PREFIX_LEN, versionLen);
  out[versionLen] = '\0';
  Version v;
  if (!parseVersion(out, v)) {
    out[0] = '\0';
    return false;
  }
  return true;
}

bool isFirmwareAssetName(const char* name) {
  char version[32];
  return versionFromAssetName(name, version, sizeof(version));
}

}  // namespace orbit_release
