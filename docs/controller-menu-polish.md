# Controller menu polish — 4 December 2026

Version 0.1.21 makes the launcher and settings navigable with a controller while mouse and keyboard remain active.
A steady gold outline identifies focus separately from hover. Sliders have larger thumbs and bounded directional
steps; directional radio navigation selects the focused choice. Main choices wrap, explicit routes reach the duck
and animation/SFX controls, and settings restores the previous launcher selection when it closes.

The stock controller menu mappings are A Select, B Back, LB/RB Previous/Next Tab and Start Apply. Up from the active
settings tab reaches its labelled exit action; Down returns to the tab. Back closes settings one step. Applying or
discarding pending changes during a shoulder-button tab switch continues to that requested tab. Quit and Return
prompts initially focus Cancel. Legends use the active profile's actual bindings and follow the latest input device.

On configuration load, only non-custom controller profiles with the exact legacy stock Back/Apply combinations
upgrade to B/Start. Custom profiles, other edited combinations and N64 gameplay bindings remain intact. The existing
controls writer persists a changed stock profile with its normal backup behavior. The upgrade is idempotent.

## Validation

The final Windows x64 EXE builds and links. SHA-256:

`00797ec63ad61b197fc33dd02aa4e06847ea8223bf08eaf49ad57fb93657c893`

The unchanged SDL2 runtime SHA-256 is
`0e368b32ca1b85149e248dd18eec58cc1513ce6e0d81abc82b9f259c4c802f52`.

`--controller-menu-check`, through `tools/qa/run_controller_menu_check.py`, passes 42 launcher cases and 8 worker
cases using actual Windows SDL events, RmlUi focus/configuration and an embedded game session under Wine/software
Vulkan. It covers title/main focus and wrapping, duck/header routes, one-step Back, LB/RB, slider changes and reversal,
radio selection, Start Apply, Apply/Discard continuation, restored selection, pointer/keyboard/controller handover,
safe Quit cancellation, game launch, Return cancellation and explicit Return to the retained launcher. The worker
exits 0 and the host reports the same window before and after the session. A repeat on the shared test desktop
passes the same cases; visual inspection confirms the gold tab focus and controller hint row.

The disposable, structurally valid two-note test pak remains byte-for-byte unchanged, SHA-256
`6ae9308a28b62406471253db76f5837e7c6e36590aaff2f7d5a27c825ee0be21`. The runner restores its test configuration.
No player saves are read or copied. Normal launches never attach a virtual controller or drive test input; the full
menu regression requires an explicit disposable portable-folder marker as well as its CLI flag.

The lower-level `--controller-check` also passes startup-pad discovery, buttons/axes, D-pad events, releases,
disconnect/reconnect, stock binding migration, custom/edited preservation, gameplay preservation and idempotence.
The new frontend patch applies cleanly to its preceding patched baseline and reproduces all 14 modified files.

Physical USB/Bluetooth transport, native Windows GPU/audio behavior and couch readability on a television still
need player checks. This menu regression does not establish full-stage completion or earned-save persistence;
the earlier unexpected audio RSP jump remains open. Linux's return path and future Android support are unchanged.
The player bundle contains one EXE and runtime resources, without the ROM, saves or diagnostic files.
