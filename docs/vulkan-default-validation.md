# Vulkan-default Windows build

Run `GoinQuackersRecompiled.exe` normally. On Windows and Linux, Auto graphics API selection now resolves to Vulkan.
Existing saved Auto settings work without a command script. Explicit saved API choices and `--graphics-api` overrides
remain available; selecting Auto always uses the preferred platform backend. Settings, ROM files and saves are not
migrated or overwritten by this change. The application and bundled dependencies still need to stay together.

This is one player executable. There is no separate DirectX 12 player build. DirectX 12 stays in the underlying
renderer for development comparisons. See `docs/platform-plan.md` in the source repository for the Windows, Linux
and future Android direction. No new widescreen, resolution, shader or menu changes are included in this update.

## Build and execution checks

- Full Release Windows x64 application compiled and linked with clang-cl/lld-link, MSVC CRT 14.44 and Windows SDK
  10.0.26100. The EXE's SHA-256 is `3bbb287fe49fc2cb8e9d56541a852b4bab24070a5353d7bd4bfa4b872d4b537f`.
- A fresh extraction in a folder containing spaces ran under Wine64 with no graphics-API command-line override.
  The log confirmed Auto resolving to Vulkan and successful Vulkan initialization. The process remained alive for
  a bounded 65-second test and was then stopped by the harness; that stop is not a clean-exit or gameplay result.
- A second extraction loaded an existing graphics configuration with API Auto. It initialized Vulkan without an API
  override and stayed alive for a bounded 45-second test. The saved graphics file remained byte-for-byte unchanged.
- Both runs captured stdout/stderr and had no captured crash message. They used software Lavapipe and dummy audio.
  Current screenshots were black for both this build and the previously verified EXE used as a control, so these
  runs verify API selection and process survival, not menu rendering or gameplay on this Cloud session.
- Source validation and whitespace checks passed. The package uses an explicit allowlist and validates x64 PE
  headers, fonts, per-file hashes and ZIP CRC. ROMs and generated game source are excluded.

## Native Windows evidence

Before this default-selection change, the user tested the same game code with `--graphics-api Vulkan` on AMD Radeon
780M Graphics. They reported passing the menus into smooth gameplay with working controls. The uploaded report
confirmed Vulkan initialization, a roughly 67-second session, exit status 0 and no matching Windows crash event.
DirectX 12 had exited after the title spiral on that computer; its precise cause remains unresolved.

The user subsequently confirmed the direct-launch build works and reaches gameplay, while reporting persistent
top/bottom bars. The separate letterbox-overlay change and its validation are described in `docs/letterbox-fix.md`.
Extended gameplay, save/load, detailed audio checks, Linux hardware coverage and Android remain separate work.
