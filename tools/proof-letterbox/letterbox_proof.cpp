// Execute the real translated bar drawer with the production hook. Compare all
// emulated RAM with original output, including list pointers, state flags, and
// menu timers: only the two overlay commands may differ in Hide, at any aspect.
#include "recomp.h"
#include "letterbox.h"
#include <cstdio>
#include <cstring>
#include <vector>

static bool hide;
static unsigned intercepted;
extern "C" void func_8008EC5C(uint8_t*, recomp_context*);
extern "C" void func_8009A3E8(uint8_t*, recomp_context* ctx) { ctx->r2 = 0; }
extern "C" void dq_letterbox_rectangles(uint8_t* rdram, gpr commands) {
    if (dq::hide_letterbox_rectangles(&MEM_W(0, commands), hide)) intercepted++;
}

static gpr address(uint32_t value) { return static_cast<int32_t>(value); }
static constexpr uint32_t list = 0x80010000, screen = 0x80020000;

int main() {
    struct Case { const char* name; int height, top, bottom, bars, menu, timer; bool widescreen, hide_bars; };
    const Case cases[] = {
        {"lab wide full height", 240, 10, 80, 1, 0, 0, true, true},
        {"lab original bars option", 240, 10, 80, 1, 0, 0, true, false},
        {"4:3 full height", 240, 10, 80, 1, 0, 0, false, true},
        {"4:3 original bars option", 240, 10, 80, 1, 0, 0, false, false},
        {"480p bars", 480, 10, 80, 1, 0, 0, true, true},
        {"symmetric cinematic bars", 240, 20, 80, 1, 0, 0, true, true},
        {"no bars requested", 240, 0, 100, 0, 0, 0, true, true},
        {"menu countdown still decrements", 240, 10, 80, 1, 1, 2, true, true},
        {"menu without overlay", 240, 10, 80, 1, 1, 0, true, true},
    };
    for (const auto& test : cases) {
        std::vector<uint8_t> initial(0x100000), original, patched;
        uint8_t* rdram = initial.data();
        MEM_B(0, address(0x800C3D5D)) = test.bars;
        MEM_B(0, address(0x800C3D51)) = 1;
        MEM_B(0, address(0x800C0640)) = test.menu;
        MEM_W(0, address(0x800C3DF0)) = test.timer;
        MEM_W(0, address(0x800C0A40)) = address(list);
        MEM_W(0, address(0x800F8A64)) = test.top;
        MEM_W(0, address(0x800F1870)) = test.bottom;
        MEM_W(0, address(0x8001A1B4)) = test.height;
        MEM_W(0x1C, address(screen)) = test.height == 480 ? 639 : 319;
        original = initial;
        patched = initial;
        recomp_context ctx{};
        ctx.r4 = address(screen); ctx.r29 = address(0x800FF000);
        hide = false; intercepted = 0;
        func_8008EC5C(original.data(), &ctx);
        ctx = {}; ctx.r4 = address(screen); ctx.r29 = address(0x800FF000);
        hide = test.hide_bars;
        func_8008EC5C(patched.data(), &ctx);
        const bool draw = test.bars && (!test.menu || test.timer);
        const bool remove = draw && test.hide_bars;
        if (intercepted != static_cast<unsigned>(remove)) {
            std::fprintf(stderr, "FAIL interception: %s\n", test.name); return 1;
        }
        if (draw) {
            rdram = original.data();
            if ((static_cast<uint32_t>(MEM_W(0x20, address(list))) >> 24) != 0xF6 ||
                (static_cast<uint32_t>(MEM_W(0x28, address(list))) >> 24) != 0xF6) {
                std::fprintf(stderr, "FAIL original routine did not emit the expected bar pair\n"); return 1;
            }
        }
        if (remove) std::memset(original.data() + (list & 0x1FFFFFFF) + 0x20, 0, 16);
        if (original != patched) {
            std::fprintf(stderr, "FAIL other game RAM or rendering state changed: %s\n", test.name); return 1;
        }
        std::printf("PASS: %s\n", test.name);
    }
    int32_t unexpected[] = {static_cast<int32_t>(0xF6000000), 123, static_cast<int32_t>(0xF7000000), 456};
    int32_t saved[4]; std::memcpy(saved, unexpected, sizeof(saved));
    if (dq::hide_letterbox_rectangles(unexpected, true) || std::memcmp(saved, unexpected, sizeof(saved))) {
        std::fprintf(stderr, "FAIL unexpected commands were modified\n"); return 1;
    }
    std::puts("PASS: unexpected command pair left intact");
    return 0;
}
