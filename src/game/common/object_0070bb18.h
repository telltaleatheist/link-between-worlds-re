// The object the pointer at 0x0070BB18 points to. What it is has not been traced; only the members ported code reads
// are here.
#ifndef ALBW_GAME_COMMON_OBJECT_0070BB18_H
#define ALBW_GAME_COMMON_OBJECT_0070BB18_H

#include <cstdint>

namespace albw {

struct Object70BB18Entry {
    void* m20 = nullptr;   // +0x20: Link's StageIn gives each of these and +0x24 Link's place (0x003879AC)
    void* m24 = nullptr;   // +0x24
};

// What +0xF74's +0x14 points to: +0x04, the number 0x00522DDC answers.
struct Object70BB18PartF74Part14 {
    uint16_t m04 = 0;   // +0x04
};

struct Object70BB18PartF74 {
    Object70BB18PartF74Part14* m14 = nullptr;   // +0x14
};

struct Object70BB18 {
    // 0x00522DDC: +0xF74's +0x14's +0x04, or 3 when either is null. Type 2's model instances give it to
    // 0x004CE804 as their material states' number.
    uint32_t stateNumber() const;

    static Object70BB18* sInstance;      // 0x0070BB18
    int32_t m90 = 0;                     // +0x90: the entries at +0x98
    Object70BB18Entry** m98 = nullptr;   // +0x98
    Object70BB18PartF74* mF74 = nullptr;   // +0xF74
    uint8_t mFA9 = 0;   // +0xFA9: Link's Out stairs set it each frame
    uint8_t mFAA = 0;   // +0xFAA: the byte kind 0's Landing sets
};

}  // namespace albw

#endif
