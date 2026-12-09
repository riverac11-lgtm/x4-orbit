#pragma once
#include <DownloadTrace.h>
#include <HalStorage.h>
#include <TlsPolicy.h>

#include <functional>
#include <memory>
#include <string>

/**
 * HTTP client utility for fetching content and downloading files. Built on the
 * wolfSSL-backed SecureNet stack: https is verified against the curated
 * CrossPoint root set (TLS 1.3); plain http uses a WiFiClient passthrough
 * (transport is chosen from the URL scheme). Every https caller picks a
 * TlsPolicy — see the enum: the default browsing posture, fail-closed, or
 * explicitly unverified. Use fetchUrlVerified() for fail-closed streaming.
 */
class HttpDownloader {
 public:
  // Progress callback. Return false to abort the transfer.
  using ProgressCallback = std::function<bool(unsigned int downloaded, unsigned int total)>;
  // Called with each response chunk as it arrives; return false to abort.
  using DataCallback = std::function<bool(const uint8_t* data, size_t len)>;

  // Asked with each redirect's target URL before it is followed; false fails the transfer at the
  // 3xx (HTTP_ERROR). For fetching on behalf of something whose reach is fenced to an allowlist.
  using RedirectFilter = std::function<bool(const std::string& url)>;

  enum DownloadError {
    OK = 0,
    HTTP_ERROR,
    FILE_ERROR,
    ABORTED,
    AUTH_ERROR,  // HTTP 401 or 403: the server turned the credentials down, or wants some
  };

  /**
   * TLS verification posture for an https transfer: VerifiedThenUnverified (the default), Verified,
   * Strict or Unverified. See lib/SecureNet/include/TlsPolicy.h.
   *
   * A URL that must not be reached unverified says so by naming Verified or Strict. Everything else
   * falls back, which is safe for a password because the fallback is refused for a request with
   * credentials (planTls()). What it does not do is authenticate the server: an on-path attacker
   * who presents a bad certificate gets the retry, so anything fetched this way is no better than
   * plain http. Reaching a private-CA or self-signed server with credentials stays the user's
   * explicit "Skip HTTPS validation" choice.
   */
  using TlsPolicy = crosspoint::TlsPolicy;

  // How a transfer ended (status, TLS error, host, bytes, heap), for a failure report. See
  // lib/SecureNet/include/RangeDownload.h. The verified fetches below fill one when given.
  using Trace = crosspoint::DownloadTrace;

  /**
   * Reusable HTTP+TLS session. Holding one of these across multiple
   * downloadToFile() calls keeps a single SecureHttpClient (and its wolfSSL
   * connection) alive, so the TLS handshake — the heap/CPU spike from the ECC
   * key exchange and RSA/ECDSA chain verify — runs once instead of per-file.
   * This is the structural fix for back-to-back HTTPS calls failing on a
   * fragmented heap.
   *
   * Usage: construct one, pass to downloadToFile(session, …) for every file
   * served by the same host. Destroying it closes the connection.
   *
   * Cross-host reuse is transparent (SecureHttpClient reopens when host/port
   * change) but defeats the heap win — group calls by host.
   */
  class Session {
   public:
    Session();
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    struct Impl;
    Impl* impl() const { return impl_.get(); }

   private:
    std::unique_ptr<Impl> impl_;
  };

  /**
   * Fetch text content from a URL with optional credentials.
   */
  static bool fetchUrl(const std::string& url, std::string& outContent, const std::string& username = "",
                       const std::string& password = "", TlsPolicy tls = TlsPolicy::VerifiedThenUnverified);

  /**
   * Stream fetch. Returns the DownloadError rather than a bool so a caller can tell a refused
   * password (AUTH_ERROR) from any other failure. Mind the sense: OK is 0, so `!fetchUrl(...)`
   * is true on success.
   */
  static DownloadError fetchUrl(const std::string& url, Stream& stream, const std::string& username = "",
                                const std::string& password = "", TlsPolicy tls = TlsPolicy::VerifiedThenUnverified);

  static bool fetchUrl(const std::string& url, const DataCallback& onData, const std::string& username = "",
                       const std::string& password = "");

  /**
   * fetchUrl() on a kept-alive Session: catalog pages, searches and covers from one server share a
   * single TLS handshake instead of paying one per request.
   */
  static DownloadError fetchUrl(Session& session, const std::string& url, Stream& stream,
                                const std::string& username = "", const std::string& password = "",
                                TlsPolicy tls = TlsPolicy::VerifiedThenUnverified);

  // A request header, for a server that takes its login in headers of its own instead of a
  // username and password (BookOrbit's e-reader API: x-auth-user / x-auth-key).
  struct Header {
    const char* name;
    std::string value;
  };
  /**
   * Session fetch that sends `headers` instead of a username and password. They count as
   * credentials: never sent over an unverified fallback, and only to the URL's own origin.
   */
  static DownloadError fetchUrl(Session& session, const std::string& url, const DataCallback& onData,
                                const Header* headers, size_t headerCount, TlsPolicy tls);

  /**
   * Streaming fetch variant with explicit abort semantics.
   *
   * When treatAbortAsSuccess is false (default behavior), a callback abort
   * (onData returns false) is treated as failure.
   *
   * When treatAbortAsSuccess is true, a callback abort maps to success.
   * This is used by metadata parsers that intentionally stop once required
   * fields are found, to avoid depending on full-body tail reads.
   */
  static bool fetchUrl(const std::string& url, const DataCallback& onData, bool treatAbortAsSuccess,
                       const std::string& username = "", const std::string& password = "",
                       const RedirectFilter& redirectAllowed = {});

  /**
   * Streaming fetch that ALWAYS fails closed on TLS verification failure — it
   * never falls back to an unverified connection. Use for security-critical
   * transfers (OTA firmware download) where an on-path attacker must not be able
   * to force a downgrade by presenting a bad certificate.
   */
  static bool fetchUrlVerified(const std::string& url, const DataCallback& onData, bool treatAbortAsSuccess = false,
                               const std::string& username = "", const std::string& password = "",
                               Trace* trace = nullptr);

  /**
   * fetchUrlVerified() for a long download whose consumer can start over: restart() drops everything
   * onData has received so far and returns false if it cannot (a server that ignores Range partway
   * through sends the whole body again from byte 0). That makes the transfer eligible for Range
   * chunks on a tight heap, as downloadToFile() is, instead of 16 KB TLS records it may not have the
   * memory for. Strict: the skip-validation setting does not apply. ABORTED when onData stopped it.
   */
  static DownloadError fetchVerifiedRestartable(const std::string& url, const DataCallback& onData,
                                                const std::function<bool()>& restart, Trace* trace = nullptr);

  /**
   * Download a file to the SD card with optional credentials.
   *
   * Over https on a tight heap (largest free block under 40 KB: the C3 boards with Wi-Fi up), the
   * file is fetched in Range chunks of 1-6 KB on one kept-alive connection, so no TLS record can be
   * larger than a chunk plus its response headers; a server that ignores Range sends the whole file
   * instead, as before. The progress callback sees whole-file progress either way. See
   * lib/SecureNet/include/HttpRange.h.
   */
  static DownloadError downloadToFile(const std::string& url, const std::string& destPath,
                                      ProgressCallback progress = nullptr, const std::string& username = "",
                                      const std::string& password = "",
                                      TlsPolicy tls = TlsPolicy::VerifiedThenUnverified,
                                      const RedirectFilter& redirectAllowed = {});

  /**
   * Session-based variant. The first call on a fresh session opens the
   * connection (TLS handshake, cert verification, etc.); subsequent calls to
   * URLs on the same host reuse the open client and skip the handshake.
   */
  static DownloadError downloadToFile(Session& session, const std::string& url, const std::string& destPath,
                                      ProgressCallback progress = nullptr, const std::string& username = "",
                                      const std::string& password = "",
                                      TlsPolicy tls = TlsPolicy::VerifiedThenUnverified);
};
