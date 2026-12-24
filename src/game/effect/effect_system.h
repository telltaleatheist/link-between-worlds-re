// The effect system the render task's set-up makes (0x003F8600, 0x4F8 bytes, vtable 0x006EFE74) and the renderer object
// its set-up makes once (0x1118 bytes, at 0x00716270). docs/effects.md has what is known (the binary names the
// library once, as nw::eft::System); the names here are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_SYSTEM_H
#define ALBW_GAME_EFFECT_EFFECT_SYSTEM_H

#include <cstdint>
#include <vector>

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

struct EmitterSlot;
struct EffectShader;
struct EffectPrimitive;

// What a set changes of one of its emitters (0x14 bytes, the emitter's +0x1C): +4 is the emission rate.
struct EmitterRate {
    float m00;    // +0x00: times the emitter's animated +0x168, the emissions a frame for the shapes
    float rate;   // +0x04
    float life;   // +0x08: the particles' life is scaled by it
    uint32_t m0C; // +0x0C: 0 leaves the emitter out of the frame's counts
    EmitterSlot* emitter = nullptr;   // +0x10: whose it is
};

// A set of what is drawn together (0x288 bytes; 0x003E7050): one effect's emitters, where it is and what it changes of its
// file's numbers (0x00111F1C fills it and points each of its emitters' +0x18 at it); what has no value here is left as the
// heap's memory was.
struct Slot288 {
    // 0x003E6F60: its emitters stepped and their particles moved for `frames` frames at once, nothing written; how an effect starts
    // part way through. With no emitter left alive it is taken off its list.
    void runAhead(int32_t frames);
    // 0x003E6DD4: where the set is, how it is turned and how large, from here on; `m`'s columns are its axes.
    void setMatrix(const float m[12]);

    // 0x003E6D64: the `n`-th of its emitters that is still its own and has a handler; null when there are fewer.
    EmitterSlot* aliveEmitter(int32_t n) const;

    static constexpr int kEmitters = 16;
    class EffectSystem* system = nullptr;   // +0x000, written by the set-up's loop
    int32_t liveEmitters = 0;               // +0x004
    int32_t emitterCount = 0;               // +0x008: of the array below
    int32_t generation = 0;                 // +0x00C: an emitter with another number at +0x20 is no longer this set's
    EmitterSlot* emitters[kEmitters] = {};  // +0x010
    EmitterRate rates[kEmitters];           // +0x050: one for each emitter of its file's record, by its place there
    int32_t resource;                       // +0x190: its effect file's number in the system's table
    int32_t record;                         // +0x194: its record in that file (EffectSetRecord)
    uint32_t group;                         // +0x198: its list among the system's twelve drawn, in the low byte
    float matrixScaled[12];                 // +0x19C
    float matrix[12];                       // +0x1CC: the same with each axis made 1 long
    float axisLength[3];                    // +0x1FC: how long matrixScaled's axes are
    float ownScale[2];                      // +0x208: times the first two of those, its m218
    float particleScale[2];                 // +0x210
    float m218[2];                          // +0x218: kept with its particles' draw (ParticleDraw::m30)
    float shapeScale[3];                    // +0x220: times the data's +0x254
    float color[3] = {0.0f, 0.0f, 0.0f};    // +0x22C: times its particles' colors
    float alpha = 1.0f;                     // +0x238: times its emitters' own, in their shaders' constants
    float shapeSpeed;                       // +0x23C: times the emitter's animated +0x1A4: the shapes' speed
    float speedScale;                       // +0x240: times the data's speed
    float speedRandomScale;                 // +0x244: times the data's random part of it
    float velocity[3];                      // +0x248: added to every particle's, through the set's matrix
    float direction[3];                     // +0x254: the particles' direction when +0x281 is set
    int32_t startFrame;                     // +0x260
    float angle[3] = {0.0f, 0.0f, 0.0f};    // +0x264: added to the data's
    int32_t offsetCount;                    // +0x270
    const float (*offsets)[3] = nullptr;    // +0x274: one emission per offset, each moving what it made
    Slot288* next;                          // +0x278: in its group's list
    Slot288* prev;                          // +0x27C
    uint8_t fades;                          // +0x280: the emitters fade out instead of in
    uint8_t hasDirection;                   // +0x281: the set's direction, not the data's
    int8_t held;                            // +0x282: drawn as it is, its emitters not stepped
    uint8_t b283;                           // +0x283: its particles moved but not drawn, and left out of the frame's counts; with
                                            // `held`, nothing at all
    uint8_t endless;                        // +0x284: the particles of one of its emitters live for ever
    uint8_t b285;                           // +0x285: 0x80 from its start; not read by what is ported
};

// The 0x60 bytes at +0x23C of each emitter slot: a copy of a stack object 0x003F35A8 builds. The bytes it does not set
// (+0x18 to +0x27, +0x3A to +0x3F, +0x50 on) are copied from the stack as they were; FIX (A): ours are 0.
struct Record60 {
    // 0x003F3600: each of the two buffers given back to the heap at +0x30 and its words cleared, then the heap; nothing
    // without a heap.
    void release();
    // 0x0011307C: what it had given back, and both cleared, for an emitter that starts with that heap.
    void take(EffectHeap* heap_);
    // 0x00112F74: how the emitter's particles are drawn (0), or their children (1).
    void setLook(const struct EmitterLook& look, const uint32_t* textures, int which);
    // 0x0011300C: a buffer of so many words in place of the one it has; nothing without a heap.
    void makeBuffer(uint32_t words, int which);
    // 0x00112F38: `words` words copied into it, when there is room for them.
    void fill(const uint32_t* commands, uint32_t words, int which);

    void* buffers[2] = {};              // +0x00
    uint32_t m08[2] = {}, m10[2] = {};  // +0x08: the words in each buffer; +0x10
    // For the emitter's particles, then for their children (0x00112F74, from the data's +0x150 and the children's):
    const uint32_t* textureWords[2] = {};   // +0x18: the commands for their textures, in the effect file
    uint32_t textureCount[2] = {};      // +0x20: how many words
    uint32_t colorCommands[2] = {};     // +0x28: which of six constant colors are written (0x005647D4)
    EffectHeap* heap = nullptr;         // +0x30
    uint8_t b34[4] = {};                // +0x34
    uint8_t held[2] = {};               // +0x38: each particle drawn as a primitive, by the commands in the buffer
    int32_t colorRows[2][2] = {{0, 1}, {0, 1}};   // +0x40: which of a particle's two colors goes in the constants, then in the
                                                  // colors of +0x28
    uint8_t b50[2] = {};                // +0x50: a particle's writer puts a 0 at +0x6C
    uint8_t b52[2] = {};                // +0x52: it writes the particle's offset
    uint8_t b54[2] = {};                // +0x54: it does not write the emitter's matrix
    uint8_t b56 = 0;                    // +0x56
    uint32_t m58[2] = {};               // +0x58: not read by what is ported
};

struct EffectAnimation;
struct EffectCurve;
struct SetSlot;

// Two numbers drawn around a base: base + range * (1 - 2u) for a draw u in [0, 1], as 0x003E728C computes it
// ((base + range) - draw * range * 2^-31, the draw the seed's unsigned value).
struct DrawnPair {
    float base[2];    // +0x00
    float range[2];   // +0x08
};

// A particle's color choice: three words of one of three 16-byte rows.
struct ColorRow {
    uint32_t words[3];
    uint32_t m0C;
};

// A row of cells a texture plays through; its cells across and their size are beside it in the data.
struct TexturePattern {
    uint8_t random;        // +0x1: each particle starts it at a place of its own
    uint8_t once;          // +0x2: it plays once and stays at its last cell
    int16_t frames;        // +0x8: the frames each cell stays (0: the whole row takes the particle's life)
    int16_t count;         // +0xA: its length
    uint8_t cells[0x24];   // +0xC
};

// An emitter's trails, as the data's halfword +0x55A leads to it.
struct TrailData {
    int32_t kind;        // +0x00: 2 has it wide along its matrix's second axis, 1 across the way it goes; 0 leaves which way to the shader
    int32_t crossed;     // +0x04: 1, unless the kind is 0, has it drawn twice, the second time wide the other way
    int32_t joins;       // +0x08: a ribbon through all the particles: 1 closes it to a ring, 2 has it start at the emitter
    int32_t tiled;       // +0x0C: 1 keeps the texture from being stretched while the trail grows
    int32_t length;      // +0x10: the places a particle's own keeps
    float alphaStart;    // +0x14: the alpha at its first corners (a particle's own: where the particle is)
    float alphaEnd;      // +0x18: and at its last
    int32_t shown;       // +0x1C: the most places drawn, spread over those there are
    float follow;        // +0x20: below 1, its newest places are drawn in to a line this share of the way behind the particle
    float turn;          // +0x24: the share of the way its direction turns to the new one, each frame
};

// How a particle's alpha and size come and go, as the data's halfword +0x558 leads to it.
struct PulseData {
    float depth;         // +0x0: the share they lose at the lowest
    float speed;         // +0x4: in 128ths of a turn each frame
    int32_t spread;      // +0x8: times the particle's random number: where in the turn it starts
};

// How particles are drawn, as the data has it for an emitter's own and for their children (0x28 bytes): Record60's numbers.
struct EmitterLook {
    uint32_t count;          // +0x04: the words of its textures' commands
    uint32_t words;          // +0x08: where they are in the file's command tables
    uint8_t b0C, b0D, b0E;   // +0x0C: Record60's b50, b52 and b54
    uint8_t b0F;             // +0x0F: its b56
    uint32_t m14;            // +0x14: its m58
    uint32_t colorCommands;  // +0x18
    uint8_t b1C, b1D;        // +0x1C: its b34
    int32_t colorRows[2];    // +0x20
};

// What an emitter's resource gives it (E+0xD8): only the members the per-frame work and the particles' start read. It
// lives in the effect resource's memory.
struct EmitterData {
    int32_t kind;                // +0x000: 1 may have child particles
    uint32_t flags;              // +0x004: 0x400 puts new particles at the end of the first list, not its head
    int32_t seed;                // +0x008: its emitter's: 0 a new one each time, -1 one for all the set's emitters
    float size14;                // +0x014: 0x002E361C lets particles this many twentieths past the screen (0: one)
    int32_t slotHandler;         // +0x034: which of the system's eight functions is called before its particles are drawn, or -1
    const EffectAnimation* animation = nullptr;   // +0x138: the curves of its animated values
    uint32_t primitive;          // +0x14C: which of its file's shapes each particle is drawn as, when +0x324 is 1
    EmitterLook look;            // +0x150
    uint8_t worldGravity;        // +0x17B: gravity (+0x304) is in the world's directions, not the emitter's
    uint8_t keepsEmitting;       // +0x17D: 0 lets a fading emitter (set byte +0x280) go on emitting
    uint8_t pointList;           // +0x17E: shapes 5 and 6's list of points (the table at 0x00716338, from 0 and 10)
    uint8_t drawsParticles;      // +0x180: 0 leaves the particles themselves undrawn (their children may be drawn)
    uint8_t byDistance;          // +0x181: emits along the path moved (0x003F44EC)
    uint8_t jitters;             // +0x183: new jitter and matrices after each emission (0x0011410C)
    uint8_t randomStart;         // +0x17F: the circle's and sphere's start angle drawn, not +0x260
    uint8_t cap;                 // +0x182: the sphere is a cap of +0x270 round the axis +0x274, its turns drawn whole;
                                 // shapes 5 and 6 keep only the points in such a cap
    uint8_t flips[3];            // +0x184: each turns a particle's angle and spin about one axis round half the time
    uint32_t particleFlags;      // +0x188: what its particles do over their life. The bits read here: 0x40 change size, 0x80 fade, 0x100 and
                                 // 0x200 change the first and second color, 0x400 and 0x800 scroll the first and second texture,
                                 // 0x2000 and 0x4000 play their patterns, 0x10000 have a second texture
    uint32_t ownMatrices;        // +0x190: EmitterSlot's
    float scale[3];              // +0x208
    float angles[3];             // +0x214: in radians
    float translation[3];        // +0x220
    float jitterRange[6];        // +0x22C: angles x, y, z, then translation x, y, z
    int32_t shape;               // +0x250: the emission shape, an index into the table at 0x007162E8
    float size[3];               // +0x254: the shapes' size on each axis (times the set's +0x220 and the emitter's +0x1C0)
    int32_t startAngle;          // +0x260: in 2^32ths of a turn
    uint32_t arc;                // +0x264: the share of a turn the circle and sphere cover, in 2^32ths
    float spacedJitter;          // +0x268: shape 2's angles moved by up to this many degrees either way
    float fill;                  // +0x26C: the share of the box, from its surface in, that particles fill
    float capAngle;              // +0x270: in radians
    float axis[3];               // +0x274: the cap's axis
    float m280;                  // +0x280: shapes 12 and 13's line moved back along z by half this share of its length
    float m284[3];               // +0x284: the first values of the animated +0x1C0, the shapes' size
    float m290[3];               // +0x290: of the animated +0x194
    float m2A0[3];               // +0x2A0: of +0x1B4
    float m2B0;                  // +0x2B0: of +0x1A0
    float distanceStep;          // +0x2B4
    float distanceMax;           // +0x2B8
    float distanceMin;           // +0x2BC
    float distanceThreshold;     // +0x2C0: a move shorter than this counts as none
    float emitCount;             // +0x2C4: read for how many particles there will be, for a ribbon's texture
    int32_t emitStart, emitEnd;  // +0x2C8: the frames (from the set's +0x260) it emits between
    int32_t waitBase, waitRange; // +0x2D0: the frames between emissions, base and random range
    float shapeSpeed;            // +0x2D8: the first value of the animated +0x1A4
    float speed;                 // +0x2DC: the emission speed, times the set's +0x240
    float speedRandom;           // +0x2E0: the part of it taken off at random, times the set's +0x244
    float direction[3];          // +0x2E4: the direction particles leave in (unless the set gives one)
    float coneAngle;             // +0x2F0: the cone round the direction they spread over: heights 1 - this / 90 to 1
                                 // (0: none)
    float randomVelocity[3];     // +0x2F4: each axis of a random vector (0x00716454) added to the velocity
    float drag;                  // +0x300: times the velocity, each frame
    float gravity[3];            // +0x304: added to the velocity, each frame
    float randomOffset;          // +0x314: a random unit vector (0x00716458) this long added to the position
    float push;                  // +0x310: a push outward in the horizontal plane (the shapes)
    float inherit;               // +0x318: how much of the velocity is added to itself, and of the emitter's own motion
    int32_t m31C;                // +0x31C: 0x7FFFFFFF: particles live for ever (and keeps a fading emitter alive while
                                 // the fade step is not positive)
    int32_t lifeRange;           // +0x320: the random part taken off the life (the emitter's animated +0x16C)
    int32_t drawnAs;             // +0x324: 1: as one of the file's shapes
    int32_t childKind;           // +0x328: 5 gives each particle an emitter set of its own (0x003F80EC): its trail; 6 draws a trail
                                 // through all of them (drawRibbon)
    float m32C[2];               // +0x32C: constants of the particles' shader
    float m334;                  // +0x334: another
    uint8_t cellsAcross;         // +0x33B: the texture's cells in a row
    uint8_t cellCount;           // +0x33D: cells to choose among at random (1 or less: the first)
    TexturePattern patterns[2];  // +0x338 and, for the second texture, +0x3B0
    float cellSize[2];           // +0x368
    uint32_t cellOffset[2];      // +0x374: the cell the simple particles (0x003E8730) take, as its bits; as floats, what the
                                 // texture scrolls by each frame
    DrawnPair m37C;              // +0x37C
    float scroll2[2];            // +0x38C: added to the particle's +0x84 each frame
    DrawnPair m394;              // +0x394
    float scroll70;              // +0x3A4: added to its +0x70 each frame
    float m3A8[2];               // +0x3A8: a base and a range, drawn as DrawnPair's
    uint8_t cellsAcross2;        // +0x3B3: the second texture's, as +0x33B
    uint8_t cellCount2;          // +0x3B5
    float cellSize2[2];          // +0x3E0
    float scroll98[2];           // +0x3EC: added to the particle's +0x98 each frame
    DrawnPair m3F4;              // +0x3F4
    float scrollA0[2];           // +0x404: to its +0xA0
    DrawnPair m40C;              // +0x40C
    float scroll8C;              // +0x41C: to its +0x8C
    float m420[2];               // +0x420: a base and a range
    int32_t colorChoice[2];      // +0x428: 1 picks each particle's row of the two colors below at random
    ColorRow colors[2][3];       // +0x430 and +0x460
    int32_t colorMarks[3][2];    // +0x490, +0x498, +0x4A0: the hundredths of the life at which each color leaves its first row, is
                                 // at its second and at its third
    int32_t colorRepeat[2];      // +0x4A8: how many times over in the life
    int32_t colorRandom[2];      // +0x4B0: nonzero starts each particle at a place of its own
    float colorScale;            // +0x4B8: times the set's color, for the trails
    float alpha;                 // +0x4BC
    float alphaIn, alphaOut;     // +0x4C0: the alpha gained by the end of the fade in, lost from the fade out
    int32_t alphaInEnd;          // +0x4C8: in hundredths of the life
    int32_t alphaOutStart;       // +0x4CC: in hundredths of the life (100: no fade out)
    int32_t scaleInEnd;          // +0x4D8: in hundredths of the life
    int32_t scaleOutStart;       // +0x4DC
    float scaleRandom;           // +0x4E0: the part of the scale taken off at random
    float baseScale[2];          // +0x4E4: the particle's scale, unless the emitter's curves drive +0x1AC (target 17)
    float scaleStart[2];         // +0x4EC
    float scaleIn[2];            // +0x4F4: the scale gained by the end of the scale in
    float scaleOut[2];           // +0x4FC: the scale lost from the scale out
    float stretch;               // +0x504: above 0, a plain particle is taller by this share of its speed
    float angle[3];              // +0x508: added to the set's +0x264
    float spin[3];               // +0x514: the angles' random part
    float angularVelocity[3];    // +0x520
    float angularRandom[3];      // +0x52C
    float spinDrag;              // +0x538: times the angular velocity, each frame
    float fadeStep;              // +0x53C
    uint32_t shader;             // +0x544: which of its file's
    uint32_t childFlags;         // +0x548 (ChildFlag): what a child particle takes from the one that throws it off
    uint16_t fieldBits;          // +0x54C: which of the six fields its particles have
    uint16_t pulseFlags;         // +0x54E (PulseFlag)
    uint16_t trailFlags;         // +0x550: bit 0, a trail's places are in the emitter's space, not the world's
    const void* fields;          // +0x556, a halfword: how far on the fields' numbers are
    const PulseData* pulse;      // +0x558, likewise: the pulse's
    const TrailData* trail;      // +0x55A, and the trail's
    // The child particles, for those whose kind is 1:
    int32_t childCount;          // +0x560: how many at a time
    int32_t childStart;          // +0x564: the hundredths of a particle's life from which it throws them off
    int32_t childLife;           // +0x568
    int32_t childEvery;          // +0x56C: the frames between
    uint32_t childMotion;        // +0x570 (ChildMotion)
    float childInherit;          // +0x574: the share of the other's velocity they start with
    float childBurst;            // +0x578: how fast they leave, in a random direction
    float childRandomVelocity[3];   // +0x57C: each axis of a random vector added to that
    float childOffset;           // +0x588: how far off they start, in that direction
    uint32_t childPrimitive;     // +0x594: as +0x14C, when +0x5A0 is 1
    int32_t childDrawnAs;        // +0x5A0
    float childFirstColor[3];    // +0x630
    float childColor[3];         // +0x63C: the second color
    float childAlpha;            // +0x64C: between its fades
    float childAlphaEnd;         // +0x650
    float childAlphaStart;       // +0x654
    float childScaleShare;       // +0x658: of the other's size
    float childScale[2];         // +0x65C: or a size of their own
    float childScaleRandom;      // +0x664: the part of either taken off at random
    int32_t childAxis;           // +0x668: which of the other's angles they take: 1, 2, 3, any other for all
    float childAngle[3];         // +0x66C
    float childAngleRandom[3];   // +0x678
    float childSpin[3];          // +0x684
    float childSpinRandom[3];    // +0x690
    float childSpinDrag;         // +0x69C: times the spin, each frame
    uint8_t childFlips[3];       // +0x6A0: as +0x184
    float child6A4[2];           // +0x6A4: for them what +0x32C is
    float childGravity[3];       // +0x6AC
    int32_t childAlphaOutStart;  // +0x6B8: their ages, not hundredths
    int32_t childAlphaInEnd;     // +0x6BC
    int32_t childScaleOutStart;  // +0x6C0
    float childScaleEnd[2];      // +0x6C4: the share of their size they end at
    uint16_t childCellCount;     // +0x6CC: cells to choose among at random (1 or less: the first)
    uint8_t childCellsAcross;    // +0x6CE
    float childCellSize[2];      // +0x6D0
    uint8_t childCells[0x20];    // +0x6D8: the cells they play through, as a TexturePattern's
    int16_t childFrames;         // +0x6F8
    int16_t childPatternCount;   // +0x6FA
    uint8_t childOnce;           // +0x6FC
    float childDrag;             // +0x708
    EmitterLook childLook;       // +0x70C
    uint32_t childShader;        // +0x738
};

// EmitterData::pulseFlags
enum PulseFlag : uint16_t { kPulses = 1, kPulseAlpha = 2, kPulseSize = 4 };
// EmitterData::childFlags
enum ChildFlag : uint32_t {
    kHasChildren = 0x1,
    kChildTakesColor = 0x2,
    kChildTakesAlpha = 0x4,
    kChildTakesScale = 0x8,
    kChildTakesAngle = 0x10,
    kChildTakesVelocity = 0x20,
    kChildFollows = 0x40,          // it moves with the emitter
    kChildHasFields = 0x800,       // the fields push it too
    kChildRandomPattern = 0x4000,
    kChildTakesColor2 = 0x8000,
};
// EmitterData::childMotion, and the emitter's copy of it
enum ChildMotion : uint32_t {
    kChildDrag = 0x1,
    kChildGravity = 0x2,
    kChildTurns = 0x4,
    kChildSlowsSpin = 0x8,
    kChildFacesMotion = 0x10,
    kChildResizes = 0x40,
    kChildPattern = 0x2000,
};

// How an emitter's particles are stepped and drawn (its +0xD4): one of the effect system's three 0x24-byte objects. The base
// has the vtable 0x006EFDAC, with a second one, 0x006EFDD4, at +4 that all three keep. Each is made in its own block by the
// system's set-up, which inlines the constructors (0x003F7374 to 0x003F7434). +0x0C and +0x1C are left as the heap's memory was.
struct EmitterHandler {
    virtual ~EmitterHandler() = default;
    // Slot +0x08: the emitter's frame, before it is drawn.
    virtual void step(EmitterSlot* emitter) = 0;
    // Slot +0x0C: the kind each new particle is given (0x003F856C's second argument).
    virtual int32_t particleKind() = 0;
    // Slot +0x10: the emitter's particles written at `commands`, their end returned. Unless `held`, writing them also moves
    // them (docs/effects.md, "The draw moves the particles").
    virtual uint32_t* draw(uint32_t* commands, EmitterSlot* emitter, bool held) = 0;
    // Slot +0x14: the same for the particles they started.
    virtual uint32_t* drawChildren(uint32_t* commands, EmitterSlot* emitter, bool held) = 0;
    // Slots +0x18 and +0x1C: the same with nothing written, for a set run ahead (Slot288::runAhead).
    virtual void moveParticles(EmitterSlot*) {}   // 0x003EB744
    virtual void moveChildren(EmitterSlot*) {}    // 0x003ECB94

    uint32_t m08 = 0, m10 = 0, m14 = 0;   // +0x08, +0x10, +0x14: what a draw adds to the system's +0x4E0, +0x46C and +0x480
    uint32_t m0C = 0;                     // +0x0C: cleared with them, not read by what is ported
    // How it draws its emitter, as 0x003F0080 left it (it takes the object from +4 on):
    uint8_t b18 = 0;                      // +0x18: nothing is written
    uint8_t b19 = 0;                      // +0x19: the emitter's record's b56
    uint8_t b1A = 0, b1B = 0, b1C = 0;    // +0x1A: its b54, b52 and b50
    uint8_t b1D = 0;                      // +0x1D: its `held`
    float m20 = 0.0f;                     // +0x20
};

// vtable 0x006EFDE4 (the system's +0x494)
struct Callback24A : EmitterHandler {
    void step(EmitterSlot* emitter) override;                                              // 0x003F77B4
    int32_t particleKind() override { return 0; }                                          // 0x005648CC
    uint32_t* draw(uint32_t* commands, EmitterSlot* emitter, bool held) override;          // 0x003F43DC (effect_plain.cpp)
    void moveParticles(EmitterSlot* emitter) override;                                     // 0x003F4680
    uint32_t* drawChildren(uint32_t* commands, EmitterSlot*, bool) override { return commands; }   // 0x003EB73C
};
// vtable 0x006EFE34 (+0x498)
struct Callback24B : EmitterHandler {
    void step(EmitterSlot* emitter) override;                                              // 0x003F5494, a jump to 0x003F77B4
    int32_t particleKind() override { return 1; }                                          // 0x005648DC
    uint32_t* draw(uint32_t* commands, EmitterSlot* emitter, bool held) override;          // 0x003F5498 (effect_full.cpp)
    uint32_t* drawChildren(uint32_t* commands, EmitterSlot* emitter, bool held) override;  // 0x003F5734 (effect_children.cpp)
    void moveParticles(EmitterSlot* emitter) override;                                     // 0x003F62DC
    void moveChildren(EmitterSlot* emitter) override;                                      // 0x003F6638
};
// vtable 0x006EFE0C (+0x49C)
struct Callback24C : EmitterHandler {
    void step(EmitterSlot* emitter) override;                                              // 0x003F4A48
    int32_t particleKind() override { return 3; }                                          // 0x005648D4
    uint32_t* draw(uint32_t* commands, EmitterSlot* emitter, bool held) override;          // 0x003F4D34 (effect_plain.cpp)
    void moveParticles(EmitterSlot* emitter) override;                                     // 0x003F4E30
    uint32_t* drawChildren(uint32_t* commands, EmitterSlot*, bool) override { return commands; }   // 0x003EB73C
};

// The animation block at an emitter's +0xFC: its curves one after another, each `m10` bytes from the next.
struct EffectAnimation {
    uint32_t m00;
    uint32_t count;   // +0x04
    // The first curve, at +0x08, and the one after a curve.
    const EffectCurve* first() const;
    static const EffectCurve* after(const EffectCurve* curve);
};

// A particle's alpha over its life (0x10 bytes of the system's table at +0x334).
struct ParticleAlpha {
    float in;         // +0x00: alpha gained each frame of the fade in
    float out;        // +0x04: alpha lost each frame of the fade out
    int32_t inEnd;    // +0x08: the frame the fade in ends
    int32_t outStart; // +0x0C: the frame the fade out starts
};
// A particle's scale over its life (0x18 bytes of the table at +0x338).
struct ParticleScale {
    float in[2];      // +0x00
    float out[2];     // +0x08
    int32_t inEnd;    // +0x10
    int32_t outStart; // +0x14
};

// A particle slot (0x158 bytes).
struct ParticleSlot {
    int32_t age;                   // +0x000
    int32_t life;                  // +0x004
    float position[3];             // +0x008
    float startVelocity[3];        // +0x014
    float velocity[3];             // +0x020
    float worldPosition[3];        // +0x02C
    float offset[3];               // +0x038: the way it goes, in the world; written when the record's b52 is set
    float angle[3];                // +0x044
    float angularVelocity[3];      // +0x050
    float alpha;                   // +0x05C
    ParticleAlpha* alphaTiming = nullptr;   // +0x060: its 0x10 bytes of the table at +0x334
    float scale[2];                // +0x064
    ParticleScale* scaleTiming = nullptr;   // +0x06C: its 0x18 bytes of the table at +0x338
    float m70;                     // +0x070
    float cell[2];                 // +0x074: the texture cell's offset
    float m7C[4];                  // +0x07C
    float m8C;                     // +0x08C
    float cell2[2];                // +0x090: the second texture's
    float m98[4];                  // +0x098
    float mA8, mAC;                // +0x0A8
    uint32_t colors[2][3];         // +0x0B0 and +0x0C0
    uint32_t colorLast[2];         // +0x0BC and +0x0CC: a child particle's fourth numbers, 1 or the other's; not read by what is ported
    float ownWorld[12];            // +0x0D0: copies of its emitter's matrices, when the emitter keeps them apart
    float ownWorldScaled[12];      // +0x100
    const float* world;            // +0x130: its emitter's matrix or its own copy
    const float* worldScaled;      // +0x134
    const EmitterData* data = nullptr;   // +0x138: its emitter's data while in use, null when free
    ParticleSlot* prev;            // +0x13C
    ParticleSlot* next;            // +0x140
    EmitterSlot* emitter;          // +0x144
    SetSlot* childSet;             // +0x148: a set this particle started, stopped with it
    int32_t kind;                  // +0x14C: 2 in the emitter's second list, else its first
    uint32_t random;               // +0x150
    float m154;                    // +0x154: the frames since it last threw off child particles; a large number at its start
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
    Slot288* set;                  // +0x018
    const EmitterRate* rate;       // +0x01C
    int32_t m20;                   // +0x020: its drawn set's generation, -1 once stopped
    float world[12];               // +0x024: the set's +0x1CC times the emitter's +0x1CC
    float worldScaled[12];         // +0x054: the set's +0x19C times the emitter's +0x1FC
    uint16_t vectorIndex;          // +0x084: the next of the random vectors (0x00716454), modulo 0x200
    uint16_t directionIndex;       // +0x086: the next of the random unit vectors (0x00716458)
    uint32_t seed;                 // +0x088: x * 0x41C64E6D + 0x3039, the old value drawn
    int32_t wait;                  // +0x08C: frames to the next emission
    float fade;                    // +0x090
    float lastPosition[3];         // +0x094: the translation of +0x24 at the end of the last frame
    float distanceLeft;            // +0x0A0
    float jitter[9];               // +0x0A4: three unused, the angles, the translation
    uint32_t ownMatrices;          // +0x0C8: nonzero gives each particle copies of the matrices
    EmitterSlot* prev;             // +0x0CC
    EmitterSlot* next;             // +0x0D0
    EmitterHandler* handler = nullptr;   // +0x0D4
    const EmitterData* data;       // +0x0D8
    ParticleSlot* headA;           // +0x0DC
    ParticleSlot* headB;           // +0x0E0
    ParticleSlot* tailA;           // +0x0E4
    ParticleSlot* tailB;           // +0x0E8
    const EffectShader* shaders[2];         // +0x0EC: its particles' and their children's
    const EffectPrimitive* primitives[2];   // +0x0F4: the same; null for quads
    const EffectAnimation* animation;   // +0x0FC: its curves; one there runs them (0x003F4750)
    uint32_t curveCount;           // +0x100
    const EffectCurve* curves[kCurves];   // +0x104
    float animated[kAnimated];     // +0x168: the curves' targets; scale +0x170, angles +0x17C, translation +0x188
    float local[12];               // +0x1CC: angles and translation
    float localScaled[12];         // +0x1FC: scale, angles and translation
    float emitted;                 // +0x22C: the emissions owed, a part of one carried to the next frame
    uint8_t b230;                  // +0x230: 0 from its start; not read by what is ported
    uint32_t particleFlags;        // +0x234: its data's +0x188
    uint32_t childMotion;          // +0x238: its data's +0x570 when it has child particles, else 0 (0x00113A34)
    Record60 record;               // +0x23C
    uint32_t written;              // +0x29C: the particles its last draw aged or wrote
    uint32_t childrenWritten;      // +0x2A0: and the child particles
    uint32_t trailCorners;         // +0x2A4: the corners of its trails its last draw wrote
    // How its particles move, turn and scroll (effect_motion.h): chosen by 0x00113F2C, when it is made, from what its data has.
    uint8_t motion, turn, scroll;  // +0x2A8
    uint8_t facesMotion;           // +0x2AB: the way its particles go is worked out, for their drawing
    uint8_t fadesAlpha;            // +0x2AC: their alpha changes over their life
    uint8_t scales;                // +0x2AD: and their size
};

// One place of a trail (0x58 bytes).
struct TrailPoint {
    float place[3];     // +0x00
    float size;         // +0x0C: the particle's width there
    float matrix[12];   // +0x10
    float side[3];      // +0x40: the way the trail is wide
    float ahead[3];     // +0x4C: the way it goes
};

// The set a particle starts for itself (0x003F80EC; 0x5880 bytes): its trail, the last places it was at, in a ring. Members without
// an initializer are left as the heap's memory was.
struct SetSlot {
    static constexpr int kPoints = 256;

    ParticleSlot* particle;        // +0x0000
    int32_t oldestPoint = 0;       // +0x0004
    int32_t nextPoint = 0;         // +0x0008: where the next one goes
    TrailPoint points[kPoints];    // +0x000C
    int32_t pointCount = 0;        // +0x580C
    int32_t group;                 // +0x5810: its list among the system's 64 at +0x340
    const EmitterData* data = nullptr;   // +0x5814: its emitter's; nonzero while in use
    int32_t m5818 = 0;             // +0x5818: the frames it has been laid down
    float worldScaled[12];         // +0x581C: the emitter's
    float ahead[3];                // +0x584C: the way it goes, turning no faster than its data lets it
    float behind[3];               // +0x5858: a place that follows the particle
    float behind2[3];              // +0x5864: and one that follows that
    SetSlot* prev;                 // +0x5870
    SetSlot* next;                 // +0x5874
    uint32_t firstCorner;          // +0x5878: how many corners the trails before it had, in its emitter's last draw
    uint32_t corners = 0;          // +0x587C: and how many it has itself
};

class EffectSystem {
public:
    static constexpr uint32_t k3dsSize = 0x4F8;

    // 0x003F8600: the object made; when the configuration gives a heap, set up (0x003F6FF4).
    EffectSystem(const EffectConfig& config);
    // 0x003F6FF4
    void setUp(EffectHeap* heap, const EffectConfig& config);
    // What the eight words at +0x4C0 hold: functions called before an emitter's particles are drawn, each given the emitter and
    // where its commands go and answering where they go on (the game's only one, 0x002E361C, writes none).
    struct SlotCall {
        EmitterSlot* emitter;
        uint32_t* commands;
    };
    using SlotHandler = uint32_t* (*)(const SlotCall& call);
    // 0x003F8518: the emitter's function: the one the 64-bit number at +0x4B8 names, for every emitter, or with -1 there the
    // one its data names; null for none.
    SlotHandler slotHandler(const EmitterSlot* emitter) const;
    // 0x003F8500: the function for `index` of the eight at +0x4C0 (an index of 8 or more, as a signed 64-bit number,
    // is ignored).
    void setSlotWord(int64_t index, SlotHandler handler);
    // 0x003F6FBC: the frame's counters cleared.
    void startFrame();
    // 0x003F7D78 (0x003F7D70 from the holder): every emitter, particle and set made free and every list emptied, at once.
    void clear();
    // 0x003F8250: `set`'s emitters stepped and written at `commands`, the last one first, their end returned. `hidden`, or the
    // set's own +0x282, has them written without stepping. A set with none alive is taken off its list instead.
    uint32_t* drawSet(uint32_t* commands, Slot288* set, int32_t hidden);
    // 0x003F8470: `set` taken off its group's list. Answers the one after it.
    Slot288* unlinkDrawn(Slot288* set);
    // 0x00111F1C: an effect started (effect_start.cpp): a free set for the set `record` of the file `resource`, put where `matrix` says and
    // at the end of `group`'s list, with an emitter for each the file's has whose bit in `mask` is set, the last one first, as
    // long as there are free ones. False, with nothing started, for no such file or set, too few emitters free or no free set; the
    // last leaves `set` null. `generation` tells whether the set is still the one that was started.
    bool startSet(Slot288*& set, int32_t& generation, const float matrix[12], int32_t record, int32_t resource, uint32_t group, uint32_t mask);
    Slot288* takeSet(Slot288*& set);         // 0x00112448: the next free set of the ring after its cursor, null with none: in `set` too
    EmitterSlot* takeEmitter(int32_t group);   // 0x00112394: likewise an emitter, put at the head of its group's list
    void linkDrawn(Slot288* set, uint32_t group);   // 0x00112D2C: at the end of the list of what is drawn
    // 0x001124C8: an emitter started with the data `from` (null: none), the emitter's own set and rate being there; `shared` is the seed for
    // data that asks for one. With `keep` it stays the emitter of whatever set it was.
    void startEmitter(EmitterSlot* emitter, class EffectResource& resource, struct EffectEmitter* from, int32_t record, uint32_t shared, bool keep);
    // 0x003F7FB0 (0x003F7FA0 with the set's own system): `set`'s emitters stopped at once, each with its particles, and the set
    // taken off its list; nothing when none is alive.
    void endSet(Slot288& set);

    uint8_t ready = 0;                   // +0x004
    EffectHeap* heap = nullptr;          // +0x008
    uint8_t* table = nullptr;            // +0x00C and +0x4A0: (words + 0x10) * 4 bytes, cleared
    // Ours: the resources the table's words name (0x003F7CC4 writes each one's 3DS address there), one a word (#847).
    std::vector<class EffectResource*> resources;
    int32_t words = 0;                   // +0x010
    Slot288* slots288 = nullptr;         // +0x014 and +0x4A4
    int32_t slotsC = 0;                  // +0x018
    uint32_t slotsCLast = 0;             // +0x01C
    EmitterSlot* emitterLists[64] = {};  // +0x020: the heads of the emitters' lists, by group
    Slot288* drawn[64] = {};             // +0x120: the heads of the lists of what is drawn, by group
    Slot288* drawnLast[64] = {};         // +0x220: their tails
    EmitterSlot* emitters = nullptr;     // +0x320
    uint32_t m324 = 0;                   // +0x324
    int32_t emitterCount = 0;            // +0x328: emitter slots free
    ParticleSlot* particles = nullptr;   // +0x32C
    uint32_t m330 = 0;                   // +0x330
    uint8_t* particleTable10 = nullptr;  // +0x334
    uint8_t* particleTable18 = nullptr;  // +0x338
    SetSlot* sets = nullptr;             // +0x33C
    SetSlot* setLists[64] = {};          // +0x340: the heads of the sets' lists, by group
    uint32_t m440 = 0, m444 = 0;         // +0x440; +0x444 is the set ring's cursor
    int32_t emitterMax = 0;              // +0x448
    int32_t particleMax = 0;             // +0x44C
    int32_t setMax = 0;                  // +0x450
    uint32_t emitterLast = 0, particleLast = 0, setLast = 0;   // +0x454
    uint32_t m460 = 0, m464 = 0, m468 = 0, m46C = 0, m470 = 0;
    int32_t m474 = 0;                    // +0x474: sets with emitters alive
    int32_t particlesTaken = 0;          // +0x478: particles taken (0x003F856C); the set-up leaves it as the heap was
    uint32_t m47C = 0, m480 = 0, m490 = 0;
    uint32_t m488, m48C, m4E0;           // +0x488, +0x48C, +0x4E0: the set-up leaves them as the heap was
    EmitterHandler* callbacks[3] = {};       // +0x494 and +0x4A8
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
