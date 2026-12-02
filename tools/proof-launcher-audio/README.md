# Launcher audio proof

Build this directory with CMake, then run `launcher-audio-proof path/to/theme.ogg`. The proof uses the real
streaming/mixing module without the game, ROM or renderer. Select SDL's dummy or disk driver through
`SDL_AUDIODRIVER`. The disk driver writes interleaved 48000 Hz stereo float32 to `SDL_DISKAUDIOFILE`.
For a Windows test matching the release, place its SDL2.dll and Microsoft runtime DLLs beside the proof executable.

For a rapid EOF/loop check, generate a short stereo 48000 Hz Vorbis tone with FFmpeg and pass that file instead.
The log records each loop. Inspect the recorded waveform for theme output, a silent music-mute interval, a UI
effect while music is muted, the silent pause, resumed theme, and the UI effect after a missing-asset load.
The executable also checks the queue bound, immediate clearing on pause, preservation of game-owned audio on
repeated inactive updates, clean shutdown, and a missing-theme fallback. A pass does not verify physical output.
