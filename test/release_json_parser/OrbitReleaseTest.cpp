#include <OrbitRelease.h>
#include <ReleaseJsonParser.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>

using orbit_release::compareVersions;
using orbit_release::isBeta;
using orbit_release::isFirmwareAssetName;
using orbit_release::isNewer;
using orbit_release::parseVersion;
using orbit_release::Version;
using orbit_release::versionFromAssetName;

TEST(OrbitVersion, ParsesStableAndBetaForms) {
  Version v;
  ASSERT_TRUE(parseVersion("3.3", v));
  EXPECT_EQ(v.major, 3);
  EXPECT_EQ(v.minor, 3);
  EXPECT_EQ(v.patch, 0);
  EXPECT_FALSE(v.isBeta);
  ASSERT_TRUE(parseVersion("3.3.2", v));
  EXPECT_EQ(v.patch, 2);
  ASSERT_TRUE(parseVersion("3.3-beta.1", v));
  EXPECT_TRUE(v.isBeta);
  EXPECT_EQ(v.beta, 1);
  ASSERT_TRUE(parseVersion("10.0.4-beta.12", v));
  EXPECT_EQ(v.major, 10);
  EXPECT_EQ(v.patch, 4);
  EXPECT_EQ(v.beta, 12);
}

TEST(OrbitVersion, RejectsAnythingElse) {
  Version v;
  for (const char* bad : {"", "3", "3.", ".3", "v3.3", "3.3.", "3.3-beta", "3.3-beta.", "3.3-rc.1", "3.3-beta.1x",
                          "3.3.1.4", "3.3 ", "3.a", "123456.1", "70000.1", "1.2.3-dev+branch"}) {
    EXPECT_FALSE(parseVersion(bad, v)) << bad;
  }
  EXPECT_FALSE(parseVersion(nullptr, v));
}

TEST(OrbitVersion, NumericNotTextualOrder) {
  EXPECT_TRUE(isNewer("3.10", "3.9"));
  EXPECT_TRUE(isNewer("4.0", "3.99.99"));
  EXPECT_TRUE(isNewer("3.3.1", "3.3"));
  EXPECT_FALSE(isNewer("3.3", "3.3.0"));
  EXPECT_FALSE(isNewer("3.2", "3.3"));
}

TEST(OrbitVersion, BetaIsOlderThanTheSameStable) {
  EXPECT_TRUE(isNewer("3.3", "3.3-beta.4"));
  EXPECT_FALSE(isNewer("3.3-beta.4", "3.3"));
  EXPECT_TRUE(isNewer("3.3-beta.2", "3.3-beta.1"));
  EXPECT_TRUE(isNewer("3.3-beta.10", "3.3-beta.9"));
  EXPECT_TRUE(isNewer("3.4-beta.1", "3.3"));
  EXPECT_TRUE(isNewer("3.3-beta.1", "3.2"));
  EXPECT_FALSE(isNewer("3.3-beta.1", "3.3-beta.1"));
  Version a;
  Version b;
  ASSERT_TRUE(parseVersion("3.3-beta.1", a));
  ASSERT_TRUE(parseVersion("3.3", b));
  EXPECT_LT(compareVersions(a, b), 0);
  EXPECT_GT(compareVersions(b, a), 0);
  EXPECT_EQ(compareVersions(a, a), 0);
}

TEST(OrbitVersion, AnUnreadableVersionIsNeverNewerOrOlder) {
  EXPECT_FALSE(isNewer("garbage", "3.3"));
  EXPECT_FALSE(isNewer("9.9", "3.3-dev+branch"));
}

TEST(OrbitVersion, BetaDetection) {
  EXPECT_TRUE(isBeta("3.3-beta.1"));
  EXPECT_FALSE(isBeta("3.3"));
  EXPECT_FALSE(isBeta("3.3-beta"));
}

TEST(OrbitAssetName, TakesTheVersionFromTheName) {
  char out[32];
  ASSERT_TRUE(versionFromAssetName("x4-orbit-v3.3.bin", out, sizeof(out)));
  EXPECT_STREQ(out, "3.3");
  ASSERT_TRUE(versionFromAssetName("x4-orbit-v3.3-beta.1.bin", out, sizeof(out)));
  EXPECT_STREQ(out, "3.3-beta.1");
  ASSERT_TRUE(versionFromAssetName("x4-orbit-v3.3.1.bin", out, sizeof(out)));
  EXPECT_STREQ(out, "3.3.1");
}

TEST(OrbitAssetName, OtherAssetsAreNotFirmware) {
  for (const char* name :
       {"web-3.3.bin", "web-x4-orbit-v3.3.bin", "firmware.bin", "x4-orbit-v.bin", "x4-orbit-v3.3",
        "x4-orbit-v3.3.bin.sha256", "x4-orbit-3.3.bin", "x4-orbit-vlatest.bin", "X4-orbit-v3.3.bin"}) {
    EXPECT_FALSE(isFirmwareAssetName(name)) << name;
  }
  char out[32] = "x";
  EXPECT_FALSE(versionFromAssetName("web-3.3.bin", out, sizeof(out)));
  EXPECT_STREQ(out, "");
}

TEST(OrbitAssetName, TooSmallABufferFails) {
  char out[3];
  EXPECT_FALSE(versionFromAssetName("x4-orbit-v3.3.bin", out, sizeof(out)));
  EXPECT_STREQ(out, "");
}

namespace {
std::string orbitAsset(const std::string& name, size_t size) {
  return R"({"name":")" + name + R"(","size":)" + std::to_string(size) +
         R"(,"browser_download_url":"https://github.com/o/r/releases/download/x4-orbit-beta/)" + name + R"("})";
}
}  // namespace

TEST(OrbitReleaseParser, MatcherPicksTheVersionedFirmwareAndSkipsTheWebBundle) {
  ReleaseJsonParser parser;
  parser.setFirmwareAssetMatcher(isFirmwareAssetName);
  const std::string json = R"({"tag_name":"x4-orbit-beta","assets":[)" + orbitAsset("web-3.3-beta.1.bin", 111) + "," +
                           orbitAsset("x4-orbit-v3.3-beta.1.bin", 6200000) + R"(],"body":"Notes"})";
  for (char c : json) parser.feed(&c, 1);
  ASSERT_TRUE(parser.foundFirmware());
  EXPECT_STREQ(parser.getFirmwareAssetName(), "x4-orbit-v3.3-beta.1.bin");
  EXPECT_EQ(parser.getFirmwareSize(), 6200000u);
  EXPECT_NE(std::strstr(parser.getFirmwareUrl(), "x4-orbit-v3.3-beta.1.bin"), nullptr);
}

TEST(OrbitReleaseParser, MatcherKeepsTheFirstMatch) {
  ReleaseJsonParser parser;
  parser.setFirmwareAssetMatcher(isFirmwareAssetName);
  const std::string json = R"({"tag_name":"x4-orbit-latest","assets":[)" + orbitAsset("x4-orbit-v3.3.bin", 1) + "," +
                           orbitAsset("x4-orbit-v3.4.bin", 2) + "]}";
  for (char c : json) parser.feed(&c, 1);
  ASSERT_TRUE(parser.foundFirmware());
  EXPECT_STREQ(parser.getFirmwareAssetName(), "x4-orbit-v3.3.bin");
  EXPECT_EQ(parser.getFirmwareSize(), 1u);
}

TEST(OrbitReleaseParser, NoMatchingAssetIsNoFirmware) {
  ReleaseJsonParser parser;
  parser.setFirmwareAssetMatcher(isFirmwareAssetName);
  const std::string json = R"({"tag_name":"x4-orbit-latest","assets":[)" + orbitAsset("web-3.3.bin", 1) + "," +
                           orbitAsset("firmware.bin", 2) + "]}";
  for (char c : json) parser.feed(&c, 1);
  EXPECT_TRUE(parser.foundTag());
  EXPECT_FALSE(parser.foundFirmware());
}
