# Investigate a Windows startup crash

Extract the diagnostic ZIP into a new folder and keep its EXE, DLLs, PDB and map together. Run
`GoinQuackersRecompiled.exe`, load the supported ROM if needed, then reproduce the failure.

The application writes `GoinQuackers-session.log` under `%LOCALAPPDATA%\GoinQuackersRecompiled\logs`.
Portable mode uses `logs/` beside the EXE, which is also the fallback if application data is unavailable.
The retained launcher uses `GoinQuackers-launcher.log` in the same directory. It keeps the previous launch as
`GoinQuackers-session.previous.log`. Copy the log after the failure before repeatedly relaunching.

The log includes CPU features, display-adapter names, the audio backend, requested and selected graphics APIs,
runtime messages and available crash-stack details. The matching PDB provides symbols; the map retains module
addresses for offline lookup. Optimization and game validation remain enabled.

Use the `logfix` package for native Windows. The first diagnostic build reopened stdout and stderr separately against
the same log file. Microsoft's secure CRT denied the second open and left stdout invalid, causing an abort at the
video-driver message before the window opened. The corrected build opens the log once, initializes stdout through
`NUL`, then duplicates the working log descriptor. This fixes that diagnostic startup regression; it does not identify
the original failure reported after the game animation.

`Run Vulkan Test.cmd` launches one session with Vulkan instead of the saved graphics API. It does not overwrite saved
settings or saves. If this run works while the normal EXE fails, keep both session logs for comparison. Vulkan must be
supported by the computer's graphics driver.

For a failure with no crash line in the session log, place `Collect Windows Crash.ps1`, `Diagnose Vulkan.cmd` and
`Diagnose D3D12.cmd` beside the EXE. Run `Diagnose Vulkan.cmd` first, reproduce the issue or close the game, and attach
the ZIP printed by the launcher. It contains the process exit code, the current session log when present, and matching
Windows Application Error / Windows Error Reporting events when readable. The wrapper runs outside the game, so it
can record an exit even when the game's exception handler never runs. No administrator access is needed. These
launchers select an API for one session; they do not change saved graphics preferences. If Vulkan passes the title
transition, repeat with `Diagnose D3D12.cmd` to compare. A zero exit status is not proof of successful gameplay.

## Current evidence

The reported native-Windows crash has not reproduced on the Cloud computer. Scripted N64 input passed the startup
animation and reached the 3D language, save-slot and New Game menus in both a fresh-defaults run and a
Vulkan/Original-resolution run. Each stayed alive for a bounded 65-second test. The actual renderer was Vulkan on
software Lavapipe, and audio used SDL's dummy driver; these tests do not cover the user's hardware GPU or audio.

The diagnostic executable was also tested through the menus. Its file captured both stdout and stderr, including
renderer and audio metadata. A separate Vulkan-override run left the saved Auto preference unchanged. The user's
session log is needed to identify whether the failure is in the game, graphics backend, audio or another host path.

The native-CRT regression was reproduced independently using Microsoft's static CRT, rather than Wine's replacement
stdio library. Both console and GUI probes reproduced the old failure (`EACCES` 13 and an invalid-parameter call).
Both corrected probes captured stdout and stderr with zero invalid-parameter calls. The probe source and reproduction
commands are in `tools/proof-session-log/`.

The December 2 recording shows the window closing after the title spiral. Its session log confirms successful
Direct3D 12 initialization on AMD Radeon 780M Graphics and ends after recomp heap initialization, without a captured
exception or runtime fatal message. This establishes the selected backend, but does not establish a graphics-driver
fault or identify the cause of the later exit.

The follow-up Vulkan report confirms Vulkan on the same Radeon 780M, a roughly 67-second run, process exit code 0
and no matching Windows Application Error / Windows Error Reporting event. The user independently reported getting
past the menus into smooth, controllable gameplay. This verifies Vulkan as a working configuration on that system;
the Direct3D 12 failure is still unexplained. The current Windows build resolves Auto to Vulkan when the EXE is
launched directly, while respecting explicit saved API choices. No diagnostic wrapper is needed for ordinary play.
