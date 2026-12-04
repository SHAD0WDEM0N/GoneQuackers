# Build on Windows

The full game uses the existing GPL-3.0 Donald Duck recompilation, its pinned runtime, RT64 renderer and RecompFrontend. Building on Windows needs Windows x64, Visual Studio's C++ libraries and the Windows SDK. The [Linux MSVC cross-build](windows-cross-build.md) also produces the complete Windows executable. The isolated MinGW proof is a smaller compiler checkpoint.

Install these prerequisites, then open a new PowerShell terminal:

- Python 3.12 or later, with `python.exe` on PATH.
- Git for Windows, with `git.exe` on PATH.
- Visual Studio 2022 or newer Build Tools, including **Desktop development with C++**, an x64 MSVC toolset and a Windows 10/11 SDK. The script's CMake compiler check reports missing MSVC/SDK components.
- GNU make, available as `make.exe` on PATH. For example, `winget install GnuWin32.Make`, then add its `bin` directory to PATH. Verify with `make --version`.
- The x64 Visual C++ Redistributable for running the resulting application.

LLVM 22 or later must supply `clang-cl`, `clang` with the MIPS backend and `ld.lld`. The script uses a suitable LLVM already on PATH, or downloads official LLVM 22.1.8 into `.tools/` and verifies its SHA-256. That download is about 823 MiB, and extraction needs several GiB of free space. An existing installation can be selected with `-LlvmBin C:\LLVM\bin`. LLVM-MinGW is used for the separate cross-compilation proof; it does not replace MSVC and the Windows SDK in this complete build.

Use a short checkout path, such as `C:\src\gonequackers`, because nested dependencies contain long file paths. From the checkout's root:

The custom launcher theme is distributed in the verified Windows player ZIP rather than tracked in Git. Before
packaging a source build, copy `assets/launcher/theme.ogg` from the extracted
[v0.1.21 player package](https://github.com/SHAD0WDEM0N/GoneQuackers/releases/tag/TestRelease1) into the same path in
the checkout. Its required size/hash are pinned in `dependencies.lock.json`; `tools/package_windows.py` verifies
them. This is a launcher asset, not data extracted from the N64 ROM. The font bootstrap downloads the other pinned fonts.

```powershell
.\tools\GoneQuackersWindows.ps1 -RomPath 'D:\Games\Donald Duck - Goin Quackers.7z'
```

The ROM importer accepts the supported USA ROM, normalizes its byte order, and verifies the exact expected hash. A supported padded dump is trimmed only when the supported image hash matches. The launcher also accepts the same padded raw ROM directly; `.7z` or `.zip` archives must first be extracted. Other regions, revisions or modified contents fail validation. The ROM remains local under `roms/`, excluded from git.

The script installs CMake **3.31.10**, Ninja **1.13.2** and the pinned ROM-import packages from `tools/requirements-import.txt` into `.tools/windows-venv`, clones the exact dependencies in `dependencies.lock.json` with `tools/bootstrap_deps.py`, restores the four pinned launcher fonts with `tools/bootstrap_assets.py`, applies the runtime patches, builds N64Recomp/RSPRecomp, translates the complete game and audio microcode, builds the MIPS patches, then links the Windows application with clang-cl. CMake 4 is avoided because some pinned dependencies require older policy compatibility. `-Jobs 4` controls parallel compilation. Git Bash is unnecessary for this wrapper; upstream's shell scripts remain available separately.

The resulting `out/GoneQuackers-windows-x64.zip` holds the executable, SDL2/DXC DLLs, launcher assets, configuration, GPL license and upstream attribution. It contains no ROM. Unzip it, run `GoinQuackersRecompiled.exe`, choose **Load ROM**, select your local ROM, then **Start Game**. Auto graphics API selection prefers Vulkan, so the EXE needs no command script. Explicit saved API choices remain effective. Build completion confirms compilation and linking; test startup, title screen, controls, audio, a level and saving on Windows before judging the port.

The player package excludes PDB/MAP files, test launch scripts and playtest reports. `licenses/` contains legal
notices and `support/BUILD.json` records provenance and payload hashes. `--include-diagnostics` on
`tools/package_windows.py` builds a separate package with symbols, diagnostic scripts and an optional `--report`.
Extract updates into a fresh folder; overwriting an old diagnostic bundle does not remove its leftover files.
Default saves/configuration remain in the application-data folder. Keep an old portable folder intact until its
ROM, settings and saves have been copied or backed up.

Windows builds SDL 2.30.3 from its pinned source archive with the embedded-viewport keyboard-focus patch in
`cmake/sdl2-embedded-focus.cmake`. The game target depends on this build and copies its DLL into the output.
`DQ_SDL2_SOURCE_URL` may point to a local copy of the same archive for offline builds; its SHA-256 is always checked.
Do not replace the packaged DLL with an unpatched SDL binary: held keyboard input in the embedded game depends on this fix.

## GitHub validation and private builds

GitHub Actions runs source hygiene and Python tests without a ROM. It does not build the complete game on a hosted
runner or publish releases. Use the PowerShell wrapper above on a trusted local Windows machine with your own ROM.
A future private build runner must keep its ROM outside the checkout and must not upload it as a variable, artifact,
cache or repository file. The original GitLab CI configuration is retained for historical/private-runner reference.

Releases are prepared and published manually as described in [publishing releases](publishing-releases.md).
Each upload/publication needs the owner's explicit go-ahead; no build or tag automatically publishes a release.
