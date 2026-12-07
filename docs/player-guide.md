# Windows installation and player guide

This guide covers the **GoneQuackers 0.1.21 Windows x64 test build** of Donald Duck: Goin' Quackers for Nintendo 64.
It is an early playable test, not a claim that the whole game or every PC has been validated.

## Before you start

- Use a Windows 10/11 x64 PC and a Vulkan-capable GPU with an up-to-date driver from its manufacturer.
  Performance and driver compatibility need testing; no minimum hardware or guaranteed framerate has been established.
  There is no 32-bit Windows or native Windows ARM package.
- Have the complete Windows test ZIP, a keyboard/mouse or controller, and your **own legally obtained supported ROM**.
- No development tools, SDK, Python installation or separate emulator are needed to run the prepared package.
  Required runtime DLLs are included; keep the package intact.

This project does not supply or download the original game. Do not upload ROMs, extracted game data or ROM download
links to the repository, releases or issue tracker.

## 1. Get the Windows game package

Open the [v0.1.21 Windows test release](https://github.com/SHAD0WDEM0N/GoneQuackers/releases/tag/TestRelease1) and expand **Assets**.
Download **GoneQuackers-windows-x64.zip**. The automatic **Source code** ZIP/TAR contains source files,
not the Windows game. For source matching this Windows build, use the [v0.1.21 source tag](https://github.com/SHAD0WDEM0N/GoneQuackers/tree/v0.1.21).

The project and player guide are public. A GitHub account is needed to submit an issue; it is not needed to download
a published public release.

For the unchanged v0.1.21 ZIP, the optional SHA-256 download check is:

```text
2a4be02e8196700899c5df759d39335c75c82b1c2d19839dfd360be3322d5b6c
```

Open PowerShell in the downloaded ZIP's folder to check your copy:

```powershell
Get-FileHash '.\GoneQuackers-windows-x64.zip' -Algorithm SHA256
```

## 2. Extract and launch

1. Right-click the Windows game ZIP in File Explorer and choose **Extract All**.
2. Extract into a new writable folder, such as **Documents\Games\GoneQuackers**. Open the extracted folder containing
   **GoinQuackersRecompiled.exe**.
3. Keep the EXE, supplied DLLs, configuration resources, **assets/**, **licenses/** and **support/** together.
   Do not copy just the EXE elsewhere, replace **SDL2.dll**, or run the game from inside the ZIP.
4. Double-click **GoinQuackersRecompiled.exe**. The launcher opens fullscreen by default.

Use **F11** or **Alt+Enter** to switch window mode. To change future startup behavior, open **Recomp Settings >
General > Start in Fullscreen**, change it, and apply. A desktop shortcut should point to the EXE in the extracted folder.

## 3. Import your ROM

Only **Donald Duck: Goin' Quackers — Nintendo 64, USA (NTSC-U), the supported revision** works. European N64 and
PlayStation, Dreamcast, GameCube, PC or other platform releases are not interchangeable. The file's name alone does
not establish compatibility. Renaming an unsupported ROM will not make it work.

1. If your own dump is inside a **.7z** or **.zip** archive, extract it first with an appropriate archive utility.
2. On the comic title screen, press **Enter** or the controller's **Start / Menu** button.
3. Choose **Select Game ROM** and select the extracted **.z64**, **.n64** or **.v64** file.
4. The launcher validates the ROM. When accepted, the action changes to **Start Game**. Select it to play.

The launcher handles supported byte orders automatically. It accepts the canonical **20 MiB** image
(20,971,520 bytes), or the same image with all-FF trailing padding, including a matching 32 MiB dump.
It stores a normalized local copy and leaves your selected source file unchanged.
The normalized big-endian image's SHA-1 is:

```text
e31a7567d408c890065029ba537f830765b17d94
```

This is the hash after byte-order conversion and supported padding removal. A raw **.v64**/**.n64** or padded file can
have a different whole-file hash before normalization. Let the launcher validate it. Other regions, revisions,
modified contents or padding containing other data are rejected; arbitrary ROM files cannot be used.

## 4. Controls

Mouse, keyboard and controller stay enabled together. The latest menu input determines the cursor and button hints;
there is no need to select a permanent input mode. A gold outline identifies the current navigation target.
The file picker uses the normal Windows dialog, so keep a keyboard or mouse available for first-time import.

### Launcher and recomp settings defaults

| Action | Xbox-style controller | Keyboard / mouse |
| --- | --- | --- |
| Navigate | Left stick or D-pad | Arrow keys, or point with the mouse |
| Select | A | Enter, or click |
| Continue from title | Start / Menu | Enter |
| Back / cancel | B | Escape, or the visible Back/Cancel action |
| Settings tab | LB / RB | Select a tab heading |
| Apply changes | Start / Menu | F, or click Apply |
| Open recomp settings in game | View / Back | Escape |

Up from a settings tab reaches the labelled exit action; Down returns to the tab. Switching tabs with unapplied
changes offers Apply or Discard before continuing. Quit/Return confirmation starts on Cancel. Older untouched stock
menu mappings upgrade to B/Start; custom profiles and edited mappings are preserved. The on-screen hints and
**Controls** tab are authoritative if you have changed bindings.

### Gameplay defaults

| Input | Xbox-style controller | Keyboard |
| --- | --- | --- |
| Move | Left stick or D-pad | WASD or arrow keys |
| N64 A / jump | A | Space |
| N64 B / attack | X | Left Shift |
| Original game Start / pause | Start / Menu | Enter |
| N64 C buttons | Right stick, with additional face/shoulder bindings | T / F / G / H for Up / Left / Down / Right |

Review or remap remaining N64 inputs under **Recomp Settings > Controls**. The mouse operates the interface;
the game retains its original fixed-camera behavior rather than adding a free mouse camera.

### Return to the launcher

During gameplay, open recomp settings with **Escape** or **View / Back**, select **Return to Launcher** at the top,
and explicitly confirm Return. The Windows launcher remains in the same window. Choose Apply/Discard first if
prompted about changed settings. The original game's pause menu and recomp settings are separate.
Closing the application or choosing its desktop exit action exits the program.

## 5. Picture, performance and launcher sound

Start with the defaults. **Auto graphics API prefers Vulkan**. Explicitly saved DirectX 12 settings are retained;
no separate DirectX EXE is needed. If an older explicit setting prevents startup, see troubleshooting.

| Setting | What it does |
| --- | --- |
| Aspect Ratio: Original (4:3) | Keeps 4:3 proportions. On a widescreen monitor, side bars are expected; the picture can fill the available height. |
| Aspect Ratio: 16:9 | Uses a fixed widescreen view. Other screen shapes can still have bars. |
| Aspect Ratio: Expand | Adapts the wider view to the window/screen. HUD placement follows aspect automatically. |
| Letterbox Bars: Hide | Removes the game's top/bottom overlays without stretching or zooming, including in 4:3. |
| Letterbox Bars: Original | Retains the original cinematic overlays. |
| Resolution | Chooses the render-resolution mode. Auto follows the output; Original is useful for a lower GPU load. |
| Downsampling Quality | Offers Off, 2x, 4x and 8x. Higher values increase GPU cost substantially. |
| Framerate / MS Anti-Aliasing | Adjust presentation smoothness and edge quality where supported. Reduce expensive options if performance suffers. |

For a full-height wide presentation, try **Expand** with **Letterbox Bars: Hide**. There is no separate HUD position
switch: the HUD follows aspect. Apply graphics changes when prompted.

The theme pauses during gameplay and resumes on return. **Sound > Launcher Music Volume** controls it independently
of SFX; set it to 0 to mute only the theme. Main Volume also applies. The launcher's **SFX** switch controls UI sounds,
including the duck's quack. **Animation** switches the background between moving and still.

## 6. Saves, settings and updates

Use the original game's profile and save/load menus. The recomp stores a Controller Pak image for those saves;
this is not an emulator save-state interface. Let a save finish and exit normally before backing up files.

Desktop builds **0.1.22 and later** add **Save Backups** (**Saves & Backups** from 0.1.23) to the main menu. This page shows the profile
names in the current save and up to ten automatic backups. Use Previous/Next Backup to select a snapshot, then
Restore Selected Backup. The confirmation defaults to Back. Restoring rolls back **all profiles together**, and
preserves the displaced file separately. Saves cannot be managed while a game session is running.

Backups are taken before a session and after save writes settle. **Saving… / Saved to disk** indicates disk writes;
it does not create extra in-game checkpoints. Continue using the game's save points and normal Load Game menu.
Profile creation, naming and deletion remain in the original menus. See [save protection](save-protection.md) for
recovery details. The published 0.1.21 test release predates these backup features.

Normally, Windows keeps the imported ROM, configuration and saves under:

```text
%LOCALAPPDATA%\GoinQuackersRecompiled
```

Paste that path into File Explorer's address bar. Game saves are under **saves/**, including **controllerpak_1.mpk**.
Back up the whole saves folder before testing an update. For a complete private backup, keep the application-data
folder locally; it also contains your imported ROM and must not be posted with a report.

If **portable.txt** is present beside the EXE, the game uses the extracted folder for data instead. This mode is
optional. Keep an old portable folder intact until its saves, settings and ROM are safely backed up or transferred.

**Normal updates do not require moving saves.** Every normal build uses the same application-data folder above.
For a folder you can carry with the EXE, create an empty `portable.txt` beside the EXE before launching it; its
`saves/` folder then holds progress. Changing to portable mode selects a different data folder and does not move
the old data automatically. Import your saves and your own ROM there once. Subsequent in-place updates retain them.

From **0.1.23**, **Saves & Backups → Export Saves** writes all current profiles into one `.mpk` file. On another
installation, select **Import Saves**, choose that file and confirm. Import replaces all profiles together and
preserves the displaced file for recovery. It transfers progress, not settings or ROMs. **Open Saves Folder** opens
the active `saves/` folder, including its backup history, for a private folder backup with the game closed.

**Windows 0.1.23 and later** has **Updates → Check for Updates**. If a newer published Windows build is available,
choose Download Update, wait for verification, then choose Install & Restart and confirm. The complete application
updates in its existing folder; saves, settings, mods, portable.txt and the imported ROM are preserved. Checks and
downloads start only when requested. Test releases are labelled. See [Windows updates](windows-updates.md).
Private test builds can be newer than the published release, so “No newer published Windows build” is expected.

For the first updater-capable build, or a manual update, close the game and extract the complete ZIP into a **fresh folder**. Normal application-data
saves/settings remain in their existing location. Replacing only the EXE or overwriting an old diagnostic bundle can
leave incompatible DLLs or test files behind. Do not delete your data folder to update.

## Troubleshooting

| Problem | What to try |
| --- | --- |
| No EXE in the download | Download the Windows ZIP from the release Assets. The source-code archive is not the player package. |
| ROM not supported | Extract the archive first. Confirm it is your supported USA N64 dump, not another region/platform or a patched image. Renaming does not change its contents. |
| EXE does nothing / missing DLL | Extract the full ZIP again into a new folder and keep the bundled DLLs/assets together. Check the logs below. Do not download replacement DLLs from third-party DLL sites. |
| Missing Microsoft C++ runtime | The complete package includes it. Obtain a fresh complete copy; Microsoft's official [x64 Visual C++ Redistributable](https://aka.ms/vc14/vc_redist.x64.exe) is an additional repair option. |
| Graphics initialization fails / closes at startup | Update the GPU driver. With the app closed, back up graphics.json in the data folder, then rename it to graphics.json.backup if that name is unused. The next launch recreates default graphics settings and Auto selects Vulkan. Keep saves/ intact. |
| Controller detected but no input | Use the complete v0.1.21 package, verify the pad in Windows Game Controllers (joy.cpl), and try direct USB. Check Controls and avoid multiple remappers producing duplicate virtual pads. Record model/connection in your report. |
| Black bars | Check aspect and Letterbox Bars separately. Side bars are normal for 4:3 on widescreen; fixed 16:9 cannot fill every screen shape. Try Expand with Hide. |
| Low or uneven performance | Start with Original resolution, Downsampling Off and MSAA None, then increase quality gradually. Record GPU, driver, settings and exact scene. |
| No duck or menu sound | Enable SFX and check Main Volume. Muting Launcher Music alone should still allow UI sounds. |

## Report a problem or test result

[Create a GitHub issue](https://github.com/SHAD0WDEM0N/GoneQuackers/issues/new/choose) and choose **Playtest report**.
Include:

- Build version and whether this is a fresh extraction or an update.
- Windows version, CPU, GPU/driver, controller model and USB/Bluetooth connection.
- Relevant graphics settings, level/scene, repeatable steps, expected behavior and actual behavior.
- A screenshot or short recording if useful, and logs immediately after the failure.

The normal log folder is:

```text
%LOCALAPPDATA%\GoinQuackersRecompiled\logs
```

Attach **GoinQuackers-launcher.log** and **GoinQuackers-session.log** if present. Portable mode uses **logs/** beside
the EXE; that is also the fallback if application data is unavailable. Copy logs before repeatedly restarting.
Logs can contain local paths; review them before posting. Do not attach your ROM, whole data folder or save files.

Useful tests include controller-only navigation, returning to the launcher, widescreen/HUD framing, audio, completing
a level, saving earned progress, closing the app and loading that progress after restart. For successful sessions,
report session length, levels completed and save/load results.

## Current testing limits

The v0.1.21 Windows build passes 50 automated menu checks with an SDL virtual controller, including returning to the
same launcher window without changing a test pak. Startup controller discovery and profile preservation also pass.
The latest player playtest confirms working game audio on native Windows. That result covers the tested setup;
broader hardware/controller compatibility, longer playthroughs, full-stage completion and earned-save persistence
still need testing. Keep backups of test progress.

There is no ready-to-play Linux package or Android APK for this release. See the
[development source](https://github.com/SHAD0WDEM0N/GoneQuackers) for build instructions,
validation reports and platform work. [Return to the project introduction](../README.md).
