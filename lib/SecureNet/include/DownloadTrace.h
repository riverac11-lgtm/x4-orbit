#pragma once

// WitchReader SecureNet — how a download ended, kept apart from RangeDownload.h so that a caller of
// HttpDownloader can hold one without pulling in the client and Arduino's network headers.

#include <cstddef>

namespace crosspoint {

// How a download ended, for a failure report a person can send (OtaUpdater writes one to the card).
// Filled by downloadToSink() when DownloadSink::trace is set. Fixed size: no heap.
struct DownloadTrace {
  int rc = 0;                      // what downloadToSink() returned
  int status = 0;                  // HTTP status of the last request; 0 when it got no response headers
  int tlsError = 0;                // SecureClient::lastTlsError(): wolfSSL code, 0 for none
  bool outOfMemory = false;        // the last failed read could not allocate its TLS record
  bool chunked = false;            // fetched in Range chunks (else one streamed response)
  unsigned requests = 0;           // chunked: requests sent, retries included
  unsigned reconnects = 0;         // chunked: reconnects after a failed request
  unsigned chunksDone = 0;         // chunked: chunks that arrived
  int hop = 0;                     // redirects the last request followed (0: it ended at its own URL)
  size_t bytes = 0;                // body bytes written to the sink
  size_t largestAtEnd = 0;         // largest free heap block when the download ended
  size_t handshakeMinLargest = 0;  // largest-block low across the last TLS handshake (the caller fills it)
  char host[64] = "";              // host of the last request; never a path or query (presigned URLs)
};

}  // namespace crosspoint
