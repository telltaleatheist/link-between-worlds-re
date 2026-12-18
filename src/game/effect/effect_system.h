// The effect system the render task's set-up makes (0x003F8600, 0x4F8 bytes, vtable 0x006EFE74) and the renderer object
// its set-up makes once (0x1118 bytes, at 0x00716270). docs/effects.md has what is known; the reading that this is
// Nintendo Ware's effect library is not proven, and the names here are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_SYSTEM_H
#define ALBW_GAME_EFFECT_EFFECT_SYSTEM_H

#include <cstdint>

namespace albw {
namespace effect {

class EffectHeap;

// The set-up's argument (vtable 0x006EFE5C), as 0x002E2F78 builds it on its stack.
struct EffectConfig {
    // Slot +0xC (0x005648E4): the heap at +4.
    EffectHeap* heap() const { return heap_; }

    EffectHeap* heap_ = nullptr;   // +0x04
    int32_t emitters = 0;          // +0x08
    int32_t particles = 0;         // +0x0C
    int32_t slotsC = 0;            // +0x10
    int32_t words = 0;             // +0x14: the words of the table at +0x0C, less 0x10
    int32_t sets = 0;              // +0x18
    uint8_t b1C = 0;               // +0x1C
    uint8_t b1D = 0;               // +0x1D
    uint8_t b1E = 0;               // +0x1E
    uint32_t m20 = 0;              // +0x20
};

// 0x003E7050 (0x288 bytes): the system at +0, words and floats; the rest is left as the heap's memory was.
struct Slot288 {
    class EffectSystem* system = nullptr;   // +0x000, written by the set-up's loop
    uint32_t m04 = 0, m08 = 0, m0C = 0;     // +0x004
    uint32_t words[16] = {};                // +0x010
    float m22C = 0.0f, m230 = 0.0f, m234 = 0.0f, m238 = 1.0f;   // +0x22C
    float m264 = 0.0f, m268 = 0.0f, m26C = 0.0f;               // +0x264
    uint32_t m274 = 0;                                         // +0x274
};

// The 0x60 bytes at +0x23C of each emitter slot: a copy of a stack object 0x003F35A8 builds. The bytes it does not set
// (+0x18 to +0x27, +0x3A to +0x3F, +0x50 on) are copied from the stack as they were; ours leaves them unset.
struct Record60 {
    // 0x003F3600: each of the two buffers given back to the heap at +0x30 and its words cleared, then the heap; nothing
    // without a heap.
    void release();

    void* buffers[2] = {};              // +0x00
    uint32_t m08[2] = {}, m10[2] = {};  // +0x08, +0x10
    uint32_t m28 = 0, m2C = 0;          // +0x28
    EffectHeap* heap = nullptr;         // +0x30
    uint8_t b34[4] = {};                // +0x34
    uint8_t held[2] = {};               // +0x38
    uint32_t m40 = 0, m44 = 1, m48 = 0, m4C = 1;   // +0x40
};

// An emitter slot (0x2B0 bytes; the set-up writes only these).
struct EmitterSlot {
    uint32_t mD4 = 0;    // +0x0D4
    Record60 record;     // +0x23C
};

// A particle slot (0x158 bytes): two pointers into the system's own tables, and a word.
struct ParticleSlot {
    uint8_t* m60 = nullptr;    // +0x060: its 0x10 bytes of the table at +0x334
    uint8_t* m6C = nullptr;    // +0x06C: its 0x18 bytes of the table at +0x338
    uint32_t m138 = 0;         // +0x138
};

// An emitter set's slot (0x5880 bytes; the set-up writes four words).
struct SetSlot {
    uint32_t m04 = 0, m08 = 0;      // +0x0004
    uint32_t m5814 = 0, m587C = 0;  // +0x5814
};

// The three 0x24-byte objects (vtables 0x006EFDE4, 0x006EFE34 and 0x006EFE0C over the base 0x006EFDAC, with a second
// vtable 0x006EFDD4 at +4).
// +0x0C and +0x1C are left as the heap's memory was.
struct Callback24 {
    uint32_t vtable3ds = 0;   // +0x00 (the second, 0x006EFDD4, is the same for all three)
    uint32_t m08 = 0, m10 = 0, m14 = 0;
    uint8_t b18 = 0, b19 = 0;
    float m20 = 0.0f;
};

class EffectSystem {
public:
    static constexpr uint32_t k3dsSize = 0x4F8;

    // 0x003F8600: the object made; when the configuration gives a heap, set up (0x003F6FF4).
    EffectSystem(const EffectConfig& config);
    // 0x003F6FF4
    void setUp(EffectHeap* heap, const EffectConfig& config);
    // 0x003F8500: the word for `index` of the eight at +0x4C0 (an index of 8 or more, as a signed 64-bit number, is
    // ignored).
    void setSlotWord(int64_t index, uint32_t value);

    uint8_t ready = 0;                   // +0x004
    EffectHeap* heap = nullptr;          // +0x008
    uint8_t* table = nullptr;            // +0x00C and +0x4A0: (words + 0x10) * 4 bytes, cleared
    int32_t words = 0;                   // +0x010
    Slot288* slots288 = nullptr;         // +0x014 and +0x4A4
    int32_t slotsC = 0;                  // +0x018
    uint32_t slotsCLast = 0;             // +0x01C
    uint8_t blocks[4][0x100] = {};       // +0x020, +0x120, +0x220, +0x340: cleared
    EmitterSlot* emitters = nullptr;     // +0x320
    uint32_t m324 = 0;                   // +0x324
    int32_t emitterCount = 0;            // +0x328
    ParticleSlot* particles = nullptr;   // +0x32C
    uint32_t m330 = 0;                   // +0x330
    uint8_t* particleTable10 = nullptr;  // +0x334
    uint8_t* particleTable18 = nullptr;  // +0x338
    SetSlot* sets = nullptr;             // +0x33C
    uint32_t m440 = 0, m444 = 0;         // +0x440
    int32_t emitterMax = 0;              // +0x448
    int32_t particleMax = 0;             // +0x44C
    int32_t setMax = 0;                  // +0x450
    uint32_t emitterLast = 0, particleLast = 0, setLast = 0;   // +0x454
    uint32_t m460 = 0, m464 = 0, m468 = 0, m46C = 0, m470 = 0, m474 = 0, m47C = 0, m480 = 0, m490 = 0;
    Callback24* callbacks[3] = {};       // +0x494 and +0x4A8
    int32_t m4B8 = -1, m4BC = -1;        // +0x4B8
    uint32_t slotWords[8] = {};          // +0x4C0
    uint32_t m4E4 = 0, m4E8 = 0, m4EC = 0, m4F0 = 0;   // +0x4E4
};

// The renderer object (0x1118 bytes) made the first time a system is set up with a heap: what the set-up writes in it.
struct RendererSlot70 {   // 0x003CD328, then 0x003CD2EC
    uint32_t m00 = 0;
    uint8_t b[12] = {};
    uint32_t a[12] = {};
    int32_t c[12] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
};
struct RendererSlot14 {   // 0x003CD2E0, then the set-up's loop
    uint8_t b0 = 0;
    float f[4] = {};
};
struct RendererHalf {     // at +0x1B4 and +0x988
    uint32_t m000 = 0;
    uint8_t cleared[0x150] = {};    // +0x004
    uint8_t bytes[12] = {};         // +0x154
    RendererSlot70 slots70[12];     // +0x160
    RendererSlot14 slots14[12];     // +0x6A0
};
struct EffectRenderer {
    static constexpr uint32_t k3dsSize = 0x1118;
    uint32_t m000 = 0;
    uint8_t b004 = 0;
    uint32_t m008 = 0, m00C = 0;
    uint32_t triples[3][3] = {};          // +0x010 (0x003F8660 each)
    uint32_t list[30][3] = {};            // +0x034
    struct Mark { uint8_t a = 0, b = 1, c = 0xFF, d = 0xFF; uint32_t w = 0; } marks[3];   // +0x19C
    RendererHalf first;                   // +0x1B4
    uint32_t m944 = 0, m948 = 0;
    uint8_t b94C = 0;
    uint32_t m950 = 0, m954 = 0;
    uint32_t triples2[3][3] = {};         // +0x958
    uint32_t m97C = 0, m980 = 0;
    uint8_t b984 = 0;
    RendererHalf second;                  // +0x988
};
extern EffectRenderer* gRenderer;         // 0x00716270
extern EffectSystem* gLastSystem;         // 0x00716288: the system whose callbacks were made last

// The renderer's own set-up (0x003F3854), called at the end of every system's: not ported, stops the program. Tests set
// it to stand in for the call; it is given the renderer, the heap, the word +0x4F0 and the byte +0x4EC.
extern void (*gRendererSetUp)(EffectRenderer* renderer, EffectHeap* heap, uint32_t word, uint8_t flag);

}  // namespace effect
}  // namespace albw

#endif
