# x4-orbit handoff (current as of 2026-12-15)

Read this first. Do not re-explore the repo or re-read old history unless a task needs it.

## What this is
- **Project:** Chris's custom firmware **x4-orbit** for the Xteink X4 e-reader (ESP32-C3), based on
  Witch(hunt) Reader 2.41-dev.
- **Repo:** fork `riverac11-lgtm/x4-orbit`. The integration branch is `orbit-next`, and releasing means
  fast-forwarding a branch:
  - **stable:** `x4-orbit` → GitHub release tag `x4-orbit-latest`
  - **beta:** `orbit-beta` → GitHub pre-release tag `x4-orbit-beta`

  The workflow is `.github/workflows/x4-orbit.yml` (both branches). It builds, runs the host tests, publishes
  `x4-orbit-v<version>.bin` plus `web-*.bin`, and takes the notes from `docs/x4-orbit-release-notes.md`.
- **Version:** `[orbit] version` in `platformio.ini` (e.g. `3.3`, `3.4-beta.1`).
- **Focus:** fast EPUB and image loading, the BookOrbit OPDS library (self-hosted at ebooks.audio-books.win
  behind a Cloudflare tunnel), and use by non-technical people (Chris gives readers to friends and family).
- **Workflow rules:**
  - Chris says "implement" before work starts, and "publish"/"push" before any build goes out.
  - Ask before changing anything user-visible that wasn't agreed.
  - Plain language, no jargon on screen: never "OPDS", "KOReader" or "API" in the UI.

## Current state
- **Stable v3.3.1** published 2026-12-16 (drops BookOrbit "selection" stamp from saved download links; fixes "Authentication failed" after an account move). v3.3 was published (2026-12-11) and is the same code as `3.3-beta.6`. Flash use is
  94.8% (6.23 MB of a 6.55 MB partition); stay at or below about 96.5%.
- **Readers already given out** are on v3.2, which has no Wi-Fi update. They need **one manual install** of
  v3.3: File Transfer from a phone, then Settings > System > SD Card Firmware Update. Guide:
  "Updating-Your-Reader.pdf". From v3.3 on, updates are **Settings > System > System Update > Check for
  updates**, manual only. Chris tells people when a release is ready; nothing installs automatically.
- **Chris's own reader** runs v3.3. It is offered stable releases, and gets betas only if one is
  installed by hand.

## What v3.3 contains
- **Check for updates:**
  - Uses GitHub releases. A beta build checks both tags; a stable build checks only `x4-orbit-latest`.
  - The release asset digest (SHA-256) is checked.
  - On a failed update, `/.crosspoint/update-log.txt` is written.
  - The fix for GitHub's 4.2 KB header line is a port of upstream's `LineRead::Overlong` handling.
- **BookOrbit account screen** (Settings, first row):
  - Test connection; change login one field at a time; "Set up from your phone" (web form plus QR code).
- **Sync with BookOrbit:**
  - It is ON only if the reader's OPDS username/password also work on BookOrbit's e-reader API
    (`/api/v1/koreader`, the login BookOrbit labels "KOReader").
  - Otherwise the reader is download-only and writes nothing to any account.
  - **When syncing is on:**
    - The position is pushed when a book is closed with Back (3+ pages read). The screen shows one
      "Syncing, please wait..." with a Wi-Fi/library error message if it fails.
    - The 3 most recent positions are pushed during a charge.
    - Pull is manual: Confirm > Sync tab > "Pull progress from other devices".
    - "Rate it" (1–5 stars) is on the Book finished screen; finished status, stars and reading time
      upload during a charge.
    - "Update catalog" says "Already up to date" when BookOrbit's manifestVersion hasn't changed.
- **Faster keyboard:** the panel's 0x1C fast partial update is used only while a keyboard is open
  (link-time wrap of `freeink::ssd1677Driver()` in `lib/hal/HalDisplay.cpp`). Leaving the keyboard does one
  HALF refresh.
- **In-book search** starts fresh every time: an empty keyboard, no recent list.
- **Hyphenation** covers EN/FR/ES/IT/PT only (`CP_HYPH_ALL_LANGUAGES=0`). This frees about 300 KB.
- **Earlier releases:**
  - v3.0–3.2: Orbit-A/B/C themes, Library tabs, page-jump lists, saved catalog, charge-time delivery,
    reading stats rework (no dates), clock re-sync when online.
  - Full detail is in `docs/x4-orbit-release-notes.md`.

## BookOrbit accounts (server side, Chris does this)
- **Today:** each gift reader has its own OPDS login, but under **Chris's** BookOrbit user, so those
  readers are download-only.
- **To enable syncing for one person** (checklist PDF "BookOrbit-Setup-Checklist.pdf"):
  1. Create a BookOrbit user with OPDS access and the KOReader sync permission, and give it library access.
  2. Delete the reader's OPDS login from Chris's account.
  3. Recreate it under the new user with the same username and password.
  4. Add that user's KOReader login with the same username and password, with "Progress sync" on.
- Nothing has to change on the reader. Syncing turns on at the next check (charge, Update catalog or
  Test connection; the reader re-checks at most every 10 minutes).
- **Chris is setting up accounts now.** One new user still showed "Syncing: Off" (2026-12-09). The likely
  cause is that the KOReader login is missing or not matching, or the permission is missing.

## Open items, waiting for Chris's go
1. **Optional setting "Send my place when going to sleep"** (agreed, not built): off by default, same quiet
   Syncing screen, skipped when no known Wi-Fi is in range.
2. **Book finished screen:** "Rate it" is the default row, so a quick Confirm opens the stars. Ask whether
   Home should be the default again.
3. **Experiment:** a custom very fast black/white panel update (A2-like LUT) for menus and the keyboard, for a
   more Kindle-like responsiveness. It needs hardware tuning on Chris's reader.
4. **Measure button-to-screen latency** in the Speed check report. Act on press, not release, where a
   button has no hold action on that screen.
5. **Parked idea:** fetch books marked "Reading" in BookOrbit during a charge and take the newer remote
   position. Chris said to keep it manual for now.
6. **Only proposed:** send status "reading" to BookOrbit on a book's first push, because BookOrbit marks a
   book Reading only past the library threshold (default 0.25%). Chris kept the 3-page minimum.

## Sandbox / how to build (the sandbox may be reset: recreate if missing)
- **Repo:** `git clone -b orbit-next https://github.com/riverac11-lgtm/x4-orbit /home/claude/witchhunt`,
  then `git submodule update --init --recursive --depth 1`. Symlink `/root/witchhunt` to it.
- **PlatformIO:** `pip install platformio`. The registry is blocked, so:
  - Append `/root/.ccr/ca-bundle.crt` to certifi's `cacert.pem` for both `python3` and
    `~/.platformio/penv`.
  - Install SCons 4.11.1 from PyPI by hand as `~/.platformio/packages/tool-scons` (package.json version
    `4.41101.0`, `scons.py` calling `SCons.Script.main`).
  - Seed `.pio/libdeps/x4-orbit/SdFat` from github greiman/SdFat tag 2.3.1, with a `.piopm` file.
- **Build** `pio run -e x4-orbit` one at a time (2 cores), using a flock script.
- **Host tests:** CMake in `test/` with `-DFETCHCONTENT_SOURCE_DIR_SDFAT=<sdfat copy>`. CI also runs them.
- **Agents:** each in its own worktree `~/wt-<name>`, following `docs/orbit-dev/AGENT_SETUP.md` and the
  briefs in `docs/orbit-dev/briefs/`. Merge with `--no-ff`. For `english.yaml` conflicts keep both sides.
  Never force-push.
- **Push:** `git -c push.negotiate=true push origin orbit-next`. Releases push `orbit-next:refs/heads/x4-orbit`
  or `:refs/heads/orbit-beta`.
- **After CI:** download the `.bin` through the GitHub REST assets API and check it: first byte `0xE9`,
  chip byte 5, size ≤ `0x640000`, and the version string. Then send it to Chris.
- **Limits from here:** GitHub repo settings and release edits are blocked (403). Chris must set the
  default branch to `x4-orbit` himself if he wants the README on the front page.
- **BookOrbit server source** for reference: `github.com/bookorbit/bookorbit`, mainly
  `server/src/modules/koreader` and `server/src/modules/opds`.

## Documents made for Chris (regenerate from HTML with Playwright if needed)
- **E-Reader-Quick-Guide.pdf** (4 pages, for recipients), "Updating-Your-Reader.pdf" (1 page) and
  "BookOrbit-Setup-Checklist.pdf" (1 page, for Chris). Sources were in `/home/claude/manual` and
  `/home/claude/docs33`; they may be gone after a sandbox reset.
