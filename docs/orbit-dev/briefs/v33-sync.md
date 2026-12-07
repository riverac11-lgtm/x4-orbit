# Brief v3.3-sync (branch orbit-sync, worktree ~/wt-sync). Flash budget: 60 KB.
Read v33-common.md first. You own src/util/BookOrbitLink.cpp (replace the stubs) and progress sync.
1. BookOrbitLink::state()/refresh(): GET <apiBase>/users/auth with headers x-auth-user/x-auth-key
   (see server koreader-auth.guard.ts; 200 -> Syncing, 401/403 -> DownloadOnly, network/5xx -> keep).
   Persist the state (+ username it was checked for; a changed login resets to Unchecked) in a tiny SD
   file under /.crosspoint. refresh() runs in the charge-time run (src/ChargeDelivery.cpp, after Wi-Fi
   is up) and whenever the reader is online for the library anyway, at most once per Wi-Fi session.
2. Progress sync, ONLY when syncAllowed(): the firmware already has a complete KOReader-sync client and
   UI (lib/KOReaderSync, CP_FEATURE_KOSYNC=0 in [orbit] today). Turn it on and drive it from the
   BookOrbit account instead of its own settings: server = apiBase(), user/key = the OPDS login,
   document match = BINARY (partial MD5; BookOrbit matches by that hash), behaviour SMART. Hide or
   remove its separate settings screen for x4-orbit (people must not need it). Pull on book open when
   Wi-Fi is cheap (existing hooks), push on close (the X4 can only sync "On closing a book"), and push the
   last positions of recently read books during the charge run. Mind memory: the existing code knows
   what the X4 can afford; follow it.
3. Never write anything to BookOrbit when !syncAllowed(). Network failures are silent and retried later.
4. Host tests for the state machine/persistence. Leave the reader menu tidy (no technical words).
Note: the orbit-status branch adds finished status / stars / reading-time uploads using the same
contract; don't build those.
