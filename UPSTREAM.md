# Source attribution

This repository adapts **Donald Duck: Goin' Quackers Recompiled** by n64hub:

- Source: https://github.com/n64hub/donald-duck-goin-quackers-recomp
- Imported revision: `cd7b15e44f5b58fed48a1687c15f774a60db7160`
- License: GPL-3.0, retained as `LICENSE`.
- The original project documents that most implementation was produced with AI assistance and human playtesting.

The game's analysis, symbol tables, hooks, MIPS patches, launcher integration, runtime patches and release history
come from that project. It credits Rayman 2: Recompiled, N64Recomp, N64ModernRuntime, RT64 and RecompFrontend.
Their licenses and notices remain in their pinned source checkouts.

GoneQuackers adds ROM import/normalization, deterministic dependency and launcher-font bootstrap, Windows build
automation, GitLab CI and isolated translated-code validation. The four launcher fonts are fetched unchanged from
the imported revision with SHA-256 verification; they are not ROM-derived assets.

The original README is preserved in `docs/UPSTREAM-README.md`. This project does not claim to have independently
implemented the existing port. No ROM, extracted game asset or generated game code is included in the source import.

Windows SDL runtime: SDL 2.30.3, https://github.com/libsdl-org/SDL/tree/release-2.30.3,
zlib license (`assets/licenses/SDL2.txt`). This project alters the Windows focus check for the
embedded game viewport via `cmake/sdl2-embedded-focus.cmake`; this is not an unmodified SDL release.
The source archive hash and patch path are recorded in `dependencies.lock.json`.
