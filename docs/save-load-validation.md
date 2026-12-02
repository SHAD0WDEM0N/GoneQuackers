# Save/load and first-stage validation — 2 December 2026

The automated diagnostic Windows build passes profile creation, restart/reload, multiple-slot preservation, targeted first-stage
execution and clean shutdown. A full first-level playthrough and persistence of earned stage progress remain open.
The shared test desktop reports `Browser runtime unavailable`, so no visual playthrough or physical input check
is claimed. Existing player saves are not read, copied or modified; all cases use fresh portable test folders.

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
