# GoneQuackers

Windows build workspace for the N64 **Donald Duck: Goin' Quackers (USA)** static recompilation.

This adapts [n64hub's existing game port](https://github.com/n64hub/donald-duck-goin-quackers-recomp), pinned at
`cd7b15e44f5b58fed48a1687c15f774a60db7160`. Its function maps, hooks, runtime patches, RT64 renderer and
RecompFrontend integration are retained under GPL-3.0. See [UPSTREAM.md](UPSTREAM.md) and
[the original README](docs/UPSTREAM-README.md).

## Run the Windows build

The complete game executable is **`GoinQuackersRecompiled.exe`**, distributed in
`out/GoneQuackers-windows-x64.zip`. Extract the entire ZIP, then run the executable. Its SDL2, shader compiler,
Microsoft runtime DLLs and launcher assets must stay beside it. The prepared package includes those files; players
do not need the development SDK or compiler.

**Vulkan is the primary renderer.** On Windows and Linux, Auto graphics selection now prefers Vulkan, including
existing saved Auto settings. Launch the EXE normally; a command script is unnecessary. Explicit saved API choices
are respected. DirectX 12 remains in the underlying renderer for development comparisons, with no separate player
executable or download.

For a full-height widescreen view, use **Graphics > Aspect Ratio > Expand** and **Letterbox Bars > Hide in widescreen**
(the default). This removes the game's top/bottom black overlays during gameplay and cinematics without zooming or
stretching the image. Choose **Original** to retain the bars. The 4:3 view keeps its original framing.

The launcher opens in **fullscreen** with an animated comic-style title screen. Press Enter/Start to open the menu.
Use **General > Start in Fullscreen** to change startup behavior, and the launcher’s Animation/SFX switches for a
quieter or still presentation. On Windows, **Leave** returns to the already-loaded launcher in the same window;
**Quit to Desktop** and closing the app exit the program. The launcher hosts an isolated game session in its content
area and retains its own process, window and renderer. See [persistent launcher behavior](docs/persistent-launcher.md).
The design follows the supplied GoneQuackers HTML reference, implemented in the
native frontend; see [launcher changes and validation](docs/comic-launcher.md).

The supplied GoneQuackers theme loops in the desktop launcher and pauses during gameplay. Use **Sound > Launcher
Music Volume** to adjust it or set it to 0 to mute; **Main Volume** also applies. The **SFX** switch controls UI
effects independently. Returning to the launcher resumes the theme with a short fade in.

Choose **Select Game ROM**, select the extracted USA ROM (`.z64`, `.n64` or `.v64`), then **Start Game**. The launcher accepts
the canonical 20 MiB image and a matching dump with trailing `FF` padding, including the supplied 32 MiB dump. It
stores a normalized copy and leaves the selected source unchanged. Extract `.7z` or `.zip` archives first; the ROM
is supplied separately.

This is an initial test build. Compilation and packaging passed; see [the verification report](docs/build-status.md)
for startup and gameplay limits.
The user confirmed that the full-height widescreen fix removes the unwanted bars.
The user reached smooth, controllable gameplay on native Windows using Vulkan on an AMD Radeon 780M. The supplied
report confirms Vulkan initialization and a clean exit after about 67 seconds. DirectX 12 had failed after the title
spiral on that setup. For further failures, use [the session-log instructions](docs/crash-diagnostics.md).

## Build from source on Windows

Install Python 3.12+, Git for Windows, GNU make, and Visual Studio Build Tools with the C++ workload and Windows SDK.
In PowerShell, from a short checkout path such as `C:\src\gonequackers`:

```powershell
.\tools\GoneQuackersWindows.ps1 -RomPath 'D:\Games\Donald Duck.7z'
```

The script fetches pinned dependencies and launcher fonts, installs isolated build utilities, verifies/imports your
ROM, builds the patched CPU and RSP recompilers, generates game code, builds MIPS patches, and compiles and packages
the complete Windows application. LLVM 22+ is used or downloaded with checksum verification.
See [Windows prerequisites and GitLab runner setup](docs/windows-build.md).

Output: `out/GoneQuackers-windows-x64.zip`, containing no ROM. A private Windows runner can execute the manual
`windows-full-build` GitLab job using a runner-local `ROM_PATH`; a Windows runner is not supplied by this repository.
The complete Windows application can also be built on Linux with the MSVC ABI; see
[the Windows cross-build instructions](docs/windows-cross-build.md).

## Supported ROM

The normalized 20 MiB USA image must have SHA-1 `e31a7567d408c890065029ba537f830765b17d94`.
The importer accepts `.z64`, `.v64`, `.n64`, or a single-ROM `.7z`. A 32 MiB dump is accepted only when its final
12 MiB are entirely `FF` and the remaining image has that exact hash. The Windows launcher also handles FF padding
and byte order automatically while retaining the exact revision check. Input files are preserved. ROMs, generated code,
extracted data and build directories stay out of Git.

```sh
python -m pip install -r tools/requirements-import.txt
python tools/import_rom.py /path/to/your/game.7z
python tools/bootstrap_deps.py --jobs 3
python tools/bootstrap_assets.py
```

The GitLab source import uses `dependencies.lock.json` and the bootstrap tools to fetch dependencies, including when
the parent repository has no Git submodule entries. Original shell build tools remain available after bootstrap.

## First-test results

The supplied ROM was verified, normalized and successfully translated: 3,104 input CPU functions plus audio microcode.
The complete Windows game compiled and linked as a 64-bit PE application, including its renderer, frontend, runtime,
MIPS patches and application icon. Its package includes the required DLLs and launcher assets.
The CPU smoke test passed 59 checks on actual translated ROM functions, both natively and executing the Windows
PE under Wine64. The complete Linux application also built and booted the supplied ROM to the original title screen.
Subsequent scripted Windows tests under Wine/Vulkan passed the title and reached the 3D menus. The native Windows
user then confirmed smooth gameplay and working controls with Vulkan. A diagnostic Windows build subsequently
passed automated profile creation/reload, multiple-slot preservation, a targeted first-stage run, and repeated
launcher returns with an unchanged pak. A complete playthrough, persistence of earned stage progress and physical
keyboard/controller checks remain open. See [save/load validation and remaining playthrough checks](docs/save-load-validation.md).

See [build evidence and remaining validation](docs/build-status.md) and [the platform and graphics plan](docs/platform-plan.md).

Source validation runs without a ROM:

```sh
python tools/ci/check_repo.py
python -m unittest discover -s tests -v
```

GPL-3.0; see [LICENSE](LICENSE).
