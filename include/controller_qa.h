#pragma once
// An opt-in regression through SDL's virtual gamepad and the real frontend
// event/profile path. It also verifies stock menu migration preserves custom
// bindings and gameplay controls. No ROM, save or desktop input is involved.
#include "recompinput/recompinput.h"
#include "menu_bindings.h"
#include "recompinput/input_events.h"
#include "recompinput/profiles.h"
#include "recompui/recompui.h"
#include "common/rt64_sdl_event_filter.h"
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace dq::qa {
#ifdef _WIN32
inline int check_controller(void (*create_test_window)()) {
    if (!std::filesystem::is_regular_file("portable.txt") ||
        std::filesystem::exists("saves/controllerpak_1.mpk")) {
        std::fprintf(stderr,"CONTROLLER_CHECK_FAIL use a fresh portable test folder without saves\n"); return 2;
    }
    auto require=[](bool value,const char* message){if(!value)throw std::runtime_error(message);};
    SDL_Joystick* joystick=nullptr;
    int index=-1;
    auto attach=[&]() {
        SDL_VirtualJoystickDesc desc{};
        desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
        desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;
        desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;
        desc.axis_mask=(1u<<SDL_CONTROLLER_AXIS_MAX)-1;
        desc.button_mask=(1u<<SDL_CONTROLLER_BUTTON_MAX)-1;
        desc.name="GoneQuackers Virtual Controller Regression";
        index=SDL_JoystickAttachVirtualEx(&desc);
        require(index>=0,"virtual gamepad attach failed");
        joystick=SDL_JoystickOpen(index);require(joystick!=nullptr,"virtual joystick open failed");
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_TRIGGERLEFT,-32768);
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_TRIGGERRIGHT,-32768);
    };
    auto pump=[](){SDL_PumpEvents();recompinput::handle_events();recompinput::poll_inputs();};
    auto read=[](uint16_t& buttons,float& x,float& y){recompinput::profiles::get_n64_input(0,&buttons,&x,&y);};
    try {
        require(SDL_NumJoysticks()==0,"test requires no other controllers");
        using namespace recompinput;
        auto legacy=[](int profile) {
            profiles::reset_profile_bindings(profile,InputDevice::Controller);
            profiles::set_input_binding(profile,GameInput::BACK_MENU,0,InputField::controller_digital(SDL_CONTROLLER_BUTTON_X));
            profiles::set_input_binding(profile,GameInput::APPLY_MENU,0,InputField::controller_digital(SDL_CONTROLLER_BUTTON_Y));
            profiles::set_input_binding(profile,GameInput::APPLY_MENU,1,InputField::controller_digital(SDL_CONTROLLER_BUTTON_START));
        };
        const int stock=profiles::add_input_profile("qa-stock-menu","QA old stock menu",InputDevice::Controller,false);
        const int custom=profiles::add_input_profile("qa-custom-menu","QA custom menu",InputDevice::Controller,true);
        const int edited=profiles::add_input_profile("qa-edited-menu","QA edited menu",InputDevice::Controller,false);
        legacy(stock);legacy(custom);profiles::reset_profile_bindings(edited,InputDevice::Controller);
        profiles::set_input_binding(edited,GameInput::BACK_MENU,0,InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER));
        const auto gameplay=profiles::get_input_binding(stock,GameInput::B,0);
        require(dq::upgrade_stock_menu_bindings(false),"legacy stock menu was not upgraded");
        require(profiles::get_input_binding(stock,GameInput::BACK_MENU,0)==InputField::controller_digital(SDL_CONTROLLER_BUTTON_B),"stock Back is not B");
        require(profiles::get_input_binding(stock,GameInput::APPLY_MENU,0)==InputField::controller_digital(SDL_CONTROLLER_BUTTON_START)&&profiles::get_input_binding(stock,GameInput::APPLY_MENU,1).is_empty(),"stock Apply is not Start");
        require(profiles::get_input_binding(custom,GameInput::BACK_MENU,0)==InputField::controller_digital(SDL_CONTROLLER_BUTTON_X),"custom menu binding was changed");
        require(profiles::get_input_binding(edited,GameInput::BACK_MENU,0)==InputField::controller_digital(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER),"edited binding was changed");
        require(profiles::get_input_binding(stock,GameInput::B,0)==gameplay,"gameplay binding changed during menu migration");
        require(!dq::upgrade_stock_menu_bindings(false),"menu migration is not idempotent");
        std::fprintf(stderr,"CONTROLLER_CHECK_CASE stock-menu-migration-custom-and-gameplay-preserved PASS\n");
        attach();
        require(SDL_IsGameController(index)==SDL_TRUE,"virtual device is not recognized as a gamepad");
        require(SDL_PeepEvents(nullptr,0,SDL_PEEKEVENT,SDL_CONTROLLERDEVICEADDED,SDL_CONTROLLERDEVICEADDED)>0,"startup connection event missing");
        create_test_window();
        pump();
        require(recompinput::get_detected_controller_count()==1,"startup controller was detected by SDL but not opened by the frontend");
        std::fprintf(stderr,"CONTROLLER_CHECK_CASE startup-connected PASS\n");
        SDL_Event discarded{};while(recompui::try_deque_event(discarded)){}
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_A,1);
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_START,1);
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_LEFTX,32767);
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_LEFTY,-32768);
        pump();
        uint16_t buttons=0;float x=0,y=0;read(buttons,x,y);
        std::fprintf(stderr,"CONTROLLER_CHECK_STATE buttons=%04x x=%.3f y=%.3f\n",buttons,x,y);
        require((buttons&0x9000)==0x9000&&x>0.9f&&y>0.9f,"buttons/stick did not reach N64 input");
        bool menu_event=false;while(recompui::try_deque_event(discarded)) {
            menu_event|=discarded.type==SDL_CONTROLLERBUTTONDOWN&&discarded.cbutton.button==SDL_CONTROLLER_BUTTON_START;
        }
        require(menu_event,"Start did not reach the launcher UI event queue");
        std::fprintf(stderr,"CONTROLLER_CHECK_CASE buttons-stick-and-menu-event PASS\n");
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_A,0);
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_START,0);
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_LEFTX,0);
        SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_LEFTY,0);
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_DPAD_LEFT,1);
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_DPAD_UP,1);
        pump();read(buttons,x,y);require(x<-0.9f&&y>0.9f,"D-pad did not move the N64 stick");
        std::fprintf(stderr,"CONTROLLER_CHECK_CASE dpad PASS\n");
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_DPAD_LEFT,0);
        SDL_JoystickSetVirtualButton(joystick,SDL_CONTROLLER_BUTTON_DPAD_UP,0);
        pump();read(buttons,x,y);require(buttons==0&&x==0&&y==0,"released input remained held");
        require(SDL_JoystickDetachVirtual(index)==0,"virtual detach failed");index=-1;
        SDL_JoystickClose(joystick);joystick=nullptr;pump();
        require(recompinput::get_detected_controller_count()==0,"disconnected controller remained assigned");
        attach();
        // The renderer chains another filter later in startup. Exercise the
        // same queue-preserving operation with a connection pending there too.
        SDL_EventFilter filter=nullptr;void* userdata=nullptr;
        SDL_GetEventFilter(&filter,&userdata);
        RT64::SetSDLEventFilterPreservingEvents(filter,userdata);
        pump();require(recompinput::get_detected_controller_count()==1,"renderer-filter connection/reconnect failed");
        std::fprintf(stderr,"CONTROLLER_CHECK_CASE release-disconnect-reconnect PASS\n");
        SDL_JoystickDetachVirtual(index);index=-1;SDL_JoystickClose(joystick);joystick=nullptr;pump();
        std::fprintf(stderr,"CONTROLLER_CHECK_PASS\n");return 0;
    } catch(const std::exception& error) {
        if(index>=0)SDL_JoystickDetachVirtual(index);
        if(joystick)SDL_JoystickClose(joystick);
        std::fprintf(stderr,"CONTROLLER_CHECK_FAIL %s (SDL: %s)\n",error.what(),SDL_GetError());return 1;
    }
}
#else
inline int check_controller(void (*)()) {
    std::fprintf(stderr,"CONTROLLER_CHECK_FAIL this virtual-controller proof targets Windows\n");
    return 2;
}
#endif
}
