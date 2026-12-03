#ifndef DQ_LETTERBOX_H
#define DQ_LETTERBOX_H

#include <cstdint>

namespace dq {
// Only the two fill rectangles emitted by the game's letterbox drawer are passed
// here. F3DEX opcode 0 is SPNOOP. Keep list length, surrounding pipeline state,
// and the original routine's script/menu bookkeeping intact. Presentation aspect
// and bar visibility are independent: 4:3 also uses the full rendered height.
inline bool hide_letterbox_rectangles(int32_t* words, bool hide_bars) {
    if (!hide_bars ||
        (static_cast<uint32_t>(words[0]) >> 24) != 0xF6 ||
        (static_cast<uint32_t>(words[2]) >> 24) != 0xF6) {
        return false;
    }
    words[0] = words[1] = words[2] = words[3] = 0;
    return true;
}
}

#endif
