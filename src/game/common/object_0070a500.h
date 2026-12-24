// The 0x29C-byte singleton the render task's prepare makes at 0x0070A500 (0x004C8E10) and then sets up (0x004C870C):
// two pools of entries with the links' files, and the name lists the game looks things up by: the twelve pause groups
// ("Default", "Join_Dark" ...), the 25 ground materials ("Ground", "Soil" ...), ten options ("Option_0" to "Option_9")
// and the 64 light settings ("FieldLight" ...). docs/render-task.md, "Start-up H". The binary has no type names for
// these; the names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070A500_H
#define ALBW_GAME_COMMON_OBJECT_0070A500_H

#include <cstdint>

#include "game/effect/effect_links.h"
#include "game/sead/safe_string.h"
#include "game/sead/list.h"
#include "game/sead/singleton.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_ranges.h"

namespace sead {
class Heap;
}

namespace albw {

namespace effect {
class EffectSystem;
struct Slot288;
}

// A list of names, each with a number (0xC bytes): its most entries, its count and the pairs, from a heap. 0x004A261C
// makes it and 0x004A25E4 adds to it; 0x004A6C98 and 0x004A6C60 are the same code for the lists looked up the other
// way (by number).
struct NameList {
    static constexpr uint32_t k3dsSize = 0xC;
    struct Pair {
        const char* name;   // +0x00
        int32_t number;     // +0x04
    };
    // 0x004A261C (0x004A6C98): the pairs from `heap` (the current heap when null); none when it has no room.
    NameList(int32_t most_, sead::Heap* heap);
    // 0x004A25E4 (0x004A6C60): the pair put at the count, which goes up; there is no check against the most. `code`
    // is the one of the two the caller calls, for the address a write through null faults at.
    void add(const char* name, int32_t number, uint32_t code);
    // 0x00581048 (0x005817F0, whose `none` is 0xFFFF): the number beside the name, `none` when it is not there.
    int32_t find(const char* name, int32_t none = -1) const;

    int32_t most;            // +0x00
    int32_t count = 0;       // +0x04
    Pair* pairs = nullptr;   // +0x08
};

// An entry of the first pool (0x40 bytes; 0x004A3734): an effect a link has going.
struct PoolEntry40 {
    static constexpr uint32_t k3dsSize = 0x40;
    PoolEntry40();
    // 0x00111188: `link`'s from now on, with that number, and its emitters started when it has any; then the sound of its name.
    void start(EffectLink& owner, const EffectStart& what, Pool40& pool, uint32_t id);
    // 0x004A2F38: its emitters put at `where`, sized, turned and moved as its call says, and its bit 0 cleared.
    void putAt(const float where[3]);
    void startEmitters(const EffectCall& call);   // 0x00111AA0: a set of emitters started for it, which its next step puts in its place
    int32_t step();       // 0x004A2934: one frame of it; not 0 once it is over
    void giveColor();     // 0x004A2828: its color and alpha given to its set, once after it has started
    void end();        // 0x00110848: told to end; an endless one's emitters fade out
    bool emits() const;   // inlined: its set of emitters is still its own and has one alive
    void place(const float matrix[12]);   // 0x004A2D1C: put there, by its call's own scale, turn and place; its bit 0 cleared
    void letSetGo();   // 0x004A3700: 0x003F7FA0 with its set of emitters, while that is still its own and has one alive
    void letGo();      // inlined in 0x004A19EC and 0x004A1B00: that, its bits 2 and 6 cleared and bit 3 set, and +0x18 cleared

    sead::TListNode<PoolEntry40> node{this};   // +0x00: in its link's `playing`
    EffectStart what;           // +0x08: what it was started with; left as the heap's memory was until then, as is `id`
    EffectLink* link = nullptr;   // +0x18: whose it is; null for a free one
    uint32_t number = 0;        // +0x1C: 0x00714AB0's
    effect::Slot288* set;       // +0x20
    int32_t id;                 // +0x24: the set's generation when it was started
    float m28[4];               // +0x28: times its call's color and alpha. 0.0, 0.0, 0.0 (0x006A8B44) and 1.0 (0x006A8B40); each start sets all four
    uint32_t m38, m3C;          // +0x38; +0x3C: bit 0 it goes where its place goes, 2 no emitters wanted, 3 to end, 4 its color to be given,
                                // 5 its alpha, 6 no call fits, 7 emitters started
};

// An entry of the second pool (0x48 bytes; 0x004A72B4): a sound a link has going.
struct PoolEntry48 {
    static constexpr uint32_t k3dsSize = 0x48;
    PoolEntry48();
    sead::TListNode<PoolEntry48> node{this};   // +0x00: in its link's `playing`
    sound::RangePair start;     // +0x08 to +0x18: what it was started with; +0x14, the sound's number, -1
    SoundLink* link = nullptr;                  // +0x1C: its link; null while it is free
    sound::Entry109994* object = nullptr;       // +0x20
    uint8_t state = 0;          // +0x24: 1 waits `delay`, 2 is prepared, 3 is started, 4 is over
    float volume = 0.0f;        // +0x28: these are set as it is made
    float pitch = 0.0f;         // +0x2C
    float m30 = 0.0f;           // +0x30
    int32_t delay = 0;          // +0x34
    int32_t hold = 0;           // +0x38: the steps it is still asked for
    uint32_t serial = 0;        // +0x3C
    uint32_t m40 = 0;           // +0x40
    sound::SoundHandle handle;  // +0x44
};

// What may stand over the sounds of a Pool48 (its +0x24). Nothing ported makes one.
struct SoundFilterCall {
    const sound::RangePair* start;   // +0x00
    SoundLink* link;                 // +0x04
    sound::SoundHandle* handle;      // +0x08: null before there is an entry
    PoolEntry48* entry;              // +0x0C
};
class SoundFilter {
public:
    virtual bool refuses(const SoundFilterCall& call) = 0;   // +0x00: not to be made
    virtual void started(const SoundFilterCall& call) = 0;   // +0x04
    virtual void stepped(const SoundFilterCall& call) = 0;   // +0x08

protected:
    ~SoundFilter() = default;
};

// Six things that went wrong with effects, each kept for so many steps (0x3C8 bytes). Nothing ported makes one: the first
// pool's +0x24 is null.
struct PoolCounters {
    // 0x004A3BF8 (upstream's matched copy is the one counted): each running counter one up, stopped at `most`; nothing
    // while held or when `most` is 0 or below.
    void step();
    void stop(const char* name);   // 0x004A3C5C: each running counter of that name stopped; nothing while held
    // 0x00111C58: `text` about `user` put in the first free one, and `held` told. Not when the user has that kind's bit
    // (+0x30), it is there already or none is free. FIX (A): no user is read through null.
    void add(int32_t kind, const EffectUser* user, const char* text);
    struct Counter {
        uint8_t running = 0;                // +0x00: the kind of thing; 0 for a free one
        sead::FixedSafeString<0x40> name;   // +0x04: the user's
        sead::FixedSafeString<0x40> text;   // +0x50
        int32_t count = 0;                  // +0x9C
    };
    struct Told {
        virtual void added(Counter& counter) = 0;   // the virtual +0x00

    protected:
        ~Told() = default;
    };
    Counter counters[6];   // +0x000, 0xA0 bytes each
    int32_t most = 0;      // +0x3C0
    Told* held = nullptr;  // +0x3C4: told of each one; with it they stand still
};

// The first pool (0x40 bytes, vtable 0x006F7E40; 0x004A3B28): a list, `count` entries from the heap behind an
// array cookie, and room for 16 link files.
struct Pool40 {
    static constexpr uint32_t k3dsSize = 0x40;
    // 0x004A3B28: the sixth argument (0x320 from the set-up) is not read.
    Pool40(effect::EffectSystem* system_, sead::Heap* heap, int32_t count_);
    PoolEntry40* freeEntry();   // 0x001112A8: the next one that is nobody's; null for none
    // 0x0011130C: something wrong with `user`'s effects put among the counters, when there are any.
#if defined(__GNUC__)
    __attribute__((format(printf, 4, 5)))
#endif
    void log(int32_t kind, const EffectUser* user, const char* format, ...) const;

    sead::ListImpl users;             // +0x04: the EffectUsers there are
    int32_t m10 = 0;                  // +0x10: where in one its node is
    PoolEntry40* entries = nullptr;   // +0x14: after its cookie (0x40, the count)
    int32_t count;                    // +0x18
    int32_t next = 0;                 // +0x1C: where freeEntry looks first
    effect::EffectSystem* system;     // +0x20
    PoolCounters* counters = nullptr;   // +0x24
    NameList* groups = nullptr;       // +0x28: the singleton's +0x14, stored by its set-up
    LinkFiles* files = nullptr;       // +0x2C: the effects' links
    uint32_t m30 = 0;                 // +0x30
    void* m38 = nullptr;              // +0x38: the singleton's +0x24, stored by its set-up
    uint8_t m3C = 0;                  // +0x3C
};

// The second pool (0x28 bytes, vtable 0x006F7FE4; 0x004A7548): an empty list, 256 entries behind a cookie, room for
// 16 link files.
struct Pool48 {
    static constexpr uint32_t k3dsSize = 0x28;
    explicit Pool48(sead::Heap* heap);   // 0x004A7548: its third argument is not read

    sead::ListImpl list;              // +0x04: the SoundUsers there are
    uint32_t m10 = 0;                 // +0x10: where in one its node is
    PoolEntry48* entries = nullptr;   // +0x14
    int32_t count = 0x100;            // +0x18
    uint32_t m1C = 0;                 // +0x1C
    LinkFiles* files = nullptr;       // +0x20: the sounds' links
    SoundFilter* m24 = nullptr;       // +0x24
};

// 0x00714D08: the number the next sound entry is given; never 0.
extern uint32_t gSoundSerial;

// The ten options' names (sead::SafeStrings at 0x00735DE4, "Option_0" to "Option_9"), as the static initializer
// 0x0059A5F8 makes them.
extern const sead::SafeString kOptionNames[10];
// 0x00120024: the light setting `index`'s name, from a table of 64 (sead::SafeStrings at 0x00735044) made on the first
// call behind its guard word (0x00709E18, set by the C library's 0x00100174 and never set back).
sead::SafeString lightSettingName(int32_t index);
extern uint32_t gLightNamesGuard;            // 0x00709E18
extern sead::SafeString gLightNames[64];     // 0x00735044
// 0x004B070C: the ground material `index`'s name (the table at 0x00709B0C, 25 names).
const char* groundMaterialName(uint32_t index);

class Object70A500 {
public:
    static constexpr uint32_t k3dsSize = 0x29C;

    // An element of the array at +0x58 (0x18 bytes; 0x004C86E8 makes each): a set of emitters lit anew each frame.
    struct Slot {
        static constexpr uint32_t k3dsSize = 0x18;
        ActorEffects* effects;                       // +0x00: whose it is; left as the heap had it, as the next
        effect::Slot288* set;                        // +0x04
        float color[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // +0x08: what it had before it was lit, and its alpha
    };

    static Object70A500* sInstance;                                    // 0x0070A500
    static sead::SingletonDisposer<Object70A500>* sSingletonDisposer_;   // 0x0070A504
    // 0x004C8E10: made once in `heap` (the current heap when null); with no room, null.
    static Object70A500* createInstance(sead::Heap* heap);
    // 0x004C8ED0, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // Inlined in 0x004C8E10, after the disposer.
    Object70A500(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x004C8C3C, as a scene that has the world is made ready: Elink/Jack.bin and Sound/Slink.bin read, each kept in its pool, then
    // the CommonEffects made and their effects started. FIX (A): with no singleton, pool or file the original reads through
    // null.
    static void readLinks(Object70A500* self);

    // 0x004C90A4, as the world's scene ends: the first pool's files let go (0x004A26A8). FIX (A): with no singleton, pool
    // or room for files the original reads through null.
    static void leave(Object70A500* self);

    // 0x004C8DE8 and 0x004C90CC (world_stage.cpp), as a stage is made ready and dropped: its links are stepped from here on
    // (+0x298), or not. With `keepCounters`, which the game never asks for, the first pool's counters stand still and tell the
    // one at +0x28; stopLinks lets them run. FIX (A): with no singleton or pool the original goes through null.
    static void startLinks(Object70A500* self, bool keepCounters);
    static void stopLinks(Object70A500* self);

    // What an effect that is nobody's own is started with (0x18 bytes on the caller's stack).
    struct CommonArg {
        sead::SafeString name;              // +0x00
        const float* position = nullptr;    // +0x08: none: where the last one was
        const float* scale = nullptr;       // +0x0C: none: 1, 1, 1
        int32_t ground = 0;                 // +0x10
        int32_t option = 0;                 // +0x14
    };
    // 0x004C8AFC: the CommonEffects' effect of that name started there; nothing for no name.
    void startCommon(const CommonArg& arg);

    // 0x004A7528, from the render task's calc: the first pool's counters stepped when it has them (0x004A3B14). FIX (A):
    // with no singleton or no pool the original reads through null.
    static void stepCounters(Object70A500* self);

    // 0x004C8F04, from the render task's calc, while +0x298 is set: each object of the list at +0x3C stepped (0x003524B0), then
    // the ring's slots: one with no emitter alive taken out, the ones after it moved up, each other lit (0x00352034). FIX (A):
    // with no singleton the original reads +0x298 through null.
    static void stepLinks(Object70A500* self);
    // The two it calls, for the tests to put their own answers in their place.
    struct LinkParts {
        void (*step)(ActorEffects* effects);                                                // 0x003524B0
        void (*light)(ActorEffects* effects, effect::Slot288* set, const float color[3]);   // 0x00352034
    };
    static LinkParts sLinkParts;
    Slot& slot(int32_t i);   // inlined: the ring's `i`th; its buffer's first past the count
    void addLit(ActorEffects* effects, effect::Slot288& set, const float color[4]);   // inlined in 0x0020029C: at the ring's end, if there is room

    // 0x004C870C: the pools and the name lists, from the current heap and `heap`; its third argument is not read.
    void setUp(sead::Heap* heap);

    sead::SingletonDisposer<Object70A500> singletonDisposer;   // +0x00 (vtable 0x006F8070)
    Pool40* pool40 = nullptr;              // +0x10
    NameList* groups = nullptr;            // +0x14: "Default" ... "StopWallIn" to 0 ... 11
    NameList* materials = nullptr;         // +0x18: each ground material's name to its number
    NameList* options = nullptr;           // +0x1C
    NameList* lights = nullptr;            // +0x20
    uint32_t* m24 = nullptr;               // +0x24: a 4-byte object, its vtable 0x006D2490 (none with no room)
    struct Quiet final : PoolCounters::Told {
        void added(PoolCounters::Counter&) override {}   // 0x0035971C
    } quiet;                               // +0x28 (vtable 0x006E36FC): does nothing with what it is told
    CommonEffects* common;                 // +0x2C: left as the heap's memory was until readLinks
    Pool48* pool48 = nullptr;              // +0x30
    NameList* materialsByNumber = nullptr; // +0x34
    NameList* optionsByNumber = nullptr;   // +0x38
    sead::ListImpl list;                   // +0x3C: the ActorEffects stepped each frame
    // +0x48: a ring over the slots: its buffer, its most (0x18), the first one's place and its count
    Slot* buffer = slots;                  // +0x48
    int32_t most = 0x18;                   // +0x4C
    int32_t first = 0;                     // +0x50
    int32_t count = 0;                     // +0x54
    Slot slots[0x18];                      // +0x58
    uint8_t m298 = 0;                      // +0x298: whether its links are stepped
};

}  // namespace albw

#endif
