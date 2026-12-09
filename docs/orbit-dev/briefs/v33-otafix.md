# Brief v3.3-otafix (branch orbit-otafix, worktree ~/wt-otafix). Flash budget: 8 KB.
Read v33-common.md first. Device report (Chris, X4, 2026-12-09): running 3.3-beta.1, Settings > System >
System Update > Check for updates correctly finds "Version 3.3-beta.2 is available". After Install the
progress bar stays at 0% and within ~30 s it shows "Update failed / The download stopped. Nothing was
changed." (OtaUpdateActivity maps OtaUpdater::HTTP_ERROR while downloading to that text.) Reader on
battery 90%, home Wi-Fi that otherwise works (BookOrbit sync, catalog, web bundle downloads all work).
Release: tag x4-orbit-beta, asset x4-orbit-v3.3-beta.2.bin (6,225,632 B, GitHub digest present);
browser_download_url https://github.com/riverac11-lgtm/x4-orbit/releases/download/x4-orbit-beta/... answers 302
to https://objects.githubusercontent.com/github-production-release-asset-2e65be/... (presigned, long URL).
So the FIRST bytes never arrive. Find the cause by reading the code path carefully:
src/network/OtaUpdater.cpp (installUpdate / fetchVerifiedRestartable, TlsPolicy::Strict), src/network/
HttpDownloader.cpp, lib/SecureNet (SecureHttpClient, RangeDownload.cpp chunk loop and redirect handling,
CrossPointRoots.pem trust set), heap state after the release-metadata check (two release checks on a beta:
x4-orbit-latest AND x4-orbit-beta; are sessions/buffers freed? Wi-Fi power save?), the long presigned
Location (any URL/header length limits, header line buffer sizes, Location parsing), redirect host
checks/filters, Range on the first request, and anything the v3.3 merges (orbit-update, orbit-catalog's
HttpDownloader header changes, orbit-sync, orbit-status) changed in these paths vs. the upstream version that is
known to work for upstream OTA (git log / git diff on those files). Compare with how the web bundle (web-*.bin,
same release, same redirect) is downloaded successfully (scripts/build_html.py tag + its downloader call).
Deliver:
1. The most likely root cause(s), argued from code with file:line, and the fix.
2. Diagnostics: on any update failure write /.crosspoint/update-log.txt (overwrite; < 2 KB): time/uptime,
   phase (metadata / redirect / first chunk / chunk N), HTTP status, SecureHttpClient/TLS error code + text,
   host (no query string, never the signature), bytes received, free heap + largest free block, attempts.
   Show one extra small line on the failure screen: "Details saved to update-log.txt".
3. Robustness only where justified by (1) (e.g. free the check session/buffers before downloading, more
   retries on the first chunk). Keep the SHA-256 and size checks.
Host tests for any pure logic. Build env x4-orbit through the lock. No device: say what remains unverified.
