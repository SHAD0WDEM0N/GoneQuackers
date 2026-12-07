// Donald Duck: Goin' Quackers Recompiled on RecompFrontend: its launcher (Load ROM, Start Game), settings menus, input and RT64
// render context. session_host.cpp retains the Windows launcher around isolated game sessions.
// launcher_audio.cpp streams menu music and effects through the existing SDL output.
// --qa-plan opts into isolated, state-checked game tests (game_qa.h).
// --startup-smoke measures a real launcher frame and exits without starting a game.
// --controller-check exercises SDL's virtual pad through real event/profile mappings.
// --controller-menu-check drives the complete native menu/session flow in marked QA folders.
// Save protection preserves validated pak snapshots and reports completed disk writes.
// Explicit Windows updates run in a copied helper after clean launcher shutdown.
// The natives the patches call are recomp_api.cpp, the settings config.cpp.

#include <cstdio>
#include <cstring>
#include <cassert>
#include <vector>
#include <array>
#include <string>
#include <stdexcept>
#include <cinttypes>
#include <filesystem>
#include <chrono>
#include <mutex>
#include <optional>
#include <cmath>
#include <algorithm>
#include <atomic>
#if defined(__linux__)
#include <spawn.h>
#include <unistd.h>
extern char** environ;
#endif

#ifndef __EMSCRIPTEN__
#include "nfd.h" // a browser has no native file dialogs; RecompFrontend asks the page instead
#endif

#include "ultramodern/ultra64.h"
#include "ultramodern/ultramodern.hpp"

#define SDL_MAIN_HANDLED
#ifdef _WIN32
#include "SDL.h"
#else
#include "SDL2/SDL.h"
#include "SDL2/SDL_syswm.h"
#undef None
#undef Status
#undef LockMask
#undef ControlMask
#undef Success
#undef Always
#endif

#include "recompui/recompui.h"
#include "recompui/program_config.h"
#include "recompui/renderer.h"
#include "recompui/config.h"
#include "util/file.h"
#ifdef __EMSCRIPTEN__
#include "audio_output.h"
#endif
#include "recompinput/input_events.h"
#include "recompinput/recompinput.h"
#include "recompinput/profiles.h"

#include "ddgq.h"
#include "session_host.h"
#include "save_protection.h"
#include "launcher_updates.h"
#include "launcher_audio.h"
#include "game_qa.h"
#include "graphics_qa.h"
#include "controller_qa.h"
#include "controller_menu_qa.h"
#include "startup_trace.h"
#include "librecomp/game.hpp"
#include "librecomp/mods.hpp"
#include "librecomp/helpers.hpp"
#include "recomp.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <timeapi.h>
#include "SDL_syswm.h"
#endif

#include "icon_bytes.h"
#if defined(__linux__)
#include "window_icon_bmp.h"
#endif

const std::string version_string = "0.1.23";

template<typename... Ts>
void exit_error(const char* str, Ts ...args) {
    ((void)fprintf(stderr, str, args), ...);
    assert(false);
    ultramodern::error_handling::quick_exit(__FILE__, __LINE__, __FUNCTION__);
}

ultramodern::gfx_callbacks_t::gfx_data_t create_gfx() {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS4_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS5_RUMBLE, "1");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");

    // Emscripten's SDL2 is built without haptics, and asking for them there fails the whole call, gamepads with it.
#ifdef __EMSCRIPTEN__
    const Uint32 sdl_subsystems = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK;
#else
    const Uint32 sdl_subsystems = SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK | SDL_INIT_HAPTIC;
#endif
    if (SDL_Init(sdl_subsystems) < 0) {
        exit_error("Failed to initialize SDL2: %s\n", SDL_GetError());
    }

    dq::menu_qa::attach();
    fprintf(stdout, "SDL Video Driver: %s\n", SDL_GetCurrentVideoDriver());
    const int controllers = SDL_NumJoysticks();
    fprintf(stderr, "Controller discovery: devices=%d\n", controllers);
    for (int i=0;i<controllers;i++) {
        const char* name=SDL_JoystickNameForIndex(i);
        fprintf(stderr,"Controller discovery: index=%d gamepad=%d name=%s\n",
            i,SDL_IsGameController(i),name?name:"unnamed");
    }
    return {};
}

// The game is one player's: port 1 has a controller, any pad or the keyboard, with a pak in it. The game reads the
// controllers' status for a pak before it opens its Controller Pak save (the runtime's, librecomp/src/pak.cpp), and with none
// it waits on the save slots' screen for good. ultramodern reports a pak for any Pak but None, and RumblePak is the
// only other it has.
ultramodern::input::connected_device_info_t get_connected_device_info(int controller_num) {
    if (recompinput::players::is_single_player_mode() || recompinput::players::get_player_is_assigned(controller_num)) {
        if (controller_num == 0) {
            return ultramodern::input::connected_device_info_t{
                .connected_device = ultramodern::input::Device::Controller,
                .connected_pak = ultramodern::input::Pak::RumblePak,
            };
        }
    }

    return ultramodern::input::connected_device_info_t{
        .connected_device = ultramodern::input::Device::None,
        .connected_pak = ultramodern::input::Pak::None,
    };
}

SDL_Window* window;
// --window <w>x<h>: the size the window opens at.
static int window_width = 1280;
static int window_height = 720;
static bool window_size_override = false;
static bool launcher_menu_on_start = false;
static bool startup_smoke = false;
static std::atomic<double> startup_smoke_deadline{0};
static std::atomic_bool return_to_launcher_requested{false};

// The runtime is single-session. Re-enter it in a clean process only after its
// shutdown path has joined the game/event/save threads. Never replay --boot/input.
static bool reopen_launcher() {
    std::string window_arguments = window_size_override ?
        " --window " + std::to_string(window_width) + "x" + std::to_string(window_height) : "";
#ifdef _WIN32
    std::wstring executable(32768, L'\0');
    DWORD length=GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
    if(length==0 || length>=executable.size())return false;
    executable.resize(length);
    std::wstring command=L"\""+executable+L"\" --launcher-menu";
    command.append(window_arguments.begin(),window_arguments.end());
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION process{};
    if(!CreateProcessW(executable.c_str(),command.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&startup,&process)) {
        fprintf(stderr,"Return to launcher failed: Windows error %lu\n",GetLastError());return false;
    }
    fprintf(stderr,"Return to launcher: started process %lu after save shutdown\n",process.dwProcessId);
    CloseHandle(process.hThread);CloseHandle(process.hProcess);return true;
#elif defined(__linux__)
    std::array<char,4096> buffer{};
    ssize_t length=readlink("/proc/self/exe",buffer.data(),buffer.size()-1);
    if(length<=0 || static_cast<size_t>(length)>=buffer.size()-1)return false;
    std::string executable(buffer.data(),static_cast<size_t>(length));
    std::string dimensions=std::to_string(window_width)+"x"+std::to_string(window_height);
    char* arguments[]={executable.data(),const_cast<char*>("--launcher-menu"),
        window_size_override?const_cast<char*>("--window"):nullptr,
        window_size_override?dimensions.data():nullptr,nullptr};
    pid_t child{};
    int result=posix_spawn(&child,executable.c_str(),nullptr,nullptr,arguments,environ);
    if(result!=0){fprintf(stderr,"Return to launcher failed: %s\n",strerror(result));return false;}
    fprintf(stderr,"Return to launcher: started process %d after save shutdown\n",child);return true;
#else
    return false;
#endif
}


ultramodern::renderer::WindowHandle create_window(ultramodern::gfx_callbacks_t::gfx_data_t) {
    uint32_t flags = SDL_WINDOW_RESIZABLE;

#if defined(__APPLE__)
    flags |= SDL_WINDOW_METAL;
#elif defined(RT64_SDL_WINDOW_VULKAN)
    flags |= SDL_WINDOW_VULKAN;
#endif

    if(dq::session::worker())flags|=SDL_WINDOW_HIDDEN|SDL_WINDOW_BORDERLESS|SDL_WINDOW_SKIP_TASKBAR;
    window = SDL_CreateWindow(std::string{ dq::program_name }.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        window_width, window_height, flags);
    if (window == nullptr) {
        exit_error("Failed to create window: %s\n", SDL_GetError());
    }

#if defined(__linux__)
    // On Windows SDL gives the window the executable's icon (icons/app.rc). Elsewhere the window has none until it is
    // given one: icons/icon.bmp, built in (CMakeLists.txt; tools/icon.py makes it).
    if (SDL_Surface* icon = SDL_LoadBMP_RW(SDL_RWFromConstMem(window_icon_bmp, (int)window_icon_bmp_size), 1)) {
        SDL_SetWindowIcon(window, icon);
        SDL_FreeSurface(icon);
    }
#endif

    dq::session::window_created(window);
    dq::startup_mark("window created");

    SDL_SysWMinfo wmInfo;
    SDL_VERSION(&wmInfo.version);
    SDL_GetWindowWMInfo(window, &wmInfo);

#if defined(_WIN32)
    return ultramodern::renderer::WindowHandle{ wmInfo.info.win.window, GetCurrentThreadId() };
#elif defined(__linux__) || defined(__ANDROID__) || defined(__EMSCRIPTEN__)
    // In a browser the window is the page's canvas, sized by the page.
    return ultramodern::renderer::WindowHandle{ window };
#elif defined(__APPLE__)
    SDL_MetalView view = SDL_Metal_CreateView(window);
    return ultramodern::renderer::WindowHandle{ wmInfo.info.cocoa.window, SDL_Metal_GetLayer(view) };
#else
    static_assert(false && "Unimplemented");
#endif
}

void update_gfx(void*) {
    if (startup_smoke) {
        const double deadline = startup_smoke_deadline.load();
        const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (deadline > 0 && now > deadline) {
            dq::startup_mark("STARTUP_SMOKE_PASS");
            startup_smoke_deadline = -1;
            ultramodern::quit();
        }
    }
    dq::qa::tick();
    dq::menu_qa::tick();
    dq::session::tick();
    dq::launcher_audio::set_active(!dq::session::busy()&&!ultramodern::is_game_started());
    dq::session::handle_input();
}

static SDL_AudioCVT audio_convert;
static SDL_AudioDeviceID audio_device = 0;

// Samples come in at the game's rate and go out at the device's, both stereo floats.
static uint32_t sample_rate = 48000;
static uint32_t output_sample_rate = 48000;
constexpr uint32_t input_channels = 2;
static uint32_t output_channels = 2;

// A few frames of each buffer are repeated at the start of the next, so the resampler has context across buffers,
// and the frames they turn into are dropped again.
constexpr uint32_t duplicated_input_frames = 4;
static uint32_t discarded_output_frames;

constexpr uint32_t bytes_per_frame = input_channels * sizeof(float);

// The page plays through N64Recomp-browser's audio output (frontend/audio_output.h), not SDL's queue: Emscripten's
// SDL2 plays from the page's thread, where WebGPU's work runs, and its sound broke up whenever that thread was busy.
// Both take and count whole output frames.
#ifdef __EMSCRIPTEN__
static uint64_t get_queued_audio_bytes() {
    return uint64_t(n64recomp_browser::audio::queued_frames()) * output_channels * sizeof(float);
}

static void queue_audio(const float* samples, uint32_t byte_count) {
    n64recomp_browser::audio::queue(samples, byte_count / (output_channels * sizeof(float)));
}
#else
static uint64_t get_queued_audio_bytes() {
    return SDL_GetQueuedAudioSize(audio_device);
}

static void queue_audio(const float* samples, uint32_t byte_count) {
    SDL_QueueAudio(audio_device, samples, byte_count);
}
#endif

void queue_samples(int16_t* audio_data, size_t sample_count) {
    dq::launcher_audio::set_active(false);
    static std::vector<float> swap_buffer;
    static std::array<float, duplicated_input_frames * input_channels> duplicated_sample_buffer;

    size_t resampled_sample_count = sample_count + duplicated_input_frames * input_channels;
    size_t max_sample_count = std::max(resampled_sample_count, resampled_sample_count * audio_convert.len_mult);
    if (max_sample_count > swap_buffer.size()) {
        swap_buffer.resize(max_sample_count);
    }

    for (size_t i = 0; i < duplicated_input_frames * input_channels; i++) {
        swap_buffer[i] = duplicated_sample_buffer[i];
    }

    // The game's samples are 16-bit, its channels in order; the Sound tab's main volume scales them.
    float cur_main_volume = recompui::config::sound::get_main_volume() / 100.0f;
    for (size_t i = 0; i < sample_count; i += input_channels) {
        swap_buffer[i + 0 + duplicated_input_frames * input_channels] = audio_data[i + 0] * (1.0f / 32768.0f) * cur_main_volume;
        swap_buffer[i + 1 + duplicated_input_frames * input_channels] = audio_data[i + 1] * (1.0f / 32768.0f) * cur_main_volume;
    }

    assert(sample_count > duplicated_input_frames * input_channels);
    for (size_t i = 0; i < duplicated_input_frames * input_channels; i++) {
        duplicated_sample_buffer[i] = swap_buffer[i + sample_count];
    }

    audio_convert.buf = reinterpret_cast<Uint8*>(swap_buffer.data());
    audio_convert.len = (sample_count + duplicated_input_frames * input_channels) * sizeof(swap_buffer[0]);

    if (SDL_ConvertAudio(&audio_convert) < 0) {
        printf("Error using SDL audio converter: %s\n", SDL_GetError());
        throw std::runtime_error("Error using SDL audio converter");
    }

    uint64_t cur_queued_microseconds = get_queued_audio_bytes() / (output_channels * sizeof(float)) * 1000000 / output_sample_rate;
    uint32_t num_bytes_to_queue = audio_convert.len_cvt - output_channels * discarded_output_frames * sizeof(swap_buffer[0]);
    float* samples_to_queue = swap_buffer.data() + output_channels * discarded_output_frames / 2;

    // With more than 100 ms queued (the window was dragged, a slow boot), drop samples to catch up, whole frames only:
    // SDL's queue is a byte stream, so a part of one would put every sample queued after it out of step, read as noise.
    uint32_t skip_factor = cur_queued_microseconds / 100000;
    if (skip_factor != 0) {
        uint32_t skip_ratio = 1 << skip_factor;
        uint32_t output_frame_bytes = output_channels * sizeof(swap_buffer[0]);
        num_bytes_to_queue = num_bytes_to_queue / skip_ratio / output_frame_bytes * output_frame_bytes;
        for (size_t i = 0; i < num_bytes_to_queue / (output_channels * sizeof(swap_buffer[0])); i++) {
            samples_to_queue[2 * i + 0] = samples_to_queue[2 * skip_ratio * i + 0];
            samples_to_queue[2 * i + 1] = samples_to_queue[2 * skip_ratio * i + 1];
        }
    }

    queue_audio(samples_to_queue, num_bytes_to_queue);
}

// What osAiGetLength reads: the frames queued, less a retrace's worth, so that the game makes enough to cover a late
// one.
size_t get_frames_remaining() {
    constexpr float buffer_offset_frames = 1.0f;
    uint64_t buffered_byte_count = get_queued_audio_bytes();
    buffered_byte_count = buffered_byte_count * 2 * sample_rate / output_sample_rate / output_channels;
    uint32_t frames_per_vi = (sample_rate / 60);
    if (buffered_byte_count > (buffer_offset_frames * bytes_per_frame * frames_per_vi)) {
        buffered_byte_count -= (buffer_offset_frames * bytes_per_frame * frames_per_vi);
    }
    else {
        buffered_byte_count = 0;
    }
    return static_cast<uint32_t>(buffered_byte_count / bytes_per_frame);
}

void update_audio_converter() {
    if (SDL_BuildAudioCVT(&audio_convert, AUDIO_F32, input_channels, sample_rate, AUDIO_F32, output_channels, output_sample_rate) < 0) {
        printf("Error creating SDL audio converter: %s\n", SDL_GetError());
        throw std::runtime_error("Error creating SDL audio converter");
    }
    discarded_output_frames = duplicated_input_frames * output_sample_rate / sample_rate;
}

void set_frequency(uint32_t freq) {
    sample_rate = freq;
    update_audio_converter();
}

void reset_audio(uint32_t output_freq) {
#ifdef __EMSCRIPTEN__
    output_freq = n64recomp_browser::audio::open(output_channels);
#else
    SDL_AudioSpec spec_desired{
        .freq = (int)output_freq,
        .format = AUDIO_F32,
        .channels = (Uint8)output_channels,
        .silence = 0,
        .samples = 0x100, // small, for the latency of SDL's own buffering
        .padding = 0,
        .size = 0,
        .callback = nullptr,
        .userdata = nullptr
    };

    audio_device = SDL_OpenAudioDevice(nullptr, false, &spec_desired, nullptr, 0);
    if (audio_device == 0) {
        // Said in a message box too: the release is a windowed program, with no console for stderr, so without one it
        // would close without a word on a system with no audio device.
        std::string message = std::string("No audio device could be found. Please make sure an audio device is "
            "available.\nError opening audio device: ") + SDL_GetError();
        ultramodern::error_handling::message_box(message.c_str());
        exit_error("SDL error opening audio device: %s\n", SDL_GetError());
    }
    SDL_PauseAudioDevice(audio_device, 0);
    fprintf(stderr, "Audio: driver=%s, output=%u Hz, channels=%u, format=float32\n",
        SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "unknown", output_freq, output_channels);
#endif

    output_sample_rate = output_freq;
    update_audio_converter();
}

// UI effects mix with the theme on the existing float32 device. Their switch
// remains independent of music volume; game audio retains its original format.
void dq::launcher_sound(int sound) {
#ifndef __EMSCRIPTEN__
    if (!dq::launcher_sounds_enabled()) return;
    const double volume = std::clamp(std::get<double>(recompui::config::get_sound_config().get_option_value("main_volume")), 0.0, 100.0) / 100.0;
    dq::launcher_audio::play_effect(sound,static_cast<float>(volume));
#endif
}

// The audio microcode, recompiled by RSPRecomp from aspMain.us.toml (tools/recompile.sh). Graphics tasks go to RT64.
extern RspUcodeFunc aspMain_run;

RspUcodeFunc* get_rsp_microcode(const OSTask* task) {
    switch (task->t.type) {
    case M_AUDTASK:
        return aspMain_run;
    default:
        fprintf(stderr, "Unknown task: %" PRIu32 "\n", task->t.type);
        return nullptr;
    }
}

extern "C" void recomp_entrypoint(uint8_t* rdram, recomp_context* ctx);
gpr get_entrypoint_address();

static void on_init(uint8_t* rdram, recomp_context*) {
    dq::map_code_sections();
    dq::qa::memory=rdram;
}

std::vector<recomp::GameEntry> supported_games = {
    {
        // XXH3 of Donald Duck: Goin' Quackers (USA), SHA-1 e31a7567d408c890065029ba537f830765b17d94.
        .rom_hash = 0x861f5a0988f4ffe9ULL,
        .internal_name = "Donald Duck Goin' Qu",
        .display_name = "Donald Duck: Goin' Quackers",
        .game_id = u8"ddgq.n64.us.1.0",
        .mod_game_id = "ddgq",
        // The game saves to a Controller Pak (libultra's osPfs calls), which is no save type of the cartridge's: the
        // runtime's file-backed pak (librecomp/src/pak.cpp), in port 1, saves/controllerpak_1.mpk.
        .save_type = recomp::SaveType::None,
        .controller_pak_ports = 0b0001,
        .thumbnail_bytes = std::span<const char>(icon_bytes),
        .is_enabled = true,
        .entrypoint_address = get_entrypoint_address(),
        .entrypoint = recomp_entrypoint,
        .on_init_callback = on_init,
        // Dumps may pad this 20 MiB image to 32 MiB. Only an all-FF tail is
        // removed, and the normalized image must still match rom_hash exactly.
        .expected_rom_size = 20U * 1024U * 1024U,
    },
};

// The game's threads by id: libultra's managers and the game's own, numbered as it creates them.
static std::string game_thread_name(const OSThread* t) {
    return "[Game] " + std::to_string(t->id) + " (priority " + std::to_string(t->priority) + ")";
}

// --input <file> (development): scripted port 1 input for unattended runs. Each line is "<seconds> <buttons hex> [x y]",
// seconds counted from the game's first input read, and the last line whose time has passed is held. A line
// "<seconds> level <name>" changes to that level (its name as the game's table has it: city_2_b) once its time has
// passed, at the first frame a level plays, as tools/survey.js's go() does on the page. Lines starting with # are
// comments.
struct ScriptedInput {
    double at;
    uint32_t buttons;
    float x, y;
};
static std::vector<ScriptedInput> input_script;

struct ScriptedLevel {
    double at;
    std::string name;
};
static std::vector<ScriptedLevel> level_script;
static std::mutex level_script_mutex;
static size_t level_script_next = 0;
static double input_script_now = 0.0;

static void load_input_script(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) {
        fprintf(stderr, "--input: can't open %s\n", path);
        return;
    }
    char line[256];
    while (fgets(line, sizeof(line), f) != nullptr) {
        ScriptedInput in{};
        char level[32];
        if (line[0] != '#' && sscanf(line, "%lf level %31s", &in.at, level) == 2) {
            level_script.push_back({in.at, level});
        }
        else if (line[0] != '#' && sscanf(line, "%lf %x %f %f", &in.at, &in.buttons, &in.x, &in.y) >= 2) {
            input_script.push_back(in);
        }
    }
    fclose(f);
}

static bool get_n64_input(int player_index, uint16_t* buttons_out, float* x_out, float* y_out) {
    if(player_index==0)dq::qa::input_tick();
    bool ret = recompinput::profiles::get_n64_input(player_index, buttons_out, x_out, y_out);
    if ((!input_script.empty() || !level_script.empty()) && player_index == 0) {
        static const auto start = std::chrono::steady_clock::now();
        double now = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        {
            std::lock_guard lock{ level_script_mutex };
            input_script_now = now;
        }
        for (const ScriptedInput& in : input_script) {
            if (in.at <= now) {
                *buttons_out = (uint16_t)in.buttons;
                *x_out = in.x;
                *y_out = in.y;
                ret = true;
            }
        }
    }
    if (player_index == 0 && dq::qa::enabled) {
        dq::qa::apply_input(buttons_out,x_out,y_out);ret=true;
    }
    if (ret && player_index == 0) {
        dq::newscast_input(*buttons_out);
    }
    // Opt-in diagnostics compare SDL's physical state with the N64 callback.
    // Event-only UI shortcuts can work even when held game input is suppressed.
    static const bool trace_input=std::getenv("GQ_TRACE_GAME_INPUT")!=nullptr;
    if(trace_input&&player_index==0) {
        int count=0;const Uint8* keys=SDL_GetKeyboardState(&count);
        const bool enter=count>SDL_SCANCODE_RETURN&&keys[SDL_SCANCODE_RETURN];
        const bool space=count>SDL_SCANCODE_SPACE&&keys[SDL_SCANCODE_SPACE];
        const bool capture=recompui::is_context_capturing_input();
        const unsigned modifiers=SDL_GetModState();
        const unsigned flags=window?SDL_GetWindowFlags(window):0;
        const uint64_t state=uint64_t(*buttons_out)|(uint64_t(enter)<<16)|(uint64_t(space)<<17)|
            (uint64_t(capture)<<18)|(uint64_t(modifiers)<<19)|(uint64_t(flags)<<35)|
            (uint64_t(*x_out<0)<<60)|(uint64_t(*x_out>0)<<61)|
            (uint64_t(*y_out<0)<<62)|(uint64_t(*y_out>0)<<63);
        static uint64_t previous=~uint64_t(0);
        if(state!=previous) {
            fprintf(stderr,"Game input trace: enter=%d space=%d capture=%d mods=%x window=%x focus=%d kb_profile=%d n64=%04x x=%.2f y=%.2f\n",
                enter,space,capture,modifiers,flags,SDL_GetKeyboardFocus()==window,
                recompinput::profiles::get_sp_keyboard_profile_index(),*buttons_out,*x_out,*y_out);
            previous=state;
        }
    }
    return ret;
}

// The level script's half that writes the game's memory, called as each frame starts (us.toml's hook beside the
// newscast's). The engine's state, as src/game/newscast.cpp and tools/survey.js have it: the mode at 0x800E1B50 (9
// plays a level, 6 changes to the next one) and the next level's name at 0x800E1B72.
extern "C" void dq_script_frame(uint8_t* rdram) {
    dq::qa::apply_level(rdram);
    std::lock_guard lock{ level_script_mutex };
    if (level_script_next >= level_script.size() || level_script[level_script_next].at > input_script_now ||
        MEM_W(0, (gpr)(int32_t)0x800E1B50) != 9) {
        return;
    }
    const std::string& name = level_script[level_script_next++].name;
    for (int i = 0; i < 30; i++) {
        MEM_B(i, (gpr)(int32_t)0x800E1B72) = i < (int)name.size() ? name[i] : 0;
    }
    MEM_W(0, (gpr)(int32_t)0x800E1B50) = 6;
    fprintf(stderr, "--input: level %s\n", name.c_str());
}

// --boot (development): start the game on the launcher's first frame, as its Start Game option does, so a run
// needs nobody at the window. Needs the ROM already stored. --boot-after <seconds> starts it that long after the
// launcher's first frame instead, as a player who leaves the launcher open first.
static bool autoboot = false;
static double autoboot_after = 0.0;

void on_launcher_update(recompui::LauncherMenu*) {
    if (startup_smoke && startup_smoke_deadline.load() == 0) {
        startup_smoke_deadline = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count() + 3.0;
    }
    dq::session::ui_tick();
#ifndef __EMSCRIPTEN__
    const auto& sound_config=recompui::config::get_sound_config();
    const double music_volume=std::get<double>(sound_config.get_option_value("launcher_music_volume"))/100.0;
    dq::launcher_audio::set_volume(static_cast<float>(music_volume*recompui::config::sound::get_main_volume()/100.0));
#endif
    dq::update_launcher(recompui::get_launcher_menu());
    static bool done = false;
    if (!autoboot || done) {
        return;
    }
    static const auto first_frame = std::chrono::steady_clock::now();
    if (std::chrono::duration<double>(std::chrono::steady_clock::now() - first_frame).count() < autoboot_after) {
        return;
    }
    done = true;
    std::u8string game_id = supported_games[0].game_id;
    if (!recomp::is_rom_valid(game_id)) {
        fprintf(stderr, "--boot: no valid stored ROM, staying in the launcher\n");
        return;
    }
    auto save_error=dq::save_protection::prepare_launch();
    if(!save_error.empty()) {
        fprintf(stderr,"SAVE_PROTECTION_BLOCKED %s\n",save_error.c_str());
        recompui::open_info_prompt("Save needs attention",save_error,"Back",[]{});
        return;
    }
    recomp::start_game(game_id, dq::session::game_mode());
    recompui::hide_all_contexts();
}

void on_launcher_init(recompui::LauncherMenu* menu) {
    dq::init_launcher(menu, launcher_menu_on_start);
}

void enable_texture_pack(recomp::mods::ModContext& context, const recomp::mods::ModHandle& mod) {
    recompui::renderer::enable_texture_pack(context, mod);
}

void disable_texture_pack(recomp::mods::ModContext&, const recomp::mods::ModHandle& mod) {
    recompui::renderer::disable_texture_pack(mod);
}

void reorder_texture_pack(recomp::mods::ModContext&) {
    recompui::renderer::trigger_texture_pack_update();
}

void install_crash_trace();
void print_stacks_after(double seconds);

// Development check that exercises the launcher's actual import path without
// starting graphics/audio. The explicit output directory holds the stored copy;
// the source file is left unchanged. Used by the Windows ROM-import regressions.
static int check_rom_import(const std::filesystem::path& source, const std::filesystem::path& output) {
    try {
        std::filesystem::create_directories(output);
        recomp::register_config_path(output);
        for (const auto& game : supported_games) {
            recomp::register_game(game);
        }
        const auto& game = supported_games.front();
        auto result = recomp::select_rom(source, game.game_id);
        const char* name = "OtherError";
        switch (result) {
        case recomp::RomValidationError::Good: name = "Good"; break;
        case recomp::RomValidationError::FailedToOpen: name = "FailedToOpen"; break;
        case recomp::RomValidationError::NotARom: name = "NotARom"; break;
        case recomp::RomValidationError::IncorrectRom: name = "IncorrectRom"; break;
        case recomp::RomValidationError::NotYet: name = "NotYet"; break;
        case recomp::RomValidationError::IncorrectVersion: name = "IncorrectVersion"; break;
        case recomp::RomValidationError::OtherError: break;
        }
        if (result != recomp::RomValidationError::Good) {
            printf("ROM validation: %s\n", name);
            return 2;
        }
        auto stored_size = std::filesystem::file_size(output / game.stored_filename());
        printf("ROM validation: Good; stored size: %llu\n", static_cast<unsigned long long>(stored_size));
        return 0;
    }
    catch (const std::exception& error) {
        fprintf(stderr, "ROM import check failed: %s\n", error.what());
        return 1;
    }
}

int main(int argc, char** argv) {
    const int update_command=dq::launcher_updates::command_line(argc,argv,version_string);
    if(update_command>=0)return update_command;
    if (argc == 4 && strcmp(argv[1], "--check-rom") == 0) {
        return check_rom_import(std::filesystem::u8path(argv[2]), std::filesystem::u8path(argv[3]));
    }
    dq::session::configure(argc,argv);
    install_crash_trace();
    dq::startup_mark("logging ready");
    fprintf(stderr, "Game version: %s\n", version_string.c_str());
    dq::menu_qa::configure(argc,argv);
    std::optional<ultramodern::renderer::GraphicsApi> graphics_api_override;
    bool graphics_check = false;
    bool controller_check = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--game-session") == 0 && i+3<argc) {
            i+=3;autoboot=true;
        }
        else if (strcmp(argv[i], "--launcher-menu") == 0) {
            launcher_menu_on_start = true;
        }
        else if (strcmp(argv[i], "--startup-smoke") == 0) {
            startup_smoke = true;
        }
        else if (strcmp(argv[i], "--graphics-check") == 0) {
            graphics_check = true;
        }
        else if (strcmp(argv[i], "--controller-check") == 0) {
            controller_check = true;
        }
        else if (strcmp(argv[i], "--boot") == 0) {
            autoboot = true;
        }
        else if (strcmp(argv[i], "--boot-after") == 0 && i + 1 < argc) {
            autoboot = true;
            autoboot_after = atof(argv[++i]);
        }
        else if (strcmp(argv[i], "--input") == 0 && i + 1 < argc) {
            load_input_script(argv[++i]);
        }
        else if (strcmp(argv[i], "--qa-plan") == 0 && i + 1 < argc) {
            if(!dq::qa::load(argv[++i]))return 2;
        }
        else if (strcmp(argv[i], "--window") == 0 && i + 1 < argc) {
            sscanf(argv[++i], "%dx%d", &window_width, &window_height);
            window_size_override = true;
        }
        else if (strcmp(argv[i], "--stacks") == 0 && i + 1 < argc) {
            print_stacks_after(atof(argv[++i]));
        }
        else if (strcmp(argv[i], "--graphics-api") == 0 && i + 1 < argc) {
            const char* api = argv[++i];
            if (strcmp(api, "Vulkan") == 0) graphics_api_override = ultramodern::renderer::GraphicsApi::Vulkan;
            else if (strcmp(api, "D3D12") == 0) graphics_api_override = ultramodern::renderer::GraphicsApi::D3D12;
            else if (strcmp(api, "Auto") == 0) graphics_api_override = ultramodern::renderer::GraphicsApi::Auto;
            else {
                fprintf(stderr, "Unknown --graphics-api value: %s\n", api);
                return 2;
            }
        }
    }

    recomp::Version project_version{};
    if (!recomp::Version::from_string(version_string, project_version)) {
        ultramodern::error_handling::message_box(("Invalid version string: " + version_string).c_str());
        return EXIT_FAILURE;
    }

#if (defined(__linux__) || defined(_WIN32)) && !defined(__EMSCRIPTEN__)
    // RecompFrontend finds assets/ (and portable.txt) in the working directory, which a desktop launcher, a shortcut
    // or a shell elsewhere doesn't set to the release's folder: when assets/ isn't there, work from the program's own
    // folder. Without assets/ the launcher throws on its first frame and the program closes. A dev build run from the
    // repo's root keeps the root, which is where assets/ is.
    {
        std::error_code ec;
        if (!std::filesystem::is_directory("assets", ec)) {
#ifdef _WIN32
            wchar_t exe_path[MAX_PATH];
            DWORD exe_len = GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
            std::filesystem::path exe_dir = std::filesystem::path(std::wstring(exe_path, exe_len)).parent_path();
            // is_directory left its "not found" in ec.
            ec = exe_len == 0 || exe_len == MAX_PATH ? std::make_error_code(std::errc::filename_too_long) : std::error_code{};
#else
            std::filesystem::path exe_dir = std::filesystem::read_symlink("/proc/self/exe", ec).parent_path();
#endif
            if (!ec && std::filesystem::is_directory(exe_dir / "assets", ec)) {
                std::filesystem::current_path(exe_dir, ec);
            }
        }
    }
#endif

#ifdef _WIN32
    timeBeginPeriod(1);
    SetConsoleOutputCP(CP_UTF8);
    // wasapi; directsound has had sample queueing issues. One already set wins, so a test can record the game's sound
    // with SDL's disk driver (SDL_AUDIODRIVER=disk, SDL_DISKAUDIOFILE) instead of playing it.
    SDL_setenv("SDL_AUDIODRIVER", "wasapi", false);
#endif

#ifndef __EMSCRIPTEN__
    NFD_Init();
#endif

    recompui::programconfig::set_program_name(std::string{ dq::program_name });
    recompui::programconfig::set_program_id(std::u8string{ dq::program_id });

    SDL_InitSubSystem(SDL_INIT_AUDIO);
    reset_audio(48000);
    dq::startup_mark("audio ready");

    std::u8string controller_db_path = (recompui::file::get_program_path() / "recompcontrollerdb.txt").u8string();
    if (SDL_GameControllerAddMappingsFromFile(reinterpret_cast<const char*>(controller_db_path.c_str())) < 0) {
        fprintf(stderr, "Failed to load controller mappings: %s\n", SDL_GetError());
    }

    recompui::register_primary_font("launcher/Fredoka.ttf", "Fredoka");
    recompui::register_extra_font("ChiaroNormal.otf");
    recompui::register_extra_font("ChiaroBold.otf");
    recompui::register_extra_font("launcher/Bangers.ttf");
    recompui::register_extra_font("launcher/JetBrainsMono.ttf");

    recomp::register_config_path(recompui::file::get_app_folder_path());
    dq::save_protection::initialize();
    dq::launcher_updates::initialize(version_string);

    for (const auto& game : supported_games) {
        recomp::register_game(game);
    }

    recompui::register_ui_exports();

    dq::register_overlays();
    dq::register_patches();

    // One player, on any pad or the keyboard.
    recompinput::players::set_single_player_mode(true);

    dq::init_config();
    dq::startup_mark("settings ready");
    if (graphics_check || controller_check) {
        int result;
        if (controller_check) {
            create_gfx();
            result = dq::qa::check_controller([](){create_window({});});
        } else result = dq::qa::check_graphics();
        SDL_Quit();
#ifndef __EMSCRIPTEN__
        NFD_Quit();
#endif
#ifdef _WIN32
        timeEndPeriod(1);
#endif
        return result;
    }
    if (window_size_override) {
        auto& graphics = recompui::config::get_graphics_config();
        graphics.set_option_value(recompui::config::graphics::options::wm_option,
            static_cast<uint32_t>(ultramodern::renderer::WindowMode::Windowed));
        graphics.apply_option_value(recompui::config::graphics::options::wm_option);
        auto config = ultramodern::renderer::get_graphics_config();
        config.wm_option = ultramodern::renderer::WindowMode::Windowed;
        ultramodern::renderer::set_graphics_config(config);
    }
    if(dq::session::worker()) {
        auto& graphics=recompui::config::get_graphics_config();
        graphics.update_option_hidden(recompui::config::graphics::options::wm_option,true);
        graphics.set_option_value(recompui::config::graphics::options::wm_option,static_cast<uint32_t>(ultramodern::renderer::WindowMode::Windowed));
        graphics.apply_option_value(recompui::config::graphics::options::wm_option);
        auto runtime=ultramodern::renderer::get_graphics_config();runtime.wm_option=ultramodern::renderer::WindowMode::Windowed;
        ultramodern::renderer::set_graphics_config(runtime);
    }
    dq::session::register_frontend();
    if(!dq::session::worker())dq::launcher_audio::initialize(audio_device);
    fprintf(stderr, "Launch window mode: %s\n", ultramodern::renderer::get_graphics_config().wm_option ==
        ultramodern::renderer::WindowMode::Fullscreen ? "Fullscreen" : "Windowed");
    // Prefer the validated Vulkan path for both fresh and existing Auto configs.
    // Keep explicit saved choices and development overrides; never change the
    // stored settings just to resolve Auto for this process.
    {
        auto config = ultramodern::renderer::get_graphics_config();
        if (graphics_api_override) {
            config.api_option = *graphics_api_override;
        }
#if (defined(_WIN32) || defined(__linux__)) && !defined(__EMSCRIPTEN__)
        if (config.api_option == ultramodern::renderer::GraphicsApi::Auto) {
            config.api_option = ultramodern::renderer::GraphicsApi::Vulkan;
            fprintf(stderr, "Graphics Auto selection: preferring Vulkan on this platform.\n");
        }
#endif
        ultramodern::renderer::set_graphics_config(config);
    }
    {
        auto config = ultramodern::renderer::get_graphics_config();
        fprintf(stderr, "Graphics requested: api=%s, resolution=%d, MSAA=%d, aspect=%d, refresh=%d\n",
            ultramodern::renderer::get_graphics_api_name(config.api_option).c_str(),
            static_cast<int>(config.res_option), static_cast<int>(config.msaa_option),
            static_cast<int>(config.ar_option), static_cast<int>(config.rr_option));
    }

    recompui::register_launcher_init_callback(on_launcher_init);
    recompui::register_launcher_update_callback(on_launcher_update);
    recompui::register_ui_update_callback([] {
        dq::save_protection::update();
        dq::save_protection::update_feedback_ui();
        dq::menu_qa::observe();
    });

    recomp::rsp::callbacks_t rsp_callbacks{
        .get_rsp_microcode = get_rsp_microcode,
    };

    // Skip Buffering: RT64 presents a framebuffer once the game swaps to it at a VI. Present Early, which shows one as
    // soon as a task fills it, is untried with this game.
    ultramodern::renderer::callbacks_t renderer_callbacks{
        .create_render_context = [](uint8_t* rdram, ultramodern::renderer::WindowHandle window_handle, bool developer_mode) {
            dq::startup_mark("renderer setup begin");
            // Render to RAM: RT64's exact copy, each display list's frame in RDRAM before the game goes on, on the page
            // too, where each copy waits 5-6 ms for the browser's readback. The game's CPU writes into frames it drew: the
            // scene transition's spiral blacks out the frame the RDP has drawn, and RT64 shows those writes by comparing
            // RDRAM with its copy (RT64_STRETCH_CPU_CHANGES, CMakeLists.txt). With the copy a list late, a play from a new
            // game to the first world's trail wrote three times to a framebuffer whose copy was still pending (RT64's
            // console report), where a black word written over a black one would get the frame instead. Off isn't for a
            // game that writes into its frames, though the transitions played looked the same with it off on the
            // desktop.
            recompui::renderer::set_render_to_ram(true);
            // Profiling can compare the previous full-quality launcher path.
            recompui::renderer::set_launcher_only(dq::session::hosting() && std::getenv("GQ_LAUNCHER_FULL_QUALITY") == nullptr);
            auto context = recompui::renderer::create_render_context(rdram, window_handle, ultramodern::renderer::PresentationMode::SkipBuffering, developer_mode);
            if (context) {
                fprintf(stderr, "Renderer initialized: api=%s, result=%d\n",
                    ultramodern::renderer::get_graphics_api_name(context->get_chosen_api()).c_str(),
                    static_cast<int>(context->get_setup_result()));
            }
            dq::startup_mark("renderer setup end");
            return context;
        },
    };

    ultramodern::gfx_callbacks_t gfx_callbacks{
        .create_gfx = create_gfx,
        .create_window = create_window,
        .update_gfx = update_gfx,
    };

    ultramodern::audio_callbacks_t audio_callbacks{
        .queue_samples = queue_samples,
        .get_frames_remaining = get_frames_remaining,
        .set_frequency = set_frequency,
    };

    ultramodern::input::callbacks_t input_callbacks{
        .poll_input = recompinput::poll_inputs,
        .get_input = get_n64_input,
        .set_rumble = recompinput::set_rumble,
        .get_connected_device_info = get_connected_device_info,
    };

    ultramodern::events::callbacks_t thread_callbacks{
        .vi_callback = recompinput::update_rumble,
        .gfx_init_callback = nullptr,
    };

    ultramodern::error_handling::callbacks_t error_handling_callbacks{
        .message_box = recompui::message_box,
    };

    // Texture packs: an .rtz holding an rt64.json.
    recomp::mods::ModContentType texture_pack_content_type{
        .content_filename = "rt64.json",
        .allow_runtime_toggle = true,
        .on_enabled = enable_texture_pack,
        .on_disabled = disable_texture_pack,
        .on_reordered = reorder_texture_pack,
    };
    auto texture_pack_content_type_id = recomp::mods::register_mod_content_type(texture_pack_content_type);
    recomp::mods::register_mod_container_type("rtz", std::vector{ texture_pack_content_type_id }, false);

#if defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
    recompui::register_return_to_launcher_callback([]() {
        if(dq::session::worker()){dq::session::request_return();return;}
        // The frontend resolves settings and confirmation before this callback.
        if (!return_to_launcher_requested.exchange(true)) ultramodern::quit();
    });
#endif

    // Value-initialized: the runtime calls create_window only while cfg.window_handle is empty.
    recomp::Configuration cfg{};
    cfg.project_version = project_version;
    cfg.rsp_callbacks = rsp_callbacks;
    cfg.renderer_callbacks = renderer_callbacks;
    cfg.audio_callbacks = audio_callbacks;
    cfg.input_callbacks = input_callbacks;
    cfg.gfx_callbacks = gfx_callbacks;
    cfg.events_callbacks = thread_callbacks;
    cfg.error_handling_callbacks = error_handling_callbacks;
    cfg.threads_callbacks = { .get_game_thread_name = game_thread_name };
    recomp::start(cfg);
    dq::launcher_updates::shutdown();
    dq::save_protection::finish();
    dq::launcher_audio::shutdown();

#ifndef __EMSCRIPTEN__
    NFD_Quit();
#endif

#ifdef _WIN32
    timeEndPeriod(1);
#endif

    dq::session::shutdown();
    if (return_to_launcher_requested.load() && !reopen_launcher()) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "GoneQuackers",
            "The game ended, but the launcher could not reopen. Start GoinQuackersRecompiled again.", nullptr);
        return EXIT_FAILURE;
    }
    return dq::qa::result.load()!=0||dq::menu_qa::result.load()!=0?1:dq::session::exit_code();
}
