// The game's actors and the object at the pointer 0x00706E20 that makes, keeps and runs them (docs/stages.md, "The actors
// made, ported"). Each kind of actor is a class of its own; none is ported. What these objects are beyond the members here
// (the only ones ported code reads) has not been traced.
#ifndef ALBW_GAME_COMMON_ACTORS_H
#define ALBW_GAME_COMMON_ACTORS_H

#include <cstdint>

#include "game/actor/actor_profile.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {
namespace sound {
class Entry109994;
}
namespace display {
class ModelInstance;
struct WorldPair;
}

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

// An actor (vtable 0x006ED844, made by 0x004ED00C, not ported). On the 3DS its virtual slot 0 is sead's run-time type
// check; here that check is C++'s own (dynamic_cast). The slots Object00706E20 calls are pure here, so a kind's class must
// give each one, or stop by its own function's address (notPorted); what the base's own does is said at each.
class Actor {
public:
    Actor() = default;
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;

    virtual void endSetUp() = 0;    // +0x08, right after setUp: the base's (0x004ECF08) sets +0x2D6
    virtual ~Actor() = default;     // +0x0C (the base's, 0x004ED124, is not ported)
    virtual void setUp() = 0;       // +0x14, once, before its first frame: the base's (0x004ECEAC) does nothing
    virtual bool mayCalc() = 0;     // +0x18: whether it moves this frame; the base's is 0x004ECEB0
    virtual void calc() = 0;        // +0x1C, its frame: the base's (0x004ED008) does nothing
    // +0x20, each frame in any case; `how` is 0 when it did not move, 1 when it did and is gone, 2 when it did. The base's
    // (0x004ECEFC) does nothing.
    virtual void afterCalc(int32_t how) = 0;

    // 0x00588BE4: its kind (its profile's number).
    uint32_t kind() const;
    // The virtual +0x2C (0x00588C58, in 678 of the actors' vtables): the number a model instance of its takes for its
    // material states (0x004CE804), of the lights of the room it is in (+0x56, else +0x54), or of no room with no
    // +0x2D0. `instance` is not read.
    virtual uint32_t lightsNumber(display::ModelInstance* instance);

    // +0x04: the record it was made from is copied here whole (0x004ED048); this is its first word.
    ActorProfile* recordProfile = nullptr;
    FlagWaits waits;                // +0x34 (the banks), +0x36 (the ids)
    int16_t m54 = 0;                // +0x54: its room's number
    int16_t m56 = 0;                // +0x56: another, taken before it unless below 0
    sead::Heap* heap = nullptr;     // +0x2C8: its own, with all it makes; destroyed after it
    uint32_t m2CC = 0;              // +0x2CC: its number: its place in the table (the upper 10 bits) and a serial
    ActorProfile* profile = nullptr;   // +0x2D0
    uint8_t m2D6 = 0;               // +0x2D6: it is set up
    uint8_t m2D7 = 0;               // +0x2D7: set, it is gone: passed over by the searches, and deleted at the next frame
    sead::TListNode<Actor> node{this};   // +0x2D8: its place in one of the three lists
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

// The object at 0x00706E20: the world's actors and the queue of those to be made (docs/stages.md, "How an entry becomes an
// actor"). 0x004C5B2C makes it (not ported): room for 0x165 records in the queue and for as many actors in the table.
struct Object00706E20 {
    // These four are in actor_queue.cpp.
    // 0x004C43E0: the actor's model files loaded when one is not yet, then a copy of the record put last in the queue. A
    // full queue takes no more: the actor is never made.
    static void queueRecord(Object00706E20* actors, const Placement& record);
    // 0x004C4AF4: the record's actor made and set up at once, the files loaded first as above. `how` 0: it waits in `fresh`
    // as a queued one does; 1: it is among the living right away; any other: in no list. Null when there was no room for
    // it, or when it was gone (+0x2D7) once set up.
    static Actor* spawnActor(Object00706E20* actors, const Placement& record, int32_t how);
    // 0x004C4884: a heap of the actor's own, by what the record is, and in it the actor, by its profile's maker, with a
    // number and a place in the table. Null when there is no room for the heap, or when the maker gives none. `atOnce` is 1
    // for spawnActor's.
    static Actor* makeActor(Object00706E20* actors, const Placement& record, uint8_t atOnce);
    // 0x004C5100: the actors' frame: those gone deleted, the queue's made, the new ones set up, then each living one's
    // frame. The queue is emptied at once, but a few a frame while the engine singleton's +0x25 is 3 (3 a frame) or while
    // the object at 0x0070B728's +0x44 asks for it (8).
    static void frame(Object00706E20* actors);

    // 0x0052FCA4 on +0x3DBBC: the first slot from `from` whose actor is there, not passed over (+0x2D7) and answers
    // `pred`; the end when none does, or when `from` is outside the actors.
    Actor** findIf(Actor** from, const ActorPredicate& pred);
    // 0x005841A8: the first slot whose actor is of the kind; the end when none is.
    Actor** findKind(uint32_t kind);
    // 0x0052FBA0 on +0x3DBBC: the actor with the id `id`; null for the id 0, when it is gone or passed over (+0x2D7).
    Actor* actorOf(uint32_t id) const;
    // 0x00584150: whether an instance that keeps `pair` is drawn: with no actor to it, or its actor's +0x2D6.
    bool showsModelOf(const display::WorldPair* pair) const;
    // 0x004C4D6C: every actor that waits on flag `id` of the set `bank` told of its new value: a group (Actor006F6314)
    // looks through its own, another by the first of its two flags that is this one.
    void flagChanged(uint32_t id, uint32_t bank, uint32_t value);

    sead::Heap* playerHeaps = nullptr;   // +0x14: where the heap of the actor 32 (PlayerObject) is made
    sead::Heap* massUnits = nullptr;     // +0x18: those of "TYP" 9, each all this one gives, when it is there
    sead::Heap* massHeaps = nullptr;     // +0x1C: else in this one, by their size
    sead::Heap* smallHeaps = nullptr;    // +0x20: those of the small ones (Placement::isSmall)
    sead::Heap* actorHeaps = nullptr;    // +0x24: every other's
    Placement* queue = nullptr;   // +0x28: a ring of records
    int32_t queueRoom = 0;        // +0x2C: how many it holds at most
    int32_t queueFirst = 0;       // +0x30: the next to be made
    int32_t queueCount = 0;       // +0x34
    // The three lists of actors' `node`s, each actor in one at most.
    sead::ListImpl fresh;    // +0x3DB8C: made, not set up yet
    sead::ListImpl gone;     // +0x3DB9C: deleted at the next frame
    sead::ListImpl living;   // +0x3DBAC: by their kind's number, the least first
    // The table of the actors, by the upper 10 bits of their numbers.
    uint32_t slotCount = 0;    // +0x3DBBC: how many it holds at most
    Actor** begin = nullptr;   // +0x3DBC0
    uint32_t firstFree = 0;    // +0x3DBC4: the next actor's place
    Actor** end = nullptr;     // +0x3DBC8: the first free place past the last one used
    uint32_t serial = 1;       // +0x3DBCC: the next actor's, 1 to 0x3FFFFF
    bool serialsWrapped = false;   // +0x3DBD0: they have started again: one a living actor has is passed over
    uint32_t nextNumber = 0;       // +0x3DBD4: the number of the actor being made (0x004ED06C)
    uint8_t nextAtOnce = 0;        // +0x3DBD8: makeActor's `atOnce`
    // The profile and the number of the actor being made or set up, null and 0 otherwise. The model instances made
    // meanwhile keep them (0x004CE0BC).
    const ActorProfile* m3DBDC = nullptr;   // +0x3DBDC
    uint32_t m3DBE0 = 0;                    // +0x3DBE0
    uint32_t m3DBEC = 0;   // +0x3DBEC: not 0, a heap is taken from the end of `massHeaps`

    static Object00706E20* sInstance;   // 0x00706E20

private:
    Placement& queued(int32_t i, uint32_t faultsAt);
    void makeQueued(int32_t i);
    void makeSome(bool massFirst);
    void makeAll();
    void setUpNow(Actor& actor);
    void setUpFresh();
    void calcLiving();
    void deleteGone();                    // 0x004C4674
    void insertLiving(Actor& actor);      // 0x004C4C80
    void takeSlot(Actor* actor);          // 0x001E5884
    void leaveSlot(const Actor& actor);   // 0x001E5810
};

}  // namespace albw

#endif
