#include "UpdateLog.h"

#include <cinttypes>
#include <cstdarg>
#include <cstdio>
#include <ctime>

namespace update_log {

namespace {

// Appends to a fixed buffer; anything past its end is dropped, never overrun.
struct Writer {
  char* out;
  size_t size;
  size_t len = 0;

  void add(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    if (len + 1 >= size) return;
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(out + len, size - len, fmt, args);
    va_end(args);
    if (n > 0) len += static_cast<size_t>(n) < size - len ? static_cast<size_t>(n) : size - len - 1;
  }
};

}  // namespace

void phaseText(const Report& report, char* out, const size_t size) {
  if (size == 0) return;
  switch (report.stage) {
    case Stage::NameLookup:
      snprintf(out, size, "name lookup");
      return;
    case Stage::Metadata:
      snprintf(out, size, "metadata");
      return;
    case Stage::AfterDownload:
      snprintf(out, size, "image check or write");
      return;
    case Stage::Download:
      break;
  }
  const crosspoint::DownloadTrace& t = report.trace;
  if (!report.haveTrace) {
    snprintf(out, size, "download");
  } else if (t.chunked && t.chunksDone > 0) {
    snprintf(out, size, "chunk %u", t.chunksDone + 1);
  } else if (!t.chunked && t.bytes > 0) {
    snprintf(out, size, "body");
  } else if (t.hop > 0) {
    // Past the redirect: the file host (GitHub's CDN) failed before the first bytes.
    snprintf(out, size, "first chunk");
  } else {
    snprintf(out, size, "redirect");
  }
}

const char* tlsErrorText(const int code) {
  // wolfSSL codes (wolfcrypt/error-crypt.h, wolfssl/error-ssl.h, ssl.h).
  switch (code) {
    case 2:
      return "handshake timed out";  // WOLFSSL_ERROR_WANT_READ, as SecureClient records a timeout
    case -125:
      return "out of memory";  // MEMORY_E
    case -140:
      return "certificate unreadable";  // ASN_PARSE_E
    case -150:
      return "certificate not valid yet (clock?)";  // ASN_BEFORE_DATE_E
    case -151:
      return "certificate expired (clock?)";  // ASN_AFTER_DATE_E
    case -155:
      return "certificate signature check failed (or out of memory)";  // ASN_SIG_CONFIRM_E
    case -188:
      return "no trusted root for the certificate";  // ASN_NO_SIGNER_E
    case -308:
      return "socket error";  // SOCKET_ERROR_E
    case -313:
      return "server sent a fatal alert";  // FATAL_ERROR
    case -322:
      return "certificate is for another name";  // DOMAIN_NAME_MISMATCH
    case -329:
      return "certificate verify failed";  // VERIFY_CERT_ERROR
    case -368:
      return "certificate chain too long";  // MAX_CHAIN_ERROR
    case -397:
      return "connection closed by the server";  // SOCKET_PEER_CLOSED_E
    case -501:
      return "no common cipher suite";  // MATCH_SUITE_ERROR
    default:
      return "";
  }
}

const char* transferResultText(const int rc) {
  // SecureHttpClient::SecureHttpError and RangeDownload.h's codes (static_assert in HttpDownloader.cpp).
  switch (rc) {
    case -1:
      return "bad address";
    case -2:
      return "could not connect (name, network or TLS)";
    case -3:
      return "request could not be sent";
    case -4:
      return "no response (timed out or unreadable headers)";
    case -5:
      return "too many redirects";
    case -6:
      return "stopped";
    case -7:
      return "connection dropped mid-transfer";
    case -20:
      return "could not restart the file";
    case -21:
      return "the file changed on the server";
    case 200:
      return "OK";
    case 206:
      return "partial content";
    case 302:
      return "redirect";
    case 403:
      return "forbidden (expired address?)";
    case 404:
      return "not found";
    case 416:
      return "range not satisfiable";
    default:
      return "";
  }
}

size_t format(const Report& report, char* out, size_t size) {
  if (size == 0) return 0;
  if (size > kMaxBytes) size = kMaxBytes;
  out[0] = '\0';
  Writer w{out, size};
  char phase[32];
  phaseText(report, phase, sizeof(phase));

  w.add("x4-orbit update failure\n");
  if (report.epoch > 0) {
    const time_t when = static_cast<time_t>(report.epoch);
    tm utc{};
    gmtime_r(&when, &utc);
    // Not strftime(): it would link a second printf engine (~9 KB of flash) for one line.
    w.add("time: %04d-%02d-%02d %02d:%02d:%02d UTC\n", utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday, utc.tm_hour,
          utc.tm_min, utc.tm_sec);
  } else {
    w.add("time: (clock not set)\n");
  }
  w.add("uptime: %" PRIu32 " s\n", report.uptimeMs / 1000);
  w.add("running: %s\n", report.runningVersion);
  if (report.offeredVersion[0] != '\0') w.add("offered: %s\n", report.offeredVersion);
  w.add("result: %s\n", report.result);
  w.add("phase: %s\n", phase);
  if (report.release[0] != '\0') w.add("release: %s\n", report.release);
  if (report.attempts > 0) w.add("attempts: %u\n", report.attempts);

  if (report.haveTrace) {
    const crosspoint::DownloadTrace& t = report.trace;
    const char* rcText = transferResultText(t.rc);
    w.add("transfer: %d%s%s\n", t.rc, rcText[0] != '\0' ? " " : "", rcText);
    w.add("http status: %d%s\n", t.status, t.status == 0 ? " (no response headers)" : "");
    const char* tlsText = tlsErrorText(t.tlsError);
    w.add("tls error: %d%s%s\n", t.tlsError, tlsText[0] != '\0' ? " " : "", tlsText);
    if (t.outOfMemory) w.add("last read: out of memory\n");
    w.add("host: %s (after %d redirect%s)\n", t.host[0] != '\0' ? t.host : "-", t.hop, t.hop == 1 ? "" : "s");
    if (report.imageBytes > 0) {
      w.add("bytes: %zu of %zu\n", t.bytes, report.imageBytes);
    } else {
      w.add("bytes: %zu\n", t.bytes);
    }
    if (t.chunked) {
      w.add("chunks: %u done, %u requests, %u reconnects\n", t.chunksDone, t.requests, t.reconnects);
    } else {
      w.add("mode: streamed\n");
    }
    w.add("largest block at end: %zu B\n", t.largestAtEnd);
    if (t.handshakeMinLargest > 0) w.add("largest block in handshake: %zu B\n", t.handshakeMinLargest);
  }
  w.add("free heap: %zu B, largest block: %zu B\n", report.freeHeap, report.largestBlock);
  return w.len;
}

}  // namespace update_log
