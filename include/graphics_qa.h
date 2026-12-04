#pragma once
// Opt-in frontend configuration regression. Only fresh portable test folders
// are accepted; settings are restored and no game or ROM is loaded.
#include "recompui/config.h"
#include "ultramodern/config.hpp"
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace dq::qa {
inline int check_graphics() {
    if (!std::filesystem::is_regular_file("portable.txt") ||
        std::filesystem::exists("saves/controllerpak_1.mpk")) {
        std::fprintf(stderr, "GRAPHICS_CHECK_FAIL use a fresh portable test folder without saves\n");
        return 2;
    }
    using namespace ultramodern::renderer;
    auto& config = recompui::config::get_graphics_config();
    const auto before = config.get_json_config();
    auto require = [](bool value, const char* message) { if (!value) throw std::runtime_error(message); };
    try {
        require(!config.has_option("hr_option"), "HUD must not be a separate option");
        const auto& quality = std::get<recomp::config::ConfigOptionEnum>(config.get_option("ds_option").variant);
        require(std::any_of(quality.options.begin(), quality.options.end(), [](auto& item) { return item.value == 8; }), "8x quality missing");
        const auto& aspects = std::get<recomp::config::ConfigOptionEnum>(config.get_option("ar_option").variant);
        require(aspects.options.size() == 3, "three aspect choices required");
        for (auto resolution : {Resolution::Original, Resolution::Original2x}) {
            for (auto aspect : {AspectRatio::Original, AspectRatio::Expand, AspectRatio::Manual}) {
                config.set_option_value("res_option", static_cast<uint32_t>(resolution));
                config.set_option_value("ar_option", static_cast<uint32_t>(aspect));
                config.set_option_value("ds_option", uint32_t(8));
                require(config.save_config(), "could not save test settings");
                const auto& runtime = get_graphics_config();
                const auto expected_hud = aspect == AspectRatio::Original ? HUDRatioMode::Original :
                    aspect == AspectRatio::Manual ? HUDRatioMode::Clamp16x9 : HUDRatioMode::Full;
                require(runtime.ar_option == aspect && runtime.hr_option == expected_hud, "aspect/HUD mismatch");
                require(runtime.res_option == resolution && runtime.ds_option == 8, "8x did not reach runtime");
                const auto saved = config.get_json_config();
                require(saved.at("ds_option") == 8 && !saved.contains("hr_option"), "serialized settings mismatch");
                std::fprintf(stderr, "GRAPHICS_CHECK_CASE resolution=%d aspect=%d hud=%d quality=8 PASS\n",
                    int(resolution), int(aspect), int(runtime.hr_option));
            }
        }
        require(config.save_config_json(before), "could not restore settings");
        std::fprintf(stderr, "GRAPHICS_CHECK_PASS cases=6\n");
        return 0;
    } catch (const std::exception& error) {
        config.save_config_json(before);
        std::fprintf(stderr, "GRAPHICS_CHECK_FAIL %s\n", error.what());
        return 1;
    }
}
}
