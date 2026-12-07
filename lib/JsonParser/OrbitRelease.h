#pragma once

#include <cstddef>
#include <cstdint>

// x4-orbit's release naming: the firmware asset is "x4-orbit-v<version>.bin", and a version is
// major.minor[.patch] with an optional "-beta.N" ("3.3", "3.3.1", "3.3-beta.1"). A beta is older
// than the stable release of the same number.
namespace orbit_release {

struct Version {
  uint16_t major = 0;
  uint16_t minor = 0;
  uint16_t patch = 0;
  uint16_t beta = 0;
  bool isBeta = false;
};

// False for anything that is not exactly one of the forms above.
bool parseVersion(const char* text, Version& out);

// Negative, zero or positive as a is older than, the same as, or newer than b.
int compareVersions(const Version& a, const Version& b);

// True only when both parse and candidate is newer than running.
bool isNewer(const char* candidate, const char* running);

// True when the text parses and is a beta.
bool isBeta(const char* text);

// True for "x4-orbit-v<version>.bin" with a valid version; "web-*.bin" and the rest are not firmware.
bool isFirmwareAssetName(const char* name);

// The version in a firmware asset's name, copied to out. False, with out empty, for any other name
// or when out is too small.
bool versionFromAssetName(const char* name, char* out, size_t outSize);

}  // namespace orbit_release
