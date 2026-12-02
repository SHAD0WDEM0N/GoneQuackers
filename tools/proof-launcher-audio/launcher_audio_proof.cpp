// Exercises the real streamer with a short generated loop or supplied theme.
// SDL's disk output permits waveform checks without a physical sound device.
#include "launcher_audio.h"
#include <cstdio>
#include <cstdlib>

static void check(bool valid,const char* message) {
    if(!valid){fprintf(stderr,"FAIL: %s (%s)\n",message,SDL_GetError());std::exit(1);}
}
int main(int argc,char** argv) {
    check(argc==2,"provide a 48000 Hz stereo Ogg Vorbis file");
    SDL_SetMainReady();
    check(SDL_Init(SDL_INIT_AUDIO)==0,"initialize SDL audio");
    SDL_AudioSpec spec{};spec.freq=48000;spec.format=AUDIO_F32;spec.channels=2;spec.samples=256;
    const auto device=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
    check(device!=0,"open output");SDL_PauseAudioDevice(device,0);
    dq::launcher_audio::initialize(device,argv[1]);
    dq::launcher_audio::set_volume(0.5f);dq::launcher_audio::set_active(true);
    SDL_Delay(700);
    check(SDL_GetQueuedAudioSize(device)<=48000*2*sizeof(float)/10,"bounded queue");
    dq::launcher_audio::set_volume(0);SDL_Delay(250);
    dq::launcher_audio::play_effect(3,1);SDL_Delay(420);
    dq::launcher_audio::set_active(false);SDL_Delay(200);
    check(SDL_GetQueuedAudioSize(device)==0,"pause clears all launcher audio");
    // Subsequent inactive updates must preserve audio queued by the game.
    float game_audio[4096]{};
    check(SDL_QueueAudio(device,game_audio,sizeof(game_audio))==0,"queue simulated game audio");
    dq::launcher_audio::set_active(false);
    check(SDL_GetQueuedAudioSize(device)>0,"inactive launcher preserves game queue");
    SDL_ClearQueuedAudio(device);
    dq::launcher_audio::set_volume(0.5f);dq::launcher_audio::set_active(true);SDL_Delay(450);
    dq::launcher_audio::shutdown();
    check(SDL_GetQueuedAudioSize(device)==0,"shutdown clears pending launcher output");
    // Missing theme is nonfatal and still allows independent UI effects.
    dq::launcher_audio::initialize(device,"missing-theme-for-proof.ogg");
    dq::launcher_audio::set_active(true);dq::launcher_audio::play_effect(1,1);SDL_Delay(250);
    dq::launcher_audio::shutdown();SDL_CloseAudioDevice(device);SDL_Quit();
    fprintf(stderr,"LAUNCHER_AUDIO_PROOF_PASS\n");return 0;
}
