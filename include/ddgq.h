#ifndef __DDGQ_H__
#define __DDGQ_H__

#include <cstdint>
#include <string_view>

namespace recomp::config {
    class Config;
}
namespace recompui { class LauncherMenu; }

namespace dq {
    inline constexpr std::u8string_view program_id = u8"GoinQuackersRecompiled";
    inline constexpr std::string_view program_name = "Donald Duck: Goin' Quackers Recompiled";

    // The game's code sections (register_overlays.cpp) and the patches over it (register_patches.cpp).
    void register_overlays();
    void register_patches();

    // The settings (config.cpp): RecompFrontend's tabs.
    void init_config();

    // Skip Newscast (newscast.cpp): its option on the General tab, and port 1's buttons each time they are read.
    void add_newscast_option(recomp::config::Config& general);
    void newscast_input(uint16_t buttons);

    // Original screen-covering bars or the full rendered height at any aspect.
    void add_letterbox_option(recomp::config::Config& graphics);

    void init_launcher(recompui::LauncherMenu* menu, bool menu_page = false);
    void update_launcher(recompui::LauncherMenu* menu);
    bool launcher_motion_enabled();
    bool launcher_sounds_enabled();
    void launcher_sound(int sound);

    // Maps the main and support segments at the addresses the game reads them to (register_overlays.cpp), before the
    // game runs.
    void map_code_sections();
}

#endif
