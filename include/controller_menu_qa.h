#pragma once
// Opt-in integration regression for the real SDL -> RmlUi -> session flow.
// Each embedded process owns a virtual pad. Only an explicitly marked portable
// QA folder is accepted; normal builds never attach or drive a test controller.
// Backup navigation exercises safe focus, creation, restore cancellation and Back.
// Transfer actions use private QA paths; the update check uses an empty release fixture.
#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompinput/profiles.h"
#include "session_host.h"
#include "launcher_updates.h"
#include "elements/ui_modal.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <vector>

namespace dq::menu_qa {
inline bool enabled=false;
inline std::atomic_int result{0};
#ifdef _WIN32
inline SDL_Joystick* pad=nullptr;
inline std::atomic_int request{-1};
inline int held=-1;
inline Uint64 released_at=0, began=0, ready_at=0, phase_at=0;
inline size_t phase=0;
struct Step { const char* label; std::function<bool()> ready; int button; };
inline std::vector<Step> steps;
inline double rumble_before=0;
inline bool initialized=false;
inline size_t recovery_before=0;
inline size_t recovery_copies() {
    const std::filesystem::path folder="saves/backups/controllerpak_1/replaced";
    size_t count=0;
    if(std::filesystem::is_directory(folder))
        for(const auto& file:std::filesystem::directory_iterator(folder))if(file.is_regular_file())++count;
    return count;
}
inline void fail(const char* message) {
    if(result.exchange(1)==0)std::fprintf(stderr,"MENU_CHECK_FAIL phase=%zu %s\n",phase,message);
    ultramodern::quit();
}
inline void configure(int argc,char** argv) {
    for(int i=1;i<argc;++i)if(std::strcmp(argv[i],"--controller-menu-check")==0) {
        enabled=true;_putenv_s("GQ_CONTROLLER_MENU_CHECK","1");
    }
    const char* flag=std::getenv("GQ_CONTROLLER_MENU_CHECK");enabled=enabled||(flag&&std::strcmp(flag,"1")==0);
    if(!enabled)return;
    std::fprintf(stderr,"MENU_CHECK_ENABLED role=%s\n",dq::session::worker()?"worker":"host");
    std::ifstream marker("qa-only.txt");std::string value;std::getline(marker,value);
    if(!std::filesystem::is_regular_file("portable.txt")||value!="GQ_CONTROLLER_MENU_TEST")
        throw std::runtime_error("Controller menu test requires an explicitly marked portable QA folder");
}
inline void attach() {
    if(!enabled)return;
    if(SDL_NumJoysticks()!=0)throw std::runtime_error("Controller menu test requires no other controllers");
    SDL_VirtualJoystickDesc desc{};desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;
    desc.axis_mask=(1u<<SDL_CONTROLLER_AXIS_MAX)-1;desc.button_mask=(1u<<SDL_CONTROLLER_BUTTON_MAX)-1;
    desc.name="GoneQuackers Controller Menu Regression";
    int index=SDL_JoystickAttachVirtualEx(&desc);pad=index>=0?SDL_JoystickOpen(index):nullptr;
    if(!pad)throw std::runtime_error("Could not attach controller menu test pad");
    SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
    SDL_JoystickSetVirtualAxis(pad,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
    began=SDL_GetTicks64();phase_at=began;
}
inline void tick() {
    if(!enabled||!pad)return;
    Uint64 now=SDL_GetTicks64();
    if(now-began>120000){fail("overall timeout");return;}
    if(held>=0&&now>=released_at){SDL_JoystickSetVirtualButton(pad,held,0);held=-1;}
    if(held>=0)return;
    int next=request.exchange(-1);
    if(next>=0){held=next;SDL_JoystickSetVirtualButton(pad,next,1);released_at=now+90;}
    else if(next==-2){SDL_Event e{};e.type=SDL_MOUSEMOTION;e.motion.x=4;e.motion.y=4;e.motion.xrel=1;SDL_PushEvent(&e);}
    else if(next==-3){SDL_Event e{};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_DOWN;e.key.keysym.scancode=SDL_SCANCODE_DOWN;SDL_PushEvent(&e);e.type=SDL_KEYUP;SDL_PushEvent(&e);}
}
inline Rml::Element* focused() {auto* c=Rml::GetContext("main");return c?c->GetFocusElement():nullptr;}
inline bool focus(const char* id){auto* e=focused();return e&&e->GetAttribute<Rml::String>("data-menu-name","")==id;}
inline bool option(const char* id){for(auto* e=focused();e;e=e->GetParentNode())if(e->GetAttribute<Rml::String>("data-menu-name","")==std::string("option-")+id)return true;return false;}
inline bool config_open(){return recompui::is_context_shown(recompui::config::get_config_context_id());}
inline bool tab(const char* id){return config_open()&&recompui::config::get_config_modal()->get_active_tab_id()==id;}
inline double rumble(){return std::get<double>(recompui::config::get_general_config().get_option_value("rumble_strength"));}
inline void setup_steps() {
    using namespace recompui;
    constexpr int A=SDL_CONTROLLER_BUTTON_A,B=SDL_CONTROLLER_BUTTON_B,U=SDL_CONTROLLER_BUTTON_DPAD_UP;
    constexpr int D=SDL_CONTROLLER_BUTTON_DPAD_DOWN,L=SDL_CONTROLLER_BUTTON_DPAD_LEFT,R=SDL_CONTROLLER_BUTTON_DPAD_RIGHT;
    constexpr int LB=SDL_CONTROLLER_BUTTON_LEFTSHOULDER,RB=SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,S=SDL_CONTROLLER_BUTTON_START,V=SDL_CONTROLLER_BUTTON_BACK;
    auto add=[](const char* label,std::function<bool()> ready,int button){steps.push_back({label,std::move(ready),button});};
    if(dq::session::worker()) {
        add("worker started",[]{return ultramodern::is_game_started()&&!config_open();},V);
        add("View opens settings",[]{return tab("general");},U);
        add("Up reaches session action",[]{return focus("settings-leave");},A);
        add("Return defaults to Cancel",[]{return is_prompt_open()&&focus("prompt-cancel");},B);
        add("B cancels Return",[]{return config_open()&&!is_prompt_open();},U);
        add("session action remains reachable",[]{return focus("settings-leave");},A);
        add("Return confirmation reopened",[]{return is_prompt_open()&&focus("prompt-cancel");},L);
        add("explicit Return selected",[]{return focus("prompt-confirm");},A);
        add("worker return requested",[]{return true;},-1);
        return;
    }
    rumble_before=rumble();
    recovery_before=recovery_copies();
    add("title default focus",[]{return focus("launcher-continue");},U);
    add("Up reaches title duck",[]{return focus("launcher-duck");},A);
    add("duck activation keeps title focus",[]{return focus("launcher-duck");},U);
    add("Up reaches animation control",[]{return focus("launcher-motion");},R);
    add("Right reaches SFX control",[]{return focus("launcher-sfx");},D);
    add("Down returns to duck",[]{return focus("launcher-duck");},D);
    add("Down returns to Continue",[]{return focus("launcher-continue");},S);
    add("Start opens main page",[]{return focus("launcher-play");},R);
    add("main page header route",[]{return focus("launcher-sfx");},D);
    add("header returns to Play",[]{return focus("launcher-play");},D);
    add("Down selects settings",[]{return focus("launcher-settings");},A);
    add("A opens General",[]{return tab("general");},D);
    add("Down reaches rumble slider",[]{return option("rumble_strength");},R);
    add("Right increments slider",[]{return rumble()>rumble_before;},L);
    add("Left restores slider",[]{return rumble()==rumble_before;},RB);
    add("RB selects Controls",[]{return tab("controls");},RB);
    add("RB selects Graphics",[]{return tab("graphics");},D);
    add("Graphics first row",[]{return option("res_option");},D);
    add("Graphics downsampling row",[]{return option("ds_option");},D);
    add("Graphics aspect row",[]{return option("ar_option");},R);
    add("aspect edit is pending",[]{return config::get_graphics_config().is_dirty();},S);
    add("Start applies Graphics",[]{return tab("graphics")&&!config::get_graphics_config().is_dirty();},RB);
    add("shoulder reaches Sound",[]{return tab("sound");},LB);
    add("LB returns to Graphics",[]{return tab("graphics");},D);
    add("Graphics row after return",[]{return option("res_option");},D);
    add("downsampling after return",[]{return option("ds_option");},D);
    add("aspect after return",[]{return option("ar_option");},L);
    add("second aspect edit pending",[]{return config::get_graphics_config().is_dirty();},RB);
    add("tab change asks Apply/Discard",[]{return is_prompt_open()&&focus("prompt-cancel");},A);
    add("Discard continues to Sound",[]{return tab("sound")&&!is_prompt_open();},B);
    add("B closes settings in one press",[]{return !config_open()&&focus("launcher-settings");},B);
    add("B returns to title",[]{return focus("launcher-continue");},A);
    add("A continues from title",[]{return focus("launcher-play");},D);
    add("main page settings focus restored",[]{return focus("launcher-settings");},-2);
    add("mouse motion retakes hints",[]{return !get_cont_active()&&get_cursor_visible();},-3);
    add("keyboard navigates without a switch",[]{return !get_cont_active()&&focus("launcher-mods");},D);
    add("controller reaches save backups",[]{return get_cont_active()&&focus("launcher-saves");},A);
    add("save manager defaults to Back",[]{return focus("save-back");},U);
    add("Export Saves is reachable",[]{return focus("save-export");},A);
    add("export creates a portable pak file",[]{return focus("save-export")&&std::filesystem::is_regular_file("qa-export.mpk");},L);
    add("Import Saves is reachable",[]{return focus("save-import");},A);
    add("import defaults to Back",[]{return is_prompt_open()&&focus("prompt-cancel");},A);
    add("import cancellation retains selection",[]{return !is_prompt_open()&&focus("save-import");},A);
    add("import confirmation reopens safely",[]{return is_prompt_open()&&focus("prompt-cancel");},L);
    add("explicit import selected",[]{return focus("prompt-confirm");},A);
    add("import preserves displaced profiles",[]{return !is_prompt_open()&&focus("save-import")&&recovery_copies()==recovery_before+1;},R);
    add("transfer grid moves horizontally",[]{return focus("save-export");},U);
    add("backup current profiles is reachable",[]{return focus("save-create");},A);
    add("manual backup keeps selection",[]{return focus("save-create");},L);
    add("restore selected backup is reachable",[]{return focus("save-restore");},A);
    add("restore confirmation defaults to Back",[]{return is_prompt_open()&&focus("prompt-cancel");},A);
    add("restore cancellation retains manager",[]{return !is_prompt_open()&&focus("save-restore");},A);
    add("restore confirmation reopens safely",[]{return is_prompt_open()&&focus("prompt-cancel");},L);
    add("explicit restore selected",[]{return focus("prompt-confirm");},A);
    add("restore preserves displaced pak",[]{return !is_prompt_open()&&focus("save-restore")&&recovery_copies()==recovery_before+2;},B);
    add("B returns from backups in one press",[]{return focus("launcher-saves");},D);
    add("Updates is reachable",[]{return focus("launcher-updates");},A);
    add("Updates defaults to Back",[]{return focus("updates-back");},U);
    add("Check for Updates is reachable",[]{return focus("updates-check");},A);
    if(std::filesystem::is_regular_file("qa-releases.json")) {
        add("newer fixture offers Download Update",[]{return focus("updates-install")&&dq::launcher_updates::state().phase==dq::launcher_updates::Phase::Available;},A);
        add("verified download offers Install Restart",[]{return focus("updates-install")&&dq::launcher_updates::state().phase==dq::launcher_updates::Phase::Ready;},D);
        add("Ready navigation skips disabled Cancel",[]{return focus("updates-back");},U);
        add("Up returns to Install Restart",[]{return focus("updates-install");},A);
        add("install confirmation defaults to Back",[]{return is_prompt_open()&&focus("prompt-cancel");},A);
        add("cancelled install keeps verified update",[]{return !is_prompt_open()&&focus("updates-install")&&dq::launcher_updates::state().phase==dq::launcher_updates::Phase::Ready;},B);
    }else add("explicit check handles no newer published build",[]{return focus("updates-check")&&dq::launcher_updates::state().phase==dq::launcher_updates::Phase::UpToDate;},B);
    add("B returns from Updates",[]{return focus("launcher-updates");},D);
    add("controller reaches Quit",[]{return get_cont_active()&&focus("launcher-quit");},A);
    add("Quit defaults to Back",[]{return is_prompt_open()&&focus("prompt-cancel");},A);
    add("A on Back keeps launcher open",[]{return !is_prompt_open()&&focus("launcher-quit");},D);
    add("main navigation wraps to Play",[]{return focus("launcher-play");},A);
    add("game session launched",[]{return dq::session::busy();},-1);
    add("game returned to same launcher",[]{return !dq::session::busy()&&focus("launcher-play");},-1);
}
inline void observe() {
    using namespace recompui;
    if(!enabled||!pad||result.load())return;
    if(!initialized){setup_steps();initialized=true;ready_at=SDL_GetTicks64()+400;}
    const auto now=SDL_GetTicks64();if(now<ready_at)return;
    if(phase>=steps.size())return;
    const auto& step=steps[phase];
    if(!step.ready()) {
        if(now-phase_at>25000){
            auto* f=focused();std::fprintf(stderr,"MENU_CHECK_STATE focus=%s name=%s config=%d tab=%s prompt=%d controller=%d\n",f?f->GetId().c_str():"none",f?f->GetAttribute<Rml::String>("data-menu-name","").c_str():"none",config_open(),config::get_config_modal()->get_active_tab_id().c_str(),is_prompt_open(),get_cont_active());
            fail(step.label);
        }
        return;
    }
    std::fprintf(stderr,"MENU_CHECK_CASE %s PASS\n",step.label);
    if(phase==steps.size()-1) {
        std::fprintf(stderr,dq::session::worker()?"MENU_CHECK_WORKER_UI_PASS\n":"MENU_CHECK_PASS\n");
        if(!dq::session::worker())ultramodern::quit();
        ++phase;return;
    }
    if(step.button!=-1)request=step.button;
    ++phase;phase_at=now;ready_at=now+300;
}
#else
inline void configure(int,char**){}
inline void attach(){}
inline void tick(){}
inline void observe(){}
#endif
}
