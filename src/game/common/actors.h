// The game's actors and the object at the pointer 0x00706E20 that makes, keeps and runs them (docs/stages.md, "The actors
// made, ported" and "What an actor is made of"). Each kind of actor is a class of its own, in src/game/actor/. What these
// objects are beyond the members here has not been traced.
#ifndef ALBW_GAME_COMMON_ACTORS_H
#define ALBW_GAME_COMMON_ACTORS_H

#include <cstdint>

#include "game/actor/actor_profile.h"
#include "game/collision/line.h"
#include "game/common/stage_file.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/sound_links.h"
#include "game/sead/delegate_event.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class ExpHeap;
class UnitHeap;
}  // namespace sead

namespace albw {
namespace sound {
class Entry109994;
class Part10A464;
}
namespace display {
class ModelInstance;
struct WorldPair;
}
class CollisionTarget;
class Shape;
class LineListener;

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
    // +0x58: told a byte as its actor is told to go. The classes of a group's members are not ported: the call of one stops.
    virtual void setEffects3A(uint8_t value);

    // The one of the four for the flag `i` (0 or 1) and its new value.
    void tell(uint32_t i, uint32_t value);
};

// An actor (vtable 0x006ED844). On the 3DS its virtual slot 0 is sead's run-time type check; here that check is C++'s own
// (dynamic_cast). Its slot +0x30 (0x004ECF00) is not here: nothing ported calls it.
class Actor {
public:
    // 0x004ED00C: the record copied whole, the current heap taken for its own, its number the one the object at 0x00706E20
    // is giving. The actor is where a heap put it.
    explicit Actor(const Placement& record_);
    // One the tests make outside any heap, with nothing set.
    Actor() : told2E4(0, this, &Actor::told) {}
    Actor(const Actor&) = delete;
    Actor& operator=(const Actor&) = delete;

    virtual void endSetUp();              // +0x08, 0x004ECF08: right after setUp: it is set up
    virtual ~Actor() = default;           // +0x0C, 0x004ED124
    virtual void setUp() {}               // +0x14, 0x004ECEAC: once, before its first frame
    // +0x18, 0x004ECEB0: whether it moves this frame: always while the object at 0x0070B728 holds nothing up, else what that
    // says of it.
    virtual bool mayCalc();
    virtual void calc() {}                // +0x1C, 0x004ED008: its frame
    // +0x20, 0x004ECEFC: each frame in any case; `how` is 0 when it did not move, 1 when it did and is gone, 2 when it did.
    virtual void afterCalc(int32_t how) { static_cast<void>(how); }
    // +0x24, 0x004ECDE8: it is to go (+0x2D7). With `how` 1 only when `number` is its +0x2D4 and its record's +0x2C0 has not
    // bit 0.
    virtual void goAway(int32_t how, uint32_t number);
    // +0x28, 0x004ECF80: the event that starts, or null as one ends, for those that listen (`told2E4`).
    virtual void told(Object0070B728Part44* event) { static_cast<void>(event); }
    // +0x2C, 0x00588C58: the number a model instance of its takes for its material states (0x004CE804), of the lights of the
    // room it is in (its record's +0x52, else its room), or of no room with no +0x2D0. `instance` is not read.
    virtual uint32_t lightsNumber(display::ModelInstance* instance);

    // 0x00588BE4: its kind (its profile's number).
    uint32_t kind() const;
    // The flags it waits on: its record's "ARG" 4 to 7.
    FlagWaits waits() const { return {{record.arg4, record.arg5}, {record.arg6, record.arg7}}; }
    // 0x00588BF0: whether the first (0) or the second (1) of them is set.
    bool flagOn(uint32_t i) const;

    Placement record;               // +0x04: the record it was made from
    sead::Heap* heap = nullptr;     // +0x2C8: its own, with all it makes; destroyed after it
    uint32_t m2CC = 0;              // +0x2CC: its number: its place in the table (the upper 10 bits) and a serial
    ActorProfile* profile = nullptr;   // +0x2D0
    uint8_t m2D4 = 0;               // +0x2D4: the low byte of 0x00709DF8's +0x6A as it was made
    uint8_t m2D5 = 0;               // +0x2D5: it was made at once (Object00706E20::nextAtOnce)
    uint8_t m2D6 = 0;               // +0x2D6: it is set up
    uint8_t m2D7 = 0;               // +0x2D7: set, it is gone: passed over by the searches, and deleted at the next frame
    sead::TListNode<Actor> node{this};   // +0x2D8: its place in one of the three lists
    uint32_t m2E0 = 0;              // +0x2E0
    // +0x2E4 (vtable 0x006F54BC): its place among those told of the events (0x004ECF6C puts it there), calling `told`.
    class Listener : public Object0070B728::Event::Slot {
    public:
        using Delegate = sead::Delegate1<Actor, Object0070B728Part44*>;
        Listener(uint32_t address3ds, Actor* actor, Delegate::Method method)
            : Object0070B728::Event::Slot(address3ds, &delegate), delegate(actor, method) {}
        Delegate delegate;   // +0x24 (vtable 0x006F7B84)
    } told2E4;
    // These three are Actor006F64F4's on the 3DS; the sound code asks any actor it is given for them.
    float m3D0[3] = {};             // +0x3D0: where it is, and where its sounds come from
    sound::Entry109994* sound3F4 = nullptr;   // +0x3F4: its sound object, once it has one (0x001507D8)
    sead::OffsetList list3F8;       // +0x3F8: the sound objects it has made (their node20)
};

// What an actor's sounds are made for (0x1C bytes, vtable 0x006DA4A4; the disposer at its +0x04, 0x006DA4D4).
class ActorSounds final : public SoundOwner, public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    // 0x002978FC, where the 3DS has it at `address3ds`.
    ActorSounds(uint32_t address3ds, EffectOwner* places_, Actor* actor_);
    const float* placeOf(const char* name) override;   // 0x00540AF8: what the actor says
    sound::Entry109994* takeObject() override;         // 0x0029788C
    void giveBack(sound::Entry109994* object) override;   // 0x002978EC

    EffectOwner* places;   // +0x14: the actor's part at +0x320
    Actor* actor;          // +0x18
};

// The class nearly every kind of actor is built on (vtable 0x006C7D70; the object at 0x006F64F4 is its run-time type). It
// has a place that moves, sounds and effects, and does nothing far from the camera. Its part at +0x320 (vtable 0x006C7DC4)
// is told of the flags it waits on.
class Actor006F64F4 : public Actor, public FlagListener, public EffectOwner {
public:
    explicit Actor006F64F4(const Placement& record_);   // 0x00150E40
    // One the tests make outside any heap, with nothing set.
    Actor006F64F4() = default;
    ~Actor006F64F4() override;   // 0x001510A4

    void endSetUp() override;                 // 0x0014E5FC: and its slots +0x3C and +0x40 called, unless it is gone
    bool mayCalc() override;                  // 0x0014DDEC: and only when `inView`
    void afterCalc(int32_t how) override;     // 0x0014E138: its sounds looked after, and its two counts
    void goAway(int32_t how, uint32_t number) override;   // 0x004ECDE8, whose type check this is

    // +0x34, 0x0014F794: whether it is near enough to the camera's middle to be seen (its +0x3AC, squared; below 0 always)
    // and in a room that is shown.
    virtual bool inView();
    virtual bool slot38() { return false; }   // +0x38, 0x0014E8FC: asked out of view with +0x391 set
    virtual void startEffects();              // +0x3C, 0x002C40D8 (falling into 0x002C40E4)
    virtual void slot40();                    // +0x40, 0x0014FD48
    virtual void slot44(int32_t a, int32_t b);   // +0x44, 0x0014E818
    virtual const char* effectsName() const;  // +0x48, 0x00521028: its kind's name (+0x320's slot +0x24, 0x0058F274, too)
    // +0x320's slot +0x58, 0x002C42F0: the byte at its effects' +0x3A, set to 0 as it is told to go.
    void setEffects3A(uint8_t value) override { effects.m3A = value; }

    // 0x00544010, its part at +0x320's slot +0x00: the matrix of its model's joint of that name; the model's own when the model
    // has no joints that move it; null with no model or no such joint.
    const float* placeOf(const char* name) override;

    // 0x0014E2A0: whether anything of the collision lists `mask` that is not itself touches `shape`. `reaction` is its +0x3A0
    // when null; `listener` and `first` as CollisionQuery's.
    bool touches(Shape* shape, LineListener* listener, uint32_t mask, LineListener* first, const ActorReaction* reaction);

    // Its sounds by name (actor/placed_sound.cpp; docs/sound.md, "A placed actor's sounds").
    // 0x00150A84: the sound `name` started for it as the sound's marks say, kept by `record` when one is given.
    // Whether it started. A caller whose `name` is a fixed string makes its end sure first.
    bool playSound(const sead::SafeString& name, sound::Part10A464* record);
    // 0x00150C80: the same by the sound's number in the archive; one that has no name there is not started.
    void playNumberedSound(uint32_t id, sound::Part10A464* record);
    // 0x0014E500: the same, but always one that goes with the actor.
    bool playFollowingSound(const sead::SafeString& name, sound::Part10A464* record);
    // 0x0014DBF4: the same, started at `at` by a sound object of its own that is never used again.
    bool playSoundAt(const sead::SafeString& name, const float (&at)[3], sound::Part10A464* record);
    // 0x0014F0F8: what the marks ask before a start. `name` is changed to the sound of its kind or of a material
    // where the archive has one (`renamed` set then). False when it is not to be started.
    bool readySound(sead::BufferedSafeString& name, bool& renamed);
    // 0x0014E670: `name` started by the sound object that goes with it (+0x3F4); with `also`, the entry answering to
    // `alsoName` too.
    bool startFollowingSound(const sead::SafeString& name, const sead::SafeString& alsoName, bool also,
                             sound::Part10A464* record);

    int32_t metGround(const LineAnswer* answer);   // 0x001507A8, for `m3BC`: a face is noted, and the types 0 to 4 and 6 count
    // 0x0014D9D8: what a face says is noted: the ground's material and color, water, lava, that it falls in. `seen` is its +0x39C.
    void noteGround(uint32_t& seen, const LineAnswer& answer);

    // In placed_actor.cpp.
    // 0x0014DF18: an instance of the model `index` of the profile's file `file`, with states of its own (`flags`: ModelInstanceArg's);
    // an actor with a shadow of the second list has bit 20 of its flags set.
    static display::ModelInstance* makeModel(ActorProfile* profile, uint32_t flags, int32_t file, uint32_t index, uint8_t mode, uint8_t type);
    // 0x0014E428: the same of its own profile, and the model its effects follow, unless `forEffects` is 0.
    display::ModelInstance* makeModel(uint32_t flags, int32_t file, uint32_t index, int32_t forEffects, uint8_t mode, uint8_t type);
    // What is told of each thing that touches a target of its.
    using TouchListener = LineListener;
    // 0x0014EB8C: a target made ready: what is touched, whose it is and in which room, and who is told. With a reaction it hurts as that
    // says and goes in the list that names; without one it is in no list, and the answer is false.
    static bool startTarget(CollisionTarget* target, Shape* shape, const ActorReaction* reaction, uint32_t number, int16_t room,
                            TouchListener* listener, uint16_t groups);
    // 0x0014EE44: `reaction` is its reaction from now on, and `target`, when it is in a list, hurts as that says, from the list that
    // names. Nothing with no reaction.
    void changeReaction(CollisionTarget* target, const ActorReaction* reaction);
    // 0x001501C8: what it stands on asked for, the size of `model`'s sphere, and told to its effects and to the colors of its models;
    // over water or lava it splashes when bit 0 of its +0x397 asks. Nothing without a model or for one whose +0x164 has not bit 26.
    void lookAtGround(display::ModelInstance* model);
    void clearGround();   // 0x0014F0B0: what is noted of the ground forgotten
    // Its part's slots +0x38 (0x002C4338) and +0x3C (0x002C4308).
    virtual void playWaterFall();
    virtual void playLavaFall();

    // In each of the five that ask for the ground, once it is known: its splash, its effects and its model's colors.
    void tellGround();

    // In placed_move.cpp: a ball of the radius `radius` goes from where it last was to where it is, its middle `middle` over it, against what
    // its +0x3B8 names; a face whose kind's bit isn't in `mask` lets it through. Whether it met anything; `push` is then how far it is moved
    // out. The first two forget what was known of the ground before, the others add to it. The original has each of them twice.
    bool moveBall14EEC8(float radius, float push[3], const float middle[3], uint32_t mask);   // 0x0014EEC8
    bool moveBall14F5A8(float radius, float push[3], const float middle[3], uint32_t mask);   // 0x0014F5A8
    bool moveBall14FFEC(float radius, float push[3], const float middle[3], uint32_t mask);   // 0x0014FFEC
    bool moveBall1503F4(float radius, float push[3], const float middle[3], uint32_t mask);   // 0x001503F4
    // 0x0014FA44: as `touches`, and `place` is moved out of what touches.
    bool pushOut(float* place, Shape* shape, LineListener* listener, uint32_t mask, LineListener* first, const ActorReaction* reaction);
    bool isBelowWorld() const;   // 0x005211A0: lower than -75
    bool moveBall(float radius, float push[3], const float middle[3], uint32_t mask);   // what the four do alike

    ActorEffects effects;            // +0x324
    Actor006F64F4* m364 = nullptr;   // +0x364: itself
    float m368[3] = {};              // +0x368: where it was as it last moved
    float m374[3] = {};              // +0x374
    float m380[3] = {};              // +0x380
    // +0x38C: [0] it falls into a hole; [1] it is over water and [2] over lava; [3] over a pool of water, with +0x3CE set only a level one
    uint8_t m38C[4] = {};
    // +0x390: [0] an edge, of the type 4 and the surface 0x12 or 6 and 0x18; [2] the ground it is on, [3] another its effects may be for, [4] a second color for its models; [5] and [6] count down to 0,
    // one a frame it moves; [7]: bit 0 asks for a splash, bit 1 keeps its effects from being told, bit 2 tells them [3].
    uint8_t m390[8] = {};
    uint32_t m398 = 0;               // +0x398: a bit for each type of face it is over
    uint32_t m39C = 0;               // +0x39C: the same as noteGround adds to it: bit 1 too for ground to stand on, 3 for a wall
    const ActorReaction* m3A0 = nullptr;   // +0x3A0: its profile's first, when that is set
    const ActorReaction* m3A4 = nullptr;   // +0x3A4
    uint32_t m3A8 = 0;               // +0x3A8
    float m3AC = 0.0f;               // +0x3AC: how far from the camera's middle it is still seen, squared; below 0 any
    float m3B0 = 0.0f;               // +0x3B0
    float m3B4 = 0.0f;               // +0x3B4
    uint32_t m3B8 = 0;               // +0x3B8: the lists of colliders it goes against, a bit each
    LineDelegate<Actor006F64F4> m3BC;   // +0x3BC (vtable 0x006F44C4)
    uint8_t m3CC = 0;                // +0x3CC
    uint8_t m3CD = 0;                // +0x3CD: it did not move this frame
    uint8_t m3CE = 0;                // +0x3CE
    float m3DC[3] = {};              // +0x3DC
    uint32_t m3E8 = 0;               // +0x3E8: its angle about y
    LineListener* m3EC = nullptr;    // +0x3EC: told of the ground and walls: &m3BC, unless a class has its own
    sound::Entry109994* sound3F0 = nullptr;   // +0x3F0: one given its place at the frame's end, then let go of
    SoundOwner* m408 = nullptr;      // +0x408: what its sounds are made for (ActorSounds); null when the files link none to its kind
    static float s706E38[2];         // 0x00706E38: how far a face must push it to name [0] its ground, [1] a wall: any does, as nothing raises them
};

// The field's map ("MapField", the kind 0x15B; the object at 0x006F5D5C is its run-time type), as far as the title's camera
// asks for it. Its type check (0x00584FD0) names the class it is built on; its maker and the rest of it are not ported.
class ActorMapField : public Actor006F64F4 {
public:
    // 0x004D15E8 (stage_made.cpp): the simple one of a field shown, but not while Link is in that field or has just left it.
    void showLow();

    display::ModelInstance* m530 = nullptr;   // +0x530
    uint32_t m560 = 0;   // +0x560: the number of its field's map, 0 with none
    uint8_t m564 = 0;    // +0x564: its name has "low" in it: the simple map of a field; 0 for the one the camera tours
};

// How the camera goes round one kind of tower (0x40 bytes on the 3DS).
struct TowerCameraRow {
    uint32_t pitch;       // +0x00: an angle
    float distance;       // +0x04
    float above[2];       // +0x08: how high over the actor it looks, with Link at the top of `height` and at its foot
    float distanceStep;   // +0x10: how fast the distance changes
    int32_t mostTurn;     // +0x14: an angle: by how much it turns in a frame at most
    float fastest;        // +0x18: how fast Link must go for that
    float inner, outer;   // +0x1C: how far from the middle he must be for it to turn with him, and to do so in full
    float ease;           // +0x24: how much of its turn it gains in a frame
    int32_t slowNear;     // +0x28: an angle: nearer than this to where it goes, it slows down
    int32_t slowFar;      // +0x2C: an angle: the same at the far side of the turn
    uint32_t aside;       // +0x30: an angle: added to the way from Link to there
    float foot;           // +0x34: how high Link must be for it to turn with him
    float height;         // +0x38
    uint32_t yaw;         // +0x3C: the angle it stands at while it does not
};

// "TagTowerCamera", the kind 0x186: nothing the player sees; its place is the middle of a tower the camera goes round. As far
// as the camera asks for it: its maker (0x00606680) and the rest of it are not ported.
class TowerCameraTag : public Actor006F64F4 {
public:
    // 0x00541190: its row of the two at 0x00712818 while its first flag, if it waits on one, is set and its second is not;
    // else null.
    const TowerCameraRow* row() const;
    static TowerCameraRow* rows();   // 0x00712818: the two

    int16_t m40C = 0;   // +0x40C: which row
};

// The actors of the class whose run-time type is the object at 0x006F6314: one actor for a group of things that each wait
// on flags of their own. It is built on the class of 0x006F64F4, through that of 0x006F5D5C.
class Actor006F6314 : public Actor006F64F4 {
public:
    // One of the group, by its place in both lists.
    struct Entry {
        FlagWaits waits;   // +0x30 (the banks), +0x32 (the ids)
    };

    // 0x001E5374: each of the group that waits on flag `id` of the set `bank` told of its new value, for each of its two
    // flags. Nothing when no listener is made.
    void flagChanged(uint32_t id, uint32_t bank, uint32_t value);
    void setEffects3A(uint8_t value) override;   // +0x320's slot +0x58, 0x0058F214: each of its members told instead
    bool inView() override { return true; }      // +0x34, 0x001E536C
    // Its own, none ported: +0x1C (0x0016FAB0), +0x3C (0x001E4C74), +0x40 (0x001E548C) and +0x48 (0x0052FA40).
    void calc() override;
    void startEffects() override;
    void slot40() override;
    const char* effectsName() const override;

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

// The four lists of place flags the object at 0x00706E20 keeps for each kind of place (0x34 bytes on the 3DS, no vtable).
struct PlaceFlagGroup {
    static constexpr uint32_t k3dsSize = 0x34;
    PlaceFlagGroup();   // inlined at 0x004C472C: each put among the object at 0x0070C8E0's

    PlaceFlagList lists[4];   // +0x00
    uint16_t m30 = 0;         // +0x30
    uint16_t m32 = 1;         // +0x32
};

// What a stage's actors share between them (0x18 bytes on the 3DS, no vtable; 0x004C457C makes it). None that uses it is ported.
struct StageShared {
    static constexpr uint32_t k3dsSize = 0x18;
    uint32_t m00[4] = {};   // +0x00
    uint32_t number = 0;    // +0x10: the number of the one actor that has something to itself; 0 for none
    uint8_t m14 = 1;        // +0x14: turned round by each that asks for it
};

// 0x004AD590: a list put among those of the object at 0x0070C8E0, unless it is there or there is no room.
void addPlaceFlags(Object0070C8E0* map, PlaceFlagList& list);

// The object at 0x00706E20 (0x3DBF0 bytes on the 3DS): the world's actors and the queue of those to be made (docs/stages.md,
// "How an entry becomes an actor" and "Who makes the actors' object").
struct Object00706E20 {
    static constexpr uint32_t k3dsSize = 0x3DBF0;
    static constexpr int32_t kMost = 0x165;

    // In actors_start.cpp.
    // 0x004C4808: it made in `heap` (the current one when null), when there is none; without room there stays none.
    static void createInstance(sead::Heap* heap);
    Object00706E20(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x004C5B2C
    // One the tests make outside any heap, with nothing in it.
    Object00706E20() = default;
    Object00706E20(const Object00706E20&) = delete;
    Object00706E20& operator=(const Object00706E20&) = delete;
    static void deleteSingleton_();   // 0x004C4D38 to 0x004C4D54
    // 0x004C58F0: the heaps for Link, the small actors and the others made inside `heap` (the current one when null), then
    // what the player's files change of the actors' profiles read.
    void makeHeaps(sead::Heap* heap);
    // 0x001E5A50: a table of `count` places from the current heap; without room for it, or for none, there is none, and no
    // places.
    void makeTable(int32_t count);
    // 0x004C4708, for each kind of place: its lists of place flags, and the heaps for scenery: one of any size for all of it
    // (`byLinks`), or else eight of the same size.
    void makeKindHeaps(bool byLinks);
    // 0x004C4364, when a kind of place is dropped: every actor told to go and deleted (KindParts::dropActors), then the scenery's
    // heaps destroyed.
    void dropKind();

    // 0x0052FD7C (way_in_event.cpp): every actor not already going told to go (goAway) with these.
    void sendAway(int32_t how, uint32_t number);
    // 0x004C4FF8 (way_in_event.cpp): each actor made for the half `area` told to go, and the heaps for scenery taken from the
    // other end from now on.
    void dropOldField(uint32_t area);
    // 0x0027B078 (stage_object.cpp): each actor told (leaveFloor) that Link is now on `floor` of a dungeon whose floors are
    // all there at once; nothing for the floor 0.
    static void floorChanged(int32_t floor);
    // In stage_object.cpp (docs/world-frame.md, "How a room fills and empties").
    // 0x00437438: an actor of the profiles with 2 at +0x21 is told to go when its room is more than a floor from `floor`.
    static void leaveFloor(Actor& actor, int32_t floor);
    // 0x0027B0A8: each actor told that the room `room` goes (leaveRoom), the number of the one Link holds noted first.
    static void takeRoomThings(int16_t room);
    // 0x00437560: whether this actor goes with the room `room`, and it told so.
    static void leaveRoom(Actor& actor, int16_t room);
    // 0x0052FBDC on +0x3DBBC: the first living actor whose entry's "UNQ" is `unique`, after `skip` of them; null for a
    // number of 0 or below, and when there is none.
    static Actor* findUnique(const Object00706E20* actors, int32_t unique, int32_t skip);

    // These are in world_stage.cpp, as a stage is made ready and dropped.
    // 0x004C457C: a new StageShared in the current heap. FIX (A): with no object the original writes through null.
    static void makeStageShared(Object00706E20* self);
    // 0x004C5AF0: every actor told to go, then those marked deleted at once, and the StageShared forgotten.
    void dropStage();
    // 0x004C45C4: the queue emptied, those not set up yet and those living that are gone (+0x2D7) deleted.
    void deleteMarked();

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
    // The same from the slot `from` on.
    Actor** findKind(Actor** from, uint32_t kind);
    // 0x00584150: whether an instance that keeps `pair` is drawn: with no actor to it, or its actor's +0x2D6.
    bool showsModelOf(const display::WorldPair* pair) const;
    // 0x004C4D6C: every actor that waits on flag `id` of the set `bank` told of its new value: a group (Actor006F6314)
    // looks through its own, another by the first of its two flags that is this one.
    void flagChanged(uint32_t id, uint32_t bank, uint32_t value);
    // 0x0052FBA0 on +0x3DBBC: the actor of the number, when it is still that one and not gone; null for the number 0.
    static Actor* find(const Object00706E20* actors, uint32_t number);

    sead::SingletonDisposer<Object00706E20> singletonDisposer;   // +0x00
    sead::Heap* playerHeaps = nullptr;   // +0x14: where the heap of the actor 32 (PlayerObject) is made
    sead::Heap* massUnits = nullptr;     // +0x18: those of "TYP" 9, each all this one gives, when it is there
    sead::Heap* massHeaps = nullptr;     // +0x1C: else in this one, by their size
    sead::Heap* smallHeaps = nullptr;    // +0x20: those of the small ones (Placement::isSmall)
    sead::Heap* actorHeaps = nullptr;    // +0x24: every other's
    Placement* queue = nullptr;   // +0x28: a ring of records
    int32_t queueRoom = 0;        // +0x2C: how many it holds at most
    int32_t queueFirst = 0;       // +0x30: the next to be made
    int32_t queueCount = 0;       // +0x34
    Placement records[kMost];     // +0x38: where `queue` keeps them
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
    PlaceFlagGroup* placeFlags = nullptr;   // +0x3DBE4
    StageShared* stageShared = nullptr;     // +0x3DBE8: in the stage's memory, so gone with it
    uint32_t m3DBEC = 0;   // +0x3DBEC: not 0, a heap is taken from the end of `massHeaps`

    static Object00706E20* sInstance;   // 0x00706E20
    static sead::SingletonDisposer<Object00706E20>* sSingletonDisposer_;   // 0x00706E24
    static uint32_t sHeldNumber;   // 0x0070C968: takeRoomThings's note for leaveRoom

private:
    Placement& queued(int32_t i, uint32_t faultsAt);
    void makeQueued(int32_t i);
    void makeSome(bool massFirst);
    void makeAll();
    void setUpNow(Actor& actor);
    void setUpFresh();
    void calcLiving();
    void deleteAll();                     // 0x004C5C80
    void deleteGone();                    // 0x004C4674
    void insertLiving(Actor& actor);      // 0x004C4C80
    void takeSlot(Actor* actor);          // 0x001E5884
    void leaveSlot(const Actor& actor);   // 0x001E5810
};

}  // namespace albw

#endif
