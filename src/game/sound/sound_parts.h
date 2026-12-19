// The parts the sound system's start makes (docs/sound.md, "The game's sound system"). What most of them are for is not
// known yet: they are named by their constructor's address and their members by offset, until the code that uses them
// is ported. Each class's comment gives its vtable on the 3DS; nothing reads a vtable word, so none is kept here.
#ifndef ALBW_GAME_SOUND_SOUND_PARTS_H
#define ALBW_GAME_SOUND_SOUND_PARTS_H

#include <cstddef>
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

class AudioMgr;
class EffectHolder;
class Part10B64C;

// nw::snd's SoundSystemParam as the framework part keeps it (0x24 bytes, at its +0x30): what nw::snd's sound system is
// sized and started with. What each member means is nw::snd's business and not checked: they are named by offset.
struct SystemParams {
    uint32_t m00 = 4;          // +0x00
    uint32_t m04 = 0;          // +0x04
    uint32_t m08 = 0x4000;     // +0x08
    uint32_t m0C = 0x20000;    // +0x0C
    uint32_t m10 = 3;          // +0x10
    uint32_t m14 = 0x4000;     // +0x14
    uint32_t m18 = 0x2000;     // +0x18
    uint8_t m1C = 1;           // +0x1C
    uint8_t m1D = 0;           // +0x1D
    uint8_t m1E = 1;           // +0x1E
    uint8_t m1F = 0;           // +0x1F: padding, copied with the rest
    int32_t m20 = -1;          // +0x20
};

// A member of the audio manager's list (the sound system's +0x30 and +0x34): its place in the list (+0x04) and the
// slots the manager calls.
class AudioMember {
public:
    // Slot +0x14: started by the manager, with the heap it was given.
    virtual void start(AudioMgr* mgr, sead::Heap* heap) = 0;
    // Slot +0x18: stopped by the manager's stop.
    virtual void stop() = 0;
    // Slot +0x2C: 0x0057EAB8 in both members: false. 0x0057E050 asks it of each member.
    virtual bool slot2C() const { return false; }

    sead::TListNode<AudioMember> node{this};   // +0x04

protected:
    ~AudioMember() = default;
};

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
    // A link that joins a ring later: both words zero.
    explicit Ring(std::nullptr_t) : prev(nullptr), next(nullptr) {}
    Ring(const Ring&) = delete;
    Ring& operator=(const Ring&) = delete;
    // 0x00112364's link: `link` goes just after this one, and `count` goes up by one.
    void insertAfter(Ring* link, uint32_t& count) {
        link->prev = this;
        link->next = next;
        next = link;
        link->next->prev = link;
        count += 1;
    }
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

    // 0x0052EF94: whether it is in use (+0x109 set, or its handle holding a sound) and the archive's label for its
    // +0xE0, cut to 63 characters, has `name` in it (sead's include); false with no label.
    bool labelHas(const sead::SafeString& name) const;
    // 0x0052EF04 (the same code as RingEntry::isSound): whether it is the sound `id`: in use (+0x109 set, or its handle
    // holding a sound), and `id` is either its handle's sound's (+0xE0 when the handle holds none) or its +0xE4.
    bool isSound(uint32_t id) const;
    // The entry a node of Pool107AF8's lists belongs to (their offset, 8, is the node's place).
    static Entry109A64* entryOf(sead::ListNode* n) { return static_cast<sead::TListNode<Entry109A64>*>(n)->data; }

    uint32_t m00 = 0;                           // +0x00
    uint32_t m04 = 0;                           // +0x04
    sead::TListNode<Entry109A64> node{this};    // +0x08: its place in Pool107AF8's lists
    uint32_t m10[4] = {};                       // +0x10
    SoundHandle handle20;                       // +0x20: holding no sound, as the constructor leaves it
    SoundHandle* handle = &handle20;            // +0x24: the handle in use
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

    // 0x005471B4: whether an entry of the second list has `name` in its label (labelHas).
    bool anyLabelHas(const sead::SafeString& name);
    // 0x0054722C (through 0x00547224 on the sound system): whether an entry of the second list is the sound `id`
    // (isSound).
    bool anyIsSound(uint32_t id);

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

// The audio manager's framework part (0x8C bytes, vtables 0x006F572C and 0x006F5778; 0x0010B6E0): the settings nw::snd's
// sound system is started with, and the start. The manager makes one of these when its list object gives none; the
// game's is the sound system's +0x20, a Part107CFC.
class Part10B6E0 {
public:
    static constexpr uint32_t k3dsSize = 0x8C;
    explicit Part10B6E0(uint32_t address3ds);
    virtual ~Part10B6E0() = default;
    // Slot +0x0C, the deleting destructor: 0x0048F260 (the lock at +0x70 destroyed, then the block freed).
    void destroy();

    // Slot +0x10: 0x0048EF78, nw::snd's sound system started with the settings (docs/sound.md, "The audio manager").
    virtual void start();
    // Slot +0x14: 0x0048F20C. Not ported: stops the program.
    void stop();
    // Slot +0x24: 0x0048F0B0, the holder's effect handed to nw::snd's aux bus `busId` (1 is bus B; anything else bus
    // A) by the effect's kind. nw::snd's answer.
    bool appendEffect(int8_t busId, EffectHolder* holder);

    uint32_t m08 = 4;              // +0x08: copied into params.m00 by the start
    uint32_t m0C = 3;              // +0x0C: into params.m10
    uint32_t m10 = 0x4000;         // +0x10: into params.m08
    uint32_t m14 = 0x4000;         // +0x14: into params.m14
    sead::Heap* workHeap = nullptr;   // +0x18: where the start takes nw::snd's work memory (null: the current heap)
    void* work = nullptr;          // +0x1C: nw::snd's work memory
    uint32_t workSize = 0;         // +0x20
    uint8_t m24 = 0;               // +0x24: into params.m04; 1 in a Part107CFC
    uint8_t m25 = 1;               // +0x25: into params.m1C
    uint8_t m26 = 0;               // +0x26: into params.m1D
    int32_t m28 = -1;              // +0x28: into params.m20
    uint8_t m2C = 1;               // +0x2C: into params.m1E
    SystemParams params;           // +0x30
    uint8_t paramsSet = 0;         // +0x54: set by the start
    void* userWork = nullptr;      // +0x58: the user work memory, with userWorkOnly
    uint8_t userWorkOnly = 0;      // +0x5C: set, the start hands nw::snd a user work area and only sizes the rest
    uint8_t started = 0;           // +0x5D: set once nw::snd's sound system is started
    sead::OffsetList list60;       // +0x60 (its offset 4)
    sead::CriticalSection cs;      // +0x70
};

// The sound system's +0x20 (vtables 0x006E07F8 and 0x006E0844; 0x00107CFC over 0x0010B6E0).
class Part107CFC : public Part10B6E0 {
public:
    explicit Part107CFC(uint32_t address3ds);
    // Slot +0x10: 0x00321368, the base's start, then nn::snd's master volume (1.0), 0x003DE2D0 with 0, and nw::snd's
    // output mode set from nn::snd's (0, 1 or 2; any other is left).
    void start() override;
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

// The audio manager's archive player (0x16C bytes, vtables 0x006F56C4, 0x006F5708 at +0x04, 0x006F5720 at +0x11C;
// 0x0010B64C over 0x0010C67C): its library side is nw::snd's (docs/sound.md, "The library's side"). The manager makes
// one when its list object gives none; the game's is the sound system's +0x24, a Part107C90. Mostly rings and zeros at
// the start; the library fills in the players (+0x1C, +0x20) and the sound heap (+0x144) when the archive opens.
class Part10B64C {
public:
    static constexpr uint32_t k3dsSize = 0x16C;
    explicit Part10B64C(uint32_t address3ds);
    // Slot +0x0C, the deleting destructor: 0x0048EEB0 over 0x0048EEC0. Not ported: stops the program.
    void destroy();

    // Slot +0x10: 0x0048EABC, nothing.
    void start() {}
    // Slot +0x14: 0x0048ED90. Not ported: stops the program.
    void stop();
    // 0x0048EB14: the player's memory the library asks for, scaled by `scale`, then allocate. `userArg` is the user
    // area asked for (the holder's +0x18), `streamArg` what the stream buffer is sized from (its +0x1C).
    void setUp(float scale, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048EB80: the same with `extra` bytes added to the player's memory instead of a scale.
    void setUpWith(uint32_t extra, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048EBE8: the stream buffer, the player's memory (`size`, none when 0) and the user area (when `userArg` is set)
    // taken from `heap`, 0x20-aligned, and nw::snd's archive player set up in them.
    void allocate(bool archive, uint32_t size, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048ED44: every sound player's sounds stopped with `frames` of fade.
    void stopAllSounds(int32_t frames);

    uint32_t m08 = 0;                 // +0x08
    uint32_t m0C = 0x006F0410;        // +0x0C: a vtable word that no later constructor replaces (a member's)
    Part10B64C* self10;               // +0x10: the object at +0x04 (this + 4)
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
    void* streamBuffer = nullptr;     // +0x120: sized by the library (0x00569F3C)
    uint32_t streamSize = 0;          // +0x124
    void* playerBuffer = nullptr;     // +0x128: the archive player's own memory
    uint32_t playerSize = 0;          // +0x12C
    uint32_t playerNeed = 0;          // +0x130: what the library says the archive player needs (0x0056A0D0)
    uint32_t m134 = 0;                // +0x134
    void* userBuffer = nullptr;       // +0x138: sized by the library (0x0056A0A0)
    uint32_t userSize = 0;            // +0x13C
    Part10CAAC* part140 = nullptr;    // +0x140: null when the heap had no room
    void* soundHeap = nullptr;        // +0x144: the library's sound heap (SoundLibrary::makeSoundHeap)
    uint8_t m148 = 0;                 // +0x148
    sead::CriticalSection cs;         // +0x14C
    uint8_t m168 = 0;                 // +0x168
};

// The sound system's +0x24 (0x1A8 bytes, vtables 0x006E0790, 0x006E07D4 at +0x04, 0x006E07EC at +0x11C; 0x00107C90 over
// 0x0010B64C): the game's sound archive player, with a volume ramp for each of its sound players.
class Part107C90 : public Part10B64C {
public:
    static constexpr uint32_t k3dsSize = 0x1A8;
    explicit Part107C90(uint32_t address3ds) : Part10B64C(address3ds) {}

    // 0x00320F90: a volume ramp for each sound player, each calling the player's volume through a delegate.
    void buildPlayerVolumes();
    // 0x00320E80: the volume ramp of the sound player `id` (0x04000000 and up, below +0x1C's count of them) set to
    // `value` over `frames`; nothing for another id. A player past `volumes` has no ramp, and the original sets one
    // through null there.
    void setPlayerVolume(uint32_t id, uint32_t frames, float value);

    sead::ObjArray<Ramp> volumes;                                     // +0x16C
    sead::ObjArray<PlayerVolume> playerVolumes;                       // +0x180
    sead::ObjArray<sead::Delegate1<PlayerVolume, float>> setters;     // +0x194 (vtable 0x006F7BCC)
};

// The default third part of the audio manager (0x10 bytes, vtable 0x006F6778; 0x00493EAC over 0x0048CF5C, vtable
// 0x006F52C8): the manager makes one when its list object gives none, which the game's never does (its +0x08 is 0).
class Part493EAC {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    // Slot +0x08: 0x0048CF50 into 0x0048CF54, the manager kept.
    void attach(AudioMgr* mgr_) { mgr = mgr_; }
    // Slot +0x0C: 0x00493D8C. Once the fade at 0x007A3AAC reaches 0 with the state at 1 and +0x08 at 1, every sound
    // player's sounds are stopped at once and +0x08 becomes 2. Never called; preserved.
    void update();
    // Slot +0x14: 0x0057EE84, true when +0x08 is set, else 0x0057E050's answer. Never called; preserved.
    bool slot14() const;
    // Slot +0x04: 0x00493EDC, sead's delete (0x0058FA5C).

    AudioMgr* mgr = nullptr;   // +0x04
    uint8_t m08 = 0;           // +0x08
    uint8_t state = 0;         // +0x09: 1 turns to 2 when the fade reaches 0; 2, nothing is done
    float m0C = 1.0f;          // +0x0C
};

// The fade 0x00493D8C reads (the four words at 0x007A3AAC): from `from` to `to` over `frames`, `frame` of them gone.
struct Fade007A3AAC {
    float from = 0.0f;      // +0x00
    float to = 0.0f;        // +0x04
    int32_t frames = 0;     // +0x08
    int32_t frame = 0;      // +0x0C
};
extern Fade007A3AAC gFade007A3AAC;

class Archive1097A4;

// The sound system's +0x28 (0x24 bytes, vtable 0x006F6E1C; 0x00109758): the parts the audio manager is started with,
// and its members (offset 4), which the manager's start moves into its own list. The AudioTask is given it as its
// parameter (0x00588054, from the root task's prepare).
class Links109758 {
public:
    static constexpr uint32_t k3dsSize = 0x24;
    Links109758() { list14.offset = 4; }
    Part10B6E0* framework = nullptr;   // +0x04: the sound system's +0x20
    Part493EAC* third = nullptr;       // +0x08: none in the game
    Part10B64C* player = nullptr;      // +0x0C: the sound system's +0x24
    Archive1097A4* holder = nullptr;   // +0x10: the sound system's +0x2C
    sead::OffsetList list14;           // +0x14 (its offset 4)

    // 0x00109730: `node` goes at the end of the list.
    void append(sead::ListNode* node) { list14.pushBack(node); }
};

// The sound system's +0x2C (0x30 bytes, vtable 0x006F7064; 0x001097A4): how the sound archive is opened (by path or
// from memory) and the sizes the archive player is set up with.
class Archive1097A4 {
public:
    static constexpr uint32_t k3dsSize = 0x30;
    // 0x00109790: the path kept (its text pointer) and the kind set to 1.
    void setPath(const sead::SafeString& p) {
        path.str = p.str;
        kind = 1;
    }
    // Slot +0x10: 0x004991E4 into 0x004991F0. The manager kept, then the archive opened in the manager's archive
    // player's data manager, by kind: 1 and 3 by path, 2 from memory; any other, nothing.
    void open(AudioMgr* mgr_);
    // Slot +0x14: 0x004992EC into 0x004992F4. The manager's archive player set up from the sizes here, then its sound
    // heap of soundHeapSize bytes made.
    void setUp();
    // Slot +0x18: 0x00499408, nothing.
    void stop() {}

    uint8_t kind = 0;              // +0x04
    sead::Heap* heap = nullptr;    // +0x08: where the opens and the set-up take memory (null: the current heap)
    uint32_t soundHeapSize = 0;    // +0x0C
    uint32_t extra = 0;            // +0x10: set, the archive player gets this many bytes more (0x0048EB80)
    float scale = 1.0f;            // +0x14: else its own buffer is scaled by this (0x0048EB14)
    uint32_t m18 = 0;              // +0x18: sizes the archive player's user area (0x0056A0A0), when set
    uint32_t m1C = 0;              // +0x1C: sizes its stream buffer (0x00569F3C)
    sead::SafeString path;         // +0x20 (vtable 0x006F5988), empty at first: the text at 0x006C57E0
    uint32_t memory = 0;           // +0x28: the archive in memory, for kind 2
    AudioMgr* mgr = nullptr;       // +0x2C
};

// The sound system's +0x30 (0x1C bytes, vtable 0x006F5270; 0x001095EC), in Links109758's list: the aux buses.
class Part1095EC : public AudioMember {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    // Slot +0x14: 0x0048CB18, once: the manager kept, and busCount buses made in `heap`.
    void start(AudioMgr* mgr_, sead::Heap* heap) override;
    // Slot +0x18: 0x0048CEC0. Not ported: stops the program.
    void stop() override;

    AudioMgr* mgr = nullptr;       // +0x0C
    int32_t busCount = 2;          // +0x10
    uint8_t started = 0;           // +0x14
    EffectBus** buses = nullptr;   // +0x18

    // 0x0048CD0C: the holder handed to bus `bus`. A bus taking effects gets it at once (its work buffer taken, then
    // the bus's owner's framework part asked to start it); a bus that is busy puts it at the end of its waiting list.
    // False when the buffer or nw::snd refuses.
    bool appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap);
};

// 0x3C bytes, vtables 0x006F02FC and 0x006F031C at +0x04 (0x0010C51C).
class Part10C51C {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    uint32_t m08 = 0;                           // +0x08
    uint32_t listenerCount = 0;                 // +0x0C
    Ring listeners;                             // +0x10: the Params10C5EC joined by 0x0048C6A0 (their +0x64)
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
    Ring link{nullptr};       // +0x64: its place in Part10C51C's listeners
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
class Part1064F8 : public AudioMember {
public:
    static constexpr uint32_t k3dsSize = 0xA4;
    Part1064F8();
    // Slot +0x14: 0x0048C6A0. With an archive the library says is available: the 3D manager (+0x0C) given its work
    // memory from `heap` and started, and the listener (+0x10) joined to it.
    void start(AudioMgr* mgr, sead::Heap* heap) override;
    // Slot +0x18: 0x0048C7A0. Not ported: stops the program.
    void stop() override;

    Part10C51C* part0C = nullptr;      // +0x0C
    Params10C5EC* params = nullptr;    // +0x10
    void* work = nullptr;              // +0x14: the 3D manager's work memory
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

// An entry of the ring's list (+0x58): a sound the ring keeps track of. Only the members the ring's code reads and
// writes are here; the entry's size, what makes one and the rest of it are not traced.
struct RingEntry {
    // 0x0052EF6C: whether it is in use: +0x109 set, or its handle holding a sound.
    bool active() const;
    // 0x0052EF04: whether it is the sound `id`: in use, and `id` is either its handle's sound's (+0xE0 when the
    // handle holds none) or its +0xE4.
    bool isSound(uint32_t id) const;
    // 0x00110DB8: +0x109 cleared, +0xF8 0 and +0xF4 0x00FFFFFF, then its handle's sound stopped over `frames`
    // (0x00110DDC).
    void stop(int32_t frames);
    // 0x001E0634: the volume `volume` (+0x104) given to its sound over `frames` (below 0 taken as 0), when its handle
    // holds one. With +0x108 clear, nothing when +0x100 is below `volume`; with +0x110 clear, +0x100 becomes `volume`,
    // otherwise +0x104 is +0x100 times it.
    void setVolume(float volume, int32_t frames);

    sead::ListNode node;            // +0x00: its place in the ring's list
    SoundHandle* handle = nullptr;  // +0x24
    uint32_t mE0 = 0;               // +0xE0
    uint32_t mE4 = 0;               // +0xE4
    uint32_t mF4 = 0;               // +0xF4
    uint32_t mF8 = 0;               // +0xF8
    float m100 = 0.0f;              // +0x100
    float m104 = 0.0f;              // +0x104
    uint8_t m108 = 0;               // +0x108
    uint8_t m109 = 0;               // +0x109
    uint8_t m110 = 0;               // +0x110
};

// 0x00110DDC (nw::snd's SoundHandle::Stop): the sound the handle holds stopped over `frames`; nothing when it holds
// none.
void stopHandle(SoundHandle& handle, int32_t frames);

// The singleton's +0x40 (0x88 bytes; 0x00106FC4 over 0x0010C428): a ring the play-by-name calls fill.
class Ring106FC4 : public Part10C428 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    // 0x0025BDA4: the sound named `name` started (its id from the archive, 0x00587FCC); 0 when the archive has no
    // such sound or the start is refused. Ported up to the ring's check (0x0025B970).
    // `ring` is the singleton's +0x40, read only once the id is known.
    static uint32_t startByName(Ring106FC4* ring, const sead::SafeString& name);
    // 0x0025B970: whether the sound `id` may start, by its player and its user parameter (the archive's answers; with
    // its bit 2, not while the sound system's pool has the sound); ported up to the call its bit 3 leads to
    // (0x002DF174).
    bool mayStart(uint32_t id);
    // 0x0025BAAC: the sound `name` started (startById) once the archive's id is known (0x00587FCC); null when the
    // archive has no such sound.
    static RingEntry* startByIdNamed(Ring106FC4* ring, const sead::SafeString& name);
    // 0x0025BAE4, up to the entry's start: null unless +0x84 is set or the sound's player (0x005883B0) is 3, or 5 to
    // 7 with +0x85 set; then the list's entry that is the sound restarted (0x001E0090), or a free one taken
    // (0x002DEB34); neither is ported (both stop the program).
    RingEntry* startById(uint32_t id);
    // 0x0025BCAC: the sounds of the list that are the archive's item `name` stopped (stopById); nothing when the
    // archive has no such item. `ring` is the singleton's +0x40, read only once the id is known.
    static void stopByName(Ring106FC4* ring, const sead::SafeString& name, int32_t frames);
    // 0x0025BCE8: each entry of the list walked: one no longer in use is taken out; one that is the sound `id` is
    // stopped over `frames`, and taken out too when `frames` is 0. Nothing for the id 0xFFFFFFFF.
    void stopById(uint32_t id, int32_t frames);
    // An entry from its node (its first member; the list's offset, +0x64, is 0 from the constructor 0x00106FC4).
    static RingEntry* entryOf(sead::ListNode* node) { return reinterpret_cast<RingEntry*>(node); }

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

    // 0x00539200: whether it has an entry (+0x10).
    bool started() const { return entry != nullptr; }
    // 0x0025B838: its entry given the volume (RingEntry::setVolume); nothing with none.
    void setVolume(float volume, int32_t frames);
    // 0x0025B6A8 and 0x0025B74C: the entry taken, then its sound sent the command 0x0B. Not ported (both stop): they
    // run only after a start, which stops before them.
    void take(RingEntry* e);
    void command0B(int8_t value);

    RingEntry* entry = nullptr;   // +0x10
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
// children (their node at +0x30). Its first members are a ramp's: 0x0029740C sets one with the ramp's 0x0010C7F8.
class Node10B7D8 : public Ramp {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Node10B7D8(float v, uint8_t b) : Ramp(v), m18(b) { children.offset = 0x30; }   // 0x0010B7D8
    // 0x0010B7A4: `child` goes at the end of the children, with this as its parent.
    void addChild(Node10B7D8* child) {
        children.pushBack(&child->childNode);
        child->parent = this;
    }

    uint8_t m18;                  // +0x18
    Node10B7D8* parent = nullptr; // +0x1C
    sead::OffsetList children;    // +0x20 (its offset 0x30)
    sead::ListNode childNode;     // +0x30
};

// The singleton's +0x54 (0x110 bytes; 0x00107D38): seventeen one-argument delegates (vtable 0x006F7B3C, invoke
// 0x0068B714) on itself, one for each of the seventeen command functions of the table at 0x006A37F0. The event
// scripts reach them through SoundSystem::runCommand (docs/sound.md, "The sound commands"). Each command takes the
// script's argument; where it reaches a function not ported yet, the program stops there.
class Commands107D38 {
public:
    static constexpr uint32_t k3dsSize = 0x110;
    using Command = void (Commands107D38::*)(int32_t);
    static const Command kCommands[17];   // the table at 0x006A37F0
    Commands107D38();

    void command003217B0(int32_t arg);   // a sound by name (0x00711FC8), started by the ring (0x0025BDA4)
    void command00321738(int32_t arg);   // the same names, to 0x0025BCAC
    void command0032181C(int32_t arg);   // a music row (0x007120E4)
    void command00321800(int32_t arg);   // the music stopped (0x00297298)
    void command0032140C(int32_t arg);   // a music row, to 0x00297138
    void command00321610(int32_t arg);   // the singleton's +0x74: 1 for an argument above 0, 0 for 0
    void command0032153C(int32_t arg);   // the same for +0x76
    void command00321690(int32_t arg);   // a music row, to 0x004EBB28
    void command00321634(int32_t arg);   // to 0x004EC4FC
    void command00321560(int32_t arg);   // to 0x004EB4A4
    void command00321570(int32_t arg);   // a music row, to 0x00296784
    void command00321650(int32_t arg);   // the music machines in the first three lists marked (0x00296A38)
    void command003213FC(int32_t arg);   // to 0x002973C4
    void command003214AC(int32_t arg);   // with 0: the name at 0x00711FB0, to 0x002944C4
    void command003214F4(int32_t arg);   // with 0: the same name, to 0x004EA120
    void command00321678(int32_t arg);   // the singleton's +0x80 cleared
    void command00321660(int32_t arg);   // and set

    sead::Delegate1<Commands107D38, int32_t> commands[17];   // +0x00
};

}  // namespace sound
}  // namespace albw

#endif
