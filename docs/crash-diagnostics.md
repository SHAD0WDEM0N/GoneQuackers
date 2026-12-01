# Investigate a Windows startup crash

Extract the diagnostic ZIP into a new folder and keep its EXE, DLLs, PDB and map together. Run
`GoinQuackersRecompiled.exe`, load the supported ROM if needed, then reproduce the failure.

The application writes `GoinQuackers-session.log` beside the EXE. If that folder is read-only, the fallback is
`%LOCALAPPDATA%\GoinQuackersRecompiled\GoinQuackers-session.log`. It keeps the previous launch as
`GoinQuackers-session.previous.log`. Copy the log after the failure before repeatedly relaunching.

The log includes CPU features, display-adapter names, the audio backend, requested and selected graphics APIs,
runtime messages and available crash-stack details. The matching PDB provides symbols; the map retains module
addresses for offline lookup. Optimization and game validation remain enabled.

`Run Vulkan Test.cmd` launches one session with Vulkan instead of the saved graphics API. It does not overwrite saved
settings or saves. If this run works while the normal EXE fails, keep both session logs for comparison. Vulkan must be
supported by the computer's graphics driver.

## Current evidence

The reported native-Windows crash has not reproduced on the Cloud computer. Scripted N64 input passed the startup
animation and reached the 3D language, save-slot and New Game menus in both a fresh-defaults run and a
Vulkan/Original-resolution run. Each stayed alive for a bounded 65-second test. The actual renderer was Vulkan on
software Lavapipe, and audio used SDL's dummy driver; these tests do not cover the user's hardware GPU or audio.

The diagnostic executable was also tested through the menus. Its file captured both stdout and stderr, including
renderer and audio metadata. A separate Vulkan-override run left the saved Auto preference unchanged. The user's
session log is needed to identify whether the failure is in the game, graphics backend, audio or another host path.
