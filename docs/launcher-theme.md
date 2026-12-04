# Launcher theme — 2 December 2026

The desktop launcher loops the project owner's supplied `GoneQuackers-Theme.mp3`, about 2 minutes 26 seconds long.
`assets/launcher/theme.ogg` is a 48000 Hz stereo Vorbis conversion, using the existing pinned stb_vorbis decoder.
The track is streamed on a separate audio thread and mixed with UI effects into the existing SDL output queue.
There is no additional audio DLL or second audio device, and the whole track is not expanded into a PCM buffer.

Sound > Launcher Music Volume defaults to 55%. Set it to 0 to mute the theme; the existing SFX switch controls
UI effects independently. Main Volume applies to both. Settings use the existing sound config and its save/reload
path. Music pauses and clears its queued samples when a game session starts. Returning to the retained launcher
resumes the stream from its retained position with a short fade in. Workers never load the theme. Direct game
boots also suspend launcher audio before the first game audio submission. Web audio remains unchanged.

The supplied track is separate from the ROM and is not extracted from it. Source/conversion hashes and decoder
attribution are in `assets/launcher/README.md`. The asset's size and SHA-256 are pinned in `dependencies.lock.json`;
Windows packaging fails if it is missing or modified.
The track is provided in the Windows bundle rather than the GitLab source commit. Source builders copy
`assets/launcher/theme.ogg` from that bundle into the checkout; its locked hash identifies the exact asset.

## Validation

The Windows x64 MSVC-target build passes. The real audio module also builds as a small standalone proof on Linux
and Windows, without a ROM or renderer. The Windows proof uses the same dynamic Microsoft runtime DLLs and SDL
DLL as the game. SDL mutex/condition variables keep synchronization within the SDL DLL; this avoids the stall
caught with the initial standard-library timed wait in the packaged runtime combination.

Native and Windows disk-output recordings pass waveform checks: audible looping music, independent UI effects
while music is muted, a silent pause, resumed music, finite samples and no output beyond [-1,1]. The proof also
passes bounded-queue, pause-clear, repeated inactive updates preserving game-owned audio, clean shutdown, and
missing-theme fallback checks. A 0.22-second generated tone exercises repeated EOF/seek loops quickly; the actual
supplied track is also verified as stereo Vorbis at the expected rate/duration.

The final Windows build also passes two successive game sessions under Wine/software Vulkan. The host loads the
actual 146.08-second theme, pauses launcher output at each session start and resumes it between sessions. Both
workers exit cleanly; neither loads the launcher track. The same host PID/HWND and window dimensions survive both
returns. Repository hygiene and all ten ROM-import tests pass.

Physical Windows audio output and longer listening still need user testing; software-device recordings do not
establish hardware latency or listening quality. Full-game checks use a dummy audio device; the separate audio
proof supplies the recorded waveform evidence. No ROM, saves or test configs are included in the release.
