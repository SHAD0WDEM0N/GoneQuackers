/* Exercise actual translated ROM functions without the graphics/runtime stack.
 * This checks the generated ABI, MIPS32 sign extension, RDRAM access and a COP1
 * delay-slot result. It does not test booting or gameplay. */
#include "recomp.h"
#include <stdio.h>
#include <string.h>

extern void func_80002410(uint8_t *, recomp_context *);
extern void func_80004BF0(uint8_t *, recomp_context *);
extern void func_80006FC0(uint8_t *, recomp_context *);
extern void func_80003650(uint8_t *, recomp_context *);

int main(void) {
    uint8_t rdram[256] = {0};
    recomp_context ctx = {0};
    const uint32_t values[] = {0, 1, 15, 16, 17, 0x7ffffff1u, 0x80000001u, 0xfffffff1u};
    unsigned checks = 0;
    for (unsigned i = 0; i < sizeof(values) / sizeof(values[0]); ++i) {
        for (unsigned alignment = 1; alignment <= 64; alignment *= 2) {
            ctx.r4 = (gpr)(int32_t)values[i];
            ctx.r5 = alignment;
            func_80002410(rdram, &ctx);
            uint32_t expected = (values[i] + alignment - 1) & ~(alignment - 1);
            if (ctx.r2 != (gpr)(int32_t)expected) {
                fprintf(stderr, "alignment translation mismatch\n");
                return 1;
            }
            ++checks;
        }
    }
    ctx.r4 = (gpr)(int32_t)0x80000040u;
    int32_t word = (int32_t)0x87654321u;
    memcpy(rdram + 0x40 + 0x2c, &word, sizeof(word));
    func_80004BF0(rdram, &ctx);
    if (ctx.r2 != (gpr)word) {
        fprintf(stderr, "RDRAM load/sign-extension mismatch\n");
        return 1;
    }
    ++checks;
    memset(rdram + 0x40, 0xff, sizeof(word));
    func_80006FC0(rdram, &ctx);
    memcpy(&word, rdram + 0x40, sizeof(word));
    if (word != 0) {
        fprintf(stderr, "RDRAM store mismatch\n");
        return 1;
    }
    ++checks;
    ctx.f12.fl = 81.0f;
    func_80003650(rdram, &ctx);
    if (ctx.f0.fl != 9.0f) {
        fprintf(stderr, "COP1 sqrt delay-slot mismatch\n");
        return 1;
    }
    ++checks;
    printf("PASS: %u translated CPU/ABI checks\n", checks);
    return 0;
}
