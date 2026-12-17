#include "point_slots.h"

#include <cstring>

#include "../../crt/arm_arith.h"

namespace albw {

void set_point_slot(uint8_t* self, const uint8_t* position, uint32_t index, float value) {   // 0x004F8864
    uint8_t* slot = self + 0x748 + 16 * (index & 1);
    memcpy(slot, &value, 4);                       // vstmia r3!, {s0}
    uint8_t xyz[12];
    memcpy(xyz, position, 12);                     // vldmia r1: read after the value is stored
    memcpy(slot + 4, xyz, 12);
    self[0x768] = (uint8_t)(self[0x768] | albw_lsl(1u, index));   // lsl r1, r1, r2; orr; strb
}

}  // namespace albw
