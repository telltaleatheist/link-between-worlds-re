// Two small objects of the 3DS SDK's graphics library that the primitive renderer (src/game/graphics/primitive_renderer.h)
// holds two of each: a set of four units and a six-stage combiner. They hold numbers only; the GPU commands made from them
// are written by the code that owns them. The binary has no type names: these names are ours, named by shape (what each
// field configures is not checked, beyond what a comment says).
#ifndef ALBW_GAME_SDK_GR_RENDER_PARTS_H
#define ALBW_GAME_SDK_GR_RENDER_PARTS_H

#include <cstdint>

namespace nn {
namespace gr {

struct UnitSet;

// A unit (0x1A bytes written of it, 0x003CD388). Its first values (a word, two halfwords, then 0xC, 2 and 2, a float
// 0) look like a texture unit's address, size, format and wrap modes: not checked.
struct Unit {
    uint32_t m00 = 0;     // +0x00
    uint16_t m04 = 0;     // +0x04
    uint16_t m06 = 0;     // +0x06
    uint8_t m08 = 0xC;    // +0x08
    uint8_t m09 = 2;      // +0x09
    uint8_t m0A = 2;      // +0x0A
    uint8_t m0B = 0;      // +0x0B
    uint8_t m0C = 0;      // +0x0C
    float m10 = 0.0f;     // +0x10
    uint8_t m14[6] = {};  // +0x14
};

// The set (0xA8 bytes, 0x003CD3DC): four units, each followed by a kind byte and a pointer back to the set; the first
// also has five words, all 0.
struct UnitSet {
    // 0x003CD3DC: every unit given its first values (0x003CD388), the first unit's kind 5, the others' 0.
    UnitSet();
    UnitSet(const UnitSet&) = delete;
    UnitSet& operator=(const UnitSet&) = delete;

    struct First {
        Unit unit;                 // +0x00
        uint8_t kind = 5;          // +0x1C
        uint32_t m20[5] = {};      // +0x20 to +0x30
        uint32_t m34 = 0;          // +0x34
        UnitSet* owner = nullptr;  // +0x38
    };
    struct Second {
        Unit unit;                 // +0x00 (+0x3C of the set)
        uint8_t kind = 0;          // +0x1C
        UnitSet* owner = nullptr;  // +0x20
    };
    struct Other {
        Unit unit;                 // +0x00 (+0x60, +0x84 of the set)
        uint8_t kind = 0;          // +0x1C
        uint8_t m1D = 0;           // +0x1D
        UnitSet* owner = nullptr;  // +0x20
    };
    First first;          // +0x00
    Second second;        // +0x3C
    Other others[2];      // +0x60, +0x84
};

// A combiner stage (0x18 bytes): the bytes +0x00 to +0x11 are its settings, four bytes follow, then the stage's register.
// The constructor (0x003CD524) runs element constructors over the runs +1 to +3, +4 to +6, +0x0A to +0x0C and +0x0D to
// +0x0F, which write nothing: those runs are arrays of three. 0x003CD588's values (+4 to +6 and +0x0D to +0x0F 0xE for
// the first stage, else 0xF) look like each stage's sources and operands: not checked.
struct CombinerStage {
    uint8_t m00 = 0;       // +0x00
    uint8_t m01[3] = {};   // +0x01
    uint8_t m04[3] = {};   // +0x04
    uint8_t m07 = 0;       // +0x07
    uint8_t m08 = 0;       // +0x08
    uint8_t m09 = 0;       // +0x09
    uint8_t m0A[3] = {};   // +0x0A
    uint8_t m0D[3] = {};   // +0x0D
    uint8_t m10 = 0;       // +0x10
    uint8_t m11 = 0;       // +0x11
    uint8_t m12[4] = {};   // +0x12
    uint16_t reg = 0;      // +0x16: 0xC0, 0xC8, 0xD0, 0xD8, 0xF0 or 0xF8

    // 0x003CD45C: the settings (+0x00 to +0x11) all 0.
    void clearSettings();
    // 0x003CD4B4: the settings given fixed values (+0 1, +5 3, +6 0xF, +9 1, +0x0E 3, +0x0F 0xF, the rest 0).
    void defaultSettings();
};

// The combiner (0x94 bytes, 0x003CD588): six stages, then four bytes, all 0.
struct Combiner {
    // 0x003CD588: each stage built (as a temporary on the stack, then copied in), with its register.
    Combiner();
    CombinerStage stages[6];   // +0x00
    uint8_t m90[4] = {};       // +0x90
};

}  // namespace gr
}  // namespace nn

#endif
