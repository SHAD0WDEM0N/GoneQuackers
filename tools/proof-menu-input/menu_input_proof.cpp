// Deterministic regressions for released negative stick directions and the
// original procedural quack. No ROM, renderer, window or real controller.
#include "ui_menu_input.h"
#include "quack_sound.h"
#include <cassert>
#include <cstdio>
#include <cmath>
int main(int argc, char** argv) {
    for (int sign : {-1,1}) {
        recompui::StickNavigation stick;
        bool waiting=false;
        auto down=stick.update(sign*.9f,waiting,10,20);
        assert(down.pressed==(sign<0?10:20));
        assert(stick.update(sign*.8f,waiting,10,20).pressed==0);
        auto neutral=stick.update(0,waiting,10,20);
        assert(neutral.released==down.pressed && !waiting);
        assert(stick.update(0,waiting,10,20).released==0);
        assert(stick.update(-sign*.9f,waiting,10,20).pressed==(sign<0?20:10));
    }
    recompui::StickNavigation stick; bool waiting=true;
    assert(stick.update(-.9f,waiting,10,20).pressed==0);
    stick.update(0,waiting,10,20);
    assert(stick.update(-.9f,waiting,10,20).pressed==10);
    assert(stick.release()==10 && stick.release()==0);
    auto quack=dq::make_quack();
    double energy=0;float peak=0;
    for(float sample:quack){assert(std::isfinite(sample));energy+=sample*sample;peak=std::max(peak,std::abs(sample));}
    assert(quack.size()==18720 && peak>.4f && peak<.43f && energy/quack.size()>.002);
    assert(quack.front()==0 && quack.back()==0);
    if (argc == 2) {
        FILE* f=fopen(argv[1],"wb"); assert(f);
        assert(fwrite(quack.data(),sizeof(float),quack.size(),f)==quack.size()); fclose(f);
    }
    printf("MENU_INPUT_PROOF_PASS negative/positive release, hysteresis, transition suppression\nQUACK_PROOF_PASS frames=%zu peak=%.3f rms=%.3f\n",quack.size(),peak,std::sqrt(energy/quack.size()));
}
