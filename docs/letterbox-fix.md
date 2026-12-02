# Full-height widescreen view

Extract the complete Windows package and run `GoinQuackersRecompiled.exe` as usual. In Graphics settings, use
**Aspect Ratio: Expand** and **Letterbox Bars: Hide in widescreen**. The latter is the default for both new settings
and existing settings that have no letterbox option. **Original** restores the game's bars. Original 4:3 rendering
retains the original framing regardless of this option. Vulkan remains the preferred Auto backend.

Hide in widescreen affects both gameplay and cinematics. It reveals the rendered image under the bars without
zooming, stretching, changing the camera projection, clearing script flags or skipping story events. It does not
remove letterboxing introduced by a fixed-aspect presentation setting or a video with bars baked into its image.

## Cause and implementation

The user confirmed that the top and bottom bars persist after the intro, during controllable gameplay and after
leaving the lab. The screenshot's roughly 10% top and 20% bottom masks match the original game's scripted bar
overlay. This establishes an overlay mechanism; it does not establish why the original scripts retain that framing.

`func_8008EC5C` draws two black FILLRECT commands using the script's top and bottom percentages. The patch at
`0x8008EE6C` runs after those two commands have been completed and changes only those commands to F3DEX no-ops when
the view is wide and Hide is selected. It retains the display-list length and surrounding render-state commands,
the game's state flags, and the original menu countdown. An unexpected command pair is left intact. The persistent
bar presentation is handled without guessing whether a particular script state means the player can move.

## Validation

The regression proof recompiles the actual ROM routine using its hook directly from `us.toml` and executes it on
synthetic RAM. Eight routine cases and one malformed-command check pass natively. The checks cover the reported
asymmetric lab masks, symmetric cinematic masks, 240p and 480p inputs, Original bars, 4:3, absent overlays and menu
countdowns. Each routine case compares all emulated RAM with original output after accounting for just the two
removed commands. Test-generated game code stays under ignored `build/` directories.

The same nine checks also passed running a real Windows x64 proof EXE under Wine, linked with Microsoft's static
CRT. The complete Windows Release game compiled and linked successfully with the new option and hook. A fresh ZIP
extraction at 1280x720 initialized Vulkan, created the new setting as Hide, and stayed alive for a bounded 25-second
startup test; it was stopped by the harness. An existing configuration without the new key also initialized Vulkan
and stayed alive for a bounded 20-second run, with the original settings file byte-for-byte unchanged. These startup
checks are separate from the routine proof. Current Cloud
GPU captures were black with both the previous and new
renderer builds, so this does not claim a visually verified hardware fix. The affected Windows computer still needs
to verify the intro, full-height lab/gameplay, transitions, and the Original setting.

Reproduction commands are in `tools/proof-letterbox/README.md`. No ROM is included in the package or repository.
