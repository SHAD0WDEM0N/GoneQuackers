// The settings: RecompFrontend's General, Controls, Graphics, Sound and Mods tabs, with its default bindings. Its own
// Graphics options carry what a recomp needs: Resolution and MS Anti-Aliasing (high resolution), Framerate
// (interpolation to the display's rate) and Aspect Ratio (which also owns HUD placement). Its default bindings change in
// one way: the arrow keys and a pad's D-pad move Donald too, as the game's PC version's arrows do. General adds one
// option of the game's, Skip Newscast (newscast.cpp), and keeps Rumble Strength (the game drives a Rumble Pak). It
// leaves out Mouse Sensitivity and Gyro Sensitivity: the game's camera follows Donald where each level puts it, and
// nothing the player presses turns it (docs/architecture.md, Input), so there is no camera for the mouse or a gyro to
// turn, and Mouse Sensitivity above 0 would only hold the cursor in the window.
// Sound adds a separate launcher-theme volume; zero mutes it without muting UI effects.
// Menu defaults use B for Back and Start for Apply; only old stock bindings migrate.

#include <filesystem>

#include "recompinput/recompinput.h"
#include "recompui/config.h"
#include "util/file.h"
#include "ddgq.h"
#include "menu_bindings.h"
#include "ultramodern/config.hpp"

namespace {
    constexpr const char* fullscreen_option = "start_fullscreen";
    constexpr const char* motion_option = "launcher_motion";
    constexpr const char* sounds_option = "launcher_sounds";
}

bool dq::launcher_motion_enabled() {
    return std::get<bool>(recompui::config::get_general_config().get_option_value(motion_option));
}

bool dq::launcher_sounds_enabled() {
    return std::get<bool>(recompui::config::get_general_config().get_option_value(sounds_option));
}

// The stock defaults put the C buttons on the arrow keys and leave the stick on WASD alone. Here the arrows are a second
// stick (walking and menus, like WASD) and the C buttons move to a T/F/G/H diamond; a pad's D-pad moves the stick as well
// as pressing the N64 D-pad. Only defaults: saved bindings still apply.
static void set_default_bindings() {
    using recompinput::GameInput;
    using recompinput::InputField;
    recompinput::set_default_mapping_for_controller(GameInput::BACK_MENU,
        { InputField::controller_digital(SDL_CONTROLLER_BUTTON_B) });
    recompinput::set_default_mapping_for_controller(GameInput::APPLY_MENU,
        { InputField::controller_digital(SDL_CONTROLLER_BUTTON_START) });
    recompinput::set_default_mapping_for_keyboard(GameInput::X_AXIS_NEG,
        { InputField::keyboard(SDL_SCANCODE_A), InputField::keyboard(SDL_SCANCODE_LEFT) });
    recompinput::set_default_mapping_for_keyboard(GameInput::X_AXIS_POS,
        { InputField::keyboard(SDL_SCANCODE_D), InputField::keyboard(SDL_SCANCODE_RIGHT) });
    recompinput::set_default_mapping_for_keyboard(GameInput::Y_AXIS_POS,
        { InputField::keyboard(SDL_SCANCODE_W), InputField::keyboard(SDL_SCANCODE_UP) });
    recompinput::set_default_mapping_for_keyboard(GameInput::Y_AXIS_NEG,
        { InputField::keyboard(SDL_SCANCODE_S), InputField::keyboard(SDL_SCANCODE_DOWN) });
    recompinput::set_default_mapping_for_keyboard(GameInput::C_UP, { InputField::keyboard(SDL_SCANCODE_T) });
    recompinput::set_default_mapping_for_keyboard(GameInput::C_LEFT, { InputField::keyboard(SDL_SCANCODE_F) });
    recompinput::set_default_mapping_for_keyboard(GameInput::C_DOWN, { InputField::keyboard(SDL_SCANCODE_G) });
    recompinput::set_default_mapping_for_keyboard(GameInput::C_RIGHT, { InputField::keyboard(SDL_SCANCODE_H) });

    recompinput::set_default_mapping_for_controller(GameInput::X_AXIS_NEG, {
        InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTX, false),
        InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_LEFT) });
    recompinput::set_default_mapping_for_controller(GameInput::X_AXIS_POS, {
        InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTX, true),
        InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) });
    recompinput::set_default_mapping_for_controller(GameInput::Y_AXIS_POS, {
        InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTY, false),
        InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_UP) });
    recompinput::set_default_mapping_for_controller(GameInput::Y_AXIS_NEG, {
        InputField::controller_analog(SDL_CONTROLLER_AXIS_LEFTY, true),
        InputField::controller_digital(SDL_CONTROLLER_BUTTON_DPAD_DOWN) });
}

void dq::init_config() {
    set_default_bindings();

    std::filesystem::path app_dir = recompui::file::get_app_folder_path();
    if (!app_dir.empty()) {
        std::filesystem::create_directories(app_dir);
    }

    recompui::config::GeneralTabOptions general_options{};
    general_options.has_rumble_strength = true;
    auto& general = recompui::config::create_general_tab(general_options);
    dq::add_newscast_option(general);
#ifndef __EMSCRIPTEN__
    general.add_bool_option(fullscreen_option, "Start in Fullscreen",
        "Open the launcher in fullscreen. F11 or Alt + Enter switches window mode. Turn this off to use your saved window mode at startup.", true);
#endif
    general.add_bool_option(motion_option, "Animated Launcher Background",
        "Animate the launcher clouds, stars and logo. Turn off for a still background.", true);
    general.add_bool_option(sounds_option, "Launcher Sound Effects",
        "Play short synthesized sounds when using the launcher.", true);
    recompui::config::create_controls_tab();
    dq::add_letterbox_option(recompui::config::create_graphics_tab());
    auto& sound=recompui::config::create_sound_tab();
#ifndef __EMSCRIPTEN__
    sound.add_percent_number_option("launcher_music_volume", "Launcher Music Volume",
        "Volume of the looping launcher theme. Set to 0 to mute music. Main Volume also applies. Music pauses during gameplay and resumes on return.",55.0);
#endif
    recompui::config::create_mods_tab();
    recompui::config::finalize();
    dq::upgrade_stock_menu_bindings();
#ifndef __EMSCRIPTEN__
    if (std::get<bool>(recompui::config::get_general_config().get_option_value(fullscreen_option))) {
        auto& graphics = recompui::config::get_graphics_config();
        graphics.set_option_value(recompui::config::graphics::options::wm_option,
            static_cast<uint32_t>(ultramodern::renderer::WindowMode::Fullscreen));
        graphics.apply_option_value(recompui::config::graphics::options::wm_option);
        auto runtime = ultramodern::renderer::get_graphics_config();
        runtime.wm_option = ultramodern::renderer::WindowMode::Fullscreen;
        ultramodern::renderer::set_graphics_config(runtime);
    }
#endif
}
