# Brief v3.3-update (branch orbit-update, worktree ~/wt-update). Flash budget: 30 KB.
Read v33-common.md first.
Goal: Settings > System > "Check for updates" that ONLY acts when the person chooses it. The user's rule:
never download or install anything automatically.
Reuse the upstream updater (src/network/OtaUpdater.*, CP_FEATURE_OTA, today =0 in [orbit] of
platformio.ini; SettingsActivity has the menu entry). Turn it on for x4-orbit and retarget it:
- Releases live in riverac11-lgtm/x4-orbit. Stable: tag "x4-orbit-latest". Beta: tag "x4-orbit-beta"
  (I am adding the CI for it). Use GET https://api.github.com/repos/riverac11-lgtm/x4-orbit/releases/tags/<tag>
  (not /latest). The firmware asset is named x4-orbit-v<version>.bin (e.g. x4-orbit-v3.3.bin,
  x4-orbit-v3.3-beta.1.bin); there is also a web-*.bin asset to ignore. Take the version from the asset
  name. Keep the SHA-256 check against GitHub's asset "digest" field (already implemented).
- The running version is CROSSPOINT_VERSION = [orbit] version (e.g. "3.3-beta.1" or "3.3"). Version
  compare: numeric major.minor[.patch], and "-beta.N" is older than the same stable number.
- Channel without a setting: a reader running a beta build checks BOTH tags and offers the newest; a
  stable build checks only x4-orbit-latest. So test builds can only reach a reader someone put a beta on
  by hand.
- Flow on screen (plain words): "Checking for updates..." -> "You're up to date (version 3.3)" or
  "Version 3.4 is available" + first lines of release notes + "Download and install?" (Confirm / Back).
  Then progress, verify, install, restart. Errors: "No internet", "Couldn't reach the update server",
  "The download was damaged. Nothing was changed." Nothing changes unless Confirm was pressed.
- Settings, books, progress all live on the SD card and survive; say so on the confirm screen.
- Make sure the upstream "Witch Reader" naming / repo never appears for x4-orbit.
- Host tests for version parsing/compare and asset-name matching.
