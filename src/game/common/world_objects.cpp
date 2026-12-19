// The objects at the pointers 0x0070B728, 0x0070D858 and 0x0070FB60 (world_objects.h).
#include "game/common/world_objects.h"

#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/crt/runtime_leaves.h"

namespace albw {

Object0070B728* Object0070B728::sInstance = nullptr;
Object0070D858* Object0070D858::sInstance = nullptr;
Object0070FB60* Object0070FB60::sInstance = nullptr;

// 0x00120B44. FIX (A): an id past the table stops (the original reads the halfword that lies there).
uint32_t flagBit(uint32_t id) {
    const GameTables& t = gameTables();
    if (id >= sizeof t.flagBits / sizeof t.flagBits[0])
        originalFaults(0x00120B4C, "a flag id past the game's table of flag bits");
    return t.flagBits[id];
}

// 0x004CDF40
void Object0070B728::setFlag(uint32_t id, bool value) {
    const uint32_t bit = flagBit(id);
    if (bit == 0)
        return;
    uint32_t& word = flags[bit >> 5];
    const uint32_t mask = 1u << (bit & 31);
    word = value ? word | mask : word & ~mask;
}

// 0x00523958
float Object0070D858::fraction() const {
    if (m70 == 9 || m2C0 == -1)
        return 0.0f;
    const uint64_t whole = uint64_t(m2C0);
    const float total = albw_f32_from_bits(s64_to_float_bits(uint32_t(whole), uint32_t(whole >> 32)));
    const float f = albw_f32_canon(static_cast<float>(m2C8) / total);
    if (0.0f > f)
        return 0.0f;
    if (f > 1.0f)
        return 1.0f;
    return f;
}

// 0x00556E64
bool Object0070FB60::part28Not1() const {
    if (!m28)
        originalFaults(0x00556E68, "no part at +0x28");
    return albw_f32_bits(m28->m04) != 0x3F800000u;
}

}  // namespace albw
