# Brief v3.3-quietpush (branch orbit-quietpush, worktree ~/wt-quietpush). Flash budget: 6 KB.
Read v33-common.md first.
User feedback on v3.3-beta.1 (Chris, 2026-12-09): when he presses Back to close a book, the reader runs
through the Wi-Fi page and switches between several screens while it sends his place to BookOrbit. He wants:
- ONE simple screen: "Syncing, please wait..." (wording free but plain), drawn once, while Wi-Fi connects and
  the position is sent in the background. No Wi-Fi list, no "Connecting to <network>" page, no sync-result
  page, no flicker between screens.
- If no saved Wi-Fi network can be joined (away from home, Wi-Fi off, wrong password): one message such as
  "Couldn't connect to Wi-Fi. Your place will be sent next time you charge." shown ~2 s (or until a button),
  then Home. Same idea for a server/network failure after connecting ("Couldn't reach your library...").
- Success: go straight to Home (optionally a 1 s "Saved" is fine, but not required).
Path today: EpubReaderSync.cpp (AUTO_PUSH on close, launchKOReaderSync) -> KOReaderSyncActivity
(quietSync(), ~line 660-760, 1237, 1312) -> WifiSelectionActivity(quietIfNoSavedNetwork). Find every
screen drawn on that path for the orbit AUTO_PUSH case and replace them with the single screen; keep the
menu-driven Sync tab / pull flows exactly as they are (those are deliberate and may show their pages).
If the flow ends in a silent restart (memory after TLS), make sure the user still only sees the one screen
then Home -- no boot screen flash if avoidable with the existing silent-restart mechanism.
Must not block longer than needed: give up joining Wi-Fi after a sensible timeout and say so. A button press
during "Syncing" may cancel (then Home, place goes at next charge).
Only the x4-orbit build (CP_ORBIT_PROFILE / BookOrbitSync::followsAccount()); upstream behaviour unchanged.
Host tests for any pure decision logic. Note what you could not verify without a device.
