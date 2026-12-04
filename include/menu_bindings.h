#pragma once
// Upgrade only the old stock menu bindings. Custom profiles and changed
// combinations remain intact; N64 gameplay mappings are never rewritten.
#include "recompinput/profiles.h"
#include "recompui/config.h"
#include "librecomp/game.hpp"
#include <cstdio>

namespace dq {
inline bool upgrade_stock_menu_bindings(bool persist = true) {
    using namespace recompinput;
    bool changed = false;
    for (int profile = 0; profile < profiles::get_input_profile_count(); ++profile) {
        if (profiles::get_input_profile_device(profile) != InputDevice::Controller ||
            profiles::is_input_profile_custom(profile)) continue;
        auto binding = [&](GameInput input, size_t index) { return profiles::get_input_binding(profile,input,index); };
        if (binding(GameInput::BACK_MENU,0) == InputField::controller_digital(SDL_CONTROLLER_BUTTON_X) &&
            binding(GameInput::BACK_MENU,1).is_empty()) {
            profiles::reset_input_binding(profile,InputDevice::Controller,GameInput::BACK_MENU);changed=true;
        }
        if (binding(GameInput::APPLY_MENU,0) == InputField::controller_digital(SDL_CONTROLLER_BUTTON_Y) &&
            binding(GameInput::APPLY_MENU,1) == InputField::controller_digital(SDL_CONTROLLER_BUTTON_START)) {
            profiles::reset_input_binding(profile,InputDevice::Controller,GameInput::APPLY_MENU);changed=true;
        }
    }
    if (changed && persist) {
        const auto path = recomp::get_config_path() / (recompui::config::controls::id+".json");
        if (!profiles::save_controls_config(path)) std::fprintf(stderr,"Menu controls: could not save upgraded stock bindings\n");
        else std::fprintf(stderr,"Menu controls: upgraded stock Back/Apply bindings\n");
    }
    return changed;
}
}
