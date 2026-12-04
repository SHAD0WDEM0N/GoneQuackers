# CLAUDE.md

A static recompilation of the N64 *Donald Duck: Goin' Quackers* (USA) with N64Recomp, N64ModernRuntime, RecompFrontend
and RT64. There is no decompilation of this game: its functions are found in the ROM's code. It runs on the engine of
Rayman 2's N64 version, so its hooks are Rayman 2: Recompiled's, found again at this game's addresses. Almost all of it
is written by AI agents, so this file is what the next one needs: the rules, where things are, and the facts about the
game the code can't say on its own.

## What lives where

This repo is the game: its recompilation, the hooks and patches over it, the desktop build and its web page.

- `syms/`: the symbols N64Recomp reads, written from the ROM by `tools/gen_syms.py` (its header says how), never
  edited by hand: the game's three code sections with their ROM offsets and VRAM, libultra's functions named by
  n64sym's signatures and the rest `func_<address>`. A name worked out since goes into `syms/names.toml`, and keeps it.
- `us.toml`: N64Recomp's configuration, with the game's hooks; `tools/recompile.sh` writes `RecompiledFuncs/` with it,
  and the audio microcode with `aspMain.us.toml`.
- `patches/` and `patches.toml`: MIPS C recompiled into PatchesLib, where a patch to the game's code goes
  (`patches/Makefile`'s header says how they build). With no decomp there are no headers of the game's: a patch
  declares what it touches by address. `ui_funcs.h`, `patch_helpers.h` and `recompui_event_structs.h` are
  RecompFrontend's.
- `src/`: RecompFrontend's main (`src/main/main.cpp`, with the GameEntry), the code sections it gives the runtime
  (`src/main/register_overlays.cpp`), the natives the patches call (`src/game/recomp_api.cpp`), the Controller Pak manager's font
  (`src/game/pak_manager.cpp`), the libultra functions the runtime lacks (`src/game/libultra.cpp`), the newscast's
  skip (`src/game/newscast.cpp`), the settings, and on Windows a stack trace on a crash (`src/main/crash_trace.cpp`).
- `lib/`: upstream `rt64`, `N64ModernRuntime` and `RecompFrontend` at the commits N64Recomp-browser's web forks are
  built on, and `N64Recomp-browser` at a release tag. The web support every recomp's page shares is developed and
  documented there; `tools/build_n64recomp.sh` and `CMakeLists.txt` apply its `patches/` to the other three, and
  `CMakeLists.txt` then this game's own changes to them (`runtime-patches/`, its README lists them).
- `docs/web.md`: the web page: `tools/build_web.sh`, its prebuilt shader list (`src/rt64_shaders.txt`,
  `tools/shader_plan.json`) and its play plans (`tools/play_plan*.json`).
- `docs/architecture.md`: how the game and its recompilation fit together, the facts the code can't say on its
  own (How it fits together, below).
- Comments beside the code, for how and why: each file's header. Read the header of the file you change and update
  it in the same commit.

## Rules

- Every release upload or publication requires the project owner's explicit go-ahead for that specific release.
  Preparing builds, notes and previews is allowed; never auto-upload future releases from builds, tags, CI or schedules.
  `tools/publish_github_release.py` previews by default; `--prepare-draft` and `--publish` both need specific approval.
- No ROMs, ROM-derived assets or extracted game data in git, CI or PRs (`tools/ci/check_repo.py` checks). Nothing made
  from the ROM is committed but `syms/`'s names, addresses and sizes. The comic duck icon (`icons/duck-master.png`, the thumbnail and native icons built by `tools/icon.py`)
  adapts the project owner's supplied launcher artwork. It contains no extracted ROM data; source and generated sizes
  are documented in `icons/README.md`.
- GitHub is the primary project home. Windows releases use `tools/package_windows.py` and the manually invoked
  `tools/publish_github_release.py`, with notes in `releases/`; see `docs/publishing-releases.md`. The GitLab publisher
  remains a legacy helper and is never invoked automatically.
- The scope is the game as it plays, plus what a web page needs (RT64 interpolation to the display's rate, resolution
  Auto), plus modern enhancements: each an option with an Original value that plays as the console does, none
  changing how the game plays. USA only.
- Write for a stranger, in the present tense: nothing about a contributor's machine, servers, paths or accounts, and
  nothing about where anyone keeps ROMs.
- GPL-3.0, as the recompilations it follows.

## How it fits together

`docs/architecture.md` has the facts about the game the code can't say on its own: the code, spins, the idle watchdog,
the clock, the RSP's done message, one frame a VI, the sound queue, an animation's last frame, microcodes, saves, the
Expansion Pak, input, the newscast's skip, widescreen and testing. Read its part before changing the recompilation, a
patch or a hook, and add a new finding there, not here.
