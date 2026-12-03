# Save/load and first-stage validation — 3 December 2026

The automated diagnostic Windows build passes profile creation, restart/reload, multiple-slot preservation, targeted first-stage
execution and clean shutdown. A full first-level playthrough and persistence of earned stage progress remain open.
The initial pass ran while the shared test desktop was unavailable. A subsequent visual pass restores
desktop access and exposes the embedded Windows viewport keyboard-focus defect described below. Existing player saves are not read, copied or modified; all cases use fresh portable test folders.

## Tested behavior

| Check | Evidence |
| --- | --- |
| Create a new profile | Normal menus create `DONALD DUCK AAA`; the game enters the world map and exits cleanly. |
| Fresh-process reload | The game reads AAA before any New Game action; the full pak hash is unchanged. |
| Save a second slot | Normal menus create BBB; AAA's complete note payload remains byte-for-byte identical. |
| Read both after restart | Both slot labels are read from game memory; the two-note pak hash is unchanged. |
| Load an existing profile | Load Game selects the first slot and enters `mapmonde` normally. |
| Targeted first-stage run | The test explicitly requests `trail`, sends stick/jump/pause/resume input, and reaches clean shutdown with the engine still in that level. This is not a natural stage completion. |
| Repeated launcher returns | Two clean game-session returns retain the same host window; both notes and the full pak hash remain unchanged. |

The first-stage run reaches `trail` at game-clock 157 and exits its scripted sequence at clock 590, with counted
retraces advancing from 1078 to 2582. The engine remains in playing mode. This supplies liveness evidence, not
confirmation of the rendered animation, character displacement, pause appearance or successful completion.

Pak validation checks the standard one-bank 32768-byte layout, matching ID copies/checksums, inode checksum and
backup, note chains, page ownership and free-page count. Two saves occupy two data pages, leaving 121 free.
The test starts separate game processes and uses normal runtime shutdown, allowing save threads to join.
The validator also rejects six deliberately corrupted local test copies: inconsistent IDs, inode checksum damage,
truncation, cyclic chains, shared pages and orphan allocated pages.

The Windows x64 build is tested under Wine 10 with software Vulkan, an isolated 1280x720 display, original internal
resolution/framerate, widescreen Expand and no MSAA. Dummy audio is used. This pass targets save correctness and
game-state stability; it does not establish native GPU performance or audio quality. The existing music release
remains the player build; the new `--qa-plan` diagnostics are opt-in test tooling. Source hygiene, ten ROM-import
tests and Linux syntax checks pass. The recipes and independent pak validator are in `tools/qa/README.md`.
All six final cases use diagnostic EXE SHA-256
`7b6765cbc95769a3dac242655749d9eb2ce65da24df9c5000c122c47d937c2f0`.

## Remaining playthrough checks

1. On Windows, use a spare save slot and load it through the launcher with the normal keyboard/controller bindings.
2. Enter and finish Duckie Mountain's first stage through normal gameplay, checking HUD/cutscene framing and controls.
3. Confirm the result/progress is saved. Return to the launcher, start again, and verify that progress is retained.
4. Close the application entirely, reopen it, and verify the same progress again.
5. Check controller-only launcher/settings navigation, Return/Cancel prompts, music handoff, audio and frame pacing.

No ROM, test save, memory dump or generated game data is added to source control. Runtime logs and pak snapshots
remain local build artifacts. The validation does not justify marking the full first-level milestone complete yet.

## Embedded keyboard focus follow-up

Visual testing of the persistent launcher finds that stock SDL can deliver key events to the game viewport
without recognizing keyboard focus. The opt-in trace distinguishes physical SDL state from the N64 callback.
The Windows SDL focus patch and worker activation bridge restore SDL keyboard focus; Return/Space reach the
N64 callback as Start/A, and keyboard navigation loads AAA through the original menus. Keyboard movement is
visible in the world-map hub. The normal lab teleporter and world-select route reaches Forest Edge;
walking and jumping past its first fallen tree are observed. The retained launcher returns with the same HWND after a clean game-worker exit,
and launcher theme playback resumes. A subsequent Quit closes the application cleanly. The test pak remains
structurally valid with AAA and BBB unchanged.

The runtime DLL is built from the pinned SDL 2.30.3 archive, with the embedded-focus patch applied by CMake.
The final DLL passes the launcher audio proof: loop, mute, UI effects, pause/resume, game-audio queue preservation,
missing-theme fallback and shutdown. Disk output contains finite samples with nonzero audio and a peak below 1.

These checks use Wine and software Vulkan with dummy/disk audio. They verify remote keyboard acceptance, not a
physical controller or native Windows GPU/audio performance. One earlier unfocused diagnostic run exits on an
unexpected audio RSP jump; the cause is not established. A successful focus patch does not by itself resolve that
separate failure. Full first-stage completion and persistence of earned stage progress remain unverified.

The six automated cases also pass with EXE SHA-256
`8f366693bcd2b102b2e8c0dcc2af11cc1ff390fb80ce741907388f728e8df847` and SDL DLL SHA-256
`0e368b32ca1b85149e248dd18eec58cc1513ce6e0d81abc82b9f259c4c802f52`.
The final targeted stage run advances from clock 139 to 471 and remains in playing mode; it still does not complete
the stage. Both retained-launcher cycles end with exit 0 and preserve the complete two-note pak hash
`6ae9308a28b62406471253db76f5837e7c6e36590aaff2f7d5a27c825ee0be21`.
The initial visual playthrough is interrupted when the test environment stops, before stage completion or a save
of earned progress. After desktop access recovers, a fresh normal-menu run reaches Forest Edge again, clears
the opening log hurdles and raised ledges, collects four Yellow Stars and reaches the first checkpoint area.
The remote-control run does not reliably clear the following gap after repeated jump-timing attempts. No stage
completion result or save of earned progress is observed; this does not establish a game-side jump defect.
The run remains paused in the original in-game menu, with its test-only unsaved progress retained in memory.
Existing player saves remain untouched. The packaged Windows player build includes the tested focus fix;
its EXE and SDL DLL hashes are the final pair listed above.
