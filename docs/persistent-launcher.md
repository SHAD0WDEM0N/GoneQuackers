# Persistent Windows launcher — 2 December 2026

Windows now retains the original launcher process, top-level window and renderer during a game session. The same
executable runs the isolated N64 runtime in a borderless child viewport inside the existing window. Return ends only
that session and reveals the already-loaded main menu; it does not reopen or rebuild the launcher. There is one
player EXE and no second launcher download.

The host owns fullscreen, window size and taskbar identity. The in-game Window Mode option is hidden because F11 /
Alt-Enter changes the host window. The game viewport follows the client area. Launcher rendering/input pause while
the game runs; Start becomes available again after game/save-thread shutdown. Preferences reload on return. The
ROM, Controller Pak and config locations are retained. Desktop close/quit remains separate, and abnormal game exit
returns to the retained launcher. Logs are split into GoinQuackers-launcher.log and GoinQuackers-session.log.

This host is Windows-specific. Linux retains its earlier restart return; Android remains separate port work. Runtime
isolation remains intentional: this does not make the N64 runtime reentrant. Additional launcher memory remains
resident while the game runs, although its background rendering is suspended.

## Verification

The Windows x64 build passes a two-session integration run under Wine 10 with software Vulkan. Both workers
initialize the game runtime, verify that their viewport belongs to the original host, and return through the same
session-return function used by the frontend. Both exit cleanly. The host retains the same PID and HWND through
both sessions, remains visible, and can start a fresh session. A resize from 1000x700 to 900x620 reaches the child;
the host retains those dimensions on return. A preference changed by the game reloads in the host. Fullscreen
reload preserves the host's mode rather than briefly applying the child viewport's Windowed mode.

The integration mode is `GoinQuackersRecompiled.exe --launcher-menu --session-smoke`. Run it only in a separate
test folder with `portable.txt` and an already-imported supported ROM: it changes window dimensions and disables
launcher sounds. It returns zero only after two clean returns and writes `SESSION_SMOKE_PASS` to the launcher log.
It checks the native window relationship and lifecycle directly; it does not exercise mouse navigation or save/load
gameplay. Logs are local test output and contain no packaged ROM data.

During interactive testing the game rendered inside the existing top-level window, keyboard focus reached its
settings without an extra click, and desktop quit ended both processes. The shared desktop disconnected before
the final return transition could be visually checked. Final validation uses the automated native-window assertions
above. Native Windows transition appearance, hardware smoothness, audio, physical controllers, taskbar behavior
and longer gameplay still need user testing. Repository hygiene and all ten ROM-import tests pass. The package
contains one player EXE and its dependencies, assets, icon and diagnostics, with no ROM or user saves/configs.
