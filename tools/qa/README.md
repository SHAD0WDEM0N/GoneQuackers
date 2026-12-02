# Isolated Windows save and stage checks

Build the game with the opt-in `--qa-plan` runner, extract a complete Windows bundle into a fresh test folder, replace
its EXE with that build, and add `portable.txt` plus the supported imported ROM named `ddgq.n64.us.1.0.z64`.
Use a folder without player progress: plans operate the game's menus and create saves. The suite refuses to run
its new-game case if a Controller Pak already exists. It does not read or copy saves from another folder.

Run `python tools/qa/run_save_checks.py <test-game-folder>`. On Linux, add `--launcher <wine-wrapper>` and configure
the test display, software Vulkan ICD and SDL dummy audio through the environment. `--case` selects one case
after earlier cases have produced its required baseline. Each case starts a new process and exits through the
runtime's normal shutdown/save join path. Logs, pak snapshots and structural/hash reports remain beside the test
folder, outside source control. No screenshots or physical input are supplied by this suite.

The cases create AAA, restart and read it, create BBB while preserving AAA's note payload, restart and read both,
and load the existing profile through Load Game before targeted coverage of `trail`. The trail case explicitly
changes the engine's level request after the normal profile load. It sends stick/jump/pause/resume input and
checks that the game remains responsive enough to reach the end of the plan and shut down. It does not prove
that a stage was played to completion, earned progress was saved, or keyboard/controller hardware responds.
The final case runs the Windows persistent-launcher two-session smoke mode with those saves present, checks the
retained host's assertions, and verifies that the pak remains byte-for-byte unchanged after both returns.

`check_pak.py <file.mpk>` independently validates the standard one-bank Controller Pak structure: ID copies and
checksums, inode checksum/backup, note chains, page ownership and free pages. Its options assert note count,
unchanged whole-pak hashes on read-only restart, and preservation of prior note payloads when another slot is saved.

## Plans

All commands have a label. Addresses, masks, values and button bitfields use hexadecimal; durations/stick axes
use decimal. Input is injected into the project's N64 port-1 callback, not the desktop. Conditions are checked at
controller reads so menu transitions can release buttons even while the 3D frame hook is inactive. Level requests
are applied only at the existing engine frame hook. Wait/find buttons pulse for about 100 ms every 1.5 seconds.

- `wait label address mask value timeout buttons`: wait for `(word & mask) == value`.
- `range label address lower upper timeout buttons`: wait for `lower <= word < upper`.
- `find label word1 word2 timeout buttons`: find eight consecutive big-endian bytes at any byte alignment.
- `hold label seconds buttons x y`: hold the controller state, with stick axes in the usual [-1,1] range.
- `mark label`: log the current level/mode/clock state.
- `level name`: explicitly request a level through the engine's next-level fields; logged as forced coverage.
- `end label`: request clean shutdown and return success, unless an earlier failure occurred.

Plans require an explicit end. Malformed plans, failed conditions and wall-time deadlines return nonzero. The
boot range waits for at least 64 valid retraces before sending Start, avoiding the game's held-Start Pak manager.
The state addresses and save format are documented in `docs/architecture.md` and the runtime's pak implementation.
