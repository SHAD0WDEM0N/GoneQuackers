// Persistent Windows launcher and isolated game sessions in its client area.
// The UI/window/renderer survive Return; only the game worker ends. No shell,
// extra executable, save copying, or in-process runtime reset is involved.
// Preserve queued SDL device connections when installing the window input gate.
// Menu-requested returns are logged separately from automatic session smoke checks.
// The host validates/backups saves before a worker starts; live I/O belongs to that worker.
#include "session_host.h"
#include "save_protection.h"
#include "librecomp/game.hpp"
#include "recompui/recompui.h"
#include <atomic>
#include <mutex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <stdexcept>
#include <cstdint>
#include "recompinput/input_events.h"
#include "common/rt64_sdl_event_filter.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include "SDL.h"
#include "SDL_syswm.h"
#include "recompui/recompui.h"
#include "recompui/config.h"
#include "recompinput/profiles.h"
#include "librecomp/game.hpp"
#include "ultramodern/ultramodern.hpp"
#include "ultramodern/config.hpp"

namespace {
bool host_mode=true, worker_mode=false;
bool smoke=false, smoke_resized=false, smoke_geometry=false;
std::atomic_bool smoke_failed{false};
std::atomic_int smoke_completed{0};
ULONGLONG launched_at=0, worker_running_at=0;

HWND owner{}, viewport{};
SDL_Window* sdl_window{};
HANDLE game_process{}, game_job{}, return_event{}, quit_event{}, toggle_event{};
std::atomic_bool active{false}, launch_pending{false}, return_pending{false}, close_pending{false}, refresh_pending{false};
std::mutex request_mutex, input_mutex;
std::string requested_mode, worker_game_mode;
std::wstring token;
std::wstring graphics_api_argument;
bool returning=false;
int last_width=-1,last_height=-1;
std::string encode(const std::string& value) {
    if(value.empty())return "-";
    const char* digits="0123456789abcdef";std::string out;
    for(unsigned char c:value){out+=digits[c>>4];out+=digits[c&15];}return out;
}
std::string decode(const char* text) {
    if(std::strcmp(text,"-")==0)return {};
    std::string out;size_t length=std::strlen(text);
    if(length%2)throw std::runtime_error("Invalid game mode argument");
    auto nibble=[](char c)->int {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;throw std::runtime_error("Invalid game mode argument");};
    for(size_t i=0;i<length;i+=2)out+=static_cast<char>((nibble(text[i])<<4)|nibble(text[i+1]));return out;
}
void close_handle(HANDLE& value){if(value){CloseHandle(value);value=nullptr;}}
void release_session(){close_handle(game_process);close_handle(game_job);close_handle(return_event);close_handle(quit_event);close_handle(toggle_event);viewport=nullptr;}
void resume_launcher() {
    ultramodern::renderer::set_launcher_rendering_enabled(true);
    refresh_pending=true;
    SDL_RaiseWindow(sdl_window);
}
BOOL CALLBACK find_viewport(HWND child,LPARAM) {
    DWORD pid=0;GetWindowThreadProcessId(child,&pid);
    if(game_process && pid==GetProcessId(game_process)){viewport=child;return FALSE;}return TRUE;
}
void resize_viewport() {
    if(!viewport)EnumChildWindows(owner,find_viewport,0);
    if(!viewport)return;
    RECT rect{};GetClientRect(owner,&rect);
    int width=rect.right,height=rect.bottom;
    RECT current{};GetClientRect(viewport,&current);
    if(width>0&&height>0&&(width!=last_width||height!=last_height||current.right!=width||current.bottom!=height)) {
        SetWindowPos(viewport,nullptr,0,0,width,height,SWP_NOACTIVATE|SWP_NOZORDER);
        last_width=width;last_height=height;
    }
}
void sync_worker_focus() {
    if(!viewport)return;
    const HWND foreground=GetForegroundWindow();
    const bool focused=!returning&&IsWindowVisible(viewport)&&
        (foreground==owner||GetAncestor(foreground,GA_ROOT)==owner);
    static int previous=-1;
    // SDL's Win32 backend learns keyboard focus from WM_ACTIVATE. A child
    // viewport receives native SetFocus but is never activated as a top-level
    // window. Mirror its host's activation so held keys and mouse coordinates
    // have the same SDL focus state as event-driven menu shortcuts.
    // Clicking an embedded viewport can focus its parent without changing the
    // foreground root. Repair that handover as well as activation transitions.
    const bool repair = focused && (GetFocus()!=viewport || SDL_GetKeyboardFocus()!=sdl_window);
    if(previous!=int(focused) || repair) {
        if(repair && previous==int(focused))fprintf(stderr,"Viewport focus: repairing embedded input handover\n");
        if(focused)SetFocus(viewport);
        SendMessageW(viewport,WM_ACTIVATE,focused?WA_ACTIVE:WA_INACTIVE,0);
        fprintf(stderr,"Viewport focus: active=%d SDL=%d\n",focused,SDL_GetKeyboardFocus()==sdl_window);
        previous=int(focused);
    }
}
int event_filter(void*,SDL_Event* event) {
    static const bool trace_input=std::getenv("GQ_TRACE_GAME_INPUT")!=nullptr;
    if(trace_input&&(event->type==SDL_KEYDOWN||event->type==SDL_KEYUP)) {
        fprintf(stderr,"Session key trace: role=%s scan=%d down=%d mods=%x focus=%d\n",
            worker_mode?"game":"launcher",event->key.keysym.scancode,event->type==SDL_KEYDOWN,
            event->key.keysym.mod,SDL_GetKeyboardFocus()==sdl_window);
    }
    if(worker_mode) {
        if((event->type==SDL_KEYDOWN||event->type==SDL_KEYUP) &&
            (event->key.keysym.scancode==SDL_SCANCODE_F11 ||
             (event->key.keysym.scancode==SDL_SCANCODE_RETURN && (event->key.keysym.mod&KMOD_ALT)))) {
            if(event->type==SDL_KEYDOWN&&!event->key.repeat)SetEvent(toggle_event);
            return 0;
        }
    } else if(active.load()) {
        if(event->type==SDL_QUIT ||
            (event->type==SDL_WINDOWEVENT&&event->window.event==SDL_WINDOWEVENT_CLOSE)) {
            close_pending=true;return 0;
        }
        // Keep connection/window events alive, but don't let the retained
        // launcher's direct shortcuts (Escape, bindings, etc.) open behind the
        // game. Its queued UI-event gate alone does not cover these shortcuts.
        switch(event->type) {
        case SDL_KEYDOWN:case SDL_KEYUP:
            if(event->type==SDL_KEYDOWN&&!event->key.repeat&&
                (event->key.keysym.scancode==SDL_SCANCODE_F11||
                (event->key.keysym.scancode==SDL_SCANCODE_RETURN&&(event->key.keysym.mod&KMOD_ALT))))SetEvent(toggle_event);
            return 0;
        case SDL_TEXTINPUT:case SDL_TEXTEDITING:case SDL_MOUSEMOTION:
        case SDL_MOUSEBUTTONDOWN:case SDL_MOUSEBUTTONUP:case SDL_MOUSEWHEEL:
        case SDL_CONTROLLERBUTTONDOWN:case SDL_CONTROLLERBUTTONUP:case SDL_CONTROLLERAXISMOTION:
            return 0;
        }
    }
    return 1;
}
bool launch_worker(const std::string& mode) {
    std::wstring executable(32768,L'\0');
    DWORD length=GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
    if(!length||length>=executable.size())return false;executable.resize(length);
    token=L"GoinQuackers."+std::to_wstring(GetCurrentProcessId())+L"."+std::to_wstring(GetTickCount64());
    return_event=CreateEventW(nullptr,TRUE,FALSE,(token+L".return").c_str());
    quit_event=CreateEventW(nullptr,FALSE,FALSE,(token+L".quit").c_str());
    toggle_event=CreateEventW(nullptr,FALSE,FALSE,(token+L".toggle").c_str());
    game_job=CreateJobObjectW(nullptr,nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if(!return_event||!quit_event||!toggle_event||!game_job||
        !SetInformationJobObject(game_job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)))return false;
    RECT host_rect{};GetClientRect(owner,&host_rect);
    int sw=0,sh=0;SDL_GetWindowSize(sdl_window,&sw,&sh);
    fprintf(stderr,"Host client: %ldx%ld SDL=%dx%d\n",host_rect.right,host_rect.bottom,sw,sh);
    std::string hex=encode(mode);std::wstring wide_hex(hex.begin(),hex.end());
    std::wstring command=L"\""+executable+L"\" --game-session "+
        std::to_wstring(reinterpret_cast<uintptr_t>(owner))+L" "+token+L" "+wide_hex;
    if(smoke)command+=L" --session-smoke-worker";
    command+=graphics_api_argument;
    STARTUPINFOW startup{};startup.cb=sizeof(startup);PROCESS_INFORMATION child{};
    if(!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&startup,&child))return false;
    game_process=child.hProcess;
    if(!AssignProcessToJobObject(game_job,game_process)) {
        TerminateProcess(game_process,1);CloseHandle(child.hThread);return false;
    }
    returning=false;last_width=last_height=-1;launched_at=GetTickCount64();smoke_resized=false;
    recompui::set_external_session_active(true);
    ultramodern::renderer::set_launcher_rendering_enabled(false);
    ResumeThread(child.hThread);CloseHandle(child.hThread);
    fprintf(stderr,"Session host: launcher pid=%lu hwnd=%p; game pid=%lu\n",GetCurrentProcessId(),owner,child.dwProcessId);
    return true;
}
}

void dq::session::configure(int argc,char** argv) {
    for(int i=1;i<argc;i++) {
        if(std::strcmp(argv[i],"--graphics-api")==0&&i+1<argc) {
            const char* api=argv[i+1];
            if(std::strcmp(api,"Vulkan")==0)graphics_api_argument=L" --graphics-api Vulkan";
            else if(std::strcmp(api,"D3D12")==0)graphics_api_argument=L" --graphics-api D3D12";
            else if(std::strcmp(api,"Auto")==0)graphics_api_argument=L" --graphics-api Auto";
        }
        if(std::strcmp(argv[i],"--session-smoke")==0||std::strcmp(argv[i],"--session-smoke-worker")==0)smoke=true;
        if(std::strcmp(argv[i],"--boot")==0||std::strcmp(argv[i],"--boot-after")==0)host_mode=false;
        if(std::strcmp(argv[i],"--game-session")==0&&i+3<argc) {
            worker_mode=true;host_mode=false;
            owner=reinterpret_cast<HWND>(std::stoull(argv[++i]));
            const char* value=argv[++i];token.assign(value,value+std::strlen(value));
            worker_game_mode=decode(argv[++i]);
            return_event=OpenEventW(EVENT_MODIFY_STATE,FALSE,(token+L".return").c_str());
            quit_event=OpenEventW(SYNCHRONIZE,FALSE,(token+L".quit").c_str());
            toggle_event=OpenEventW(EVENT_MODIFY_STATE,FALSE,(token+L".toggle").c_str());
            if(!IsWindow(owner)||!return_event||!quit_event||!toggle_event)throw std::runtime_error("The launcher session is no longer available");
        }
    }
    SetEnvironmentVariableW(L"GQ_LOG_ROLE",host_mode?L"launcher":L"game");
}
bool dq::session::hosting(){return host_mode;}
bool dq::session::worker(){return worker_mode;}
bool dq::session::busy(){return active.load();}
const std::string& dq::session::game_mode(){return worker_game_mode;}
void dq::session::register_frontend() {
    if(host_mode)recompui::register_game_launch_callback([](const std::u8string&,const std::string& mode) {
        if(active.load())return;
        auto error=dq::save_protection::prepare_launch();
        if(!error.empty()) {
            recompui::open_info_prompt("Save needs attention",error,"Back",[]{});return;
        }
        bool expected=false;
        if(active.compare_exchange_strong(expected,true)) {
            std::lock_guard lock(request_mutex);requested_mode=mode;launch_pending=true;
        }
    });
}
void dq::session::window_created(SDL_Window* window) {
    sdl_window=window;
    SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS,"0");
    SDL_SysWMinfo info{};SDL_VERSION(&info.version);SDL_GetWindowWMInfo(window,&info);
    if(host_mode)owner=info.info.win.window;
    if(worker_mode) {
        HWND child=info.info.win.window;
        viewport=child;
        RECT rect{};GetClientRect(owner,&rect);
        LONG_PTR style=GetWindowLongPtrW(child,GWL_STYLE);
        // Retain the native resize style while embedding. SDL otherwise
        // constrains the client to its previous placement during resize.
        style=(style&~(WS_POPUP|WS_CAPTION))|WS_CHILD|WS_CLIPSIBLINGS|WS_THICKFRAME;
        SetWindowLongPtrW(child,GWL_STYLE,style);
        SetLastError(0);
        if(!SetParent(child,owner)&&GetLastError()!=0)throw std::runtime_error("Could not attach the game viewport");
        SetWindowPos(child,nullptr,0,0,rect.right,rect.bottom,SWP_FRAMECHANGED|SWP_NOZORDER|SWP_SHOWWINDOW);
        DWORD owner_thread=GetWindowThreadProcessId(owner,nullptr);
        AttachThreadInput(GetCurrentThreadId(),owner_thread,TRUE);
        SDL_SetWindowSize(window,rect.right,rect.bottom);
        SDL_ShowWindow(window);
        // SDL's ShowWindow may restore its original placement. Reapply the
        // embedded client bounds after showing, and verify real Win32 sizes.
        SetWindowPos(child,nullptr,0,0,rect.right,rect.bottom,SWP_NOACTIVATE|SWP_NOZORDER);
        RECT child_rect{};GetClientRect(child,&child_rect);
        fprintf(stderr,"Viewport flags: SDL=%x style=%llx\n",SDL_GetWindowFlags(window),static_cast<unsigned long long>(GetWindowLongPtrW(child,GWL_STYLE)));
        fprintf(stderr,"Viewport client: owner=%ldx%ld child=%ldx%ld\n",rect.right,rect.bottom,child_rect.right,child_rect.bottom);
        SetForegroundWindow(owner);SetFocus(child);
        sync_worker_focus();
        fprintf(stderr,"Session viewport: pid=%lu hwnd=%p parent=%p\n",GetCurrentProcessId(),child,GetParent(child));
    }
    if(host_mode||worker_mode)RT64::SetSDLEventFilterPreservingEvents(event_filter,nullptr);
}
void dq::session::tick() {
    if(worker_mode) {
        sync_worker_focus();
        RECT rect{};GetClientRect(owner,&rect);
        int width=0,height=0;SDL_GetWindowSize(sdl_window,&width,&height);
        SDL_SysWMinfo view_info{};SDL_VERSION(&view_info.version);SDL_GetWindowWMInfo(sdl_window,&view_info);
        RECT actual{};GetClientRect(view_info.info.win.window,&actual);
        if(rect.right>0&&rect.bottom>0&&(width!=rect.right||height!=rect.bottom||actual.right!=rect.right||actual.bottom!=rect.bottom)) {
            SDL_SetWindowSize(sdl_window,rect.right,rect.bottom);
            SetWindowPos(view_info.info.win.window,nullptr,0,0,rect.right,rect.bottom,SWP_NOACTIVATE|SWP_NOZORDER);
        }
        static bool focused=false;
        if(!focused&&ultramodern::is_game_started()) {
            SDL_SysWMinfo info{};SDL_VERSION(&info.version);SDL_GetWindowWMInfo(sdl_window,&info);
            SetForegroundWindow(owner);SetFocus(info.info.win.window);focused=true;
            RECT client{};GetClientRect(info.info.win.window,&client);
            fprintf(stderr,"Viewport active: owner=%ldx%ld child=%ldx%ld SDL=%dx%d focus=%p\n",rect.right,rect.bottom,client.right,client.bottom,width,height,GetFocus());
        }
        if(smoke&&!smoke_geometry) {
            RECT bounds{};GetClientRect(view_info.info.win.window,&bounds);
            if(bounds.right==rect.right&&bounds.bottom==rect.bottom&&GetParent(view_info.info.win.window)==owner) {
                smoke_geometry=true;fprintf(stderr,"SESSION_SMOKE_GEOMETRY initial=%ldx%ld parent=%p\n",bounds.right,bounds.bottom,owner);
            }
        }
        if(smoke&&ultramodern::is_game_started()) {
            if(!worker_running_at)worker_running_at=GetTickCount64();
            if(GetTickCount64()-worker_running_at>8000) {
                RECT bounds{};GetClientRect(view_info.info.win.window,&bounds);GetClientRect(owner,&rect);
                bool valid=smoke_geometry&&bounds.right==rect.right&&bounds.bottom==rect.bottom&&rect.right==900&&rect.bottom==620;
                smoke_failed=!valid;
                fprintf(stderr,"SESSION_SMOKE_WORKER %s bounds=%ldx%ld owner=%ldx%ld focus=%p\n",valid?"PASS":"FAIL",bounds.right,bounds.bottom,rect.right,rect.bottom,GetFocus());
                return_pending=true;smoke=false;
            }
        }
        if(return_pending.exchange(false)) {
            returning=true;sync_worker_focus();
            SetEvent(return_event);SDL_HideWindow(sdl_window);ultramodern::quit();
        }
        if(WaitForSingleObject(quit_event,0)==WAIT_OBJECT_0) {
            SDL_Event close{};close.type=SDL_WINDOWEVENT;close.window.event=SDL_WINDOWEVENT_CLOSE;close.window.windowID=SDL_GetWindowID(sdl_window);SDL_PushEvent(&close);
            SDL_Event quit{};quit.type=SDL_QUIT;SDL_PushEvent(&quit);
        }
        return;
    }
    if(!host_mode)return;
    if(launch_pending.exchange(false)) {
        std::string mode;{std::lock_guard lock(request_mutex);mode=requested_mode;}
        if(!launch_worker(mode)) {
            fprintf(stderr,"Session launch failed: Windows error %lu\n",GetLastError());release_session();active=false;resume_launcher();
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"GoneQuackers","The game session could not start. See the launcher log.",sdl_window);
        }
    }
    if(!game_process)return;
    if(smoke&&!smoke_resized&&GetTickCount64()-launched_at>5000) {
        // The assertion measures client bounds, not the decorated outer window.
        RECT bounds{0,0,900,620};
        AdjustWindowRectEx(&bounds,static_cast<DWORD>(GetWindowLongPtrW(owner,GWL_STYLE)),FALSE,
            static_cast<DWORD>(GetWindowLongPtrW(owner,GWL_EXSTYLE)));
        SetWindowPos(owner,nullptr,0,0,bounds.right-bounds.left,bounds.bottom-bounds.top,
            SWP_NOACTIVATE|SWP_NOZORDER);smoke_resized=true;
    }
    resize_viewport();
    if(smoke&&GetTickCount64()-launched_at>60000){smoke_failed=true;TerminateJobObject(game_job,2);}
    if(close_pending.exchange(false))SetEvent(quit_event);
    if(WaitForSingleObject(toggle_event,0)==WAIT_OBJECT_0)recompui::config::graphics::toggle_fullscreen();
    if(!returning&&WaitForSingleObject(return_event,0)==WAIT_OBJECT_0) {
        returning=true;resume_launcher();
        fprintf(stderr,"Session return: retained launcher hwnd=%p\n",owner);
    }
    if(WaitForSingleObject(game_process,0)==WAIT_OBJECT_0) {
        DWORD result=1;GetExitCodeProcess(game_process,&result);
        bool returned=returning||WaitForSingleObject(return_event,0)==WAIT_OBJECT_0;
        fprintf(stderr,"Session ended: exit=%lu returned=%d launcher hwnd=%p\n",result,returned,owner);
        release_session();active=false;
        if(smoke) {
            smoke_failed=smoke_failed||result!=0||!returned||!IsWindow(owner)||!IsWindowVisible(owner);
            smoke_completed++;
            fprintf(stderr,"SESSION_SMOKE_RETURN cycle=%d %s pid=%lu hwnd=%p\n",smoke_completed.load(),smoke_failed?"FAIL":"PASS",GetCurrentProcessId(),owner);
            if(smoke_failed||smoke_completed>=2) {
                fprintf(stderr,"SESSION_SMOKE_%s cycles=%d retained_pid=%lu retained_hwnd=%p\n",smoke_failed?"FAIL":"PASS",smoke_completed.load(),GetCurrentProcessId(),owner);
                ultramodern::quit();
            } else resume_launcher();
        } else if(returned||result!=0)resume_launcher();else ultramodern::quit();
        if(!smoke&&!returned&&result!=0)SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"GoneQuackers","The game session ended unexpectedly. See GoinQuackers-session.log.",sdl_window);
    }
}
void dq::session::handle_input() {
    if(host_mode){std::lock_guard lock(input_mutex);recompinput::handle_events();}
    else recompinput::handle_events();
}
void dq::session::ui_tick() {
    static bool smoke_preferences_written=false;
    if(smoke&&worker_mode&&!smoke_preferences_written) {
        auto& general=recompui::config::get_general_config();
        general.update_option_value("launcher_sounds",false);general.save_config();
        smoke_preferences_written=true;
    }
    const bool refreshed=refresh_pending.exchange(false);
    if(refreshed) {
        const auto window_mode=ultramodern::renderer::get_graphics_config().wm_option;
        auto notify=[](recomp::config::Config& config) {
            for(const auto& option:config.get_config_schema().options)
                config.update_option_value(option.id,config.get_option_value(option.id));
        };
        auto& general=recompui::config::get_general_config();general.load_config();notify(general);
        auto& graphics=recompui::config::get_graphics_config();
        // Filter the embedded session's window mode before load callbacks run.
        // Loading it and restoring afterward can visibly toggle the host twice.
        graphics.load_config([window_mode](nlohmann::json& data) {
            data[recompui::config::graphics::options::wm_option]=
                window_mode==ultramodern::renderer::WindowMode::Fullscreen?"Fullscreen":"Windowed";
            return true;
        });
        notify(graphics);
        auto& sound=recompui::config::get_sound_config();sound.load_config();notify(sound);
        {
            std::lock_guard lock(input_mutex);
            recompinput::profiles::load_controls_config(recomp::get_config_path()/(recompui::config::controls::id+".json"));
        }
        recompui::set_external_session_active(false);
        if(smoke) {
            bool kept=!std::get<bool>(general.get_option_value("launcher_sounds"));
            smoke_failed=smoke_failed||!kept;
            fprintf(stderr,"SESSION_SMOKE_PREFS %s\n",kept?"PASS":"FAIL");
        }
    }
    if(smoke&&host_mode&&!active.load()&&smoke_completed<2&&!smoke_failed&&!refreshed) {
        if(smoke_completed==0)SetWindowPos(owner,nullptr,0,0,1000,700,SWP_NOACTIVATE|SWP_NOZORDER);
        else {
            RECT rect{};GetClientRect(owner,&rect);
            if(rect.right!=900||rect.bottom!=620) {
                smoke_failed=true;fprintf(stderr,"SESSION_SMOKE_FAIL host changed bounds on return %ldx%ld\n",rect.right,rect.bottom);
                ultramodern::quit();return;
            }
        }
        {std::lock_guard lock(request_mutex);requested_mode={};active=true;launch_pending=true;}
    }
}
void dq::session::request_return(){
    fprintf(stderr,"Session return requested: game menu\n");return_pending=true;
}
int dq::session::exit_code(){return smoke_failed?1:0;}
void dq::session::shutdown(){release_session();}
#else
namespace {const std::string empty_mode;}
void dq::session::configure(int,char**){}
bool dq::session::hosting(){return false;}
bool dq::session::worker(){return false;}
bool dq::session::busy(){return false;}
const std::string& dq::session::game_mode(){return empty_mode;}
void dq::session::register_frontend(){
    recompui::register_game_launch_callback([](const std::u8string& game,const std::string& mode) {
        auto error=dq::save_protection::prepare_launch();
        if(!error.empty()){recompui::open_info_prompt("Save needs attention",error,"Back",[]{});return;}
        recomp::start_game(game,mode);recompui::hide_all_contexts();
    });
}
void dq::session::window_created(SDL_Window*){}
void dq::session::tick(){}
void dq::session::handle_input(){recompinput::handle_events();}
void dq::session::ui_tick(){}
void dq::session::request_return(){}
int dq::session::exit_code(){return 0;}
void dq::session::shutdown(){}
#endif
