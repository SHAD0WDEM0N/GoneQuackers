// Native adaptation of the user's GoneQuackers HTML design. RmlUi elements,
// bundled vector art and fonts; frame-based transforms avoid per-frame layout.
// Actions use the existing frontend; the application owns game-session lifetime.
// The duck click plays its original call without the generic confirmation tone.
// Explicit directional paths and live profile hints keep every action usable with a pad.
// Save Backups manages complete pak snapshots while no worker is running.
// Import/export transfers profiles; the Windows Updates page is explicitly invoked.
#include "ddgq.h"
#include "startup_trace.h"
#include "session_host.h"
#include "save_protection.h"
#include "launcher_updates.h"
#include "librecomp/game.hpp"
#include "recompui/recompui.h"
#include "recompui/config.h"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/config.hpp"
#include "elements/ui_svg.h"
#include "elements/ui_pseudo_border.h"
#include "elements/ui_document.h"
#include <chrono>
#include <cmath>
#include <algorithm>
#include <vector>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#ifndef __EMSCRIPTEN__
#include "nfd.h"
#endif
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include "SDL.h"
#include <shellapi.h>
#else
#include "SDL2/SDL.h"
#endif

extern std::vector<recomp::GameEntry> supported_games;

namespace {
using namespace recompui;
constexpr Color gold{255,190,11,255}, white{240,246,255,255}, muted{163,190,234,255};
constexpr Color panel{5,13,39,225}, line{81,122,205,110}, blue{39,73,168,245};
constexpr const char* body_font = "Fredoka";
constexpr const char* comic_font = "Bangers";
constexpr const char* mono_font = "JetBrains Mono";
Element *title_layer{}, *info_layer{};
GameOptionsMenu* game_options{};
GameOption *press_start{}, *motion_button{}, *sound_button{};
Label *status{}, *profile{}, *quack{};
Label *play_caption{}, *play_badge{};
Label *title_badge{}, *footer{};
Element* title_logo{};
Element* title_logo_art{};
float logical_width=1920;
Element *small_logo{}, *game_name{};
Svg *emblem{}, *halo{};
bool title_page = true;
bool saves_page = false;
bool updates_page = false;
Element* updates_layer{};
GameOption *updates_button{}, *updates_check{}, *updates_action{}, *updates_cancel{}, *updates_back{};
Label* updates_details{};
void show_updates(bool show);
Element* saves_layer{};
GameOption *saves_button{}, *backup_previous{}, *backup_next{}, *backup_restore{}, *backup_create{}, *backup_back{};
GameOption *save_import{}, *save_export{}, *save_folder{};
Label *backup_details{};
std::vector<dq::saves::Backup> backup_list;
size_t backup_index=0;
std::string backup_notice;
void show_saves(bool show);
double burst_at = -100;
std::string previous_profile, previous_status, previous_hint;
const auto started = std::chrono::steady_clock::now();
Element* pending_focus{};
int focus_delay{};
float logo_top=125, duck_y=610;
bool compact_layout=false;
bool animation_layout_dirty=true;
double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now()-started).count(); }
struct SkyItem { Svg* element; float x,y,size,speed; int type; };
std::vector<SkyItem> sky;

// Opt-in CPU/cadence diagnostics, excluded from the normal launcher path.
struct ProfileSample {
    using Clock=std::chrono::steady_clock;
    static bool profiling() { static const bool value=std::getenv("GQ_PROFILE_LAUNCHER")!=nullptr;return value; }
    bool enabled=profiling();
    bool advanced=false;
    Clock::time_point began=enabled?Clock::now():Clock::time_point{};
    ~ProfileSample() {
        if(!enabled)return;
        static std::array<double,300> costs{},gaps{};
        static size_t count=0,updates=0;
        static auto last=began;
        costs[count]=std::chrono::duration<double,std::micro>(Clock::now()-began).count();
        gaps[count]=std::chrono::duration<double,std::milli>(began-last).count();last=began;
        updates+=advanced;
        if(++count==costs.size()) {
            double total=0;for(double value:costs)total+=value;
            std::sort(costs.begin(),costs.end());std::sort(gaps.begin(),gaps.end());
            fprintf(stderr,"Launcher profile: calls=300 animation_updates=%zu cpu_mean_us=%.2f cpu_p95_us=%.2f frame_gap_p95_ms=%.2f\n",
                updates,total/count,costs[284],gaps[284]);
            count=0;updates=0;
        }
    }
};

void place(Element* e, float left, float top, float width, float height, Unit unit = Unit::Dp) {
    e->set_position(Position::Absolute); e->set_left(left,unit); e->set_top(top,unit);
    e->set_width(width,unit); e->set_height(height,unit);
}
Label* label(ContextId context, Element* parent, const std::string& text, float font_size,
        Color color = white, const char* family = body_font) {
    auto* e = context.create_element<Label>(parent,text,LabelStyle::Normal);
    e->set_font_family(family); e->set_font_size(font_size); e->set_color(color);
    e->set_pointer_events(PointerEvents::None); return e;
}
Svg* art(ContextId context, Element* parent, const char* name) {
    // Dynamic documents resolve src relative to assets/, like the stock icons.
    auto* e = context.create_element<Svg>(parent,std::string("launcher/")+name+".svg");
    e->set_pointer_events(PointerEvents::None); return e;
}
void show_title(bool show) {
    title_page = show;
    if (show) {
        title_layer->display_show(); info_layer->display_hide(); game_options->display_hide(); pending_focus=press_start;
    } else {
        title_layer->display_hide(); info_layer->display_show(); game_options->display_show();
        pending_focus=game_options->get_start_game_option();
    }
    focus_delay=2;
    get_current_context().set_autofocus_element(pending_focus);
    motion_button->set_nav_manual(NavDirection::Down,show?emblem->get_parent()->get_id():game_options->get_start_game_option()->get_id());
    sound_button->set_nav_manual(NavDirection::Down,show?emblem->get_parent()->get_id():game_options->get_start_game_option()->get_id());
}
class NavigationRoot final : public Element {
    void process_event(const Event& event) override {
        if (event.type != EventType::MenuAction) return;
        auto action = std::get<EventMenuAction>(event.variant).action;
        if(updates_page) {
            if(action==MenuAction::Back||action==MenuAction::Toggle)show_updates(false);
            return;
        }
        if(saves_page) {
            if(action==MenuAction::Back||action==MenuAction::Toggle)show_saves(false);
            return;
        }
        // Start is the frontend's Apply action; Escape/Back return to the title.
        if (action == MenuAction::Apply) { dq::launcher_sound(1); show_title(!title_page); }
        else if ((action == MenuAction::Back || action == MenuAction::Toggle) && !title_page) {
            dq::launcher_sound(0); show_title(true);
        }
    }
public:
    NavigationRoot(ResourceId id, Element* parent) : Element(id,parent,Events(EventType::MenuAction)) {}
};
void style_button(GameOption* option, bool primary = false, bool compact = false, bool circle = false) {
    auto* focus_ring=get_current_context().create_element<FocusBorder>(option,true);
    focus_ring->set_border_radius(circle?100:compact?28:24);
    option->set_height(compact ? 47 : 108); option->set_flex_shrink(0);
    option->set_padding(compact ? 12 : 22); option->set_border_width(primary ? 3 : 2);
    option->set_border_color(primary ? gold : line); option->set_border_radius(compact ? 24 : 20);
    option->set_background_color(primary ? blue : panel);
    option->set_justify_content(JustifyContent::SpaceBetween);
    auto* text = option->get_label(); text->set_font_family(compact ? mono_font : comic_font);
    text->set_font_size(compact ? 18 : 42); text->set_color(white);
    option->hover_style.set_background_color(blue); option->hover_style.set_border_color(gold);
    option->focus_style.set_background_color(blue); option->focus_style.set_border_color(gold);
    option->set_event_callback([](const Event& e) {
        if (e.type == EventType::Click) dq::launcher_sound(1);
        else if (e.type == EventType::Focus && std::get<EventFocus>(e.variant).active) dq::launcher_sound(0);
        return false;
    });
    option->apply_styles();
}
struct Annotation { Label* caption; Label* badge; };
std::vector<Annotation> annotations;
Annotation annotate(ContextId context, GameOption* option, const char* caption, const char* badge) {
    auto* text = option->get_label(); text->set_margin_top(-21);
    auto* sub = label(context,option,caption,18,muted);place(sub,22,70,85,25);sub->set_width(85,Unit::Percent);
    auto* chip = label(context,option,badge,16,gold,mono_font);
    chip->set_background_color({8,24,62,255});chip->set_padding(8);chip->set_border_radius(6);
    annotations.push_back({sub,chip}); return {sub,chip};
}
void toggle(const char* key) {
    auto& config = config::get_general_config();
    config.set_option_value(key,!std::get<bool>(config.get_option_value(key))); config.save_config();
}
std::string profiles_text(const std::vector<std::string>& profiles) {
    std::string text;
    for(const auto& name:profiles){if(!text.empty())text+=" / ";text+=name;}
    return text.empty()?"No profiles yet":text;
}
void refresh_saves(bool reload=true) {
    if(reload)backup_list=dq::save_protection::backups();
    if(backup_index>=backup_list.size())backup_index=0;
    auto current=dq::save_protection::current();
    std::string text=std::filesystem::exists("portable.txt")?"Storage: Portable folder (beside the EXE)":"Storage: Application data (kept between builds)";
    text+="\n\nCURRENT PROFILES\n"+(current.error.empty()?profiles_text(current.profiles):current.error);
    text+="\n\n";
    if(backup_list.empty())text+="No backups yet. Create a profile inside the game first.";
    else {
        const auto& selected=backup_list[backup_index];
        text+="BACKUP "+std::to_string(backup_index+1)+" OF "+std::to_string(backup_list.size())+"  /  "+selected.date;
        text+="\n"+profiles_text(selected.profiles);
    }
    text+="\n\n"+(backup_notice.empty()?"Backups protect all profiles together. Saving follows the original game's save points.":backup_notice);
    backup_details->set_text(text);
    const bool busy=dq::session::busy();
    backup_previous->set_enabled(!busy&&backup_list.size()>1);
    backup_next->set_enabled(!busy&&backup_list.size()>1);
    backup_restore->set_enabled(!busy&&!backup_list.empty());
    backup_create->set_enabled(!busy&&current.error.empty()&&!current.profiles.empty());
    save_export->set_enabled(!busy&&current.error.empty()&&!current.profiles.empty());
    save_import->set_enabled(!busy);
}
void show_saves(bool show) {
    if(show&&dq::session::busy())return;
    saves_page=show;
    motion_button->set_enabled(!show);sound_button->set_enabled(!show);
    if(show) {
        info_layer->display_hide();game_options->display_hide();saves_layer->display_show();
        backup_notice=dq::save_protection::backup_now();backup_index=0;refresh_saves();pending_focus=backup_back;
    }else {
        saves_layer->display_hide();info_layer->display_show();game_options->display_show();pending_focus=saves_button;
    }
    focus_delay=2;get_current_context().set_autofocus_element(pending_focus);
}
void show_updates(bool show) {
    if(show&&dq::session::busy())return;
    updates_page=show;motion_button->set_enabled(!show);sound_button->set_enabled(!show);
    if(show) {
        info_layer->display_hide();game_options->display_hide();updates_layer->display_show();pending_focus=updates_back;
    }else {
        updates_layer->display_hide();info_layer->display_show();game_options->display_show();pending_focus=updates_button;
    }
    focus_delay=2;get_current_context().set_autofocus_element(pending_focus);
}
#ifndef __EMSCRIPTEN__
std::filesystem::path save_dialog(bool exporting) {
    // Marked integration tests exercise actions without opening an OS file picker.
    const char* flag=std::getenv("GQ_CONTROLLER_MENU_CHECK");
    if(flag&&std::string(flag)=="1") {
        std::ifstream marker("qa-only.txt");std::string text;std::getline(marker,text);
        if(text!="GQ_CONTROLLER_MENU_TEST"||!std::filesystem::is_regular_file("portable.txt"))throw std::runtime_error("Invalid save-transfer QA folder.");
        return std::filesystem::current_path()/"qa-export.mpk";
    }
    nfdu8char_t* path=nullptr;nfdu8filteritem_t filter={"GoneQuackers saves","mpk"};
    auto result=exporting?NFD_SaveDialogU8(&path,&filter,1,nullptr,"GoneQuackers-saves.mpk"):
        NFD_OpenDialogU8(&path,&filter,1,nullptr);
    if(result==NFD_CANCEL)return {};
    if(result!=NFD_OKAY)throw std::runtime_error("The save file picker could not open.");
    auto chosen=std::filesystem::u8path(path);NFD_FreePathU8(path);return chosen;
}
void import_saves() {
    if(dq::session::busy())return;
    try {
        auto path=save_dialog(false);if(path.empty())return;
        auto size=std::filesystem::file_size(path);
        if(!size||size>62*32768)throw std::runtime_error("Choose a valid Controller Pak .mpk save file.");
        std::vector<uint8_t> data(size);std::ifstream file(path,std::ios::binary);
        if(!file.read(reinterpret_cast<char*>(data.data()),size))throw std::runtime_error("Could not read the selected save.");
        auto info=dq::saves::inspect(data);if(!info.error.empty())throw std::runtime_error(info.error);
        open_choice_prompt("Import these saves?","Replace all current profiles with "+profiles_text(info.profiles)+"? The current save is preserved as a recovery copy.","Import","Back",[data=std::move(data)] {
            if(dq::session::busy())return;auto error=dq::save_protection::import_data(data);
            backup_notice=error.empty()?"Profiles imported. Start Game and choose Load Game.":error;refresh_saves();
        },[]{},ButtonStyle::Danger,ButtonStyle::Success,true);
    }catch(const std::exception& error){backup_notice=error.what();refresh_saves(false);}
}
void export_saves() {
    if(dq::session::busy())return;
    try {
        auto path=save_dialog(true);if(path.empty())return;
        auto extension=path.extension().string();for(auto& c:extension)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if(extension!=".mpk")path+=".mpk";
        auto error=dq::save_protection::export_file(path);
        backup_notice=error.empty()?"All profiles exported. Import this .mpk file on another installation or PC.":error;refresh_saves(false);
    }catch(const std::exception& error){backup_notice=error.what();refresh_saves(false);}
}
void open_saves_folder() {
    try {
        auto folder=recomp::get_config_path()/"saves";std::filesystem::create_directories(folder);
#ifdef _WIN32
        if(reinterpret_cast<intptr_t>(ShellExecuteW(nullptr,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
            throw std::runtime_error("Could not open the saves folder.");
#else
        auto path=folder.u8string();std::string uri="file://"+std::string(reinterpret_cast<const char*>(path.data()),path.size());
        if(SDL_OpenURL(uri.c_str()))throw std::runtime_error("Could not open the saves folder.");
#endif
    }catch(const std::exception& error){backup_notice=error.what();refresh_saves(false);}
}
#endif
void resize_layout(int width, int height) {
    if(width<=0 || height<=0)return;
    const float logical=1080.f*width/height;
    logical_width=logical;animation_layout_dirty=true;
    compact_layout=logical<1296;
    logo_top=logical<850?185:125;
    const float logo_width=std::min(900.f,logical*.9f);
    title_logo->set_width(logo_width);title_logo->set_height(logo_width*.425f);
    const float badge_top=logo_top+logo_width*.425f-3;
    title_badge->set_top(badge_top);title_badge->set_width(std::min(380.f,logical*.8f));
    duck_y=badge_top+105;
    emblem->get_parent()->set_top(duck_y);halo->set_top(duck_y-40);
    press_start->set_width(std::min(620.f,logical*.88f));
    status->set_font_size(logical<1300?15:19);
    status->set_width(logical<850?logical-72:std::min(850.f,logical-530));
    status->set_top(logical<850?92:30);
    if(compact_layout) {
        small_logo->set_left(50,Unit::Percent);small_logo->set_top(120);
        small_logo->set_width(std::min(540.f,logical*.8f));small_logo->set_height(std::min(540.f,logical*.8f)*.425f);
        small_logo->set_translate_2D(-50,0,Unit::Percent);
        game_name->set_left(50,Unit::Percent);game_name->set_top(345);game_name->set_width(logical*.9f);
        game_name->set_translate_2D(-50,0,Unit::Percent);game_name->set_text_align(TextAlign::Center);game_name->set_font_size(18);
        profile->set_left(50,Unit::Percent);profile->set_translate_2D(-50,0,Unit::Percent);
        profile->set_top(390);profile->set_width(std::min(720.f,logical*.88f));profile->set_height(112);
        profile->set_font_size(18);profile->set_line_height(26);profile->set_padding(16);
        game_options->set_left(10,Unit::Percent);game_options->set_width(80,Unit::Percent);game_options->set_top(445);game_options->set_gap(10);
        footer->set_font_size(18);previous_hint.clear();
    } else {
        small_logo->set_left(7,Unit::Percent);small_logo->set_top(230);small_logo->set_width(650);small_logo->set_height(277);small_logo->unset_transform();
        game_name->set_left(9,Unit::Percent);game_name->set_top(525);game_name->set_width(600);game_name->unset_transform();game_name->set_text_align(TextAlign::Left);game_name->set_font_size(22);
        profile->set_left(9,Unit::Percent);profile->unset_transform();profile->set_top(590);profile->set_width(600);profile->set_height(225);
        profile->set_font_size(24);profile->set_line_height(40);profile->set_padding(25);
        game_options->set_left(55,Unit::Percent);game_options->set_width(37,Unit::Percent);game_options->set_top(240);game_options->set_gap(14);
        footer->set_font_size(22);previous_hint.clear();
    }
    auto& buttons=game_options->get_options();
    for(size_t i=0;i<buttons.size();++i) {
        buttons[i]->set_height(compact_layout?80:98);buttons[i]->set_padding(compact_layout?8:18);
        buttons[i]->get_label()->set_font_size(compact_layout?30:38);
        buttons[i]->get_label()->set_margin_top(compact_layout?-17:-21);
        annotations[i].caption->set_left(compact_layout?12:18);annotations[i].caption->set_top(compact_layout?52:64);
        annotations[i].caption->set_font_size(compact_layout?16:18);
        annotations[i].badge->set_font_size(compact_layout?14:16);
    }
    // Static anchors change only with the viewport. Animation uses transforms.
    for(auto& item:sky) {
        item.element->set_left(item.type==0?0:item.x/1920.f*logical);
        item.element->set_top(item.y);
    }
    quack->set_top(duck_y-15);
    previous_profile.clear();
}
}

void dq::init_launcher(recompui::LauncherMenu* menu, bool menu_page) {
    dq::startup_mark("launcher layout begin");
    using namespace recompui;
    // The same palette carries into the real settings/mod menus.
    theme::set_theme_color(theme::color::Background1,{5,10,24,255});
    theme::set_theme_color(theme::color::Background2,{10,23,53,255});
    theme::set_theme_color(theme::color::Primary,gold);
    theme::set_theme_color(theme::color::Secondary,{96,165,250,255});
    theme::set_theme_color(theme::color::Elevated,{30,58,138,255});
    theme::set_theme_color(theme::color::Text,white);
    theme::set_theme_color(theme::color::TextDim,muted);
    auto context = get_current_context();
    menu->remove_default_title(); menu->set_overflow(Overflow::Hidden); menu->set_font_family(body_font);
    auto* background = menu->get_background_container(); background->set_pointer_events(PointerEvents::None);
    auto* backdrop = art(context,background,"sky"); place(backdrop,0,0,100,100,Unit::Percent);
    sky.clear();
    for (int i=0;i<9;i++) {
        auto* e = art(context,background,"cloud"); const float size=210+(i%3)*85;
        place(e,0,0,size,size/2);e->set_opacity(.08f+(i%3)*.035f);
        sky.push_back({e,float((i*211)%2100-100),float(80+(i*143)%850),size,8.f+(i%4)*3.f,0});
    }
    for (int i=0;i<5;i++) {
        auto* e=art(context,background,"gear");float size=120+(i%3)*55;
        place(e,0,0,size,size);e->set_opacity(.11f);
        sky.push_back({e,float(180+i*400),float(180+(i*213)%650),size,0,1});
    }
    for (int i=0;i<24;i++) {
        auto* e=art(context,background,"star");float size=10+(i%4)*5;
        place(e,0,0,size,size);e->set_opacity(.2f+(i%3)*.07f);
        sky.push_back({e,float((i*211+81)%1920),float((i*137+140)%980),size,0,2});
    }

    auto* container=menu->get_menu_container();container->set_inset(0);
    auto* root=context.create_element<NavigationRoot>(container);place(root,0,0,100,100,Unit::Percent);
    root->set_as_navigation_container(NavigationType::Vertical);

    status=label(context,root,"",19,muted,mono_font);place(status,36,30,850,45);
    status->set_background_color(panel);status->set_border_color(line);status->set_border_width(1);
    status->set_border_radius(23);status->set_padding(10);

    motion_button=context.create_element<GameOption>(root,"ANIMATION ON",[]{toggle("launcher_motion");},GameOptionsMenuLayout::Center);
    motion_button->set_navigation_name("launcher-motion");style_button(motion_button,false,true);place(motion_button,0,30,245,47);motion_button->unset_left();motion_button->set_right(208);
    sound_button=context.create_element<GameOption>(root,"SFX ON",[]{toggle("launcher_sounds");},GameOptionsMenuLayout::Center);
    sound_button->set_navigation_name("launcher-sfx");style_button(sound_button,false,true);place(sound_button,0,30,155,47);sound_button->unset_left();sound_button->set_right(36);

    title_layer=context.create_element<Element>(root);place(title_layer,0,0,100,100,Unit::Percent);title_layer->set_pointer_events(PointerEvents::None);
    title_logo=context.create_element<Element>(title_layer);place(title_logo,50,125,900,383);
    title_logo->set_left(50,Unit::Percent);title_logo->set_translate_2D(-50,0,Unit::Percent);
    title_logo_art=art(context,title_logo,"logo");place(title_logo_art,0,0,100,100,Unit::Percent);
    auto* badge=label(context,title_layer,"N64 RECOMPILED",23,gold,mono_font);title_badge=badge;place(badge,50,505,380,50);
    badge->set_left(50,Unit::Percent);badge->set_translate_2D(-50,0,Unit::Percent);badge->set_text_align(TextAlign::Center);
    badge->set_background_color(panel);badge->set_border_color(gold);badge->set_border_width(1);badge->set_border_radius(25);badge->set_padding(10);
    auto* duck_button=context.create_element<GameOption>(title_layer,"",[]{burst_at=now();dq::launcher_sound(3);},GameOptionsMenuLayout::Center);
    style_button(duck_button,true,false,true);
    // The duck's own call replaces the generic confirm beep.
    duck_button->set_event_callback([](const Event& e) {
        if(e.type==EventType::Focus && std::get<EventFocus>(e.variant).active)dq::launcher_sound(0);
        return false;
    });
    place(duck_button,50,610,185,185);duck_button->set_left(50,Unit::Percent);
    duck_button->set_navigation_name("launcher-duck");
    duck_button->set_nav_manual(NavDirection::Up,motion_button->get_id());
    duck_button->set_pointer_events(PointerEvents::Auto);
    duck_button->set_translate_2D(-50,0,Unit::Percent);duck_button->set_border_radius(100);duck_button->set_background_color({26,72,167,255});
    emblem=art(context,duck_button,"duck");place(emblem,25,25,130,130);
    halo=art(context,title_layer,"halo");place(halo,50,570,265,265);halo->set_left(50,Unit::Percent);halo->set_translate_2D(-50,0,Unit::Percent);halo->set_opacity(.55);
    quack=label(context,title_layer,"QUACK!",58,gold,comic_font);place(quack,50,600,340,90);quack->set_left(50,Unit::Percent);quack->set_translate_2D(-50,0,Unit::Percent);quack->set_text_align(TextAlign::Center);quack->set_opacity(0);
    press_start=context.create_element<GameOption>(title_layer,"PRESS START / ENTER",[]{show_title(false);},GameOptionsMenuLayout::Center);
    press_start->set_navigation_name("launcher-continue");
    press_start->set_nav_manual(NavDirection::Up,duck_button->get_id());
    duck_button->set_nav_manual(NavDirection::Down,press_start->get_id());
    style_button(press_start,true);place(press_start,50,875,620,95);press_start->set_left(50,Unit::Percent);press_start->set_translate_2D(-50,0,Unit::Percent);
    press_start->set_pointer_events(PointerEvents::Auto);
    press_start->set_justify_content(JustifyContent::Center);press_start->set_background_color(gold);press_start->get_label()->set_color({11,24,58,255});
    press_start->hover_style.set_background_color({255,218,82,255});press_start->focus_style.set_background_color({255,218,82,255});
    press_start->get_label()->set_font_size(50);press_start->apply_styles();

    info_layer=context.create_element<Element>(root);place(info_layer,0,0,100,100,Unit::Percent);info_layer->set_pointer_events(PointerEvents::None);
    small_logo=art(context,info_layer,"logo");place(small_logo,7,230,650,277);small_logo->set_left(7,Unit::Percent);
    auto* name=label(context,info_layer,"DONALD DUCK: GOIN' QUACKERS",22,gold,mono_font);game_name=name;place(name,9,525,600,40);name->set_left(9,Unit::Percent);
    profile=label(context,info_layer,"",24,white,mono_font);place(profile,9,590,600,225);profile->set_left(9,Unit::Percent);
    profile->set_white_space(WhiteSpace::Preline);profile->set_background_color(panel);profile->set_border_color(line);
    profile->set_border_width(1);profile->set_border_radius(20);profile->set_padding(25);profile->set_line_height(40);

    const auto& game=supported_games.front();
    game_options=menu->init_game_options_menu(game.game_id,game.mod_game_id,game.display_name,game.thumbnail_bytes,GameOptionsMenuLayout::Left);
    game_options->set_parent(root);game_options->unset_bottom();game_options->set_top(280);game_options->set_left(55,Unit::Percent);
    game_options->set_width(37,Unit::Percent);game_options->set_gap(20);
    annotations.clear();
    game_options->set_as_navigation_container(NavigationType::Vertical);
    game_options->set_nav_wrapping(true);
    motion_button->set_nav_manual(NavDirection::Right,sound_button->get_id());
    sound_button->set_nav_manual(NavDirection::Left,motion_button->get_id());
    auto* play=game_options->add_start_game_or_load_rom_option("SELECT GAME ROM","START GAME");style_button(play,true);
    auto play_note=annotate(context,play,"Import your USA N64 ROM","ROM");play_caption=play_note.caption;play_badge=play_note.badge;
    auto* settings=game_options->add_settings_option("RECOMP SETTINGS");style_button(settings);annotate(context,settings,"Graphics, controls, audio & launcher","CONFIG");
#ifndef __EMSCRIPTEN__
    auto* mods=game_options->add_mods_option("MODS & EXTRAS");style_button(mods);annotate(context,mods,"Manage installed game mods","MODS");
    saves_button=game_options->add_option("SAVES & BACKUPS",[]{show_saves(true);});
    style_button(saves_button);annotate(context,saves_button,"Import, export, backup history & recovery","SAVES");
#ifdef _WIN32
    updates_button=game_options->add_option("UPDATES",[]{show_updates(true);});style_button(updates_button);
    annotate(context,updates_button,"Check, download & update this installation","UPDATE");
#endif
    auto* quit=game_options->add_option("QUIT TO DESKTOP",[]{
        open_choice_prompt("Quit to desktop?","Close GoneQuackers?","Quit","Back",[]{ultramodern::quit();},[]{},ButtonStyle::Danger,ButtonStyle::Success,true);
    });style_button(quit);annotate(context,quit,"Close GoneQuackers","EXIT");
#endif
    const char* ids[]={"launcher-play","launcher-settings","launcher-mods","launcher-saves",
#ifdef _WIN32
        "launcher-updates",
#endif
        "launcher-quit"};
    auto& options=game_options->get_options();
    for(size_t i=0;i<options.size();++i) {
        options[i]->set_navigation_name(ids[i]);
        options[i]->set_nav_manual(NavDirection::Up,options[(i+options.size()-1)%options.size()]->get_id());
        options[i]->set_nav_manual(NavDirection::Down,options[(i+1)%options.size()]->get_id());
        options[i]->set_nav_manual(NavDirection::Right,sound_button->get_id());
    }
#ifndef __EMSCRIPTEN__
    saves_layer=context.create_element<Element>(root);place(saves_layer,5,150,90,760);saves_layer->set_left(5,Unit::Percent);saves_layer->set_width(90,Unit::Percent);
    saves_layer->set_background_color({5,13,39,250});saves_layer->set_border_color(line);saves_layer->set_border_width(2);saves_layer->set_border_radius(24);
    auto* save_title=label(context,saves_layer,"PLAYER SAVES",64,gold,comic_font);place(save_title,32,22,85,80);save_title->set_width(85,Unit::Percent);
    backup_details=label(context,saves_layer,"",20,white,mono_font);place(backup_details,32,115,90,295);backup_details->set_width(90,Unit::Percent);
    backup_details->set_white_space(WhiteSpace::Preline);backup_details->set_line_height(28);backup_details->set_overflow_y(Overflow::Auto);
    auto* actions=context.create_element<Element>(saves_layer);place(actions,4,430,92,295);actions->set_left(4,Unit::Percent);actions->set_width(92,Unit::Percent);
    auto make_save_action=[&](const char* text,const char* id,std::function<void()> callback) {
        auto* button=context.create_element<GameOption>(actions,text,callback,GameOptionsMenuLayout::Center);
        style_button(button,false,true);button->set_navigation_name(id);return button;
    };
    backup_previous=make_save_action("PREVIOUS BACKUP","save-previous",[]{
        if(backup_list.empty())return;backup_index=(backup_index+backup_list.size()-1)%backup_list.size();refresh_saves(false);
    });
    backup_next=make_save_action("NEXT BACKUP","save-next",[]{
        if(backup_list.empty())return;backup_index=(backup_index+1)%backup_list.size();refresh_saves(false);
    });
    backup_restore=make_save_action("RESTORE SELECTED BACKUP","save-restore",[]{
        if(dq::session::busy()||backup_list.empty())return;
        const auto chosen=backup_list[backup_index];
        open_choice_prompt("Restore this backup?","Restore all profiles from "+chosen.date+"? Progress after that backup will be rolled back. The current file is preserved separately.","Restore","Back",[chosen]{
            if(dq::session::busy())return;
            auto error=dq::save_protection::restore(chosen.id);
            backup_notice=error.empty()?"Backup restored. Start Game and choose Load Game to play.":error;refresh_saves();
        },[]{},ButtonStyle::Danger,ButtonStyle::Success,true);
    });
    backup_create=make_save_action("BACK UP CURRENT PROFILES","save-create",[]{
        if(dq::session::busy())return;auto error=dq::save_protection::backup_now();
        backup_notice=error.empty()?"Current profiles are backed up. Identical saves share one snapshot.":error;refresh_saves();
    });
    save_import=make_save_action("IMPORT SAVES","save-import",import_saves);
    save_export=make_save_action("EXPORT SAVES","save-export",export_saves);
    save_folder=make_save_action("OPEN SAVES FOLDER","save-folder",open_saves_folder);
    backup_back=make_save_action("BACK TO MENU","save-back",[]{show_saves(false);});
    std::array<GameOption*,8> save_actions={backup_previous,backup_next,backup_restore,backup_create,save_import,save_export,save_folder,backup_back};
    actions->set_as_navigation_container(NavigationType::Vertical);actions->set_nav_wrapping(true);
    for(size_t i=0;i<save_actions.size();i++) {
        place(save_actions[i],i%2?51:0,static_cast<float>(i/2)*70,49,58);save_actions[i]->set_left(i%2?51:0,Unit::Percent);save_actions[i]->set_width(49,Unit::Percent);
        save_actions[i]->set_nav_manual(NavDirection::Up,save_actions[(i+6)%8]->get_id());
        save_actions[i]->set_nav_manual(NavDirection::Down,save_actions[(i+2)%8]->get_id());
        save_actions[i]->set_nav_manual(NavDirection::Left,save_actions[i^1]->get_id());
        save_actions[i]->set_nav_manual(NavDirection::Right,save_actions[i^1]->get_id());
    }
    saves_layer->display_hide();
    dq::save_protection::init_feedback_ui();
#endif
#ifdef _WIN32
    updates_layer=context.create_element<Element>(root);place(updates_layer,5,150,90,760);updates_layer->set_left(5,Unit::Percent);updates_layer->set_width(90,Unit::Percent);
    updates_layer->set_background_color({5,13,39,250});updates_layer->set_border_color(line);updates_layer->set_border_width(2);updates_layer->set_border_radius(24);
    auto* update_title=label(context,updates_layer,"UPDATES",64,gold,comic_font);place(update_title,32,22,85,80);update_title->set_width(85,Unit::Percent);
    updates_details=label(context,updates_layer,"",24,white,body_font);place(updates_details,32,125,90,300);updates_details->set_width(90,Unit::Percent);updates_details->set_white_space(WhiteSpace::Preline);updates_details->set_line_height(32);
    updates_details->set_overflow_y(Overflow::Auto);updates_details->set_pointer_events(PointerEvents::Auto);
    auto* update_actions=context.create_element<Element>(updates_layer);place(update_actions,4,450,92,280);update_actions->set_left(4,Unit::Percent);update_actions->set_width(92,Unit::Percent);
    update_actions->set_display(Display::Flex);update_actions->set_flex_direction(FlexDirection::Column);update_actions->set_gap(12);
    auto update_action=[&](const char* text,const char* id,std::function<void()> callback) {
        auto* button=context.create_element<GameOption>(update_actions,text,callback,GameOptionsMenuLayout::Center);
        style_button(button,false,true);button->set_height(54);button->set_navigation_name(id);return button;
    };
    updates_check=update_action("CHECK FOR UPDATES","updates-check",[]{if(!dq::session::busy())dq::launcher_updates::check();});
    updates_action=update_action("DOWNLOAD UPDATE","updates-install",[]{
        if(dq::session::busy())return;
        auto state=dq::launcher_updates::state();
        if(state.phase==dq::launcher_updates::Phase::Available){dq::launcher_updates::download();return;}
        if(state.phase!=dq::launcher_updates::Phase::Ready)return;
        open_choice_prompt("Install and restart?","Install version "+state.version+" and restart the launcher? Saves, settings, mods and your imported ROM stay in their existing folders.","Install & Restart","Back",[]{
            if(dq::session::busy())return;auto error=dq::save_protection::prepare_launch();
            if(error.empty())error=dq::launcher_updates::install();
            if(error.empty())ultramodern::quit();else open_info_prompt("Update could not start",error,"Back",[]{});
        },[]{},ButtonStyle::Success,ButtonStyle::Success,true);
    });
    updates_cancel=update_action("CANCEL DOWNLOAD / CHECK","updates-cancel",[]{dq::launcher_updates::cancel();});
    updates_back=update_action("BACK TO MENU","updates-back",[]{show_updates(false);});
    std::array<GameOption*,4> update_options={updates_check,updates_action,updates_cancel,updates_back};
    update_actions->set_as_navigation_container(NavigationType::Vertical);update_actions->set_nav_wrapping(true);
    for(size_t i=0;i<update_options.size();i++) {
        update_options[i]->set_nav_manual(NavDirection::Up,update_options[(i+3)%4]->get_id());
        update_options[i]->set_nav_manual(NavDirection::Down,update_options[(i+1)%4]->get_id());
    }
    updates_action->set_nav_manual(NavDirection::Down,updates_back->get_id());
    updates_cancel->set_nav_manual(NavDirection::Up,updates_back->get_id());
    updates_layer->display_hide();
#endif
    auto* help=label(context,root,"",22,muted,"promptfont");footer=help;
    help->set_navigation_name("launcher-input-hint");
    place(help,36,1015,1250,40);
    context.set_autofocus_element(press_start);show_title(!menu_page);
    int width=0,height=0;get_window_size(width,height);resize_layout(width,height);
    previous_profile.clear();previous_status.clear();
}

void dq::update_launcher(recompui::LauncherMenu*) {
    static bool first_update = true;
    if (first_update) { dq::startup_mark("launcher first frame"); first_update = false; }
    using namespace recompui;
    if (!title_layer) return;
    ProfileSample sample;
    static int last_busy=-1;
    const bool busy=dq::session::busy()||dq::launcher_updates::busy();
    if(last_busy!=int(busy)) {
        game_options->get_start_game_option()->set_enabled(!busy);
        if(saves_button)saves_button->set_enabled(!busy);
        if(last_busy==1&&!busy&&!saves_page&&!updates_page){pending_focus=game_options->get_start_game_option();focus_delay=2;}
        last_busy=int(busy);
    }
#ifdef _WIN32
    auto update_state=dq::launcher_updates::state();using Phase=dq::launcher_updates::Phase;
    static std::string previous_update;
    auto update_text="INSTALLED VERSION: "+recomp::get_project_version().to_string()+"\n\n"+
        (update_state.message.empty()?"Check for newer Windows builds published on GitHub. Downloads start only when you choose them.":update_state.message);
    if(!update_state.version.empty()&&update_state.phase!=Phase::UpToDate)update_text+="\n\nUPDATE: "+update_state.version+(update_state.prerelease?" (test release)":"");
    update_text+="\n\nSaves and settings are kept separately. Application updates preserve player data.";
    if(update_text!=previous_update){updates_details->set_text(update_text);previous_update=update_text;}
    static int previous_phase=-1;
    if(previous_phase!=int(update_state.phase)) {
        updates_check->set_enabled(!dq::launcher_updates::busy());
        updates_cancel->set_enabled(update_state.phase==Phase::Checking||update_state.phase==Phase::Downloading);
        updates_action->set_enabled(update_state.phase==Phase::Available||update_state.phase==Phase::Ready);
        updates_action->set_title(update_state.phase==Phase::Ready?"INSTALL & RESTART":"DOWNLOAD UPDATE");
        auto* next_action=update_state.phase==Phase::Available||update_state.phase==Phase::Ready?updates_action:
            dq::launcher_updates::busy()?updates_cancel:updates_back;
        updates_check->set_nav_manual(NavDirection::Down,next_action->get_id());
        updates_back->set_nav_manual(NavDirection::Up,dq::launcher_updates::busy()?updates_cancel->get_id():
            next_action==updates_action?updates_action->get_id():updates_check->get_id());
        updates_back->set_nav_manual(NavDirection::Down,dq::launcher_updates::busy()?updates_cancel->get_id():updates_check->get_id());
        if(updates_page) {
            pending_focus=dq::launcher_updates::busy()?updates_cancel:
                update_state.phase==Phase::Available||update_state.phase==Phase::Ready?updates_action:updates_check;
            focus_delay=2;
        }
        previous_phase=int(update_state.phase);
    }
#endif
    std::string hint=get_cont_active()?"D-PAD / STICK Move    ":"ARROWS Move    ";
    hint+=get_menu_action_hint(MenuAction::Accept)+" Select    ";
    hint+=get_menu_action_hint(get_cont_active()?MenuAction::Back:MenuAction::Toggle)+" Back    ";
    if(!saves_page&&!updates_page)hint+=get_menu_action_hint(MenuAction::Apply)+" Title / Menu";
    if(!compact_layout&&!get_cont_active())hint+="    F11 Fullscreen";
    if(hint!=previous_hint){footer->set_text(hint);previous_hint=hint;}
    const double time=now();
    static double previous=time, animation_time=0;
    const double elapsed=time-previous;previous=time;
    int width=0,height=0;get_window_size(width,height);static int last_width=0,last_height=0;
    if(width!=last_width || height!=last_height){resize_layout(width,height);last_width=width;last_height=height;}
    // Visibility and layout settle after the page switch. Defer focus just as
    // the frontend's game-mode menu does, so the first Enter reaches Press Start.
    if(pending_focus && --focus_delay<=0) {
        if(pending_focus->focus())pending_focus=nullptr;
        else focus_delay=1;
    }
    const bool motion=launcher_motion_enabled();
    static int previous_motion=-1;
    if(motion) {
        // Do not jump when returning from settings or after a long stall.
        animation_time+=std::min(elapsed,.05);
    }
    if(motion || previous_motion!=int(motion) || animation_layout_dirty) {
        sample.advanced=true;
        const double t=animation_time;
        for(auto& item:sky) {
            if(item.type==0) {
                const float span=logical_width+item.size+200;
                float x=std::fmod(item.x/1920.f*logical_width+static_cast<float>(t)*item.speed+item.size+100,span)-item.size-100;
                item.element->set_translate_2D(x,0);
            } else if(item.type==1) {
                item.element->set_rotation(static_cast<float>(t*3+item.x));
            }
            // Small star specks stay static; moving their 24 transforms each
            // frame costs more than the barely visible drift contributes.
        }
        if(title_page) {
            title_logo_art->set_translate_2D(0,std::sin(t*1.4)*10);
            halo->set_rotation(static_cast<float>(t*12));
            emblem->set_translate_2D(0,std::sin(t*2.4)*5);
        }
        previous_motion=int(motion);animation_layout_dirty=false;
    }
    const double burst=time-burst_at;
    static bool burst_visible=false;
    if(title_page && burst>=0 && burst<.85) {
        quack->set_opacity(static_cast<float>(1-burst/.85));
        quack->set_translate_2D(-50,-static_cast<float>(burst)*100.f/90.f*100.f,Unit::Percent);
        burst_visible=true;
    } else if(burst_visible) { quack->set_opacity(0);burst_visible=false; }
    // ROM/config/controller text is not animation. Poll four times per second,
    // and only change labels when the underlying value actually changes.
    static double status_at=-100;
    if(time-status_at<.25)return;
    status_at=time;
    int pads=0;for(int i=0;i<SDL_NumJoysticks();i++)if(SDL_IsGameController(i))pads++;
    const bool valid=recomp::is_rom_valid(supported_games.front().game_id);
    std::string state=std::string(valid?"GAME READY":"SELECT YOUR ROM")+"   |   "+(pads?"CONTROLLER CONNECTED":"KEYBOARD READY");
    if(state!=previous_status){
        status->set_text(state);previous_status=state;
        play_caption->set_text(valid?"Choose your save inside the game":"Import your USA N64 ROM");
        play_badge->set_text(valid?"PLAY":"ROM");
    }
    auto graphics=ultramodern::renderer::get_graphics_config();
    std::string res=graphics.res_option==ultramodern::renderer::Resolution::Original?"Original 240p":graphics.res_option==ultramodern::renderer::Resolution::Original2x?"Original 2x":"Match display";
    std::string fps=graphics.rr_option==ultramodern::renderer::RefreshRate::Display?"Display refresh":graphics.rr_option==ultramodern::renderer::RefreshRate::Manual?std::to_string(graphics.rr_manual_value)+" FPS":"Original";
    bool bars=std::get<uint32_t>(config::get_graphics_config().get_option_value("letterbox_bars"))!=0;
    const char* aspect=graphics.ar_option==ultramodern::renderer::AspectRatio::Original?"Original 4:3":graphics.ar_option==ultramodern::renderer::AspectRatio::Manual?"16:9":"Expand";
    std::string details="DISPLAY PROFILE\nResolution:  "+res+"\nFramerate:   "+fps+"\nAspect:      "+aspect+"\nBars:        "+(bars?"Hidden":"Original");
    if(compact_layout)details="DISPLAY PROFILE\n"+res+" / "+fps+"\n"+aspect+" / "+(bars?"Bars hidden":"Original bars");
    if(details!=previous_profile){profile->set_text(details);previous_profile=details;}
    static int last_motion=-1,last_sound=-1;
    if(last_motion!=int(motion)){motion_button->set_title(motion?"ANIMATION ON":"ANIMATION OFF");last_motion=int(motion);}
    bool sounds=launcher_sounds_enabled();
    if(last_sound!=int(sounds)){sound_button->set_title(sounds?"SFX ON":"SFX OFF");last_sound=int(sounds);}
}
