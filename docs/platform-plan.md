# Platform and graphics direction

Use Vulkan as the primary graphics backend for the Windows, Linux and future Android versions. Maintain one game
implementation and one Windows player executable. Shared renderer fixes and visual features should use the Vulkan
path first. DirectX 12 stays in the pinned upstream renderer for development comparisons; no separate DirectX 12
release is planned. Removing that dependency code is unnecessary for this decision.

Windows and Linux Auto settings select Vulkan at startup. Explicit saved API choices still apply; an older setting
of D3D12 must be changed to Auto or Vulkan. Development `--graphics-api` overrides remain available. Auto resolution
and Auto graphics API are separate settings: this change affects only API selection.

## Evidence and current limits

On December 2, 2026 the user reported passing the title and reaching smooth, controllable gameplay on native
Windows. The supplied report confirms Vulkan on AMD Radeon 780M Graphics, a roughly 67-second session, exit status
0 and no matching Windows application crash event. The same game EXE previously exited after the title spiral with
DirectX 12. This supports Vulkan as the working configuration on that computer, without establishing the precise
DirectX 12 failure or full-game stability.

Windows and Linux applications have already compiled. Android is a future port: Vulkan alone does not supply its
NDK/ARM64 build, compatible CPU/RSP vector code, Android graphics surfaces and app lifecycle, audio, ROM selection,
storage permissions, touch controls, controller handling, or APK packaging. Audit those paths before claiming an
Android build or a minimum device specification. Vulkan feature support and driver behavior vary by device.

## Further work

1. Keep the ordinary Windows EXE on the verified Vulkan path and validate longer gameplay, audio, saving and loading.
2. Validate the new full-height letterbox option on hardware, then audit the existing widescreen and HUD patches in actual levels, menus, transitions and cutscenes. The source
   already contains widescreen support; identify visible defects before replacing it.
3. Validate the existing Auto-resolution, scaling, MSAA and downsampling options, then improve resolution controls.
4. Redesign the launcher and settings menu with clear navigation, controller focus and useful graphics choices.
5. Add requested shader effects with explicit controls and performance checks, then carry them through Linux and
   Android validation. Android's GPU budgets will need separate presets and tests.

The Vulkan-default update and the targeted letterbox-overlay option are implemented. The broader audits and new
visual/menu features above remain planned work.
