#pragma once
#include <string>
struct SDL_Window;

// Windows keeps one top-level launcher window. A fresh game runtime renders in
// an embedded child window; ending that session never tears down the launcher.
namespace dq::session {
void configure(int argc, char** argv);
bool hosting();
bool worker();
bool busy();
const std::string& game_mode();
void register_frontend();
void window_created(SDL_Window* window);
void tick();
void handle_input();
void ui_tick();
void request_return();
void shutdown();
int exit_code();
}
