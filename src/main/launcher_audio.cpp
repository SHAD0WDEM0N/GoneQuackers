// Streams the owner's supplied launcher theme with the pinned RT64 stb_vorbis
// decoder. A sleeping audio thread mixes music/effects into short SDL chunks;
// file reads and decoding never run on the UI or game-audio threads. The game
// takes exclusive ownership of the same output when the launcher is suspended.
// The duck uses a precomputed original reed/formant call instead of a UI tone.
#include "launcher_audio.h"
#include "quack_sound.h"
#ifndef __EMSCRIPTEN__
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb/stb_vorbis.c"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <thread>
#include <vector>

namespace {
constexpr int rate=48000, channels=2, chunk_frames=960;
constexpr Uint32 chunk_bytes=chunk_frames*channels*sizeof(float);
struct Voice { int effect; size_t frame=0; float volume; };
SDL_mutex* mutex{};
SDL_cond* wake{};
struct Lock { Lock(){SDL_LockMutex(mutex);} ~Lock(){SDL_UnlockMutex(mutex);} };
std::thread mixer;
SDL_AudioDeviceID output{};
stb_vorbis* theme{};
bool active=false, stopping=false;
float volume=0.55f, gain=0;
std::vector<Voice> voices;
std::vector<float> quack;
size_t effect_frames(int effect) {
    return effect == 3 ? quack.size() : static_cast<size_t>((effect == 1 ? .17 : .07) * rate);
}

void stream_theme(float* samples) {
    int filled=0;
    bool retried=false;
    while(theme&&filled<chunk_frames) {
        int frames=stb_vorbis_get_samples_float_interleaved(theme,channels,
            samples+filled*channels,(chunk_frames-filled)*channels);
        if(frames>0){filled+=frames;retried=false;continue;}
        if(retried||!stb_vorbis_seek_start(theme)) {
            fprintf(stderr,"Launcher theme: decoder stopped at an unreadable stream\n");
            stb_vorbis_close(theme);theme=nullptr;break;
        }
        fprintf(stderr,"Launcher theme: loop\n");
        retried=true;
    }
}
void run() {
    SDL_LockMutex(mutex);
    std::array<float,chunk_frames*channels> samples{};
    while(!stopping) {
        if(!active || (volume==0 && voices.empty())) {
            SDL_CondWait(wake,mutex);
            continue;
        }
        if(SDL_GetQueuedAudioSize(output)>=chunk_bytes*3) {
            SDL_CondWaitTimeout(wake,mutex,10);continue;
        }
        samples.fill(0);
        stream_theme(samples.data());
        constexpr float step=1.0f/(rate*0.05f);
        for(int frame=0;frame<chunk_frames;frame++) {
            gain+=std::clamp(volume-gain,-step,step);
            for(int channel=0;channel<channels;channel++)samples[frame*channels+channel]*=gain;
            float effect_sample=0;
            for(auto& voice:voices) {
                const size_t frames=effect_frames(voice.effect);
                if(voice.frame>=frames)continue;
                if(voice.effect==3) {
                    effect_sample+=quack[voice.frame++]*voice.volume;
                    continue;
                }
                const double duration=voice.effect==1?0.17:0.07;
                const double t=static_cast<double>(voice.frame)/rate;
                const double frequency=voice.effect==1?(voice.frame<frames/2?523.25:783.99):620.0;
                const double envelope=std::min(1.0,t/0.008)*(1.0-t/duration);
                effect_sample+=static_cast<float>(std::sin(t*frequency*6.283185307179586)*envelope*0.07)*voice.volume;
                voice.frame++;
            }
            for(int channel=0;channel<channels;channel++) {
                auto& sample=samples[frame*channels+channel];
                sample=std::clamp(sample+effect_sample,-1.0f,1.0f);
            }
        }
        std::erase_if(voices,[](const Voice& voice){
            return voice.frame>=effect_frames(voice.effect);
        });
        if(SDL_QueueAudio(output,samples.data(),chunk_bytes)!=0) {
            fprintf(stderr,"Launcher audio: queue failed: %s\n",SDL_GetError());active=false;
        }
    }
    SDL_UnlockMutex(mutex);
}
}

void dq::launcher_audio::initialize(SDL_AudioDeviceID device,const char* path) {
    if(!device||mixer.joinable())return;
    mutex=SDL_CreateMutex();wake=SDL_CreateCond();
    if(!mutex||!wake) {
        if(mutex)SDL_DestroyMutex(mutex);if(wake)SDL_DestroyCond(wake);mutex=nullptr;wake=nullptr;
        fprintf(stderr,"Launcher audio: synchronization unavailable: %s\n",SDL_GetError());return;
    }
    int error=0;
    theme=stb_vorbis_open_filename(path,&error,nullptr);
    if(theme) {
        const auto info=stb_vorbis_get_info(theme);
        if(info.sample_rate!=rate||info.channels!=channels) {
            fprintf(stderr,"Launcher theme: expected 48000 Hz stereo; skipping incompatible asset\n");
            stb_vorbis_close(theme);theme=nullptr;
        } else fprintf(stderr,"Launcher theme: loaded %s (%.2f seconds, streamed)\n",path,stb_vorbis_stream_length_in_seconds(theme));
    } else fprintf(stderr,"Launcher theme: unavailable (%s, decoder error %d); UI effects remain available\n",path,error);
    quack=dq::make_quack(rate);
    output=device;stopping=false;active=false;gain=0;voices.clear();
    mixer=std::thread(run);
}
void dq::launcher_audio::set_active(bool value) {
    if(!mutex)return;
    Lock lock;
    if(!output||active==value)return;
    active=value;
    if(!active){SDL_ClearQueuedAudio(output);voices.clear();gain=0;}
    fprintf(stderr,"Launcher audio: %s\n",active?"playing":"paused");
    SDL_CondSignal(wake);
}
void dq::launcher_audio::set_volume(float value) {
    if(!mutex)return;
    Lock lock;
    volume=std::isfinite(value)?std::clamp(value,0.0f,1.0f):0.0f;SDL_CondSignal(wake);
}
void dq::launcher_audio::play_effect(int effect,float effect_volume) {
    if(!mutex)return;
    Lock lock;
    if(!output||!active)return;
    // Repeated duck clicks restart one call, rather than stacking loud voices.
    if(effect==3)std::erase_if(voices,[](const Voice& voice){return voice.effect==3;});
    if(voices.size()>=8)return;
    voices.push_back({effect,0,std::clamp(effect_volume,0.0f,1.0f)});SDL_CondSignal(wake);
}
void dq::launcher_audio::shutdown() {
    if(!mutex)return;
    {Lock lock;stopping=true;SDL_CondSignal(wake);}
    if(mixer.joinable())mixer.join();
    if(theme){stb_vorbis_close(theme);theme=nullptr;}
    if(output)SDL_ClearQueuedAudio(output);
    output=0;active=false;voices.clear();
    SDL_DestroyCond(wake);SDL_DestroyMutex(mutex);wake=nullptr;mutex=nullptr;
}
#else
void dq::launcher_audio::initialize(SDL_AudioDeviceID,const char*){}
void dq::launcher_audio::set_active(bool){}
void dq::launcher_audio::set_volume(float){}
void dq::launcher_audio::play_effect(int,float){}
void dq::launcher_audio::shutdown(){}
#endif
