// Link himself: the actor "PlayerObject" (0x728 bytes on the 3DS), made by 0x001DEA54, with the small parts of his that are
// structures of their own (docs/link.md, "How he is made"). The binary has no type names; these names are ours, and mXX is a
// member at +0xXX whose meaning is not known.
#ifndef ALBW_GAME_PLAYER_PLAYER_H
#define ALBW_GAME_PLAYER_PLAYER_H

#include <cfloat>
#include <cstdint>

#include "crt/arm_float.h"
#include "game/common/actors.h"
#include "game/common/object_00709df8.h"
#include "game/effect/effect_links.h"
#include "game/sead/delegate.h"
#include "game/collision/line.h"
#include "game/sead/disposer.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"

namespace albw {

class LinkModel;
struct ActorShadow;
struct NearWall;
namespace display {
class ModelInstance2;
struct FollowingView;
}


namespace player {

class EffectSlot;
class StateMachine;
struct WallSearch;
class FlatLink;
class EffectSlotHost;
class HitReceiver;
class PlayerPart5F8;
class PlayerPart5FC;
class PlayerPart610;
class PlayerPart618;
class SlitImage;
class StateMachine;
class Player;
EffectSlotHost& gameSlotHost();

// What he has, and how good (at his +0x40C, 0x18C bytes): every effect slot's owner. On the 3DS +0x04 to +0x1C, +0xFE and +0x100
// are left as the heap had them.
struct PlayerItems {
    static constexpr int32_t kItems = 0x2D;
    PlayerItems() = default;     // the tests' own
    void setUp(Player* owner);   // 0x00255D48

    // 0x002557A0, when a kind of place is made ready: the kind's two bytes, and with `own` what dropKind kept.
    void prepareKind(bool own);
    // 0x00255070, when a kind of place is dropped: two of its bytes kept by the kind and cleared, and what it has at +0x04 to
    // +0x1C let go of when there is something (+0x20).
    void dropKind();

    int32_t levelOf(int8_t item) const;   // 0x00537B18
    // 0x00537C14: what the bottle that is the item `item` (0x12 to 0x16) holds; 14 when he has not got it.
    uint32_t inBottle(int32_t item) const;

    Player* m00 = nullptr;      // +0x00: whose it is
    uint32_t m04[5] = {};       // +0x04
    uint32_t m18 = 0;           // +0x18
    int8_t m1C = -1;            // +0x1C: which of his button slots, -1 for none
    uint8_t m20 = 0;            // +0x20
    uint8_t m21 = 0;            // +0x21
    uint8_t m24 = 0;            // +0x24: keys the play screen shows after those of the next
    uint8_t m25 = 0;            // +0x25: keys it shows first
    int32_t m28[kItems] = {};   // +0x28: how good each item of his is, by its number (0x0055696C)
    uint32_t mDC[5] = {};       // +0xDC: +0x04 on, as it was let go of
    uint16_t mF0 = 0;           // +0xF0
    uint32_t mF4 = 0;           // +0xF4
    uint8_t mF8[6] = {};        // +0xF8
    uint16_t m102 = 0;          // +0x102
    uint32_t m104 = 0;          // +0x104
    uint32_t m108 = 0;          // +0x108
    uint8_t m10C[0x40] = {};    // +0x10C: +0x24, by the kind of place left (below 0x20)
    uint8_t m14C[0x40] = {};    // +0x14C: +0x25, the same
};

// His way on a wall (at his +0x5AC, 0x48 bytes). On the 3DS what follows +0x14 is left as the heap had it.
struct WallWay {
    void reset();   // 0x001E45E0
    // Whether +0x04 is not exactly 1.0 (its bits compared): he is flat on a wall.
    bool flat() const { return albw_f32_bits(m04) != 0x3F800000u; }

    uint8_t m00[4] = {};                 // +0x00
    float m04 = 1.0f;                    // +0x04: not 1 while Link is flat on a wall (not checked in play)
    float m08[3] = {0.0f, 0.0f, 1.0f};   // +0x08: a way; the camera takes its own from its x and z then
    uint32_t m14 = 0;                    // +0x14
    float m18[3] = {};                   // +0x18
    // Two more, the wall's to either side of him by how the camera uses them (0x0034CE10): not checked in play.
    float m24[3] = {};                   // +0x24
    float m30[3] = {};                   // +0x30
    float m3C[3] = {};                   // +0x3C
};

// One thing he touches (0x9C bytes). Only what the making writes (0x001FE4E0) is here.
struct PlayerContact {
    float m6C[5] = {};   // +0x6C
    uint8_t m90 = 1;     // +0x90
    uint8_t m91 = 0;     // +0x91
    uint8_t m92 = 0;     // +0x92
};

// A list of actors' numbers that lies elsewhere.
struct ActorNumbers {
    int32_t count = 0;                   // +0x00
    int32_t room = 0;                    // +0x04
    const uint32_t* numbers = nullptr;   // +0x08
    bool holds(uint32_t number) const {
        for (int32_t i = 0; i < count; ++i)
            if (numbers[i] == number)
                return true;
        return false;
    }
};

// What he touches as he moves (his +0x5F4, 0x3DC8 bytes, no vtable).
struct PlayerContacts {
    static constexpr uint32_t k3dsSize = 0x3DC8;
    static constexpr int32_t kMost = 0x30;
    struct List {
        int32_t count = 0;            // +0x00
        int32_t room = kMost;         // +0x04
        PlayerContact* data = items;  // +0x08
        PlayerContact items[kMost];   // +0x0C
    };
    PlayerContacts() { m3BB4.ptrs = m3BC0; m3BB4.ptrNumMax = 0x80; }   // 0x001FE6C8
    PlayerContacts(const PlayerContacts&) = delete;
    PlayerContacts& operator=(const PlayerContacts&) = delete;
    void forget();   // 0x001FE4C0: nothing of what he touched last, and no wall he is by

    // The walls near him: those of the memory at 0x00709C78. The 3DS leaves these two, `on`, the two axes, `without` and m3DC3 as the heap
    // had them until they are first looked for (FIX (A)).
    sead::ObjArray<NearWall>* walls[2] = {};         // +0x00: those he can go along, and all others
    sead::OffsetList lists08[2];                     // +0x08: their nodes are at +0x70 and +0x78 of what they hold
    NearWall* on = nullptr;                          // +0x28: the one he is on
    float m30[3] = {};                               // +0x30: the place 0x001E97D8 turns about: where he is
    float m48[3] = {};                               // +0x48: his axes, with the next: flat, the wall's, this one along it
    float m54[3] = {};                               // +0x54: up, the axis 0x001E97D8 turns about
    float m60[3] = {};                               // +0x60: out of the wall
    float m7C[3] = {FLT_MAX, FLT_MAX, FLT_MAX};      // +0x7C: a box with nothing in it
    float m88[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};   // +0x88
    float m94[3] = {0.0f, 0.0f, 0.0f};               // +0x94
    float mA0 = 0.0f;                                // +0xA0
    List mA4;                                        // +0xA4
    List m1DF0;                                      // +0x1DF0
    uint32_t m3B3C = 0;                              // +0x3B3C
    float m3B40[3] = {};                             // +0x3B40: the fissure's place (UraOmoteIn sets it)
    float m3B4C[3] = {};                             // +0x3B4C: kind 14's +0x18 turns it round, with +0x3B64
    float m3B58[3] = {};                             // +0x3B58
    float m3B64[3] = {};                             // +0x3B64: a way the action button reads
    // The rest of the wall found, which his WallWay is given: its +0x18, +0x30, +0x24 and +0x3C.
    float m3B70[3] = {};                             // +0x3B70
    float m3B7C[3] = {};                             // +0x3B7C
    float m3B88[3] = {};                             // +0x3B88
    float m3B94[3] = {};                             // +0x3B94
    uint32_t m3BA4 = 0;                              // +0x3BA4
    int32_t m3BA8 = 0;                               // +0x3BA8: -1 for none; before he comes in at a door what the heap had (FIX (A))
    uint16_t m3BAC = 0x1F;                           // +0x3BAC
    uint8_t m3BAE = 0;                               // +0x3BAE: how the last search for a wall went: 1, one was found; before the first what the heap had (FIX (A))
    const ActorNumbers* without = nullptr;           // +0x3BB0: those whose walls are not looked at; null for none
    sead::PtrArrayImpl m3BB4 = {0, 0, nullptr};      // +0x3BB4
    void* m3BC0[0x80] = {};                          // +0x3BC0: its room
    uint8_t m3DC0 = 1;                               // +0x3DC0
    uint8_t m3DC1 = 0;                               // +0x3DC1
    uint8_t m3DC3 = 0;                               // +0x3DC3: not 0: walls of the kind 4 count for nothing
};

// What the shapes of what he walks among tell when one touches him (0x14 bytes; vtable 0x006E3018 in PlayerPart604): its delegate
// (vtable 0x006F4D7C) calls its first virtual function.
class TouchListener {
public:
    using Told = LineDelegate<TouchListener>;

    TouchListener() = default;
    TouchListener(const TouchListener&) = delete;
    TouchListener& operator=(const TouchListener&) = delete;
    virtual int32_t touched(const LineAnswer* contact) = 0;

    Told told{this, &TouchListener::touched};   // +0x04

protected:
    ~TouchListener() = default;
};

// How he stands and moves (at his +0x604; docs/link.md, "How he stands and moves"): his last good places, what he stands on and
// touches in this step and had in the one before, and himself as a painting. `step` works it out.
class PlayerPart604 : public sead::IDisposer, public TouchListener {   // vtables 0x006E2FFC and, at +0x10, 0x006E3018
public:
    static constexpr uint32_t k3dsSize = 0x53C;
    using Asked = LineDelegate<PlayerPart604>;

    // A place he can be put back at (0x28 bytes; 0x003441D8 clears its room alone, and whoever makes one gives it the rest).
    struct Place {
        float at[3] = {};    // +0x00
        float m0C[3] = {};   // +0x0C: the same place, or in `good` the one before it
        Room room;           // +0x18
        uint8_t m24 = 0;     // +0x24
    };
    // What he stands on (0x24 bytes).
    struct Ground {
        void clear();   // 0x0038AF14
        // 0x0038ADC0: a floor or a slope under him taken as what he stands on. `fromAbove`: it is over him, and only whose
        // it is and what it is of are kept.
        void take(const LineAnswer& contact, bool fromAbove);

        uint8_t flags = 0;                   // +0x00: 1 and 8: BoomerangWait goes on
        uint8_t m01 = 0;                     // +0x01
        uint32_t m04 = 0;                    // +0x04: flags (0x80: with kind 0xC, he is in deep water; 2: with 9, on ice)
        float normal[3] = {0.0f, 1.0f, 0.0f};   // +0x08
        uint32_t actor = 0;                  // +0x14: the number of the actor he stands on
        uint8_t kind = 0;                    // +0x18
        float m1C = -99999.0f;               // +0x1C
        uint8_t m20 = 0;                     // +0x20
    };
    // What he touches (0xB8 bytes). Of both lists only what the counts say is read. The 3DS leaves what they have not, as the heap
    // had it; ours is 0 (FIX (A)).
    struct Touches {
        static constexpr int32_t kMost = 10;
        // 0x00340470: a wall's way put with the others, unless one of them is nearly the same, and its actor.
        void add(const LineAnswer& contact);
        float normals[kMost][3] = {};    // +0x00
        uint8_t walls[kMost] = {};       // +0x78: one for each of those
        uint8_t m82[2] = {};             // +0x82: nothing's; copied with the others
        int32_t count = 0;               // +0x84
        uint32_t actors[kMost] = {};     // +0x88: the numbers of the actors touched
        int32_t actorCount = 0;          // +0xB0
        uint8_t mB4 = 0;                 // +0xB4
    };
    // The actors he touched, by number (0x10C bytes).
    struct Numbers {
        static constexpr int32_t kMost = 0x40;
        Numbers() = default;
        Numbers(const Numbers&) = delete;
        Numbers& operator=(const Numbers&) = delete;

        int32_t count = 0;            // +0x00
        int32_t room = kMost;         // +0x04
        uint32_t* data = items;       // +0x08
        uint32_t items[kMost] = {};   // +0x0C
    };

    // 0x003441F0, in the current heap, as `player` is made: his model and what he touches are there. FIX (A): what is not there, or
    // has no room, is used through null.
    PlayerPart604(Player* player, uint32_t address3ds);
    PlayerPart604();   // one the tests make, in no heap, with nothing given
    ~PlayerPart604() override = default;   // 0x003446B0

    // 0x003402A8: what he stands on and touches is that of the step before, and nothing of it is this step's.
    void forget();
    // 0x00341328: his speeds and turns of this kind of moving, and what pushes him, as when he stands still.
    void still();
    // 0x00340704, as he comes in at a door: where he is, in the room the world is in, is every one of his good places, unless he is
    // flat on a wall; and he stands still.
    void enter();
    // 0x00341458, in link_corner.cpp: with a wall against him on one side only, his speed turned to take him past it.
    void roundCorner();
    // 0x003405D8: whether a line from `from` to `to` meets something that counts (`facing`: only what faces back along it).
    bool wayBlocked(const float from[3], const float to[3], int32_t facing);
    // 0x003426E4: what he weighs taken from his speed up, to a fastest fall; none while he is flat on a wall.
    void fall();
    // 0x00342C24, his own step (player_step.cpp; docs/link.md, "His step, as ported"): his speed, his place, what he stands on and
    // touches, the wall before him, and how fast he slows. `how`: 0, he moves by himself; 1, his state takes him along.
    void step(int32_t how);
    // 0x00341D28 (player_balls.cpp; docs/link.md, "The balls that hold him"): he is held by the floor and the walls. `tells`: his listener
    // is told of what they meet; `pushed`: he is moved out of it.
    void hold(bool tells, bool pushed);
    // 0x0034097C (player_good_place.cpp; docs/link.md, "Where he last stood well"): the balls that hold him, and then whether this is a place
    // he can be put back at, moved in from an edge.
    void ballsAndEdge();
    // 0x00341A34: a place kept as `good`, and with those before it when it is more than 1.5 from the last two. `all`: it is every one of them.
    // False when a ball his size meets something there, which `anywhere` does not ask.
    bool keepPlace(const float at[3], bool all, bool anywhere);
    // 0x003418E0: whether a ball let down onto `at` meets something. `gathered`: only the faces gathered before are asked.
    bool ballMeets(const float at[3], bool gathered);
    // In link_safe_ground.cpp. 0x003425C4: the newest of his places where he fits, or `spare`: the floor under the newest.
    const Place& safePlace();
    void markAbove();   // 0x00341240: +0x504 is half a unit above him
    // 0x00552FC0: he stands on something.
    bool stands() const { return (ground.flags & 9) != 0 || m168 != 0; }

    // 0x00341290, as a stage is made ready: with `again` the painting's bodies read for his clothes, in the heap of his items' models
    // (LinkModels::m430), and shown his picture; then the stage's own (FlatLink::readStageBody). FIX (A): what is not there is used
    // through null.
    static void readFlat(PlayerPart604* self, bool again);
    void showPainting(int32_t shown);   // 0x002D16D0: him as a painting, shown or not

    // In link_touch.cpp. What a face or an actor he meets is to him (0x003427F0 for the delegate); whether it counts.
    int32_t touched(const LineAnswer* contact) override;   // 0x003427F8
    virtual int32_t asked3417D8(const LineAnswer* contact);   // 0x003417D8: the floor's height ahead
    virtual int32_t asked342764(const LineAnswer* contact);   // 0x00342764: water only
    int32_t asked3417D0(const LineAnswer* contact);           // 0x003417D0: always
    int32_t asked3418B8(const LineAnswer* contact);           // 0x003418B8: whether it is of kind 3, 4 or 5
    int32_t asked3427A0(const LineAnswer* contact);           // 0x003427A0: with +0x16D, only one that faces +0x1E8, within 18 degrees or so

    Player* player = nullptr;                    // +0x24
    FlatLink* m28 = nullptr;                     // +0x28: him as a painting (flat_link.h)
    display::FollowingView* picture = nullptr;   // +0x2C: his model's picture of him, which the painting shows
    uint32_t m30 = 0;                            // +0x30
    PlayerPart5FC* m34 = nullptr;                // +0x34: his +0x5FC
    LinkModel* model = nullptr;                  // +0x38
    float* place = nullptr;                      // +0x3C: his +0x3D0
    const float* lastPlace = nullptr;            // +0x40: his +0x368
    float* speed = nullptr;                      // +0x44: his +0x3DC
    uint32_t* angle = nullptr;                   // +0x48: his +0x3E8
    WallWay* wall = nullptr;                     // +0x4C: his +0x5AC
    PlayerContacts* contacts = nullptr;          // +0x50: his +0x5F4
    float m54 = 0.0f;        // +0x54: half of how far in front of a painting what can hit it stands (HitReceiver::step)
    float m58 = 1.0f;        // +0x58
    uint32_t m5C = 0;        // +0x5C: an angle, for the camera
    float* m60 = nullptr;    // +0x60: his +0x59C
    uint32_t number = 0;     // +0x64: his number
    Place good;              // +0x68: the last place he can be put back at
    Place older[4];          // +0x90: those before it
    Place spare;             // +0x130: where he is put when none of them will do (0x003425C4)
    float m158[3] = {0.0f, 1.0f, 0.0f};   // +0x158; the second: how much of his weight counts this frame off the ground
    uint8_t m164 = 0;        // +0x164
    uint8_t m165 = 0;        // +0x165
    uint8_t m166 = 1;        // +0x166: kind 14 clears it each frame and sets it when it ends
    uint8_t m167 = 0;        // +0x167
    uint8_t m168 = 0;        // +0x168: with +0x324's bits 1 and 8 clear and this 0, BoomerangWait ends
    uint8_t m169 = 0;        // +0x169
    uint8_t m16A = 0;        // +0x16A
    uint8_t m16B = 0;        // +0x16B: nonzero, Link stands where he burns (0x0028FA44)
    uint8_t m16C = 1;        // +0x16C
    uint8_t m16D = 0;        // +0x16D
    uint8_t m16E = 0;        // +0x16E
    float m170[3] = {0.0f, 1.0f, 0.0f};   // +0x170: a vector, compared with the way Link faces
    float m17C[2] = {0.0f, 1.0f};         // +0x17C
    // What is asked about each thing in his way: whether it counts.
    Asked ask3417D8;         // +0x184
    Asked ask3417D0;         // +0x194
    Asked ask3418B8;         // +0x1A4
    Asked ask3427A0;         // +0x1B4
    Asked ask342764;         // +0x1C4
    float m1D4[3] = {};      // +0x1D4
    uint8_t m1E0 = 0;        // +0x1E0
    uint32_t m1E4 = 0;       // +0x1E4
    float m1E8[3] = {};      // +0x1E8
    Numbers touchedActors;   // +0x1F4
    Ground groundBefore;     // +0x300: the step before's
    Ground ground;           // +0x324
    Touches touches;         // +0x348
    Touches touchesBefore;   // +0x400: the step before's
    uint8_t m4B8 = 0;        // +0x4B8: nonzero, Link falls (state 0x11)
    uint8_t m4B9[4] = {};    // +0x4B9
    float m4C0[3] = {};      // +0x4C0
    float m4CC = 0.0f;       // +0x4CC
    float m4D0 = 1.0f;       // +0x4D0
    uint8_t m4D4 = 0;        // +0x4D4: +0x4F0 is added to the angle he looks at
    // The one before it is made of this one, before anything is written here: the 3DS then has there what the heap had, which the
    // camera reads until he first comes in at a door; ours has 0 (FIX (A)).
    float m4D8[3] = {};      // +0x4D8
    float m4E4[3] = {};      // +0x4E4: what the camera is told (0x00556A80)
    uint32_t m4F0 = 0;       // +0x4F0: a turn
    float m4F4 = 0;          // +0x4F4: with +0x4F8, set by 0x003408A4 at the end of kind 0's frame
    uint32_t m4F8 = 0;       // +0x4F8
    float m4FC = 1.0f;       // +0x4FC
    float m500 = 1.0f;       // +0x500
    float m504[3] = {};      // +0x504: half a unit above him, as he came in; before that what the heap had (FIX (A))
    float m510[3] = {};      // +0x510: a push kind 0's KokkoJump sets
    float m51C[3] = {};      // +0x51C
    uint8_t m528 = 0;        // +0x528: KokkoJump sets it with its push
    uint8_t m529 = 0;        // +0x529: cleared with +0x51C
    uint8_t m52A = 0;        // +0x52A: the fissure's crossing sets it
    uint8_t m52B = 0;        // +0x52B: kind 0 sets it when Link jumps (0x00347FE8) and clears it when he leaves
    uint8_t m52C = 0;        // +0x52C: ZeldaScroll sets it each frame
    uint8_t m52D = 0;        // +0x52D
    uint8_t m52E = 0;        // +0x52E
    float m530 = 1.0f;       // +0x530
    uint8_t m534 = 0;        // +0x534: what he splashes in, 6 or 0xC, or 0 (Player::splashIn)
    uint32_t m538 = 0;       // +0x538: an actor's number

private:
    bool onIce() const { return (ground.m04 & 2) && ground.kind == 9; }
    bool inDeepWater() const { return (ground.m04 & 0x80) && ground.kind == 0xC; }
    // The step's parts, in its order.
    void gainSpeed(int32_t how);
    void move();
    void moveOnGround();
    void gatherFaces();
    void takenAlong(StateMachine& machine);
    void lookForWall(StateMachine& machine);
    void lookFlat(WallSearch& search, StateMachine& machine, int32_t side);
    void lookFree(WallSearch& search, const float moved[3]);
    void wallFound(int32_t side);
    void noWall();
    void slowDown(int32_t how, StateMachine& machine);
    void slowTo(float down, bool all);
    // The balls' parts.
    void holdHead(bool tells, bool pushed);
    void holdLow(bool pushed);
    void moveBy(const float way[3], bool first);
    // Those of the place he can be put back at.
    bool onlyGround(bool floats) const;
    int32_t floorApart(const float at[3], uint32_t layers);
};

// A thing he has on a button (12 bytes; 0x002D4678): the three at his +0x694.
struct ButtonSlot {
    // 0x002D4404: his slot number `i`. Of a number that is none of the three, +0x05 is left as it is.
    void setUp(Player* owner, int8_t i);
    // 0x002D4460: the item asked for (+0x06) put here, when it is one this button may have and none of the others has it.
    void take();
    void check();   // 0x002D4434: an item he no longer has let go of

    Player* player = nullptr;   // +0x00
    int8_t number = -1;         // +0x04
    int8_t m05 = -1;            // +0x05: the item's number
    uint8_t m06 = 0xFE;         // +0x06: the item asked for; -1 for none, -2 when nothing is asked
    uint8_t m07 = 0;            // +0x07: usable this frame
    uint8_t m08 = 0;            // +0x08: either set, it is taken though another button has it
    uint8_t m09 = 0;            // +0x09
};

// A point of a rail (kind 21's 0x001E6720 reads its place).
struct RailPoint {
    float m18[3] = {};   // +0x18
};
// A rail: its points and their count.
struct Rail {
    uint32_t m20 = 0;            // +0x20: how many points (none: 0)
    RailPoint** m28 = nullptr;   // +0x28: the points
};
// The rail he follows (at his +0x6E4, 0x28 bytes; 0x001E6898): kind 21's FlowRailMove.
struct PlayerRail {
    Rail* m00 = nullptr;                 // +0x00
    float m04[3] = {0.0f, 0.0f, 0.0f};   // +0x04
    uint32_t m10[3] = {};                // +0x10
    float m1C = 0.0f;                    // +0x1C
    int8_t m20 = 0;                      // +0x20: negative, no point
    uint8_t m21[6] = {};                 // +0x21
    uint8_t m27 = 1;                     // +0x27
};

class Player final : public Actor006F64F4 {   // vtables 0x006D1A88 and, at +0x320, 0x006D1AE4
public:
    static constexpr uint32_t k3dsSize = 0x728;
    static constexpr int32_t kSlots = 25;

    // 0x001DEA54. FIX (A): what is not there, or has no room, is used through null where the original uses it.
    explicit Player(const Placement& record_);
    // One the tests make outside any heap, with nothing made.
    Player() = default;
    ~Player() override;   // 0x001DF43C: the sound system lets go of him

    // 0x0060456C, his kind's maker: he is made in the current heap; null without room.
    static Actor* make(const Placement& record);

    void startEffects() override;   // 0x001DBEE4: his effects and sounds, on his model
    void calc() override;         // 0x001DE420: his frame (player_frame.cpp; docs/link.md, "Link's own frame")
    void goAway(int32_t how, uint32_t number) override;   // 0x001DB544, not ported
    void told(Object0070B728Part44* event) override;      // 0x001DD334, not ported
    void slot44(int32_t a, int32_t b) override;           // 0x001DC804, not ported

    // 0x001DBD7C, when a kind of place is made ready. FIX (A): what is not there is used through null.
    static void prepareKind(Player* self);
    // 0x001DCDA4, as a stage is made ready: his items' models read again when their levels changed (+0x6BE; putAtDoor then makes what each
    // of his things holds anew), and with them his painting; and the stage's own motions. FIX (A): the same.
    static void makeModels(Player* self);
    // 0x00292770, which runs on into 0x002927A0, as his world ends: the state 0 asked for, and a frame of his state machine.
    static void stand(Player* self);
    // 0x0052EB40: which of his button slots has the item `item`, or -1.
    int8_t slotWith(int8_t item) const;
    // 0x0052E5E4: whether one of the three has it.
    static bool hasItem(const Player* player, int32_t item);
    // 0x0052EA80 (link_touch.cpp): whether the Sand Rod's sand is a step before him or behind him, 1.5 down.
    bool sandNear() const;
    // 0x001DDAF0: the first of them that has it, or null.
    ButtonSlot* slotOf(int32_t item);

    // 0x001DDDF0 (player_frame.cpp): something at `place` would have him look at it, his head pulled round by `pull`. He does when it is
    // nearer than what he looks at, no more than about 95 degrees from ahead, and he may by `how`: 1, he has stood still for a quarter
    // of a second; 2, he stands or walks; for both not when he stands with few hearts; 0, never; else always, but in the states 2 and 7.
    // FIX (A): without his machine it is read through null.
    void offerLook(const float place[3], uint32_t how, float pull);

    // 0x001DCE44: his machine asked to take him into the wall before him, or out of the one he is in; `empty`: the gauge puts him
    // out. Whether it was asked.
    bool askWall(bool empty, int32_t anyway);
    // 0x0052E83C: he is flat on a wall, with its +0x01 clear, and so may be asked out of it.
    bool mayLeaveWall() const { return albw_f32_bits(m59C[3]) != 0x3F800000u && m5AC.m00[1] == 0; }
    // 0x0052E8A0: no hearts left.
    bool noHearts() const { return m598 == 0; }
    // 0x0052E620: whether there is a wall he may go into; with `anyway` his standing and the room before the wall aren't asked about.
    bool wallAhead(int32_t anyway);

    // Coming in at a door (player_door.cpp; docs/link.md, "Put at his door").
    // 0x001DB8E0: he stands at `place`, turned by `way`, everything of his set back, in the state his way in asks for.
    void putAtDoor(const float place[3], uint32_t way);
    void addHearts(int32_t quarters);    // 0x00149BD4: +0x598, never below 0 nor above what he can have
    bool giveHearts(int32_t quarters);   // 0x001DD48C: the same, or taken; not with none left, nor while +0x6C1 is set
    static bool inRsPlace();             // 0x0052EE58: in one of the two places of the states named RS
    // 0x0052E454: whether a line from just above `at` to `reach` below it meets nothing; `more`: of more kinds of thing (0x5BF, not 7).
    bool nothingUnder(const float at[3], float reach, bool more) const;

    // Back to safe ground (link_safe_ground.cpp; docs/link.md, "Back to safe ground").
    void backToSafeGround(uint32_t way);                // 0x001DC4C8
    void putAt(const float at[3], uint32_t way);        // 0x001DE378: he is at `at`, turned by `way`
    int32_t sandUnderfoot(const LineAnswer* met);       // 0x001DDA48

    // What is shown of him (link_shown.cpp; docs/link.md, "What is shown of him").
    // 0x001DC9C8, at every step and as he is put at his door: what he wears, his pose and his things' own steps, then what is drawn.
    void ready(EffectSlotHost& host = gameSlotHost());
    // 0x001DD530, with everything hidden: him or his painting, and what he has in his hands or on him.
    void show(EffectSlotHost& host = gameSlotHost());
    // 0x001DC928: his second model drawn with the first or not, but for the places where it never is.
    void showSecond(int32_t shown);

    PlayerItems part40C;                 // +0x40C
    uint8_t m598 = 0;                    // +0x598: how many quarters of a heart he has left; zero, a hit is not taken
    uint8_t m599 = 0;                    // +0x599: how many he can have
    uint8_t m59A = 0;                    // +0x59A
    float m59C[4] = {};                  // +0x59C: a speed (each state action keeps a pointer to it)
    WallWay m5AC;                        // +0x5AC
    PlayerContacts* m5F4 = nullptr;      // +0x5F4
    PlayerPart5F8* m5F8 = nullptr;       // +0x5F8: what kind 0's item checks are given (its +0x10)
    PlayerPart5FC* m5FC = nullptr;       // +0x5FC
    LinkModel* model = nullptr;          // +0x600
    PlayerPart604* m604 = nullptr;       // +0x604
    HitReceiver* m608 = nullptr;         // +0x608
    ActorShadow* m60C = nullptr;         // +0x60C
    PlayerPart610* m610 = nullptr;       // +0x610
    StateMachine* m614 = nullptr;        // +0x614
    PlayerPart618* m618 = nullptr;       // +0x618: kind 14's stairs keep its +0x30 at least 1
    SlitImage* m61C = nullptr;           // +0x61C
    uint32_t m620 = 0;                   // +0x620: the number of the actor he holds (Actor007260D0), 0 for none
    uint32_t m624 = 0;                   // +0x624: another's (the Sand Rod's sand)
    uint32_t m628 = 0;                   // +0x628: the Ice Rod's shot's number
    uint32_t m62C = 0;                   // +0x62C: the boomerang's number
    EffectSlot* m630[kSlots] = {};       // +0x630 to +0x690 (effect_slots.h)
    ButtonSlot m694[3];                  // +0x694
    uint8_t m6B9 = 0, m6BA = 0, m6BB = 0, m6BC = 1, m6BD = 0, m6BE = 0;   // +0x6B9
    uint8_t m6BF = 0;                    // +0x6BF: set, kind 21 leaves his look as it is when he has nothing to look at
    uint8_t m6C0 = 0, m6C1 = 0, m6C2 = 0, m6C3 = 0, m6C4 = 0, m6C5 = 0, m6C6 = 0, m6C7 = 0, m6C8 = 0;   // +0x6C0
    float m6CC = FLT_MAX;                // +0x6CC
    float m6D0 = 1.0f;                   // +0x6D0
    EffectPlayed splash;                 // +0x6D4: "Splash" or "SplashSand" where he stands
    EffectPlayed run;                    // +0x6DC: the effect "Run" at his feet
    PlayerRail m6E4;                     // +0x6E4
    float m70C[3] = {0.0f, 0.0f, 0.0f};  // +0x70C: with +0x6BF, where he looks
    float m718 = 0.07f;                  // +0x718: how hard his head is then pulled round
    uint32_t m71C = 0;                   // +0x71C: his way as the frame began
    float m720 = -9999.0f;               // +0x720
    float m724 = 0.0f;                   // +0x724

    // 0x001DE0E8: what he stands on (its kind and its light) told to his model and to all his things, for their colors.
    void lightBy(int32_t kind, int32_t light);
    // 0x001DDB70: "SplashSand" (`what` 6) or "Splash" (0xC) kept going where he stands, or ended. The one that goes on is kept, whatever
    // `what` is by then.
    void splashIn(bool on, int32_t what);
    // What a scene asks of him (player_scene.cpp).
    // 0x001DC844: his models, his painting and his things hidden, and his shadow with them; or his shadow and his second model shown
    // again, the rest at his next step.
    void hideForScene(EffectSlotHost& host, bool hide);
    void setLit(bool on);                                       // 0x001DE2B0: a color laid over all he is drawn with, or not
    void plainColor(EffectSlotHost& host, int32_t word);       // 0x001DE330: a color of all that as it was made
    // 0x001DC3C4: what he holds let go with the speed `v`, and with `mark` its +0x2E0 given 2. 1 when it was; 0 when it would not go, or
    // when he held nothing that can.
    int32_t letGo(const float v[3], int32_t mark);
    bool notInEvent() const;   // 0x0052EB7C: his state is not one of kind 20, the events'

    // The slot at +`at`.
    EffectSlot*& slotAt(uint32_t at) { return m630[(at - 0x630) / 4]; }

private:
    void makeSlots();
    void look();        // 0x001DD1D8: his head turned to where he looks, or let go
    void runEffect();   // 0x001DCF58: "Run" started once he is on the ground, let go of when he isn't
};

class StateMachineHost;
// What Link's making, his frame, his coming in and his taking out call that is not ported, or calls what is not (gameHost): what is not ported stops
// at its address. The tests put their own answers in their place.
struct PlayerParts {
    void (*stepMachine)(StateMachine& machine, HitReceiver* hits, uint32_t busy);   // 0x002927A0: a frame of his machine
    void (*updateCE)(StateMachine& machine);                                        // 0x002904F8
    int32_t (*stateKind)(StateMachine& machine);                                    // 0x0053F5E0
    uint8_t (*placeAsked)(StateMachine& machine, float place[3]);                   // 0x0053F758: his action's slot +0x24
    void (*step)(PlayerPart604& moves, bool state2, bool m20Is8);                   // 0x00342C24
    void (*show)(Player& player);                                                   // 0x001DC9C8
    // 0x004D891C (way_math.h): `to` turned back toward `way` until it is no further from it than `b` radians, by `a` of the
    // angle between them; `c` is the axis for opposite ways, which the one caller never gives
    void (*holdWay)(float out[3], const float way[3], const float to[3], float a, float b, int32_t c);
    bool (*nothingUnder)(Player& player, const float place[3], float reach, int32_t more);   // 0x0052E454
    int32_t (*line)(const LineQuery& query, int32_t layers);   // 0x004A8030 on the collision: 1 when the line meets something
    StateMachineHost* host = nullptr;   // the tests' own for his machine, in place of gameHost's
};
extern PlayerParts gPlayerParts;

// What the game gives Link's state machine and his effect slots for what they call.
StateMachineHost& gameHost();

}  // namespace player
}  // namespace albw

#endif
