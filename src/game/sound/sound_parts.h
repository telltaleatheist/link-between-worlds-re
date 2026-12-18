// The parts the sound system's start makes (docs/sound.md, "The game's sound system"). What most of them are for is not
// known yet: they are named by their constructor's address and their members by offset, until the code that uses them
// is ported. Each class's comment gives its vtable on the 3DS; nothing reads a vtable word, so none is kept here.
#ifndef ALBW_GAME_SOUND_SOUND_PARTS_H
#define ALBW_GAME_SOUND_SOUND_PARTS_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_effects.h"
#include "game/sound/sound_library.h"

namespace albw {
namespace sound {

// A value that moves to a target over a number of frames (0x18 bytes, vtable 0x006F43D0; 0x0010C864). When it gets
// there it calls its delegate, if it has one, with the new value (left in s0 by 0x0010C7F8).
class Ramp {
public:
    static constexpr uint32_t k3dsSize = 0x18;
    explicit Ramp(float v) : value(v), target(v) {}   // 0x0010C864
    // 0x0010C7F8: nothing to do when it is there already; with no frames it gets there at once.
    void set(float to, uint32_t frameCount);

    float value;                           // +0x04
    float target;                          // +0x08
    float step = 0.0f;                     // +0x0C: taken off the value each frame
    uint32_t frames = 0;                   // +0x10: frames left
    sead::IDelegate1<float>* onDone = nullptr;   // +0x14
};

// A ring head whose prev and next are itself (8 bytes), as several constructors here leave it.
struct Ring {
    Ring() : prev(this), next(this) {}
    Ring(const Ring&) = delete;
    Ring& operator=(const Ring&) = delete;
    Ring* prev;   // +0x00
    Ring* next;   // +0x04
};

// Four angles (0x14 bytes, vtable 0x006F02C0; 0x0010C4E4): pi/4, pi/6, 2pi/3 and 0.
struct Angles10C4E4 {
    Angles10C4E4();
    float a04;   // +0x04
    float a08;   // +0x08
    float a0C;   // +0x0C
    float a10;   // +0x10
};

// The static instance at 0x0079D15C (the static initializer 0x005EDF1C makes it), what 0x0010C51C points at first.
extern Angles10C4E4 gAngles0079D15C;

// 0x10 bytes (0x0010D3B0): a word, an empty ring, a word of 1.
struct Part10D3B0 {
    uint32_t m00 = 0;   // +0x00
    Ring ring;          // +0x04
    uint32_t m0C = 1;   // +0x0C
};

// 0x58 bytes (vtable 0x006F0248; 0x0010C428).
class Part10C428 {
public:
    static constexpr uint32_t k3dsSize = 0x58;
    uint32_t m04 = 0;      // +0x04
    Part10D3B0 parts[4];   // +0x08
    float m48 = 1.0f;      // +0x48
    float m4C = 1.0f;      // +0x4C
    float m50 = 0.0f;      // +0x50
    uint8_t m54 = 0;       // +0x54
    uint8_t m55 = 1;       // +0x55
};

// 0x84 bytes (vtable 0x006F0268, a second at +0x58; 0x0010C484), over Part10C428.
class Part10C484 : public Part10C428 {
public:
    uint32_t m5C = 0;      // +0x5C
    uint32_t m60 = 0;      // +0x60
    uint32_t m64 = 0;      // +0x64
    float m68[6] = {};     // +0x68
    uint8_t m80 = 1;       // +0x80
    uint8_t m81 = 0;       // +0x81
    uint8_t m82 = 1;       // +0x82
};

// What each Entry109994 makes for itself (0x88 bytes, vtable 0x006F59B0; its Part10C484 at +0x04 with the vtables
// 0x006F59F8 and 0x006F5A1C).
class Part109994 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    Part10C484 part;       // +0x04
};

// One of the 96 entries of Pool1078C0 (0x50 bytes, vtable 0x006CE070; 0x00109994), a disposer in the current heap
// (vtable 0x006CE0A4, at +0x04).
class Entry109994 {
public:
    static constexpr uint32_t k3dsSize = 0x50;
    explicit Entry109994(uint32_t address3ds);
    ~Entry109994();

    sead::IDisposer disposer;         // +0x04
    Part109994* part = nullptr;       // +0x14: null when the heap had no room
    sead::ListNode node;              // +0x18: its place in Pool1078C0's lists
    uint32_t m20 = 0;                 // +0x20
    uint32_t m24 = 0;                 // +0x24
    sead::ListImpl list28;            // +0x28
    uint32_t m34 = 0;                 // +0x34
    uint32_t m38 = 0;                 // +0x38
    int32_t m3C = -1;                 // +0x3C
    float m40 = 0.0f;                 // +0x40
    float m44 = 0.0f;                 // +0x44
    uint8_t m48 = 0;                  // +0x48
    uint8_t m49 = 1;                  // +0x49
    uint8_t m4A = 1;                  // +0x4A
    uint8_t m4B = 0;                  // +0x4B
    uint8_t m4C = 0;                  // +0x4C
    uint8_t m4D = 0;                  // +0x4D
};

class Pool1078C0;

// What Pool1078C0's two delegates call through (4 bytes: the pool).
struct Pool1078C0Hook {
    explicit Pool1078C0Hook(Pool1078C0* pool_) : pool(pool_) {}
    void call002974F0(float value);   // not ported
    void call002975CC(float value);   // not ported
    Pool1078C0* pool;      // +0x00
};

// The singleton's +0x38 (0x94 bytes; 0x001078C0): 96 entries, all in the first list at the start; two ramps, the
// second calling 0x002975CC through its delegate when it gets to its target.
class Pool1078C0 {
public:
    static constexpr uint32_t k3dsSize = 0x94;
    Pool1078C0();

    sead::ObjArray<Entry109994> entries;          // +0x00
    sead::OffsetList list14;                      // +0x14
    sead::OffsetList list24;                      // +0x24
    Pool1078C0Hook hook34;                        // +0x34
    sead::Delegate1<Pool1078C0Hook, float> delegate38;   // +0x38 (vtable 0x006F7BB4)
    Pool1078C0Hook hook48;                        // +0x48
    sead::Delegate1<Pool1078C0Hook, float> delegate4C;   // +0x4C (vtable 0x006F7BC0)
    Ramp ramp5C;                                  // +0x5C
    Ramp ramp74;                                  // +0x74
    float m8C = 0.0f;                             // +0x8C
    float m90 = 0.0f;                             // +0x90
};

// One of the 128 entries of Pool107AF8 (0x138 bytes; 0x00109A64): five ramps, each calling one of the entry's
// handlers through a delegate when it gets to its target.
class Entry109A64 {
public:
    static constexpr uint32_t k3dsSize = 0x138;
    Entry109A64();

    void handle0048BCD8(float value);   // not ported
    void handle001DFEB4(float value);   // not ported
    void handle001DF678(float value);   // not ported
    void handle001DF968(float value);   // not ported
    void handle001DF7F0(float value);   // not ported

    uint32_t m00 = 0;                           // +0x00
    uint32_t m04 = 0;                           // +0x04
    sead::ListNode node;                        // +0x08: its place in Pool107AF8's lists
    uint32_t m10[4] = {};                       // +0x10
    // +0x20: a node whose prev is null and next is itself, as the constructor leaves it
    sead::ListNode node20;                      // +0x20
    uint32_t m28 = 0;                           // +0x28
    uint32_t m2C = 0;                           // +0x2C
    uint8_t m30 = 0xFF;                         // +0x30
    uint32_t m34 = 0;                           // +0x34
    uint32_t m4C = 0;                           // +0x4C
    uint32_t m50 = 0;                           // +0x50
    int32_t m54 = -1;                           // +0x54
    int32_t m58 = -1;                           // +0x58
    int32_t m5C = -1;                           // +0x5C
    int32_t m60 = -1;                           // +0x60
    uint32_t m64 = 0;                           // +0x64
    uint32_t m68 = 0;                           // +0x68
    uint32_t m6C = 0;                           // +0x6C
    uint8_t m70 = 0;                            // +0x70
    uint8_t m71 = 0xFF;                         // +0x71
    uint32_t m78 = 0;                           // +0x78
    sead::ObjArray<Ramp> ramps;                 // +0x7C
    sead::Delegate1<Entry109A64, float> delegates[5];   // +0x90 (vtable 0x006F7ADC)
    int32_t mE0 = -1;                           // +0xE0
    int32_t mE4 = -1;                           // +0xE4
    uint32_t mE8 = 0;                           // +0xE8
    uint32_t mEC = 0;                           // +0xEC
    uint32_t mF0 = 0;                           // +0xF0
    uint32_t mF4 = 0x00FFFFFF;                  // +0xF4
    uint32_t mF8 = 0;                           // +0xF8
    uint32_t mFC = 0;                           // +0xFC
    float m100 = 1.0f;                          // +0x100
    float m104 = 1.0f;                          // +0x104
    uint8_t m108[10] = {};                      // +0x108
    uint32_t m114 = 0;                          // +0x114
    float m118 = 1.0f;                          // +0x118
    float m11C[6] = {};                         // +0x11C
    float m134 = 1.0f;                          // +0x134
};

// The singleton's +0x3C (0x38 bytes; 0x00107AF8): 128 entries, all in the first list at the start.
class Pool107AF8 {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Pool107AF8();

    sead::ObjArray<Entry109A64> entries;   // +0x00
    sead::OffsetList list14;               // +0x14
    sead::OffsetList list24;               // +0x24
    uint8_t m34 = 0;                       // +0x34
};

// One of the 32 entries of Pool107E6C (0xAC bytes; 0x0010A4CC): a list and five ramps (the first at 1, the rest at 0).
class Entry10A4CC {
public:
    static constexpr uint32_t k3dsSize = 0xAC;
    Entry10A4CC();

    sead::ListNode node;      // +0x00: its place in Pool107E6C's lists
    sead::OffsetList list08;  // +0x08 (its offset 0x10)
    uint32_t m18 = 0;         // +0x18
    uint32_t m1C = 0;         // +0x1C
    uint32_t m20 = 0;         // +0x20
    int32_t m24 = -1;         // +0x24
    int32_t m28 = -1;         // +0x28
    uint16_t m2C = 0;         // +0x2C
    uint16_t m2E = 0;         // +0x2E
    Ramp ramps[5];            // +0x30
    uint8_t mA8 = 0;          // +0xA8
};

// The singleton's +0x48 (0x38 bytes; 0x00107E6C): 32 entries, all in the first list at the start, and a list of its
// own (0x0010B368, its offset 0x10).
class Pool107E6C {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Pool107E6C();

    struct List10B368 : sead::OffsetList {
        static constexpr uint32_t k3dsSize = 0x10;
        List10B368() { offset = 0x10; }   // 0x0010B368
    };

    sead::ObjArray<Entry10A4CC> entries;   // +0x00
    sead::OffsetList list14;               // +0x14
    sead::OffsetList list24;               // +0x24
    List10B368* list34 = nullptr;          // +0x34: null when the heap had no room
};

// The singleton's +0x20 (0x8C bytes, vtables 0x006E07F8 and 0x006E0844; 0x00107CFC over 0x0010B6E0).
class Part107CFC {
public:
    static constexpr uint32_t k3dsSize = 0x8C;
    explicit Part107CFC(uint32_t address3ds);

    uint32_t m08 = 4;              // +0x08
    uint32_t m0C = 3;              // +0x0C
    uint32_t m10 = 0x4000;         // +0x10
    uint32_t m14 = 0x4000;         // +0x14
    uint32_t m18 = 0;              // +0x18
    uint32_t m1C = 0;              // +0x1C
    uint32_t m20 = 0;              // +0x20
    uint8_t m24 = 1;               // +0x24: 0 in 0x0010B6E0, 1 once 0x00107CFC is done
    uint8_t m25 = 1;               // +0x25
    uint8_t m26 = 0;               // +0x26
    int32_t m28 = -1;              // +0x28
    uint8_t m2C = 1;               // +0x2C
    uint32_t m30 = 4;              // +0x30
    uint32_t m34 = 0;              // +0x34
    uint32_t m38 = 0x4000;         // +0x38
    uint32_t m3C = 0x20000;        // +0x3C
    uint32_t m40 = 3;              // +0x40
    uint32_t m44 = 0x4000;         // +0x44
    uint32_t m48 = 0x2000;         // +0x48
    uint8_t m4C = 1;               // +0x4C
    uint8_t m4D = 0;               // +0x4D
    uint8_t m4E = 1;               // +0x4E
    int32_t m50 = -1;              // +0x50
    uint8_t m54 = 0;               // +0x54
    uint32_t m58 = 0;              // +0x58
    uint8_t m5C = 0;               // +0x5C
    uint8_t m5D = 0;               // +0x5D
    sead::OffsetList list60;       // +0x60 (its offset 4)
    sead::CriticalSection cs;      // +0x70
};

// A 0x230-byte part of Part107C90 (vtables 0x006F6C94 and 0x006F6CB4 at +0x0C; 0x0010CAAC over 0x0010D370 and
// 0x0010DECC). +0x14 to +0x213 is a buffer the constructor leaves as it was.
class Part10CAAC {
public:
    static constexpr uint32_t k3dsSize = 0x230;
    uint32_t m04 = 0;       // +0x04
    uint32_t m08 = 0;       // +0x08
    uint32_t m10 = 0;       // +0x10
    uint16_t m214 = 0;      // +0x214
    uint8_t m216 = 0;       // +0x216
    uint32_t m218 = 0;      // +0x218
    uint32_t m21C = 0;      // +0x21C
    uint32_t m220 = 0;      // +0x220
    uint32_t m224 = 0;      // +0x224
    uint32_t m228 = 0;      // +0x228
    uint8_t m22C = 0;       // +0x22C
};

// What a sound player's volume ramp calls (4 bytes): the player.
class PlayerVolume {
public:
    static constexpr uint32_t k3dsSize = 4;
    explicit PlayerVolume(SoundPlayer* player_) : player(player_) {}
    // 0x00320EBC: the ramp's value as the player's volume.
    void set(float value) { player->setVolume(value); }
    SoundPlayer* player;   // +0x00
};

// The singleton's +0x24 (0x1A8 bytes, vtables 0x006E0790, 0x006E07D4 at +0x04, 0x006E07EC at +0x11C; 0x00107C90
// over 0x0010B64C and 0x0010C67C): the game's sound archive player. Mostly rings and zeros at the start; the library
// fills in the players (+0x1C, +0x20) and the sound heap (+0x144) when the archive opens.
class Part107C90 {
public:
    static constexpr uint32_t k3dsSize = 0x1A8;
    explicit Part107C90(uint32_t address3ds);

    // 0x00320F90: a volume ramp for each sound player, each calling the player's volume through a delegate.
    void buildPlayerVolumes();

    uint32_t m08 = 0;                 // +0x08
    uint32_t m0C = 0x006F0410;        // +0x0C: a vtable word that no later constructor replaces (a member's)
    Part107C90* self10;               // +0x10: the object at +0x04 (this + 4)
    uint32_t m14[2] = {};             // +0x14
    uint32_t playerCount = 0;         // +0x1C
    SoundPlayer* players = nullptr;   // +0x20
    uint32_t m24[2] = {};             // +0x24
    uint32_t m2C = 0;                 // +0x2C
    Ring ring30;                      // +0x30
    uint32_t m38 = 0;                 // +0x38
    Ring ring3C;                      // +0x3C
    // +0x44: a member with vtable 0x006F0580
    uint32_t m48[5] = {};             // +0x48
    Ring ring5C;                      // +0x5C
    uint32_t m64 = 0;                 // +0x64
    Ring ring68;                      // +0x68
    uint32_t m70[3] = {};             // +0x70
    Ring ring7C;                      // +0x7C
    uint32_t m84 = 0;                 // +0x84
    Ring ring88;                      // +0x88
    // +0x90: a member with vtable 0x006F0568
    uint32_t m94[5] = {};             // +0x94
    Ring ringA8;                      // +0xA8
    uint32_t mB0 = 0;                 // +0xB0
    Ring ringB4;                      // +0xB4
    uint32_t mBC[3] = {};             // +0xBC
    Ring ringC8;                      // +0xC8
    uint32_t mD0 = 0;                 // +0xD0
    Ring ringD4;                      // +0xD4
    uint32_t mF4 = 0;                 // +0xF4
    // +0xF8: a member with vtable 0x006F08E4 whose word at +0x04 points at the next (+0x104, vtable 0x006F0914)
    uint32_t m100 = 0;                // +0x100
    uint32_t m108[5] = {};            // +0x108
    uint32_t m120[10] = {};           // +0x120
    Part10CAAC* part140 = nullptr;    // +0x140: null when the heap had no room
    void* soundHeap = nullptr;        // +0x144: the library's sound heap (SoundLibrary::saveHeapState)
    uint8_t m148 = 0;                 // +0x148
    sead::CriticalSection cs;         // +0x14C
    uint8_t m168 = 0;                 // +0x168
    sead::ObjArray<Ramp> volumes;                                     // +0x16C
    sead::ObjArray<PlayerVolume> playerVolumes;                       // +0x180
    sead::ObjArray<sead::Delegate1<PlayerVolume, float>> setters;     // +0x194 (vtable 0x006F7BCC)
};

// The singleton's +0x28 (0x24 bytes, vtable 0x006F6E1C; 0x00109758): what the start links, and a list of two of the
// other members (offset 4).
class Links109758 {
public:
    static constexpr uint32_t k3dsSize = 0x24;
    Links109758() { list14.offset = 4; }
    void* m04 = nullptr;           // +0x04: the singleton's +0x20
    uint32_t m08 = 0;              // +0x08
    void* m0C = nullptr;           // +0x0C: the singleton's +0x24
    void* m10 = nullptr;           // +0x10: the singleton's +0x2C
    sead::OffsetList list14;       // +0x14 (its offset 4)

    // 0x00109730: `node` goes at the end of the list.
    void append(sead::ListNode* node) { list14.pushBack(node); }
};

// The singleton's +0x2C (0x30 bytes, vtable 0x006F7064; 0x001097A4): the sound archive's path, once given.
class Archive1097A4 {
public:
    static constexpr uint32_t k3dsSize = 0x30;
    // 0x00109790: the path kept (its text pointer) and the flag set.
    void setPath(const sead::SafeString& p) {
        path.str = p.str;
        hasPath = 1;
    }
    uint8_t hasPath = 0;           // +0x04
    uint32_t m08 = 0;              // +0x08
    uint32_t m0C = 0;              // +0x0C
    uint32_t m10 = 0;              // +0x10
    float m14 = 1.0f;              // +0x14
    uint32_t m18 = 0;              // +0x18
    uint32_t m1C = 0;              // +0x1C
    sead::SafeString path;         // +0x20 (vtable 0x006F5988), empty at first: the text at 0x006C57E0
    uint32_t m28 = 0;              // +0x28
    uint32_t m2C = 0;              // +0x2C
};

// The singleton's +0x30 (0x1C bytes, vtable 0x006F5270; 0x001095EC), in Links109758's list.
class Part1095EC {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    sead::ListNode node;           // +0x04
    uint32_t m0C = 0;              // +0x0C
    uint32_t m10 = 2;              // +0x10
    uint8_t m14 = 0;               // +0x14
    EffectBus** buses = nullptr;   // +0x18: the aux buses, set by the library once it is started

    // 0x0048CD0C: the holder handed to bus `bus`. A bus taking effects gets it at once (its work buffer taken, then
    // the library asked to start it); a bus that is busy puts it at the end of its waiting list. False when the
    // buffer or the library refuses.
    bool appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap);
};

// 0x3C bytes, vtables 0x006F02FC and 0x006F031C at +0x04 (0x0010C51C).
class Part10C51C {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    uint32_t m08 = 0;                           // +0x08
    uint32_t m0C = 0;                           // +0x0C
    Ring ring10;                                // +0x10
    Angles10C4E4* angles = &gAngles0079D15C;    // +0x18
    uint32_t m1C = 0x20;                        // +0x1C
    float m20 = 0.9f;                           // +0x20
    float m24 = 0.0f;                           // +0x24
    int32_t m28 = -1;                           // +0x28
    uint32_t m2C = 0;                           // +0x2C
    uint32_t m30 = 0;                           // +0x30
    uint32_t m34 = 0;                           // +0x34
    uint8_t m38 = 0;                            // +0x38
};

// 0x6C bytes of floats (0x0010C5EC).
struct Params10C5EC {
    static constexpr uint32_t k3dsSize = 0x6C;
    float m00[18] = {};       // +0x00
    float m48 = 1.0f;         // +0x48
    float m4C = 1.0f;         // +0x4C
    float m50 = 1.0f;         // +0x50
    uint32_t m54 = 0;         // +0x54
    float m58 = 0.5f;         // +0x58
    float m5C = 1.0f;         // +0x5C
    uint8_t m60 = 1;          // +0x60
    uint32_t m64 = 0;         // +0x64
    uint32_t m68 = 0;         // +0x68
};

// Six numbers (0x18 bytes) that 0x001064F8 makes three of; 0x0010C58C copies the first into Params10C5EC's +0x48.
struct Floats6 {
    static constexpr uint32_t k3dsSize = 0x18;
    float m00, m04, m08;
    uint32_t m0C;
    float m10, m14;
};

class Part1064F8;

// 0x4C bytes, vtable 0x006D68A0 (0x00109D78, over Angles10C4E4's constructor).
class Part109D78 : public Angles10C4E4 {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    Part109D78(Part1064F8* owner_, float* at80_);

    Part1064F8* owner;        // +0x14
    float* at80;              // +0x18: the owner's +0x80
    float m1C = 0.0f;         // +0x1C
    float m20 = 0.29641333f;  // +0x20 (the word 0x3E97C37D)
    float m24 = 0.29641333f;  // +0x24
    Ramp ramp;                // +0x28, at 1
    float m40 = 0.0f;         // +0x40
    float m44 = 0.0f;         // +0x44
    uint8_t m48 = 1;          // +0x48
};

// The singleton's +0x34 (0xA4 bytes, vtable 0x006C7BC0; 0x001064F8 over 0x0010B418), in Links109758's list: two
// parts, a Part109D78, three Floats6, a matrix (vtable 0x006F5108) copied from the identity at 0x007A96F0, and floats.
class Part1064F8 {
public:
    static constexpr uint32_t k3dsSize = 0xA4;
    Part1064F8();

    sead::ListNode node;               // +0x04
    Part10C51C* part0C = nullptr;      // +0x0C
    Params10C5EC* params = nullptr;    // +0x10
    uint32_t m14 = 0;                  // +0x14
    Part109D78* part18 = nullptr;      // +0x18
    Floats6* floats1C = nullptr;       // +0x1C
    Floats6* floats20 = nullptr;       // +0x20
    Floats6* floats24 = nullptr;       // +0x24
    float matrix[12];                  // +0x2C (the matrix object at +0x28)
    float m5C[17];                     // +0x5C
    uint8_t mA0 = 0;                   // +0xA0
    uint8_t mA1 = 1;                   // +0xA1
    uint8_t mA2 = 0;                   // +0xA2
};

// The identity matrix at 0x007A96F0 (3 rows of 4; the static initializer 0x005A8630 sets it).
extern const float kIdentity007A96F0[12];

// The singleton's +0x40 (0x88 bytes; 0x00106FC4 over 0x0010C428): a ring the play-by-name calls fill.
class Ring106FC4 : public Part10C428 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    sead::ListImpl list58;      // +0x58
    uint32_t m64 = 0;           // +0x64
    uint32_t m68[4] = {};       // +0x68
    int32_t m78 = -1;           // +0x78
    int32_t m7C = -1;           // +0x7C
    uint32_t m80 = 0x00FFFFFF;  // +0x80
    uint8_t m84 = 1;            // +0x84
    uint8_t m85 = 1;            // +0x85
    uint8_t m86 = 1;            // +0x86
};

// The singleton's +0x44 (0x10 bytes; 0x00107AE0): a list (its offset 0x18).
struct List107AE0 : sead::OffsetList {
    static constexpr uint32_t k3dsSize = 0x10;
    List107AE0() { offset = 0x18; }
};

// A part of the first music machine (vtable 0x006D68BC; 0x0010A464): a disposer in the current heap.
class Part10A464 : public sead::IDisposer {
public:
    explicit Part10A464(uint32_t address3ds);
    ~Part10A464() override;

    uint32_t m10 = 0;      // +0x10
    uint32_t m14 = 0;      // +0x14
    uint32_t m2C = 0;      // +0x2C
    uint32_t m30 = 0;      // +0x30
    int32_t m34 = -1;      // +0x34
    int32_t m38 = -1;      // +0x38
    int32_t m3C = -1;      // +0x3C
    int32_t m40 = -1;      // +0x40
    uint32_t m44 = 0;      // +0x44
    uint32_t m48 = 0;      // +0x48
    uint32_t m4C = 0;      // +0x4C
    uint8_t m50 = 0;       // +0x50
    uint8_t m51 = 0xFF;    // +0x51
    uint32_t m58 = 0;      // +0x58
};

// 0x38 bytes, vtable 0x006F5784 (0x0010B7D8): a node of a tree, with a value, a byte, its parent and a list of its
// children (their node at +0x30).
class Node10B7D8 {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Node10B7D8(float v, uint8_t b) : m04(v), m08(v), m18(b) { children.offset = 0x30; }   // 0x0010B7D8
    // 0x0010B7A4: `child` goes at the end of the children, with this as its parent.
    void addChild(Node10B7D8* child) {
        children.pushBack(&child->childNode);
        child->parent = this;
    }

    float m04;                    // +0x04
    float m08;                    // +0x08
    float m0C = 0.0f;             // +0x0C
    uint32_t m10 = 0;             // +0x10
    uint32_t m14 = 0;             // +0x14
    uint8_t m18;                  // +0x18
    Node10B7D8* parent = nullptr; // +0x1C
    sead::OffsetList children;    // +0x20 (its offset 0x30)
    sead::ListNode childNode;     // +0x30
};

// The singleton's +0x54 (0x110 bytes; 0x00107D38): seventeen delegates (vtable 0x006F7B3C) on itself, one for each of
// the seventeen command functions of the table at 0x006A37F0. Who calls them is not found (docs/sound.md).
class Commands107D38 {
public:
    static constexpr uint32_t k3dsSize = 0x110;
    using Command = void (Commands107D38::*)();
    static const Command kCommands[17];   // the table at 0x006A37F0
    Commands107D38();

    void command003217B0();
    void command00321738();
    void command0032181C();
    void command00321800();
    void command0032140C();
    void command00321610();
    void command0032153C();
    void command00321690();
    void command00321634();
    void command00321560();
    void command00321570();
    void command00321650();
    void command003213FC();
    void command003214AC();
    void command003214F4();
    void command00321678();
    void command00321660();

    sead::Delegate<Commands107D38> commands[17];   // +0x00
};

}  // namespace sound
}  // namespace albw

#endif
