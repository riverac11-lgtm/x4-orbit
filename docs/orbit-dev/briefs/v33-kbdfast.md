# Brief v3.3-kbdfast (branch orbit-kbdfast, worktree ~/wt-kbdfast). Flash budget: 3 KB.
Read v33-common.md first. User (Chris) wants the keyboard to feel faster and accepts extra ghosting WHILE
TYPING ONLY. Ask: use the faster panel update only while a keyboard is on screen, then back to the stock
update everywhere else.
The display SDK (git submodule freeink-sdk, pinned; we cannot push to it) already has the mechanism:
freeink-sdk/libs/display/FreeInkDisplay/src/driver/Ssd1677Driver.cpp: fastDuRefreshShortcut() sets
fastSeqOverride = 0 -> FAST refreshes use the incremental CTRL2=0x1C DU path instead of the stock X4 0xFC
sequence (~80 ms faster per refresh, but skips the per-refresh temperature load/power cycling: possible
ghosting). Today it is a compile-time opt-in (-DFREEINK_X4_FAST_DU_SHORTCUT) for the whole device.
Do:
1. Make it switchable at runtime for the X4 (SSD1677 stock config) only: e.g. a driver/HAL call
   setFastPartialShortcut(bool) that flips the active fast sequence between 0xFC and 0 (0x1C path). Look at
   how this repo already changes the pinned SDK (patch scripts under scripts/, or a local override in lib/hal,
   or an extra_script applying a patch at build) and use the same mechanism; do not depend on pushing the
   submodule. Make sure the switch is honoured at the next FAST refresh and survives the driver's own
   one-shot upgrades (first paint after wake is upgraded to HALF etc.).
2. KeyboardEntryActivity (src/activities/util/KeyboardEntryActivity.cpp; used by search, Wi-Fi password,
   login screens): turn the shortcut ON in onEnter, OFF in onExit, and make sure the screen after the
   keyboard gets a clean (HALF or the existing exit full) refresh so ghosting is wiped. Also turn it off on
   any path that leaves the keyboard without onExit (sleep, power-off, crash restart: default is OFF at boot).
3. x4-orbit only (CP_ORBIT_PROFILE); other boards/envs unchanged. X3 and other panels: no-op.
4. Add the measured keyboard refresh time to the log (LOG_DBG) so a serial capture can confirm the saving.
No device here: state clearly what needs checking on hardware (speed, ghosting while typing, clean screen
after leaving the keyboard, cold-temperature behaviour).
