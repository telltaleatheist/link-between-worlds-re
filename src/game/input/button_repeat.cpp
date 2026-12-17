#include "button_repeat.h"

#include <cstring>

#include "../../crt/arm_arith.h"

namespace albw {

void set_button_repeat(uint8_t* self, uint32_t mask, uint8_t delay, uint8_t pulse) {   // 0x0048F4A4
    int32_t count;
    memcpy(&count, self + 0xF8, sizeof count);
    for (int32_t i = 0; i < count; i++) {
        if (mask & albw_lsl(1u, (uint32_t)i)) {   // tst r1, r6, lsl ip
            self[0xA8 + i] = delay;
            self[0xC8 + i] = pulse;
        }
    }
}

}  // namespace albw
