#pragma once
// Opt-in USA-game QA plans. These drive the game's own port-1 input and inspect
// documented engine state; they never inject desktop input. Run only in an
// isolated portable test folder because normal game input can write its pak. Explicit level changes
// are logged as forced coverage and do not establish a completed playthrough.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "librecomp/helpers.hpp"
#include "ultramodern/ultramodern.hpp"

namespace dq::qa {
struct Step {
    std::string kind,label;
    uint32_t address=0,mask=0,value=0,buttons=0;
    double seconds=0;
    float x=0,y=0;
};
inline std::vector<Step> steps;
inline std::atomic_bool enabled{false};
inline std::atomic_size_t index{0};
inline double began=0,next_report=0,next_find=0;
inline std::atomic<double> deadline{0};
inline std::atomic_bool finish{false};
inline std::atomic_int result{0};
inline std::atomic_uint32_t buttons{0};
inline std::atomic<float> stick_x{0},stick_y{0};
inline uint8_t* memory=nullptr;
inline const std::string* pending_level=nullptr;
inline double now() {return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline bool load(const char* path) {
    std::ifstream input(path);
    if(!input){fprintf(stderr,"QA_FAIL cannot open plan %s\n",path);return false;}
    std::string line;
    while(std::getline(input,line)) {
        if(line.empty()||line[0]=='#')continue;
        std::istringstream fields(line);Step step;fields>>step.kind>>step.label;
        if(step.kind=="wait"||step.kind=="range")fields>>std::hex>>step.address>>step.mask>>step.value>>std::dec>>step.seconds>>std::hex>>step.buttons;
        else if(step.kind=="find")fields>>std::hex>>step.mask>>step.value>>std::dec>>step.seconds>>std::hex>>step.buttons;
        else if(step.kind=="hold")fields>>step.seconds>>std::hex>>step.buttons>>std::dec>>step.x>>step.y;
        else if(step.kind!="mark"&&step.kind!="level"&&step.kind!="end")fields.setstate(std::ios::failbit);
        if(!fields||((step.kind=="wait"||step.kind=="range")&&(step.address<0x80000000||step.address>0x807FFFFC||(step.address&3)))) {
            fprintf(stderr,"QA_FAIL invalid plan line: %s\n",line.c_str());return false;
        }
        steps.push_back(step);
    }
    if(steps.empty()||steps.back().kind!="end"){fprintf(stderr,"QA_FAIL plan must end explicitly\n");return false;}
    enabled=true;deadline=now()+180;
    fprintf(stderr,"QA_PLAN loaded %s steps=%zu\n",path,steps.size());return true;
}
inline void stop(bool success,const char* reason) {
    fprintf(stderr,"QA_%s %s step=%zu\n",success?"PASS":"FAIL",reason,index.load());
    if(!success)result=1;buttons=0;stick_x=0;stick_y=0;finish=true;
}
inline void tick() {
    if(!enabled)return;
    if(!finish&&deadline>0&&now()>deadline)stop(false,"wall-time deadline");
    if(finish.exchange(false)){enabled=false;ultramodern::quit();}
}
inline void apply_input(uint16_t* value,float* x,float* y) {
    if(!enabled)return;
    *value=static_cast<uint16_t>(buttons.load());*x=stick_x.load();*y=stick_y.load();
}
inline void report(uint8_t* rdram,const char* label) {
    char name[31]{};
    for(int i=0;i<30;i++){const unsigned c=MEM_BU(i,(gpr)(int32_t)0x800E1B54);if(c<32||c>126)break;name[i]=static_cast<char>(c);}
    fprintf(stderr,"QA_STATE %s mode=%u level=%s clock=%u retraces=%u slot=%08X:%08X\n",label,
        static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)0x800E1B50))&255,name,
        static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)0x800C3D24)),
        static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)0x800C0A50)),
        static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)0x800C061C)),
        static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)0x800C0620)));
}
inline void frame(uint8_t* rdram) {
    if(!enabled||finish)return;
    const double time=now();
    if(time>=next_report){report(rdram,"heartbeat");next_report=time+2;}
    while(index<steps.size()) {
        const auto& step=steps[index];
        if(!began){began=time;deadline=time+((step.kind=="wait"||step.kind=="range"||step.kind=="find")?step.seconds+5:step.seconds+60);next_find=0;fprintf(stderr,"QA_STEP %zu %s %s\n",index.load(),step.kind.c_str(),step.label.c_str());}
        const double elapsed=time-began;
        bool done=false;
        if(step.kind=="wait")done=(static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)step.address))&step.mask)==step.value;
        else if(step.kind=="range") {const uint32_t word=static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)step.address));done=word>=step.mask&&word<step.value;}
        else if(step.kind=="find"&&time>=next_find) {
            next_find=time+0.25;
            // Formatted slot text is not necessarily word aligned (slot two
            // has a different string offset). Match all four byte positions.
            for(uint32_t address=0x80000000;address<0x807FFFF4&&!done;address+=4) {
                const uint32_t a=static_cast<uint32_t>(MEM_W(0,(gpr)(int32_t)address));
                const uint32_t b=static_cast<uint32_t>(MEM_W(4,(gpr)(int32_t)address));
                const uint32_t c=static_cast<uint32_t>(MEM_W(8,(gpr)(int32_t)address));
                for(unsigned offset=0;offset<4;offset++) {
                    const unsigned shift=offset*8;
                    const uint32_t first=offset?(a<<shift)|(b>>(32-shift)):a;
                    const uint32_t second=offset?(b<<shift)|(c>>(32-shift)):b;
                    if(first==step.mask&&second==step.value) {
                        fprintf(stderr,"QA_FIND %s address=%08X\n",step.label.c_str(),address+offset);done=true;break;
                    }
                }
            }
        } else if(step.kind=="hold")done=elapsed>=step.seconds;
        else if(step.kind=="mark"){report(rdram,step.label.c_str());done=true;}
        else if(step.kind=="level") {
            if((MEM_W(0,(gpr)(int32_t)0x800E1B50)&255)!=9)return;
            pending_level=&step.label;done=true;
        } else if(step.kind=="end"){stop(true,step.label.c_str());return;}
        if(done){index++;began=0;buttons=0;stick_x=0;stick_y=0;continue;}
        if((step.kind=="wait"||step.kind=="range"||step.kind=="find")&&elapsed>=step.seconds){stop(false,step.label.c_str());return;}
        const bool pulse=step.kind=="hold"||(static_cast<int>(elapsed*10)%15==0);
        buttons=pulse?step.buttons:0;stick_x=step.kind=="hold"?step.x:0;stick_y=step.kind=="hold"?step.y:0;
        return;
    }
}
inline void input_tick(){if(enabled&&memory)frame(memory);}
inline void apply_level(uint8_t* rdram) {
    if(!enabled||!pending_level)return;
    for(int i=0;i<30;i++)MEM_B(i,(gpr)(int32_t)0x800E1B72)=i<static_cast<int>(pending_level->size())?(*pending_level)[i]:0;
    MEM_W(0,(gpr)(int32_t)0x800E1B50)=6;
    fprintf(stderr,"QA_FORCED_LEVEL %s (not a completed stage)\n",pending_level->c_str());pending_level=nullptr;
}
}
