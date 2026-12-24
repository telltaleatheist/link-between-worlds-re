// The classes of the actors Link can do something with, as far as he asks of them (docs/link.md, "The actors he meets"). None of
// the kinds built on them is ported. The binary has no type names: each class is named by the object that is its run-time type.
#ifndef ALBW_GAME_COMMON_MET_ACTORS_H
#define ALBW_GAME_COMMON_MET_ACTORS_H

#include "game/actor/area_change_clip.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/state_mgr.h"

namespace albw {

class Collider;

namespace display {
class ModelAnimator;
class ModelInstance;
}  // namespace display

// What an actor is given when he does something to it (on the caller's stack; the rest of it is not set).
struct ActorDeed {
    uint32_t m00 = 0, m04 = 0;   // +0x00, +0x04
    int32_t m14 = -1;            // +0x14
};

// What he can do something with: over a hundred classes of the original, each with its own two answers.
class Actor00726A64 : public Actor006F64F4 {
public:
    virtual uint32_t action(uint32_t* out) = 0;   // +0x4C: the kind of action the button offers (docs/link.md, "The action button")
    virtual int32_t act(ActorDeed& deed) = 0;     // +0x50: it is done
};

// The doors.
class Actor007260C8 : public Actor00726A64 {
public:
    uint8_t m494 = 0;   // +0x494: set once it has opened
};

// The doors that swing.
class Actor00726954 : public Actor007260C8 {
public:
    void play(int32_t animation);   // 0x001E4090: the animation played from its start, and shown at once
    void stopAsking();              // 0x003249B4: its target taken out of the collision

    CollisionTarget target;     // +0x410
    uint8_t m474 = 0;           // +0x474: it is in the collision
    display::ModelInstance* instance = nullptr;    // +0x47C
    Collider* m484 = nullptr;   // +0x484: what stands in the way; taken out of the collision as he comes in by it
    display::ModelAnimator* animator = nullptr;    // +0x48C
    uint8_t m4A8 = 0;           // +0x4A8
    uint8_t m4A9 = 0;           // +0x4A9: 0, its first flag set locks it; 1, its first flag not set
    uint8_t m4AA = 0;           // +0x4AA
};

// What he can carry. Its run-time type has the vtable of Actor006F6314's, and is another object. Fifteen classes of the original
// are built on it.
class Actor007260D0 : public Actor00726A64 {
public:
    virtual float pace() { return 1.0f; }   // +0x60, 0x0052F8C4 in four of nine: how much of his speed he keeps with it
    // +0x64, when the room of the one Link holds goes: nothing in fourteen of the classes (0x001E48F4). The fifteenth's
    // (0x0013DD10) has it go; its class overrides this when it is ported.
    virtual void roomGone() {}
    virtual int32_t letGo(uint32_t by, const float v[3]);   // +0x5C, as he lets go of it with the speed `v`; `by` is his number. Whether it went.
    virtual int32_t slot6C() = 0;   // +0x6C, 0x0052F8D0: 0, and he stands still as the picture goes over to the next field

    uint8_t m4F1 = 0;   // +0x4F1: 0, and Link lets go of the one he holds (0x001DE420)
};

// The stairs, and the cracks from one world to the other: a clip whose first number (the record's arg1) says which.
class Actor0072665C : public ActorClip {
public:
    using ActorClip::ActorClip;
};

// What he falls in, in one of Hyrule's rooms (0x005530A4).
class Actor00725F18 : public Actor006F64F4 {
public:
    Collider* m410 = nullptr;   // +0x410
};

// The holes he goes in or comes out by.
class Actor0072688C : public Actor006F64F4 {
public:
    virtual void goesIn() = 0;   // +0x4C: he goes in by it
};

// The warps among them.
class Actor00725FB8 : public Actor0072688C {
public:
    uint8_t m478 = 0;   // +0x478: 1, or not, as he goes in
};

// The floors that take him to another place.
class Actor00725E88 : public Actor006F64F4 {};

// The sand one use of the Sand Rod raised (link_touch.h's SandPatch).
class Actor00725B28 : public Actor006F64F4 {
public:
    int32_t drop();   // 0x00147DA0 (action_items.cpp): with +0x440 clear it is to go, and 1

    uint8_t m440 = 0;   // +0x440
};

// One piece of that sand ("ObjSandPillar", the kind 0x19).
class Actor00726388 : public Actor006F64F4 {};

// The floors that break under him (five kinds, "MojFloorBreak...").
class Actor00726B3C : public Actor006F64F4 {};

// A moving belt ("MojBeltConveyor", the kind 0xA).
class ActorBelt : public Actor006F64F4 {
public:
    static constexpr uint32_t kKind = 0xA;
    void speed(float out[3]) const;   // 0x005445F8: how far it carries what is on it, a frame

    uint8_t m42C = 0;     // +0x42C: 1, it runs backward
    float m46C[2] = {};   // +0x46C: which way it goes, z then x
    float m474 = 0.0f;    // +0x474: how fast
    uint8_t m47E = 0;     // +0x47E: it runs
};

// An icicle that falls ("ObjIcicle").
class ActorIcicle : public Actor006F64F4 {
public:
    void breakUp(int32_t shown);   // 0x0051228C: it is gone, with a sound; pieces fly when it is `shown`
};

// The hook of the Hookshot ("ObjHookShot").
class ActorHookshot : public Actor006F64F4 {
public:
    enum State : int8_t { kWaits = 0, kFlies = 1, kComesBack = 6 };
    // 0x0018E508: it caught in something. False when it goes on: caught already, or in another state.
    bool caught();

    StateMgr<ActorHookshot> state;   // +0x49C
    uint8_t m55D = 0;     // +0x55D: it caught
    uint8_t m55E = 0;     // +0x55E: the better one: it flies faster
};

// A ball of fire that is thrown ("ObjFireBall").
class ActorFireBall : public Actor006F64F4 {
public:
    void hitSomething();                             // 0x0018B718: it goes out over water, and else leaves a pillar of fire, unless it has just been thrown
    int32_t metUnder(const LineAnswer* answer);      // 0x0018C364: what is under it: `overWater`
    void leavePillar();                              // 0x0018BC14: a pillar of fire where it is, and it is gone

    uint8_t m4EC = 0;         // +0x4EC: which kind of pillar
    uint8_t overWater = 0;    // +0x4F3
    uint32_t m50C = 0;        // +0x50C: the pillar's too
    float from[3] = {};       // +0x52C: where it was thrown from
    uint8_t m539 = 0;         // +0x539: it hit something less than 2 from there
    uint8_t m53A = 0;         // +0x53A: 1, it leaves none, and stays
};

// What a blast tells how strong it was, near enough to it (player/blast.h): the first actor of the kind 0x11.
class Actor007261C0 : public Actor006F64F4 {
public:
    uint8_t m748 = 0;   // +0x748
};

// The ice of the Ice Rod.
class Actor007279C4 : public Actor006F64F4 {};

}  // namespace albw

#endif
