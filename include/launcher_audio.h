#pragma once
#include "SDL.h"

// The launcher streams its theme and mixes UI effects on the existing SDL
// output. Game audio owns that output exclusively once the launcher is paused.
namespace dq::launcher_audio {
void initialize(SDL_AudioDeviceID device, const char* theme_path = "assets/launcher/theme.ogg");
void set_active(bool active);
void set_volume(float volume);
void play_effect(int effect, float volume);
void shutdown();
}
