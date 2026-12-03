# Controller startup input — 3 December 2026

Version 0.1.19 fixes a startup event loss that can leave a USB controller visible to SDL but unusable in both
the launcher and game. The report is an official wired Xbox controller on normal Windows; physical hardware is
not attached to the test computer.

## Cause and change

SDL 2.30.3's `SDL_SetEventFilter` explicitly flushes pending events. SDL joystick initialization queues
`SDL_CONTROLLERDEVICEADDED` for already-connected pads, but the persistent launcher installs its window filter
afterward. RT64 also installs a chained window filter later. The frontend opens controllers in response to those
connection events, so a discarded event leaves the device counted by SDL with no opened frontend controller.

The session host and RT64 now share `RT64::SetSDLEventFilterPreservingEvents`: pending events are removed from the
queue, the filter is installed, then the events are restored with SDL's queue API. Existing filter chaining, host
input isolation during gameplay and the embedded keyboard-focus fix are retained. The source change to RT64 is
recorded in `runtime-patches/rt64-3-preserve-sdl-events.patch`.

Startup logs also record SDL's device count, names and gamepad recognition to distinguish discovery/mapping failures
from this event loss. Logs remain in LocalAppData/GoinQuackersRecompiled/logs, or logs/ for portable mode.

## Regression evidence

The opt-in `--controller-check` runs the actual application's SDL initialization, production window/session filter,
frontend event handler and controller profiles. It attaches a virtual SDL gamepad before window creation, so its
connection event is pending at the same point as an already-connected physical controller.

Before the fix, the test exits 1 with: `startup controller was detected by SDL but not opened by the frontend`.
After the fix, two fresh-process runs exit 0 and pass:

- Startup connection is opened by the frontend.
- A and Start produce N64 button bits `9000`, with left-stick X/Y reaching `1.000/1.000`.
- Start's button event reaches the launcher UI event queue.
- D-pad left/up drives the N64 stick, and releasing inputs clears the held state.
- Disconnect removes the device; reconnect survives another queue-preserving filter installation and is opened again.

Tested EXE SHA-256: `a98efe5682e31bb5b678394352c1019bb545bd611504aaccc5cbcb27fa6b4c5c`.
SDL DLL SHA-256: `0e368b32ca1b85149e248dd18eec58cc1513ce6e0d81abc82b9f259c4c802f52`.
The SDL DLL is unchanged; this fixes the callers' filter installation, not SDL's documented filter semantics.

The final EXE also passes two retained-launcher game sessions: both workers exit 0, the same host process/window
and preferences survive, and the complete valid two-note test pak is unchanged
(`6ae9308a28b62406471253db76f5837e7c6e36590aaff2f7d5a27c825ee0be21`). Its first launcher UI update is logged
at 645.3 ms in that test. Source hygiene and the ten ROM-import tests pass. All checks use isolated portable test
folders and a dedicated Wine prefix; no player saves are read or modified.

These checks exercise the SDL-to-frontend-to-N64 path with a virtual pad under Wine. They do not claim a physical
Xbox USB or Bluetooth test. Verify the connected Xbox pad in the launcher and gameplay on Windows using the full
updated package. A confirms/jumps, the Menu button is N64 Start, and the left stick/D-pad move Donald by default.
Existing saved bindings remain effective. No ROM, controller save or generated game data is committed or packaged.
