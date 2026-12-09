// Host tests: a response header line longer than SecureHttpClient's MAX_LINE (4096 B). github.com's
// 302 for a release asset carries a ~4.2 KB Content-Security-Policy; the whole response used to
// fail on it, so the x4-orbit firmware download never received its first byte (v3.3-beta OTA).
// Over the scripted network of RangeDownloadTest.

#include <RangeDownload.h>
#include <SecureHttpClient.h>
#include <WiFiClient.h>
#include <gtest/gtest.h>

#include <string>

namespace {

size_t tightHeap() { return 16372; }  // below STREAM_MIN_LARGEST_BLOCK: the download is chunked

// The shape of github.com's redirect: the long policy header comes BEFORE Location.
std::string githubRedirect(const std::string& location, size_t policyBytes = 4203) {
  return "HTTP/1.1 302 Found\r\nContent-Security-Policy: " + std::string(policyBytes, 'p') +
         "\r\nLocation: " + location + "\r\nContent-Length: 0\r\n\r\n";
}

struct LongHeader : ::testing::Test {
  crosspoint::SecureHttpClient http;
  std::string body;

  void SetUp() override {
    FakeNet::reset();
    http.setTimeout(5000);
  }

  int get(const std::string& url) {
    return http.get(url, [this](const uint8_t* d, size_t n) {
      body.append(reinterpret_cast<const char*>(d), n);
      return true;
    });
  }
};

TEST_F(LongHeader, AnOverlongHeaderTheClientIgnoresIsSkipped) {
  FakeNet::replies().push_back({githubRedirect("https://cdn.example/signed?sig=x"), FakeReply::End::KeepOpen});
  FakeNet::replies().push_back(fakeOk());
  EXPECT_EQ(get("https://github.example/releases/download/beta/fw.bin"), 200);
  EXPECT_EQ(body, "ok");
  ASSERT_EQ(FakeNet::requests().size(), 2u);
  EXPECT_EQ(FakeNet::requests()[1].rfind("GET /signed?sig=x ", 0), 0u);  // the Location after it was read
}

TEST_F(LongHeader, TheHeadersAfterTheOverlongOneStayInStep) {
  // Content-Length after the long line still frames the body.
  FakeNet::replies().push_back(
      {"HTTP/1.1 200 OK\r\nX-Long: " + std::string(9000, 'x') + "\r\nContent-Length: 3\r\n\r\nabc",
       FakeReply::End::KeepOpen});
  EXPECT_EQ(get("https://api.example/a"), 200);
  EXPECT_EQ(body, "abc");
}

TEST_F(LongHeader, AnOverlongLocationIsRefused) {
  // Cut short, it would send the request somewhere else.
  FakeNet::replies().push_back({"HTTP/1.1 302 Found\r\nLocation: https://cdn.example/" + std::string(5000, 'a') +
                                    "\r\nContent-Length: 0\r\n\r\n",
                                FakeReply::End::KeepOpen});
  EXPECT_LT(get("https://github.example/releases/download/beta/fw.bin"), 0);
  EXPECT_EQ(FakeNet::requests().size(), 1u);
}

TEST_F(LongHeader, ALineOfExactlyMaxLineBytesIsNotCut) {
  // 4096 bytes up to the line feed, the CR included: the most a line may hold, so this Location is
  // followed rather than refused as cut.
  const std::string prefix = "Location: https://cdn.example/";
  const std::string path(4096 - prefix.size() - 1, 'a');  // -1: the CR
  FakeNet::replies().push_back(
      {"HTTP/1.1 302 Found\r\n" + prefix + path + "\r\nContent-Length: 0\r\n\r\n", FakeReply::End::KeepOpen});
  FakeNet::replies().push_back(fakeOk());
  EXPECT_EQ(get("https://github.example/releases/download/beta/fw.bin"), 200);
  ASSERT_EQ(FakeNet::requests().size(), 2u);
  EXPECT_EQ(FakeNet::requests()[1].rfind("GET /" + path + " ", 0), 0u);
}

// The device report: the chunked firmware download behind github.com's long-headed redirect.
TEST_F(LongHeader, AChunkedDownloadBehindGithubsRedirectGetsItsFirstChunk) {
  std::string resource(9000, '\0');
  for (size_t i = 0; i < resource.size(); ++i) resource[i] = static_cast<char>('a' + i % 26);
  const size_t c = crosspoint::http_range::ChunkSizer().next(tightHeap());
  FakeNet::replies().push_back({githubRedirect("https://cdn.example/signed"), FakeReply::End::KeepOpen});
  FakeNet::replies().push_back({"HTTP/1.1 206 Partial Content\r\nContent-Range: bytes 0-" + std::to_string(c - 1) +
                                    "/9000\r\nContent-Length: " + std::to_string(c) + "\r\n\r\n" +
                                    resource.substr(0, c),
                                FakeReply::End::KeepOpen});
  FakeNet::resource() = resource;
  FakeNet::serving() = true;  // the rest straight from the redirect target

  crosspoint::ChunkSession session;
  crosspoint::DownloadTrace trace;
  crosspoint::DownloadSink sink;
  sink.write = [this](const uint8_t* d, size_t n) {
    body.append(reinterpret_cast<const char*>(d), n);
    return true;
  };
  sink.rewind = [this] {
    body.clear();
    return true;
  };
  sink.trace = &trace;
  EXPECT_EQ(crosspoint::downloadToSink(http, "https://github.example/releases/download/beta/fw.bin", sink, session,
                                       &tightHeap),
            200);
  EXPECT_EQ(body, resource);
  // Straight from the redirect to the file host: no retry of the redirect, no reconnect.
  ASSERT_GE(FakeNet::requests().size(), 2u);
  EXPECT_EQ(FakeNet::requests()[1].rfind("GET /signed ", 0), 0u);
  EXPECT_EQ(trace.rc, 200);
  EXPECT_TRUE(trace.chunked);
  EXPECT_EQ(trace.reconnects, 0u);
  EXPECT_EQ(trace.chunksDone, FakeNet::requests().size() - 1);  // every request but the redirect's
  EXPECT_EQ(trace.bytes, resource.size());
  EXPECT_STREQ(trace.host, "cdn.example");
}

// What a failure report gets: where the request ended, with no path or query in the host.
TEST_F(LongHeader, AFailedFirstChunkReportsTheFileHost) {
  FakeNet::replies().push_back({githubRedirect("https://cdn.example/signed?sig=secret"), FakeReply::End::KeepOpen});
  for (int i = 0; i < 20; ++i) {
    FakeNet::replies().push_back({"HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n", FakeReply::End::KeepOpen});
  }
  crosspoint::ChunkSession session;
  crosspoint::DownloadTrace trace;
  crosspoint::DownloadSink sink;
  sink.write = [](const uint8_t*, size_t) { return true; };
  sink.rewind = [] { return true; };
  sink.trace = &trace;
  EXPECT_EQ(crosspoint::downloadToSink(http, "https://github.example/releases/download/beta/fw.bin", sink, session,
                                       &tightHeap),
            403);
  EXPECT_EQ(trace.status, 403);
  EXPECT_EQ(trace.hop, 1);
  EXPECT_EQ(trace.chunksDone, 0u);
  EXPECT_EQ(trace.bytes, 0u);
  EXPECT_STREQ(trace.host, "cdn.example");
}

}  // namespace
