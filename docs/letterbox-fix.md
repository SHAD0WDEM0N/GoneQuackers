# Full-height presentation

Extract the complete Windows package and run `GoinQuackersRecompiled.exe` as usual. In Graphics settings, use
**Letterbox Bars: Hide**. This is the default for new settings and existing settings without the option.
**Aspect Ratio: Original (4:3)** fits the full-height 4:3 image, with side borders on a wide screen. **Expand** matches
the window and **16:9** fits a fixed widescreen image. HUD placement follows the aspect automatically. The bars'
**Original** setting restores the game's overlays at every aspect. Vulkan remains the preferred Auto backend.

Hide affects both gameplay and cinematics. It reveals the rendered image under the bars without
zooming, stretching, changing the camera projection, clearing script flags or skipping story events. It does not
remove letterboxing introduced by a fixed-aspect presentation setting or a video with bars baked into its image.

## Cause and implementation

The user confirmed that the top and bottom bars persist after the intro, during controllable gameplay and after
leaving the lab. The screenshot's roughly 10% top and 20% bottom masks match the original game's scripted bar
overlay. This establishes an overlay mechanism; it does not establish why the original scripts retain that framing.

`func_8008EC5C` draws two black FILLRECT commands using the script's top and bottom percentages. The patch at
`0x8008EE6C` runs after those two commands have been completed and changes only those commands to F3DEX no-ops when
Hide is selected. It retains the display-list length and surrounding render-state commands,
the game's state flags, and the original menu countdown. An unexpected command pair is left intact. The persistent
bar presentation is handled without guessing whether a particular script state means the player can move.

## Validation

The regression proof recompiles the actual ROM routine using its hook directly from `us.toml` and executes it on
synthetic RAM. Nine routine cases and one malformed-command check pass natively. The checks cover the reported
asymmetric lab masks, symmetric cinematic masks, 240p and 480p inputs, Original bars, 4:3, absent overlays and menu
countdowns. Each routine case compares all emulated RAM with original output after accounting for just the two
removed commands. Test-generated game code stays under ignored `build/` directories.

The earlier wide-only implementation also passed its Windows x64 routine proof, and the player confirmed its
widescreen result. The current full-height 4:3 lab is visually observed under Wine/software Vulkan: the picture
reaches the top and bottom of the client area with side borders, rather than borders on all four sides.
See `display-startup-cleanup.md` for the current build's settings, startup and package validation limits.

Reproduction commands are in `tools/proof-letterbox/README.md`. No ROM is included in the package or repository.
