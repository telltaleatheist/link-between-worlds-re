// The game's actors as far as the music code asks about them, and the object at the pointer 0x00706E20 that keeps
// them. What these objects are beyond the members here (the only ones ported code reads) has not been traced
// (docs/sound.md, "The third machine's handlers").
#ifndef ALBW_GAME_COMMON_ACTORS_H
#define ALBW_GAME_COMMON_ACTORS_H

#include <cstdint>

#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {
namespace sound {
class Entry109994;
}
struct Placement;

// The object an actor's +0x2D0 points to.
struct ActorInfo {
    uint32_t kind = 0;   // +0x08: the actor's kind (0x00588BE4 reads it)
};

// The two flags something waits on: each one's bank (Object0070C8E0::flagOf's) and id.
struct FlagWaits {
    uint8_t banks[2] = {};
    uint16_t ids[2] = {};

    bool waitsOn(uint32_t i, uint32_t id, uint32_t bank) const { return ids[i] == id && banks[i] == bank; }
};

// What is told when a flag it waits on changes: the first flag's set and cleared, the second's set and cleared. Each is a
// class of its own on the 3DS; none is ported, so each stops at the call.
class FlagListener {
public:
    virtual ~FlagListener() = default;
    virtual void firstSet();        // the virtual +0x48
    virtual void secondSet();       // +0x4C
    virtual void firstCleared();    // +0x50
    virtual void secondCleared();   // +0x54

    // The one of the four for the flag `i` (0 or 1) and its new value.
    void tell(uint32_t i, uint32_t value);
};

// An actor. On the 3DS its virtual slot 0 is sead's run-time type check; here that check is C++'s own (dynamic_cast).
class Actor {
public:
    virtual ~Actor() = default;

    // 0x00588BE4: its kind (+0x2D0's +0x08).
    uint32_t kind() const;

    FlagWaits waits;                // +0x34 (the banks), +0x36 (the ids)
    uint32_t m2CC = 0;              // +0x2CC
    ActorInfo* info = nullptr;      // +0x2D0
    uint8_t m2D7 = 0;               // +0x2D7: set, the actor is passed over by the searches and checks
    uint32_t m2E0 = 0;              // +0x2E0
    float m3D0[3] = {};             // +0x3D0: where its sounds come from (0x001507D8 gives it to a new sound object)
    sound::Entry109994* sound3F4 = nullptr;   // +0x3F4: its sound object, once it has one (0x001507D8)
    sead::OffsetList list3F8;       // +0x3F8: the sound objects it has made (their node20)
};

// The actors of the class whose run-time type is the object at 0x006F64F4 (0x00257A68 asks for it; which class that
// is has not been traced). Its part at +0x320 is told of the flags it waits on.
class Actor006F64F4 : public Actor, public FlagListener {};

// The actors of the class whose run-time type is the object at 0x006F6314: one actor for a group of things that each wait
// on flags of their own.
class Actor006F6314 : public Actor {
public:
    // One of the group, by its place in both lists.
    struct Entry {
        FlagWaits waits;   // +0x30 (the banks), +0x32 (the ids)
    };

    // 0x001E5374: each of the group that waits on flag `id` of the set `bank` told of its new value, for each of its two
    // flags. Nothing when no listener is made.
    void flagChanged(uint32_t id, uint32_t bank, uint32_t value);

    sead::PtrArray<Entry> entries{};            // +0x478
    sead::PtrArray<FlagListener> listeners{};   // +0x610
};

// What 0x0052FCA4 asks of each actor (an object whose virtual slot 0 answers for an actor).
class ActorPredicate {
public:
    virtual bool test(const Actor& actor) const = 0;

protected:
    ~ActorPredicate() = default;
};

// The predicate 0x005841A8 builds (vtable 0x006E5CD0): an actor of the kind.
class ActorKindIs final : public ActorPredicate {
public:
    explicit ActorKindIs(uint32_t kind_) : kind(kind_) {}
    bool test(const Actor& actor) const override;   // 0x0037C550

    uint32_t kind;   // +0x04
};

// What the world object keeps at +0x3DBDC, as a model instance's init reads it (0x004CE0BC): a byte at +0x23 (2 sets
// bits 16 and 19 of the instance's flags) and two words it copies.
struct Object3DBDC {
    uint8_t m23 = 0;    // +0x23
    uint32_t m2C = 0;   // +0x2C
    uint32_t m30 = 0;   // +0x30
};

// The object at 0x00706E20: the world's actors and the queue of those to be made (docs/stages.md, "How an entry becomes an
// actor").
struct Object00706E20 {
    // 0x004C43E0 (actor_queue.cpp): the actor's model files loaded when one is not yet, then a copy of the record put last
    // in the queue. A full queue takes no more: the actor is never made.
    static void queueRecord(Object00706E20* actors, const Placement& record);

    // 0x0052FCA4 on +0x3DBBC: the first slot from `from` whose actor is there, not passed over (+0x2D7) and answers
    // `pred`; the end when none does, or when `from` is outside the actors.
    Actor** findIf(Actor** from, const ActorPredicate& pred);
    // 0x005841A8: the first slot whose actor is of the kind; the end when none is.
    Actor** findKind(uint32_t kind);
    // 0x004C4D6C: every actor that waits on flag `id` of the set `bank` told of its new value: a group (Actor006F6314)
    // looks through its own, another by the first of its two flags that is this one.
    void flagChanged(uint32_t id, uint32_t bank, uint32_t value);

    Placement* queue = nullptr;   // +0x28: a ring of records
    int32_t queueRoom = 0;        // +0x2C: how many it holds at most
    int32_t queueFirst = 0;       // +0x30: the next to be made
    int32_t queueCount = 0;       // +0x34
    Actor** begin = nullptr;   // +0x3DBC0
    Actor** end = nullptr;     // +0x3DBC8
    const Object3DBDC* m3DBDC = nullptr;   // +0x3DBDC
    uint32_t m3DBE0 = 0;                   // +0x3DBE0

    static Object00706E20* sInstance;   // 0x00706E20
};

}  // namespace albw

#endif
