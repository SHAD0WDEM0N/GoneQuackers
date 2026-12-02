# Launcher icon, motion and return action — 2 December 2026

This report describes the earlier restart-based build. Windows now uses the persistent host described in
[persistent-launcher.md](persistent-launcher.md).

## Changes

The native application icon is now the comic duck in a blue/gold badge, adapted from the launcher
medallion. Windows embeds seven ICO sizes (16, 24, 32, 48, 64, 128 and 256 px) through app.rc. The
thumbnail and Linux window icon use the same master. The ICO is an executable resource; a loose ICO
file is not needed to run the game. `tools/icon.py` reproduces the sizes from the bundled PNG master.

The launcher removes the 30 Hz animation gate. Movement uses elapsed time and transforms on rendered
frames; static anchors update only on resize. This removes the old animation loop's 78 left/top property
writes per update. The 24 small star specks remain static; clouds and gears animate. The hidden title's logo/halo/duck stop updating on the
main page. ROM/config/controller text polls at 4 Hz instead of every animation update. Animation Off
holds the current pose without resubmitting every background property each frame. Motion time is
clamped after stalls/settings so reopening the launcher does not produce a large positional jump.

In-game settings Leave opens **Return to launcher?** with **Return** and **Cancel**. Return
requests normal runtime shutdown and starts the same executable at the launcher main page after game,
event and save-thread shutdown. ROMs, settings and Controller Pak paths remain the same. There is no
second launcher EXE. The runtime does not support resetting its global state in process, so this is a
controlled process restart with a short startup interval. Game boot and scripted input arguments are
not replayed. The main menu's Quit to Desktop, window close and Alt-F4 remain desktop exit actions.
Unapplied graphics changes open the existing Apply/Discard prompt first. After resolving them, choose
Leave again to confirm the return.

## Validation and limits

Diagnostic timing uses
`GQ_PROFILE_LAUNCHER=1`, which logs bounded 300-callback CPU/cadence summaries. It measures launcher
callback CPU time and callback intervals, not complete GPU frame time or native Windows performance.
The software Vulkan Cloud renderer is not a hardware smoothness benchmark. Native Windows hardware
should be used to judge the remaining animation feel, game frame pacing and audio quality.


The complete Windows x64 MSVC-ABI build passed. The final EXE has SHA-256
`50c471e75aac61671ce18cd303d27521b7535ed89110e63b4799193776ec85b4`.

The extracted package was executed under Wine 10/Vulkan llvmpipe in a folder containing spaces:

- The supported ROM imported through the EXE's diagnostic path, retaining its canonical SHA-256 and
  20 MiB stored size. The ordinary launcher displayed Game Ready and Start Game.
- A first return/relaunch pass booted another session and reached the rendered rooftop attract scene.
  The final prompt correction was then tested on the final EXE: changing Resolution without applying
  it produced the Apply/Discard prompt before Return; Discard restored Auto without ending the game.
- Cancel on the final Return prompt reopened settings and kept the same game session running.
  Confirming Return ended the parent with exit code 0 and opened a new fullscreen main menu in the
  same package. The stored ROM and Animation Off/SFX Off preferences were retained.
- Quit to Desktop on that returned menu opened its separate confirmation and closed the application.
  Window-close/Alt-F4 desktop exit was also checked on the preceding return build.
- The source ICO contains all seven sizes with transparency. PE resource inspection confirmed that
  its seven embedded APP_ICON images match the source ICO. The icon code/resources are unchanged by
  the final prompt correction. Windows startup and main-menu rendering were visually inspected.
- Source hygiene, whitespace checks, all ten importer unit tests, seven pinned font hashes, package
  payload hashes, ZIP CRC and ROM exclusion checks passed.

This is a launcher/lifecycle validation pass. It does not establish a new manually controlled full
level playthrough, save-slot load after return, audible sound quality, physical controller coverage,
or a measured native Windows FPS gain. Controller Pak persistence retains the existing synchronous
file-backed path; cartridge save-thread shutdown completes before the new process is launched.
Linux lifecycle code is included; the Windows return path is the one exercised interactively here.
The previously reported Wine file-picker limitation remains; this pass used diagnostic ROM import.
