#pragma once

#include <StreamingJsonParser.h>

#include <cstddef>
#include <string>
#include <string_view>

// BookOrbit's "anything new?" answer for the saved catalog. The e-reader catalog manifest
// (GET <apiBase>/plugin/catalog/manifest) carries a top-level "manifestVersion" that changes
// whenever a book file is added, replaced or removed, or the account's libraries change. An
// update of the saved catalog only ever adds new books, and a new book always brings a new file,
// so an unchanged version means the update would find nothing. Pure (host tests:
// test/orbit_catalog).
namespace BookOrbitManifest {

// A version longer than this is not BookOrbit's (16 hex digits) and is ignored.
constexpr size_t kMaxVersion = 64;

// Reads the top-level "manifestVersion" from a streamed manifest page. Nested values (the
// books' own fields) are skipped. Memory: the JSON parser's 512-byte token buffer, nothing more.
class VersionReader {
 public:
  VersionReader();
  void feed(const char* data, size_t len) { parser.feed(data, len); }
  // The version, or empty when the page had none, was not JSON, or it was malformed.
  std::string version() const;

 private:
  static void onKey(void* ctx, const char* key, size_t len);
  static void onString(void* ctx, const char* value, size_t len);
  static void onOpen(void* ctx);
  static void onClose(void* ctx);

  StreamingJsonParser parser;
  std::string found;
  int depth = 0;
  bool atVersion = false;
};

// What is kept on the card after an update: the version and the login it was read with, so a
// change of account on the same server never matches an old version.
std::string stamp(std::string_view username, std::string_view version);
// True when the saved stamp says the catalog already matches `version` for `username`.
bool upToDate(std::string_view saved, std::string_view username, std::string_view version);

}  // namespace BookOrbitManifest
