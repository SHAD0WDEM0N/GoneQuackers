# Menu return, mixed input and duck call — 3 December 2026

Version 0.1.20 addresses the reported inability to leave a session and the duck's missing quack.
The existing session host stays intact: one Windows EXE, a retained launcher/window/renderer, and isolated game workers.

## Findings and implementation

The previous Return action gave up when closing settings first required Apply/Discard. The request is now pending
until both the shared settings prompt and settings modal have closed, then shows the Return confirmation. Prompt
completion hides the old prompt and clears its previous callbacks before invoking its action, so chained prompts
are safe. Cancel reopens settings. B/View or Escape invokes the visible cancel choice; notifications without buttons stay open. The header uses a labelled Return to Launcher button during gameplay and Exit
Application in the launcher; X remains Close settings. Worker logs distinguish menu-requested returns.

Controller menu navigation omitted RmlUi key-up events and reconstructed a released stick's direction from its
neutral value. Neutral zero maps to Down/Right, so Up/Left repeats could stay active. The navigation state now stores
the actual pressed key, applies the existing hysteresis and transition suppression, and releases that key on neutral.
Only directions repeat; Confirm/Back cannot repeatedly activate dialogs while held.

Mouse motion was explicitly ignored in controller mode, with an additional 100-pixel threshold. All menu devices
now remain live and the latest actual interaction controls hints/cursor/focus. Focus mode is updated before dispatch,
so changing device cannot blur an in-progress mouse click or lose the first controller action. The gameplay profile
already combines keyboard and controller input and remains that way. Mouse navigation is supported in native menus;
the original fixed-camera gameplay does not acquire mouse aiming.

The old duck effect was a quiet wobbling sine tone. Its replacement is an original procedural reed/formant call,
generated once and mixed through the existing float32 SDL output. It includes a falling pitch, nasal harmonics,
breath noise and silent endpoints. Repeated duck clicks restart one voice; the generic confirmation beep is removed
from that button. No external sample, ROM audio, new codec or audio device is added.

## Validation

Windows EXE SHA-256: `92e2bfcff64c13e3090dee332ae023aec9ba7f5963bf94f971c8127595e3f061`.
The pre-Back-shortcut menu build (`d2bda5b7b946735f7d3b52bd5621f33f6e4042bc040158ed2cb99f16769350d9`) also verifies
two actual UI returns through Discard and Apply, using mouse and keyboard, with the same host.

SDL2.dll SHA-256: `0e368b32ca1b85149e248dd18eec58cc1513ce6e0d81abc82b9f259c4c802f52`.

- Windows release builds/links; Linux main syntax check passes with the three existing warnings.
- Navigation regression checks negative/positive releases, no repeated press while held, hysteresis and held-stick
  suppression across transitions. The quack has 18,720 mono samples at 48 kHz, peak 0.420 and RMS 0.109, with finite
  samples and zero endpoints.
- Actual Windows application controller regression passes startup connection, buttons/stick N64 mappings, launcher
  event queue, D-pad, releases and disconnect/reconnect using SDL's virtual gamepad.
- Native and Windows real-streamer proofs pass queue bounds, independent quack with theme muted, clearing on pause,
  preservation of game-owned audio, resume, missing-theme fallback and shutdown. Native disk output records silence
  in the muted interval (0.88–0.94 s), quack RMS 0.130 (1.10–1.20 s), and silence during pause (1.50–1.60 s).
- Actual in-game menu interaction verifies Cancel restores settings, both Apply and Discard lead to Return, and Return exits the
  worker with code 0 into the same host process/window. The log records the menu request and retained host HWND. The final EXE also cancels a mouse-opened Return
  dialog with Escape and returns to settings before a new return request.
- The complete valid two-note QA pak remains unchanged, SHA-256
  `6ae9308a28b62406471253db76f5837e7c6e36590aaff2f7d5a27c825ee0be21`.
- The title duck click displays QUACK through the same callback that plays the effect. Audio evidence verifies the
  mixer output; it does not claim a physical speaker listening test.
- Source hygiene and all ten ROM-import tests pass. The new runtime patch reverse-checks against the tested sources.

All tests use isolated portable QA folders, not player saves. Controller proof uses a virtual pad under Wine;
a physical Xbox controller is not attached. Native Windows hardware verification and full-stage/earned-save
milestones remain open. No ROM, extracted game data or saves are committed or included in the player package.
