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

## Completed

- Built standalone upstream N64Recomp, RSPRecomp, RecompModTool and OfflineModRecomp.
- Built the game's runtime-pinned N64Recomp and RSPRecomp with required patches.
- Generated all 3,104 input CPU functions and audio microcode.
- Compiled the complete translated CPU/audio code into a Windows x64 COFF archive.
- Linked a Windows x64 PE32+ executable exercising four selected actual ROM functions.
- Ran the matching native test: **59 translated CPU/ABI checks passed**, covering wrapping/sign extension,
  RDRAM load/store and a COP1 square-root delay slot. Windows PE execution remains untested.
- Verified the ROM importer with ten tests plus actual archive and plain-ROM imports.
- Added a complete Windows build/package script and manual private-runner GitLab job.
- Parsed the Windows script with PowerShell and validated the CI YAML.

## Remaining validation

A full Linux application build is being attempted as an additional check. The complete Windows application still
needs to be compiled/linked with clang-cl, MSVC and the Windows SDK, then tested through logos/title, a controllable
level, audio and save/load. The code archive and CPU smoke executable are build checkpoints, not the playable game.

Upstream reports desktop builds already perform those gameplay flows; that is separate from this checkout's verified
outcomes. No complete-game playthrough is claimed. Do not use code-generation success alone to approve or cancel
other recompilation projects.
