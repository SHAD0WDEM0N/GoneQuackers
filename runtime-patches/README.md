# runtime-patches

This game's own changes to the submodules, applied on top of N64Recomp-browser's patches, in order of name, by
`apply.cmake` here when `CMakeLists.txt` configures and when `tools/build_n64recomp.sh` runs. A new change is a new
file per submodule, `<submodule>-<n>-<what>.patch`, numbered after that submodule's highest, with a line here.

- `N64ModernRuntime-1-sp-done-after-display-list.patch`: ultramodern tells the game a graphics task's RSP work is
  done once RT64 has read its display list, not as the task starts. The game changes what a list reads as soon as
  the RSP is done, so with the early message a slow renderer (lavapipe, a page on a busy host) read a list being
  rewritten: RT64 crashed reading it, or found no GBI for the task.
- `N64ModernRuntime-2-normalize-padded-rom.patch`: games may opt into trimming an all-FF tail from an oversized ROM
  before the canonical hash check. This lets the same USA game dumped as 32 MiB import as its canonical 20 MiB image;
  changed ROMs and non-FF tails remain rejected. Short files are rejected before reading their headers, and a failed
  stored-ROM write reports an import error.
- `N64ModernRuntime-3-idle-launcher-rendering.patch`: suspends dummy launcher VI workloads and presents while
  an external game session owns the viewport, retaining the host's renderer/window for immediate return.
- `N64ModernRuntime-4-pak-save-policy.patch`: optional application callbacks validate existing paks before loading
  and own durable writes/backups. Failed writes reach the game as errors and restore the previous in-memory pak
  for allocation, deletion and payload writes. Applications without callbacks keep the original file policy.
- `RecompFrontend-1-rom-import-guidance.patch`: import errors distinguish an archive that needs extraction from an
  unsupported or modified ROM revision. A padded copy of the supported USA image is normalized by the runtime.
- `RecompFrontend-2-return-to-launcher.patch`: adds an optional application return callback and changes only the
  in-game settings Leave action to a Return to Launcher prompt. OS close/Alt-F4 still use the desktop quit prompt.
  Applications without the callback retain the existing quit behavior.
- `RecompFrontend-3-external-game-session.patch`: optional game-launch delegation for normal and mod game modes,
  plus an input gate while an embedded session owns the window. Projects without the delegate keep existing behavior.
- `RecompFrontend-4-aspect-hud-quality.patch`: exposes Original (4:3), Expand and fixed 16:9; derives HUD anchors
  from that choice, ignores obsolete saved HUD placement, and extends downsampling quality to 8x.
- `RecompFrontend-5-lightweight-launcher.patch`: an opt-in UI-only renderer profile uses a small, non-MSAA dummy
  VI without N64 raster workloads. The first menu no longer waits on game ubershaders; game workers keep full quality.
- `RecompFrontend-6-menu-input-return.patch`: preserves Return through an Apply/Discard prompt, labels the session
  exit, hides finished prompts before callbacks, releases controller menu keys and negative stick directions, and
  switches focus/cursor before handling the latest mouse, keyboard or controller interaction. Only directions repeat.
- `RecompFrontend-7-controller-menu-polish.patch`: steady focus outlines, live profile hints, semantic names that
  preserve resource IDs, explicit directional routes, one-step settings Back, pending shoulder-tab continuation,
  directional radio selection, usable continuous-slider steps and safe focus restoration after device switching.
  An optional completed-frame observer supports the opt-in full-menu regression.
- `rt64-1-cpu-writes-into-a-shown-framebuffer.patch`: what the CPU writes into the framebuffer the VI shows reaches
  the screen. A present carrying those writes shows that framebuffer, not the frames RT64 interpolated from the list that
  drew it, which don't hold them: with MSAA (2x by default) every frame shown at the display's rate came from those. A
  present dropped for a newer one still writes its changes into the framebuffer: each is RAM's difference from the one
  before, so a dropped one was lost for good. And a framebuffer at the VI's address that isn't as wide as the VI's or of
  its pixel size is shown from RAM, as when RT64 has none there: the VI gives it none of the CPU's changes, and it held
  a picture from before. The scene transition, which draws its spiral into the last frame from the CPU, could show that
  frame still and cut to black, or stop partway (Rayman 2, the same code, did).
- `rt64-2-desktop-cross-host-tools.patch`: Linux-to-Windows builds run the native shader compiler and can import a
  native `file_to_c` helper. Windows SDK header and import-library names use their correct casing so a case-sensitive
  build host can resolve them. Native Windows builds retain the same renderer and runtime behavior.
- `rt64-3-preserve-sdl-events.patch`: shares a queue-preserving SDL filter installer with the Windows session host.
  SDL's filter replacement otherwise discards startup controller connections before the frontend can open the pads.
