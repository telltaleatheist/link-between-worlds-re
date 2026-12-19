// The objects at the pointers 0x0070B728, 0x0070C8E0, 0x0070D858 and 0x0070FB60 (world_objects.h).
#include "game/common/world_objects.h"

#include "crt/arm_float.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/crt/runtime_leaves.h"

namespace albw {

Object0070B728* Object0070B728::sInstance = nullptr;
Object0070C8E0* Object0070C8E0::sInstance = nullptr;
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

// 0x00584B94
bool Object0070B728::flag(uint32_t id) const {
    const uint32_t bit = flagBit(id);
    return (flags[bit >> 5] >> (bit & 31) & 1) != 0;
}

// 0x00584B1C
bool Object0070B728::checkActor(const Actor* actor) {
    if (!m44 || !actor || actor->m2D7 != 0)
        return false;
    if (actor->m2E0 & 2)
        return true;
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (link) {
        if (!link->m2C)
            originalFaults(0x00584B70, "no part at Link's +0x2C");
        if (link->m2C->m00 == actor->m2CC)
            return true;
    }
    return m44->checkActor(*actor);
}

bool Object0070B728Part44::checkActor(const Actor&) { notPorted(0x00584B8C); }

// 0x00582260
const MapRow* Object0070C8E0::row(int32_t kind, int32_t number) const {
    const MapKind& k = kinds[uint32_t(kind) < 0x40 ? kind : 2];
    if (number < 0 || number >= k.m00)
        number = 0;
    if (!k.rows)   // a kind with no rows: null, which every caller reads through (FIX (A) there)
        return nullptr;
    return uint32_t(number) < k.count ? k.rows + number : k.rows;
}

// 0x00523718
float Object0070D858::seconds() const {
    uint32_t frames = 0;
    if (m70 != 9 && m2C0 != -1) {
        const uint32_t d = uint32_t(uint64_t(m2C0)) - m2C8;
        if (int32_t(d) >= 0)
            frames = d;
    }
    return static_cast<float>(frames) * albw_f32_from_bits(0x3C888889u);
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

// 0x00537B38, 0x00537B48
int32_t Object0070FB60::part10Kind() const {
    if (!m10)
        originalFaults(0x00537B48, "no part at +0x10");
    switch (m10->part40C.m28) {
    case 2:
        return 0;
    case 3:
        return 1;
    case 4:
        return 2;
    case 5:
        return 3;
    default:
        return 4;
    }
}

// 0x005568B0
uint8_t Object0070FB60::part10Byte598() const {
    if (!m10)
        originalFaults(0x005568B4, "no part at +0x10");
    return m10->m598;
}

// 0x00556E64
bool Object0070FB60::part28Not1() const {
    if (!m28)
        originalFaults(0x00556E68, "no part at +0x28");
    return albw_f32_bits(m28->m04) != 0x3F800000u;
}

}  // namespace albw
