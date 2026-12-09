#pragma once

#include <DownloadTrace.h>

#include <cstddef>
#include <cstdint>

// The text of /.crosspoint/update-log.txt, written when an online update fails (OtaUpdater), so a
// reader whose update fails can send the file instead of a description. Pure, no hardware (host
// tests: test/update_log). Holds no URL query: a GitHub asset's presigned address carries a
// signature, so only host names go in.
namespace update_log {

constexpr char kPath[] = "/.crosspoint/update-log.txt";
// The file stays under 2 KB; format() never writes more than this.
constexpr size_t kMaxBytes = 1536;

// Where the update was when it failed.
enum class Stage : uint8_t {
  NameLookup,     // Wi-Fi up, but api.github.com did not resolve
  Metadata,       // reading a release's metadata (the check)
  Download,       // fetching the firmware image (see phaseText())
  AfterDownload,  // the transfer did not fail: checking or writing the image did
};

struct Report {
  const char* result = "";  // the OtaUpdater error, by name
  Stage stage = Stage::Download;
  const char* release = "";  // Metadata: the release tag that was being read
  const char* runningVersion = "";
  const char* offeredVersion = "";  // "" until a release was found
  size_t imageBytes = 0;            // the size the release lists, 0 unknown
  bool haveTrace = false;           // trace was filled by a transfer
  crosspoint::DownloadTrace trace;
  unsigned attempts = 0;  // attempts of the stage (the check retries its metadata)
  uint32_t uptimeMs = 0;
  int64_t epoch = 0;  // wall clock in seconds (UTC), 0 when not set
  size_t freeHeap = 0;
  size_t largestBlock = 0;
};

// The phase of a failed download: "redirect" (the request to the release address, which answers
// with the file's own address), "first chunk" (the file host itself), "chunk N", or "body" for a
// transfer streamed in one response. For the other stages: "name lookup", "metadata",
// "image check or write".
void phaseText(const Report& report, char* out, size_t size);

// A wolfSSL error code in words, or "" for one not listed.
const char* tlsErrorText(int code);

// downloadToSink()'s result in words: a negative SecureHttpError, or an HTTP status.
const char* transferResultText(int rc);

// The report as text, cut to fit; returns the length written (excluding the terminator).
size_t format(const Report& report, char* out, size_t size);

}  // namespace update_log
