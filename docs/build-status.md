# First build evidence

This setup adapts n64hub's game port at `cd7b15e44f5b58fed48a1687c15f774a60db7160`, with its pinned runtime and
renderer. It is an adaptation and verification effort, not a newly reverse-engineered port.

## ROM compatibility

The supplied 32 MiB USA dump has 12 MiB of trailing `FF` padding. Its first 20 MiB match the supported image exactly:

- SHA-1: `e31a7567d408c890065029ba537f830765b17d94`
- SHA-256: `eccdbe42168f6b5efcaadcedda1cc811181d9b3ffdbd8ce8a8e6558a711a4368`
- Header game ID: `NDQE`, revision 0; entry point: `0x80000400`.
- N64 header checksum: `C16C421B/A21580F7`, verified for CIC 6102.

The original archive is preserved. Normalization does not patch the game.

## Padded-ROM import fix

The original launcher hashed the entire 32 MiB dump against the canonical 20 MiB hash. It therefore rejected the
supplied valid USA dump and misleadingly reported a wrong NTSC-U version. The command-line importer had normalized
it correctly, but the launcher did not.

The updated Windows executable removes only an all-FF tail after byte-order conversion, then requires the exact
canonical hash. The source file stays unchanged; the stored copy is 20 MiB. `.7z` archives must still be extracted.
Other regions, revisions and changed game data remain unsupported.

The actual rebuilt Windows executable passed **10 ROM-import regression cases** under Wine:

- Canonical `.z64`, the exact original 32 MiB dump, and padded `.v64`/`.n64` copies were accepted. Every stored copy
  was exactly 20 MiB with SHA-1 `e31a7567d408c890065029ba537f830765b17d94`.
- A payload change, non-FF tail, changed region, changed revision, short header and unwritable storage were rejected
  cleanly. Source fixtures and the supplied input files were unchanged.

The tests call the same `recomp::select_rom` API as the launcher, through the game's headless development check:
`GoinQuackersRecompiled.exe --check-rom <input> <output-directory>`. `tools/test_rom_import_runtime.py` creates its
ROM fixtures only under ignored `build/` directories. No ROM content is tracked.

## Completed

- Built standalone upstream N64Recomp, RSPRecomp, RecompModTool and OfflineModRecomp.
- Built the game's runtime-pinned N64Recomp and RSPRecomp with required patches.
- Generated all 3,104 input CPU functions and audio microcode.
- Compiled the complete translated CPU/audio code into a Windows x64 COFF archive.
- Linked a Windows x64 PE32+ executable exercising four selected actual ROM functions.
- Ran the matching native test: **59 translated CPU/ABI checks passed**, covering wrapping/sign extension,
  RDRAM load/store and a COP1 square-root delay slot. The actual Windows PE also passed all 59 checks under Wine64;
  Windows CTest passed 1/1. This verifies CPU-test execution, not the Windows game application.
- Verified the ROM importer with ten tests plus actual archive and plain-ROM imports.
- Added a complete Windows build/package script and manual private-runner GitLab job.
- Built the **complete Windows x64 game application**, `GoinQuackersRecompiled.exe`, with clang-cl/lld-link using
  MSVC CRT 14.44 and Windows SDK 10.0.26100. This includes the runtime, frontend, renderer, CPU/RSP code, MIPS patches
  and Windows icon resource. The complete build exited successfully.
- Verified the application as a PE32+ AMD64 executable and packaged it with SDL2, DXC, launcher assets and the official
  Microsoft x64 runtime DLLs. ZIP CRC and every payload SHA-256 passed; no ROM is included.
- Added a Linux-to-Windows MSVC toolchain and reproducible cross-build/package commands in
  `docs/windows-cross-build.md`. Native Linux helper tools perform code generation and shader compilation.
- Parsed the Windows script with PowerShell and validated the CI YAML.
- GitLab source-validation pipeline passed; all 127 imported source files matched their workspace Git blob hashes.
- A fresh source-only download fetched and verified all four launcher fonts successfully.
- Built and linked the complete Linux application, including renderer, frontend, runtime, recompiled game and MIPS
  patches. Dynamic library resolution passed without missing dependencies.
- Booted the supplied ROM to the original **Donald Duck: Goin' Quackers title screen**, rendered at 640x480 using
  software Vulkan under a headless display. A captured frame was inspected. Audio used a dummy driver for this test.

## Early runtime limitation

After the title screen, a later attract/menu transition remained black under the software Vulkan test. Synthetic
Enter/Start input did not produce a visible menu. No crash, assertion or error appeared in the log. Menu/input,
level gameplay, audio output and save/load were therefore **not validated in that early run**. The cause was not established; it needed
reproduction on the Windows build and a hardware Vulkan driver before assigning it to the game port or software
graphics environment. Test processes were stopped after capturing evidence.

## Windows execution check

The actual complete Windows PE executed under Wine64 with software Vulkan and reached the original **Donald Duck:
Goin' Quackers title screen**. A captured frame was inspected. Wine's controller/COM registry needed prefix
initialization before this launch; no game-code workaround was required. The Windows CPU smoke test and a separate
MSVC C++/SDK probe also executed successfully.

Scripted N64 input subsequently passed the startup animation and reached the 3D language, save-slot and New Game
menus. Fresh default settings and Vulkan/Original-resolution settings each stayed alive for a bounded 65-second test.
The actual renderer was software Vulkan and audio used a dummy driver. This confirms execution and scripted menu
progress under Wine, not native Windows hardware, physical keyboard/controller acceptance or real audio.

A user reported a native-Windows crash after the startup animation. It has not reproduced in those tests. The
diagnostic build now records stdout/stderr, hardware/backend metadata and crash details in a session log and ships
matching symbols. Its menus and log capture were checked; its Vulkan session override left saved settings unchanged.
See `docs/crash-diagnostics.md` for subsequent hardware evidence.

The user's native Windows log subsequently identified a separate startup regression in the first diagnostic package:
stdout was closed by a failed second secure open of the same log. This has been corrected with one log open and a
duplicated descriptor. A regression probe linked to Microsoft's static CRT reproduced the old failure and passed the
corrected case for both console and GUI processes. This addresses the diagnostic package not opening; the original
post-animation crash remains a separate investigation.

## Native Windows gameplay result

On December 2, 2026 the user reported passing the menus into smooth, playable gameplay with working controls using
Vulkan. The supplied report confirms Vulkan on AMD Radeon 780M Graphics, a roughly 67-second run, exit status 0 and
no matching Windows application crash event. The report identifies the backend and clean process exit; the gameplay
and physical-input result comes from the user's observation. The DirectX 12 title-transition failure remains
unexplained. Vulkan is now the primary backend; Auto selects it on Windows and Linux, including older Auto configs.

The Vulkan-default build's configuration and package checks are documented in
[`vulkan-default-validation.md`](vulkan-default-validation.md). Those latest Cloud runs establish API selection and
process survival; their black screenshots, also seen with the old EXE as a control, do not establish new gameplay.

## Remaining validation

The direct-launch Vulkan build was subsequently confirmed working by the user, who reported persistent black bars
during gameplay. A targeted, optional widescreen overlay patch is implemented in `src/game/widescreen.cpp` and
`us.toml`; see [`letterbox-fix.md`](letterbox-fix.md). The actual bar-drawing routine passes nine regression cases
both natively and as a Windows proof under Wine. Visual hardware validation of that new overlay change is pending.

The complete Windows application is built and packaged. A short native Windows hardware gameplay and controls test
has passed with Vulkan. Extended gameplay, real audio details, save/load and a complete playthrough still need
validation. The DirectX 12 failure is a separate unresolved path; no second player executable is planned.

Upstream reports desktop builds already perform those gameplay flows; that is separate from this checkout's verified
outcomes. No complete-game playthrough is claimed. Do not use code-generation success alone to approve or cancel
other recompilation projects.
