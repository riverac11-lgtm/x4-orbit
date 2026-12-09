// Host tests: the text of /.crosspoint/update-log.txt (src/network/UpdateLog).

#include <UpdateLog.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>

namespace {

using update_log::Report;
using update_log::Stage;

std::string phaseOf(const Report& report) {
  char out[32];
  update_log::phaseText(report, out, sizeof(out));
  return out;
}

Report downloadReport() {
  Report r;
  r.result = "HTTP_ERROR";
  r.stage = Stage::Download;
  r.runningVersion = "3.3-beta.1";
  r.offeredVersion = "3.3-beta.2";
  r.imageBytes = 6225632;
  r.haveTrace = true;
  r.trace.chunked = true;
  r.attempts = 1;
  r.uptimeMs = 123456;
  r.epoch = 1796821847;  // 2026-12-09 13:10:47 UTC
  r.freeHeap = 61000;
  r.largestBlock = 30000;
  return r;
}

TEST(UpdateLogPhase, NothingPastTheReleaseAddressIsTheRedirect) {
  Report r = downloadReport();
  r.trace.hop = 0;
  EXPECT_EQ(phaseOf(r), "redirect");
}

TEST(UpdateLogPhase, PastTheRedirectWithoutAChunkIsTheFirstChunk) {
  Report r = downloadReport();
  r.trace.hop = 1;
  EXPECT_EQ(phaseOf(r), "first chunk");
}

TEST(UpdateLogPhase, AfterSomeChunksItNamesTheOneThatFailed) {
  Report r = downloadReport();
  r.trace.chunksDone = 41;
  EXPECT_EQ(phaseOf(r), "chunk 42");
}

TEST(UpdateLogPhase, AStreamedTransferWithBytesFailedInTheBody) {
  Report r = downloadReport();
  r.trace.chunked = false;
  r.trace.bytes = 5000;
  EXPECT_EQ(phaseOf(r), "body");
}

TEST(UpdateLogPhase, OtherStages) {
  Report r = downloadReport();
  r.stage = Stage::Metadata;
  EXPECT_EQ(phaseOf(r), "metadata");
  r.stage = Stage::NameLookup;
  EXPECT_EQ(phaseOf(r), "name lookup");
  r.stage = Stage::AfterDownload;
  EXPECT_EQ(phaseOf(r), "image check or write");
}

TEST(UpdateLogText, NamesTheCommonCodes) {
  EXPECT_STREQ(update_log::tlsErrorText(-188), "no trusted root for the certificate");
  EXPECT_STREQ(update_log::tlsErrorText(-125), "out of memory");
  EXPECT_STREQ(update_log::tlsErrorText(12345), "");
  EXPECT_STREQ(update_log::transferResultText(-4), "no response (timed out or unreadable headers)");
  EXPECT_STREQ(update_log::transferResultText(403), "forbidden (expired address?)");
}

TEST(UpdateLogFormat, HoldsWhatTheBriefAsksFor) {
  Report r = downloadReport();
  r.trace.rc = -2;
  r.trace.status = 0;
  r.trace.tlsError = -155;
  r.trace.hop = 1;
  r.trace.requests = 4;
  r.trace.reconnects = 3;
  r.trace.largestAtEnd = 21000;
  r.trace.handshakeMinLargest = 9000;
  std::strcpy(r.trace.host, "release-assets.githubusercontent.com");
  char out[update_log::kMaxBytes];
  const size_t len = update_log::format(r, out, sizeof(out));
  const std::string text(out, len);
  EXPECT_EQ(text.size(), std::strlen(out));
  EXPECT_NE(text.find("time: 2026-12-09 13:10:47 UTC\n"), std::string::npos);
  EXPECT_NE(text.find("uptime: 123 s\n"), std::string::npos);
  EXPECT_NE(text.find("result: HTTP_ERROR\n"), std::string::npos);
  EXPECT_NE(text.find("phase: first chunk\n"), std::string::npos);
  EXPECT_NE(text.find("transfer: -2 could not connect"), std::string::npos);
  EXPECT_NE(text.find("http status: 0 (no response headers)\n"), std::string::npos);
  EXPECT_NE(text.find("tls error: -155 certificate signature check failed"), std::string::npos);
  EXPECT_NE(text.find("host: release-assets.githubusercontent.com (after 1 redirect)\n"), std::string::npos);
  EXPECT_NE(text.find("bytes: 0 of 6225632\n"), std::string::npos);
  EXPECT_NE(text.find("chunks: 0 done, 4 requests, 3 reconnects\n"), std::string::npos);
  EXPECT_NE(text.find("attempts: 1\n"), std::string::npos);
  EXPECT_NE(text.find("free heap: 61000 B, largest block: 30000 B\n"), std::string::npos);
  EXPECT_LT(text.size(), 2048u);
}

TEST(UpdateLogFormat, AMetadataFailureWithoutAClock) {
  Report r;
  r.result = "HTTP_ERROR";
  r.stage = Stage::Metadata;
  r.release = "x4-orbit-beta";
  r.runningVersion = "3.3-beta.1";
  r.attempts = 3;
  char out[update_log::kMaxBytes];
  const std::string text(out, update_log::format(r, out, sizeof(out)));
  EXPECT_NE(text.find("time: (clock not set)\n"), std::string::npos);
  EXPECT_NE(text.find("phase: metadata\n"), std::string::npos);
  EXPECT_NE(text.find("release: x4-orbit-beta\n"), std::string::npos);
  EXPECT_EQ(text.find("offered:"), std::string::npos);
  EXPECT_EQ(text.find("transfer:"), std::string::npos);  // no transfer to report
}

TEST(UpdateLogFormat, ASmallBufferIsCutNotOverrun) {
  Report r = downloadReport();
  char out[40];
  std::memset(out, 'X', sizeof(out));
  const size_t len = update_log::format(r, out, 32);
  EXPECT_EQ(len, 31u);
  EXPECT_EQ(out[31], '\0');
  EXPECT_EQ(out[32], 'X');
}

}  // namespace
