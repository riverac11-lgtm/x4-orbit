#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "BookOrbitManifest.h"

using BookOrbitManifest::VersionReader;

namespace {
// A one-book page as BookOrbit's getBulkManifest() answers GET .../plugin/catalog/manifest?size=1.
// The book's own fields come first and include a nested "id" and strings of every kind, so only
// the top-level key may be taken.
const char kPage[] = R"({
  "items": [
    {
      "id": 17,
      "title": "manifestVersion",
      "authors": ["Isaac Asimov"],
      "seriesName": "Foundation",
      "seriesIndex": 2.5,
      "formats": ["epub"],
      "files": [
        {
          "id": 31,
          "format": "epub",
          "downloadVariant": "original",
          "sizeBytes": 524288,
          "contentVersion": "2026-11-30T10:00:00.000Z",
          "fileHash": "abc",
          "sourceMediaOverlayAvailable": false,
          "narrationPlaybackAvailable": false,
          "downloadUrl": "/api/v1/koreader/plugin/catalog/files/31/download",
          "devicePath": "Isaac Asimov/Foundation and Empire.epub",
          "manifestVersion": "nested-not-this"
        }
      ]
    }
  ],
  "hasNext": true,
  "nextCursor": "eyJ2IjoxfQ",
  "manifestVersion": "3f9a1c0b7d2e4f60",
  "restartRequired": false
})";

std::string readAll(const char* text, size_t chunk) {
  VersionReader reader;
  const std::string all(text);
  for (size_t i = 0; i < all.size(); i += chunk) {
    reader.feed(all.data() + i, std::min(chunk, all.size() - i));
  }
  return reader.version();
}
}  // namespace

TEST(BookOrbitManifest, ReadsTopLevelVersion) { EXPECT_EQ(readAll(kPage, 4096), "3f9a1c0b7d2e4f60"); }

TEST(BookOrbitManifest, ReadsVersionAcrossTinyChunks) {
  EXPECT_EQ(readAll(kPage, 1), "3f9a1c0b7d2e4f60");
  EXPECT_EQ(readAll(kPage, 7), "3f9a1c0b7d2e4f60");
}

TEST(BookOrbitManifest, EmptyLibraryStillHasVersion) {
  EXPECT_EQ(
      readAll(R"({"items":[],"hasNext":false,"nextCursor":null,"manifestVersion":"0011aabb","restartRequired":false})",
              64),
      "0011aabb");
}

TEST(BookOrbitManifest, NoVersionWhenAbsentOrNotAString) {
  EXPECT_EQ(readAll(R"({"items":[],"hasNext":false})", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":null,"x":"y"})", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":{"a":"b"}})", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":["a"]})", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":12})", 64), "");
}

TEST(BookOrbitManifest, NoVersionFromNonJsonOrOddValues) {
  EXPECT_EQ(readAll("<!doctype html><html><body>Sign in</body></html>", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":"has space"})", 64), "");
  EXPECT_EQ(readAll(R"({"manifestVersion":""})", 64), "");
  const std::string tooLong = R"({"manifestVersion":")" + std::string(BookOrbitManifest::kMaxVersion + 1, 'a') + "\"}";
  EXPECT_EQ(readAll(tooLong.c_str(), 64), "");
}

TEST(BookOrbitManifest, StampMatchesOnlySameVersionAndLogin) {
  const std::string saved = BookOrbitManifest::stamp("reader1", "3f9a1c0b7d2e4f60");
  EXPECT_EQ(saved, "3f9a1c0b7d2e4f60\treader1\n");
  EXPECT_TRUE(BookOrbitManifest::upToDate(saved, "reader1", "3f9a1c0b7d2e4f60"));
  EXPECT_TRUE(BookOrbitManifest::upToDate("3f9a1c0b7d2e4f60\treader1\r\n", "reader1", "3f9a1c0b7d2e4f60"));
  EXPECT_FALSE(BookOrbitManifest::upToDate(saved, "reader1", "3f9a1c0b7d2e4f61"));
  EXPECT_FALSE(BookOrbitManifest::upToDate(saved, "reader2", "3f9a1c0b7d2e4f60"));
  EXPECT_FALSE(BookOrbitManifest::upToDate(saved, "reader", "3f9a1c0b7d2e4f60"));
  EXPECT_FALSE(BookOrbitManifest::upToDate("", "reader1", "3f9a1c0b7d2e4f60"));
  EXPECT_FALSE(BookOrbitManifest::upToDate("3f9a1c0b7d2e4f60", "reader1", "3f9a1c0b7d2e4f60"));
  // An empty version never matches, so a failed check can never skip the update.
  EXPECT_FALSE(BookOrbitManifest::upToDate("\treader1\n", "reader1", ""));
}
