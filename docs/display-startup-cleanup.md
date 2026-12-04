# Display and launcher cleanup — 3 December 2026

Version 0.1.18 separates the retained Windows launcher's rendering from game quality settings, fixes full-height
Original 4:3 with Hide bars, removes the independent HUD setting, exposes fixed 16:9 and adds 8x downsampling quality.
Player packages omit diagnostic scripts, debug symbols, maps and test reports. Saves and imported ROMs are not packaged.

## Startup

The first launcher background was an N64 RDP fill. RT64's fullSync waits for its game ubershaders even for that fill,
so a window could appear long before the first menu update. The Windows UI-only profile presents its zeroed dummy
VI from RAM instead, with the native UI still drawn at window resolution. It clamps only the host's dummy buffer,
MSAA and precision. Saved game settings and worker rendering keep their chosen quality.

Two alternating comparisons under Wine 10/software Vulkan recorded the first launcher UI update at:

| Path | Run 1 | Run 2 |
| --- | ---: | ---: |
| Previous N64 dummy fill | 13,282.2 ms | 11,056.0 ms |
| UI-only presentation | 657.4 ms | 689.1 ms |

These are application milestones, excluding the Windows loader, antivirus and file extraction. They are not native
Windows or Windows Sandbox benchmarks. The smoke run exits three seconds after the first UI update; shutdown can
still wait for background shader creation, so total process lifetime is not time-to-menu. The final release uses
the same presentation path. Reproduction: `tools/qa/benchmark_startup.py`; `GQ_LAUNCHER_FULL_QUALITY=1` selects the
old path only for comparison.

## Display and settings

- Original (4:3) fits a 4:3 image to the available height on wide displays. Side borders preserve its proportions.
- Expand follows the window; fixed 16:9 uses widescreen framing. Their HUD anchors follow automatically.
- Letterbox Bars Hide removes the game's own top/bottom overlays at every aspect. Original bars restores them.
- Downsampling Quality supports Off, 2x, 4x and 8x with Original 240p/Original 2x 480p output. 8x renders at 1920p
  or 3840p internally respectively, then downsamples; it does not shrink the presented image. Auto matches the display
  and does not use this setting. Rendering cost and GPU memory increase with quality.

The actual frontend configuration/save callbacks pass six aspect/quality cases, including a configuration containing
the obsolete HUD key. HUD is absent from the schema and serialized output; all three aspects derive the expected
runtime HUD mode, and 8x reaches runtime configuration at both original resolutions. This check does not benchmark
game rendering at 8x. Nine actual translated letterbox-routine cases plus a malformed-command check pass natively,
comparing the entire synthetic RAM with original output except the two intended overlay commands.

The original menus load an isolated AAA profile into Gyro's lab. A desktop observation confirms full-height 4:3 with
only side borders. The Graphics panel visibly contains Original (4:3), Expand, 16:9 and 8x quality, with no HUD row.
After desktop access resumes, applying fixed 16:9 visibly fits a widescreen image with top/bottom borders in the
taller test window. Applying Expand then fills the whole client area. The saved graphics JSON records Expand and
contains no obsolete HUD key. These are Wine/software-Vulkan observations, not native Windows GPU screenshots.

## Package layout

The normal package contains one EXE, its required SDL/DXC/MSVC DLLs, launcher assets and configuration, README,
`licenses/` and `support/BUILD.json`. The four bundled MSVC DLLs are the inspected import closure, rather than all ten
redistributable files. PDB/MAP symbols, diagnostic CMD/PowerShell scripts and the playtest report are opt-in via
`--include-diagnostics` and remain separate from the player download. Launcher/source README files are excluded
from the asset payload; font and dependency licenses remain included.

Logs use `%LOCALAPPDATA%\GoinQuackersRecompiled\logs`, or `logs/` in portable mode. A previous log per role is retained.
Extract the clean release into a fresh folder; overwriting an old diagnostic folder leaves its old files behind.
Existing default saves/settings remain in application data. Preserve an old portable folder until its saves,
settings and imported ROM have been backed up or moved deliberately. No automatic deletion/migration runs.

## Validation limits

The Windows x64 application builds and links. Source hygiene, ten ROM-import tests and the letterbox proof pass.
The six-case save/session suite initially encountered an X11 BadWindow failure while visual and private-display
Wine instances shared a prefix. Its retry uses a fresh regression-only extraction and a dedicated Wine prefix;
the original failure logs remain as harness evidence. All six cases pass on retry: profile creation/reload,
second-slot preservation/readback, normal profile load plus explicitly forced first-stage coverage, and two
retained-launcher cycles. Both workers exit 0; the same host PID/window and preferences survive the returns.
The complete two-note pak remains valid and byte-for-byte unchanged on read-only cases, SHA-256
`6ae9308a28b62406471253db76f5837e7c6e36590aaff2f7d5a27c825ee0be21`.
The forced `trail` case advances from game clock 87 to 372 and remains in playing mode; it is not stage completion.
The final host's first UI update is also logged at 734.7 ms during the retained-session test.

Tested release EXE SHA-256: `4ad9880d8746bdbee64d763c089326447ca3c65efd149eb2f37a2f9c3b97f4ff`.
SDL DLL SHA-256: `0e368b32ca1b85149e248dd18eec58cc1513ce6e0d81abc82b9f259c4c802f52`.

Native Windows GPU/audio/controller performance and maximum-quality rendering remain player checks. Full-stage
completion and persistence of earned stage progress remain outside this display change's verified coverage.
