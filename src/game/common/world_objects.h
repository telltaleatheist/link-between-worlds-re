// Three of the game's objects that the music code asks about, through the pointers at 0x0070B728, 0x0070D858 and
// 0x0070FB60. What each object is has not been traced beyond the members here, the only ones ported code reads.
#ifndef ALBW_GAME_COMMON_WORLD_OBJECTS_H
#define ALBW_GAME_COMMON_WORLD_OBJECTS_H

#include <cstdint>

namespace albw {

// 0x00120B44: the bit an event flag's id has in the flag array, through the game's table at 0x0069BC52 (read from the
// player's code.bin; docs/saves.md, "The flag array"). Bit 0 is no flag.
uint32_t flagBit(uint32_t id);

// The object at 0x0070B728: the live copy of the save's flag array is its +0x48 (docs/saves.md).
struct Object0070B728 {
    uint32_t m44 = 0;          // +0x44
    uint32_t flags[32] = {};   // +0x48: 1,024 bits

    // 0x004CDF40: the flag `id` set or cleared; nothing for an id whose bit is 0.
    void setFlag(uint32_t id, bool value);

    static Object0070B728* sInstance;   // 0x0070B728
};

// The object at 0x0070D858 (the race's, by docs/sound.md's reading of the room music: not checked).
struct Object0070D858 {
    uint8_t m70 = 0;      // +0x70
    int64_t m2C0 = -1;    // +0x2C0
    uint32_t m2C8 = 0;    // +0x2C8

    // 0x00523958: +0x2C8 over +0x2C0 as floats, held to 0 to 1 (a NaN passed through); 0 when +0x70 is 9 or +0x2C0
    // is -1.
    float fraction() const;

    static Object0070D858* sInstance;   // 0x0070D858
};

// The object at 0x0070FB60 (Link, by docs/sound.md's reading: not checked).
struct Object0070FB60 {
    struct Part28 {
        float m04 = 1.0f;   // +0x04
    };
    Part28* m28 = nullptr;   // +0x28

    // 0x00556E64: whether +0x28's +0x04 is not exactly 1.0 (its bits compared).
    bool part28Not1() const;

    static Object0070FB60* sInstance;   // 0x0070FB60
};

}  // namespace albw

#endif
