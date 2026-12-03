# Comic launcher build — 2 December 2026

The launcher now adapts the project owner's supplied GoneQuackers HTML and recording into the native
RecompFrontend UI. It uses local SVG artwork and pinned Bangers, Fredoka and JetBrains Mono fonts;
there is no embedded browser or network dependency. The original game remains in the same Windows EXE.

## Behavior

- Fullscreen at startup by default, including profiles previously saved as windowed. General > Start in
  Fullscreen can be disabled to honor the saved Graphics window mode. Development `--window WxH` overrides
  fullscreen for a test run. Windowed fallback starts at 1280x720.
- Animated blue sky with clouds, outlined gears and stars, a comic wordmark, rotating duck halo and
  interactive duck medallion. Animation and synthesized UI sounds have persistent switches.
- Enter/Start opens the menu; Escape/Back returns to the title. The existing frontend handles button focus,
  ROM validation, game launch, graphics/controls/audio settings, installed mods and quit confirmation.
- Select Game ROM becomes Start Game after import. The status and display profile reflect real ROM,
  controller and graphics settings. Game saves remain in the game's own menus.
- The mockup's example save slots, cheats, CRT effects and wobble controls are not implemented features.
  Mods & Extras opens the actual mod manager. The footer retains the actual application version.
- A stacked menu layout is provided for narrow aspect ratios; wide layouts use the reference's split
  logo/profile and menu arrangement. The settings UI also uses the blue/gold palette and Fredoka font.

## Verification

Complete Linux and Windows x64 MSVC-ABI builds passed. Seven hydrated font files matched their pinned
sizes and SHA-256 hashes. Source hygiene checks and all ten importer unit tests passed.

Native Linux desktop inspection verified the rendered title and main menu, first-Enter focus,
Escape/Back, settings access, restored menu focus and quit confirmation. Animation/SFX switches changed
labels and persisted false values in General settings. Moving artwork was observed across screenshots.

The Windows package was extracted to a directory containing spaces and executed under Wine 10 with
Vulkan llvmpipe on the shared 1364x1024 desktop. Fresh settings opened fullscreen, rendered all local
art/fonts, and Enter opened the main menu. Keyboard navigation opened General settings with the new
options. Its diagnostic importer accepted the supported ROM and stored the normalized 20 MiB image;
the next normal launch displayed Game Ready and Start Game with the correct caption. Activating Start
Game booted the ROM and reached a rendered 3D rooftop game scene with HUD (the attract/demo sequence).
The in-game settings overlay opened and closed correctly. This establishes game launch and rendering,
not a manually controlled level playthrough.

The Windows file picker did not open in this Wine environment, so graphical ROM selection is not newly
verified here. It still uses the existing importer/file-dialog path previously used on native Windows.
Audio was set to SDL's dummy driver: sound generation and mute persistence were exercised, but audible
quality is not verified. Physical gamepad navigation, portrait/square window layout, Android, and an
extended game session are not validated by this launcher pass. Fullscreen switching should also be
checked on native Windows; the Linux desktop test did apply a windowed Graphics setting successfully.

The user previously confirmed smooth native Windows Vulkan gameplay and then confirmed that the
full-height widescreen fix removed the unwanted black bars. Those reports concern the prior build;
this launcher update retains that renderer and game patch.

Windows executable SHA-256: `54756b980f58c3449e47a211822d122de2d8ba20ba41c9f111963aed707d0ed7`.
The final ZIP's support/BUILD.json records source provenance and hashes of all payload files. ROM data and test
profiles are excluded. Keep all extracted assets and DLLs beside GoinQuackersRecompiled.exe.
