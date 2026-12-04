# GoneQuackers

A Windows static recompilation of **Donald Duck: Goin' Quackers for Nintendo 64 (USA)**, with a native comic-style
launcher, Vulkan rendering, widescreen options and controller-friendly menus.

**Early test build: 0.1.21.** Gameplay is working; a complete playthrough and broad hardware testing are still needed.
This is an unofficial fan project, not affiliated with or endorsed by Disney, Ubisoft or Nintendo.

## Play and test

**[Windows installation and player guide](docs/player-guide.md)**

1. Obtain the complete **GoneQuackers-windows-x64-v0.1.21.zip** test package from the project maintainer.
   There is currently no Windows binary attached to [GitLab Releases](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/releases).
   GitLab's **Download source code** archives do not contain a playable EXE.
2. Extract the entire ZIP into a new folder and run **GoinQuackersRecompiled.exe**. Keep the supplied DLLs and
   **assets/** folder together. No compiler, SDK or separate emulator is required.
3. Press **Enter / Start**, choose **Select Game ROM**, select your extracted supported USA N64 ROM, then **Start Game**.

**You must provide your own legally obtained ROM.** No N64 ROM is included or downloaded by this project.
Only the supported USA N64 revision is accepted; other platforms, regions and modified revisions will not work.
See the guide for exact compatibility and archive extraction. Do not post ROMs or ROM download links.

The project is currently private: testers need GitLab project access to read these pages and submit reports.

## What to expect

- One Windows x64 EXE; Vulkan is the primary graphics backend.
- Fullscreen animated launcher, looping theme, duck sound effect and adjustable launcher audio/motion.
- Original 4:3, fixed 16:9 and Expand aspect options, automatic HUD placement and optional removal of cinematic bars.
- Resolution controls and downsampling quality up to 8x; higher quality costs GPU performance.
- Mouse, keyboard and controller work together. Stock menu controls: **A** Select, **B** Back, **LB/RB** tabs,
  **Start** Apply. In-game recomp settings: **Escape** or the controller's **View / Back** button.
- Return from a Windows game session to the same launcher window.

Windows is the packaged player target. Linux source builds exist, but a ready-to-play Linux package is not supplied
here. Android support is planned; there is no Android APK.

## Help test the game

[Open an issue](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/issues/new) and select the **Playtest report** template.
Include the build version, Windows/GPU/driver details, controller connection, settings and steps to reproduce.
The [player guide](docs/player-guide.md#report-a-problem-or-test-result) explains where to find logs and what to test.
Please report successful sessions as well as bugs, especially level completion and save/load results.

## Source, development and credits

The game implementation is on
[bootstrap/windows-recomp](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/tree/bootstrap/windows-recomp), tracked in
[draft merge request !1](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/merge_requests/1). The default branch provides
the player introduction and guide while the game changes remain under review.

- [Build on Windows](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/docs/windows-build.md)
- [Cross-build the Windows EXE on Linux](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/docs/windows-cross-build.md)
- [Controller menu validation and limits](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/docs/controller-menu-polish.md)
- [Save/load validation and remaining checks](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/docs/save-load-validation.md)

This adapts [n64hub's existing game port](https://github.com/n64hub/donald-duck-goin-quackers-recomp), pinned at
**cd7b15e44f5b58fed48a1687c15f774a60db7160**, retaining its function maps, hooks and runtime integration.
It builds on N64Recomp, N64ModernRuntime, RecompFrontend and RT64. See
[upstream attribution](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/UPSTREAM.md) and
the [original README](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/docs/UPSTREAM-README.md).

Recompilation source is GPL-3.0; see
[LICENSE](https://gitlab.com/SHAD0WDEM0N/gonequackers/-/blob/bootstrap/windows-recomp/LICENSE).
Bundled dependencies retain their own notices in the download's **licenses/** folder. The original game and its
characters belong to their respective rights holders; the source license does not grant rights to distribute its ROM.
