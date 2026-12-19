// The effect system the render task's set-up makes (0x003F8600, 0x4F8 bytes, vtable 0x006EFE74) and the renderer object
// its set-up makes once (0x1118 bytes, at 0x00716270). docs/effects.md has what is known (the binary names the
// library once, as nw::eft::System); the names here are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_SYSTEM_H
#define ALBW_GAME_EFFECT_EFFECT_SYSTEM_H

#include <cstdint>

#include "game/sdk/gr_vertex.h"

namespace albw {
namespace gpu {
struct BlockNode;
}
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
    gpu::BlockNode* m20 = nullptr;   // +0x20: the GPU block the renderer's tables are copied in, or the current one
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
// (+0x18 to +0x27, +0x3A to +0x3F, +0x50 on) are copied from the stack as they were; FIX (A): ours are 0.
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

struct EffectCurve;
struct EmitterSlot;
struct SetSlot;

// What an emitter's resource gives it (E+0xD8): only the members the per-frame work reads. It lives in the effect
// resource's memory.
struct EmitterData {
    uint8_t keepsEmitting;       // +0x17D: 0 lets a fading emitter (set byte +0x280) go on emitting
    uint8_t byDistance;          // +0x181: emits along the path moved (0x003F44EC)
    uint8_t jitters;             // +0x183: new jitter and matrices after each emission (0x0011410C)
    float scale[3];              // +0x208
    float angles[3];             // +0x214: in radians
    float translation[3];        // +0x220
    float jitterRange[6];        // +0x22C: angles x, y, z, then translation x, y, z
    int32_t shape;               // +0x250: the emission shape, an index into the table at 0x007162E8
    float distanceStep;          // +0x2B4
    float distanceMax;           // +0x2B8
    float distanceMin;           // +0x2BC
    float distanceThreshold;     // +0x2C0: a move shorter than this counts as none
    int32_t emitStart, emitEnd;  // +0x2C8: the frames (from the set's +0x260) it emits between
    int32_t waitBase, waitRange; // +0x2D0: the frames between emissions, base and random range
    int32_t m31C;                // +0x31C: 0x7FFFFFFF keeps a fading emitter alive while the fade step is not positive
    float fadeStep;              // +0x53C
};

// The object at an emitter's +0x1C: its +4 is the emission rate.
struct EmitterRate {
    float m00;
    float rate;   // +0x04
};

// A particle slot (0x158 bytes).
struct ParticleSlot {
    float position[3];             // +0x008
    uint8_t* m60 = nullptr;        // +0x060: its 0x10 bytes of the table at +0x334
    uint8_t* m6C = nullptr;        // +0x06C: its 0x18 bytes of the table at +0x338
    uint32_t m138 = 0;             // +0x138: nonzero while in use
    ParticleSlot* prev;            // +0x13C
    ParticleSlot* next;            // +0x140
    EmitterSlot* emitter;          // +0x144
    SetSlot* childSet;             // +0x148: a set this particle started, stopped with it
    int32_t kind;                  // +0x14C: 2 in the emitter's second list, else its first
};

// An emitter slot (0x2B0 bytes). Members without an initializer are left as the heap's memory was by the set-up.
struct EmitterSlot {
    static constexpr int kCurves = 25;     // +0x104 to +0x167
    static constexpr int kAnimated = 25;   // +0x168 to +0x1CB

    int32_t frame;                 // +0x000
    int32_t emitCounter;           // +0x004
    uint32_t flags;                // +0x008: 1 no translation jitter, 2 no angle jitter, 4 curves drive the matrices,
                                   // 8 holds emission between waits, 0x10 has run a frame
    int32_t countA, countB;        // +0x00C: particles in each list
    int32_t group;                 // +0x014: its list among the system's 64 at +0x20
    SetSlot* set;                  // +0x018
    const EmitterRate* rate;       // +0x01C
    int32_t m20;                   // +0x020: -1 once stopped
    float world[12];               // +0x024: the set's +0x1CC times the emitter's +0x1CC
    float worldScaled[12];         // +0x054: the set's +0x19C times the emitter's +0x1FC
    uint32_t seed;                 // +0x088: x * 0x41C64E6D + 0x3039, the old value drawn
    int32_t wait;                  // +0x08C: frames to the next emission
    float fade;                    // +0x090
    float lastPosition[3];         // +0x094: the translation of +0x24 at the end of the last frame
    float distanceLeft;            // +0x0A0
    float jitter[9];               // +0x0A4: three unused, the angles, the translation
    EmitterSlot* prev;             // +0x0CC
    EmitterSlot* next;             // +0x0D0
    uint32_t mD4 = 0;              // +0x0D4
    const EmitterData* data;       // +0x0D8
    ParticleSlot* headA;           // +0x0DC
    ParticleSlot* headB;           // +0x0E0
    ParticleSlot* tailA;           // +0x0E4
    ParticleSlot* tailB;           // +0x0E8
    uint32_t animates;             // +0x0FC: nonzero runs the curves (0x003F4750)
    uint32_t curveCount;           // +0x100
    const EffectCurve* curves[kCurves];   // +0x104
    float animated[kAnimated];     // +0x168: the curves' targets; scale +0x170, angles +0x17C, translation +0x188
    float local[12];               // +0x1CC: angles and translation
    float localScaled[12];         // +0x1FC: scale, angles and translation
    Record60 record;               // +0x23C
};

// An emitter set's slot (0x5880 bytes). Members without an initializer are left as the heap's memory was.
struct SetSlot {
    class EffectSystem* system;    // +0x0000
    int32_t liveEmitters = 0;      // +0x0004
    uint32_t m08 = 0;              // +0x0008
    float matrixScaled[12];        // +0x019C
    float matrix[12];              // +0x01CC
    int32_t startFrame;            // +0x0260
    int32_t offsetCount;           // +0x0270
    const float (*offsets)[3];     // +0x0274: one emission per offset, each moving what it made
    uint8_t fades;                 // +0x0280: the emitters fade out instead of in
    int32_t group;                 // +0x5810: its list among the system's 64 at +0x340
    uint32_t m5814 = 0;            // +0x5814
    SetSlot* prev;                 // +0x5870
    SetSlot* next;                 // +0x5874
    uint32_t m587C = 0;            // +0x587C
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
    // What the eight words at +0x4C0 hold: functions (the game's only one is 0x002E361C). What calls them is not
    // ported, so their arguments are not known yet.
    using SlotHandler = void (*)();
    // 0x003F8500: the function for `index` of the eight at +0x4C0 (an index of 8 or more, as a signed 64-bit number,
    // is ignored).
    void setSlotWord(int64_t index, SlotHandler handler);

    uint8_t ready = 0;                   // +0x004
    EffectHeap* heap = nullptr;          // +0x008
    uint8_t* table = nullptr;            // +0x00C and +0x4A0: (words + 0x10) * 4 bytes, cleared
    int32_t words = 0;                   // +0x010
    Slot288* slots288 = nullptr;         // +0x014 and +0x4A4
    int32_t slotsC = 0;                  // +0x018
    uint32_t slotsCLast = 0;             // +0x01C
    EmitterSlot* emitterLists[64] = {};  // +0x020: the heads of the emitters' lists, by group
    uint8_t block120[0x100] = {};        // +0x120
    uint8_t block220[0x100] = {};        // +0x220
    EmitterSlot* emitters = nullptr;     // +0x320
    uint32_t m324 = 0;                   // +0x324
    int32_t emitterCount = 0;            // +0x328: emitter slots free
    ParticleSlot* particles = nullptr;   // +0x32C
    uint32_t m330 = 0;                   // +0x330
    uint8_t* particleTable10 = nullptr;  // +0x334
    uint8_t* particleTable18 = nullptr;  // +0x338
    SetSlot* sets = nullptr;             // +0x33C
    SetSlot* setLists[64] = {};          // +0x340: the heads of the sets' lists, by group
    uint32_t m440 = 0, m444 = 0;         // +0x440
    int32_t emitterMax = 0;              // +0x448
    int32_t particleMax = 0;             // +0x44C
    int32_t setMax = 0;                  // +0x450
    uint32_t emitterLast = 0, particleLast = 0, setLast = 0;   // +0x454
    uint32_t m460 = 0, m464 = 0, m468 = 0, m46C = 0, m470 = 0;
    int32_t m474 = 0;                    // +0x474: sets with emitters alive
    uint32_t m47C = 0, m480 = 0, m490 = 0;
    Callback24* callbacks[3] = {};       // +0x494 and +0x4A8
    int32_t m4B8 = -1, m4BC = -1;        // +0x4B8
    SlotHandler slotWords[8] = {};       // +0x4C0
    uint32_t m4E4 = 0, m4E8 = 0, m4EC = 0;   // +0x4E4
    gpu::BlockNode* m4F0 = nullptr;          // +0x4F0
};

// The words of a command list the renderer keeps (12 bytes, 0x003F8660): the list, its words and the heap it is in.
struct CommandCopy {
    // The `count` words at `words` copied in: the block made again in `heap` when the count or the heap differs (none
    // for 0 words), then copied to when there is one (0x0010E3C4).
    void assign(EffectHeap* heap, const uint32_t* words, uint32_t count);
    uint32_t* list = nullptr;     // +0x00
    uint32_t count = 0;           // +0x04
    EffectHeap* heap = nullptr;   // +0x08
};

// What one of the renderer's draws reads (12 bytes): its indices' physical address, their count and a flag.
struct IndexDraw {
    uint32_t physical = 0;   // +0x0
    uint32_t count = 0;      // +0x4
    uint8_t flag = 0;        // +0x8
};

// The renderer object (0x1118 bytes) made the first time a system is set up with a heap (docs/effects.md, "The
// renderer").
struct EffectRenderer {
    static constexpr uint32_t k3dsSize = 0x1118;
    // 0x003F3854 with the system's +0x4F0 and the byte of its +0x4EC: once, its quads' vertices and indices made in
    // `heap`, placed for the GPU (placeTables), their attributes and the lists of their commands; false when there was
    // no room for one of them (what was made stays).
    bool setUp(EffectHeap* heap, gpu::BlockNode* block, uint8_t area);
    // 0x003F3668: the two tables, flushed from the cache, copied to VRAM bank A (`area` 1) or B (2) through `block`'s
    // records (the current block's with none), or read where they are (any other area); false with no VRAM.
    bool placeTables(gpu::BlockNode* block, uint8_t area);

    EffectHeap* heap = nullptr;                   // +0x000
    uint8_t ready = 0;                            // +0x004
    uint8_t* vertices = nullptr;                  // +0x008: 0x2B0 bytes from the heap
    uint32_t verticesGpu = 0;                     // +0x00C: where the GPU reads them (a 3DS address)
    CommandCopy lists[3];                         // +0x010: the first attributes' state, then two fixed lists
    uint32_t list[30][3] = {};                    // +0x034
    nn::gr::AttributeSymbol marks[3];             // +0x19C
    nn::gr::Vertex first;                         // +0x1B4
    IndexDraw quads;                              // +0x944: two triangles a quad, at the vertices' +0x280
    uint8_t* indices = nullptr;                   // +0x950: 0x24 bytes from the heap
    uint32_t indicesGpu = 0;                      // +0x954
    CommandCopy lists2[3];                        // +0x958: the second attributes' state, then two fixed lists
    IndexDraw sequence;                           // +0x97C: the indices 0 to 17, at the second table's +0x12
    nn::gr::Vertex second;                        // +0x988
};

// 0x003F9A00: VRAM at `address` given back through the free hook (0x00714824) with `kind`, when it is in bank A or B
// and the GPU manager is started.
void releaseVram(uint32_t address, uint32_t kind);

extern EffectRenderer* gRenderer;         // 0x00716270
extern EffectSystem* gLastSystem;         // 0x00716288: the system whose callbacks were made last

}  // namespace effect
}  // namespace albw

#endif
