// What can hit Link (docs/link.md, "What can hit Link"), decompiled by hand: the object at the Player's +0x608 with the
// shapes around him, and the hit he takes this frame.
#ifndef ALBW_GAME_PLAYER_HIT_RECEIVER_H
#define ALBW_GAME_PLAYER_HIT_RECEIVER_H

#include <cstdint>

#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/sead/delegate.h"
#include "game/sead/disposer.h"

namespace albw {

struct ActorReaction;

namespace player {

class Player;

// Where his head is, by his model's joint (0x0053ECB4); `read` is where the caller reads its matrix.
void headPlace(float out[3], const Player& player, uint32_t read);

// What hit Link, as the object's +0x350 points to it (0x002927A0 reads it).
struct HitInfo {
    uint8_t m0 = 0;      // +0x00
    uint8_t m1 = 0;      // +0x01: what hit (9: ice, 0xA: the boomerang's pull, 0xB: a tornado, 0xC: a hammer, 0xD: fire)
    int8_t kind = 0;     // +0x02: how hard (-1 a push, 0 to 2 the three damage sizes, 3 to 9 the special ones)
    uint8_t m3 = 0;      // +0x03
    uint16_t m10 = 0;    // +0x10: the damage
    float m14 = 0;       // +0x14: the push when a shield took the hit
};

// One actor found in front of Link (0x00361A20).
struct HitNode {
    static constexpr uint32_t k3dsSize = 0xC;
    uint32_t id = 0;             // +0x00: the actor's number (0x0052FBA0)
    uint32_t m8 = 0;             // +0x08: what kind 0's action button keeps at the machine's +0x3C
    // +0x00 again, once the node is let go: the next one no longer in use. On the 3DS the link takes the place of the
    // number (FIX (A): a pointer does not fit in a word here; docs/fixes.md).
    HitNode* next = nullptr;
};

// What a query's delegate is given with each thing its shape touches: made by code that is not ported.
struct HitContact;

class HitReceiver final : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x5D4;
    static constexpr int32_t kFound = 32;
    using Found = sead::DelegateR1<HitReceiver, uint32_t, const HitContact*>;

    HitReceiver() : IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}   // the tests' own, in no heap and in no list
    HitReceiver(Player* player, uint32_t address3ds);   // 0x003623F8: in the current heap
    ~HitReceiver() override = default;                  // 0x00362808 (vtable 0x006E492C)

    // 0x00361C34: each frame, the shapes put where Link is now and the two targets turned on or off.
    void step();
    void prepareKind();   // 0x003619F4

    uint32_t foundHit(const HitContact* contact);       // 0x00361B04, not ported
    uint32_t foundAhead(const HitContact* contact);     // 0x00361FA4, not ported
    uint32_t foundAround(const HitContact* contact);    // 0x003623E8: something is
    uint32_t foundGuarded(const HitContact* contact);   // 0x00361BEC, not ported
    uint32_t found362198(const HitContact* contact);    // 0x00362198, not ported

    Player* player = nullptr;             // +0x10
    const float* place = nullptr;         // +0x14: the Player's +0x3D0
    const uint32_t* angle = nullptr;      // +0x18: the Player's +0x3E8
    BallShape body;                       // +0x1C: at his feet, 0.4 up: what others hit; the first 0x003617B0 tries
    BallShape head;                       // +0x78: 0.4 above his head joint: the second 0x003617B0 tries
    BallShape ahead;                      // +0xD4: half a unit ahead of him: what the action button finds (0x00361A20)
    BallShape around;                     // +0x130: twice as big, 1.0 up (0x00362104)
    CylinderShape guard;                  // +0x18C: ahead of his center joint (0x00361910)
    CylinderShape painting;               // +0x1F8: in front of him while he is a painting
    CollisionTarget target{};             // +0x264: answers for `body`
    CollisionTarget paintingTarget{};     // +0x2C8: answers for `painting`
    Found onHit;                          // +0x32C
    uint8_t m33F = 0;                     // +0x33F
    float m340[3] = {};                   // +0x340: where the hit came from
    uint32_t m34C = 0;                    // +0x34C: the number of the actor that hit
    HitInfo* m350 = nullptr;              // +0x350: the hit, null when none
    float m354[3] = {};                   // +0x354: a push (a hit of kind -1)
    float m360[3] = {};                   // +0x360: the hit's direction, zero when none
    uint16_t m36C = 0x1F;                 // +0x36C
    uint32_t m370 = 0;                    // +0x370: flags (8: a shield may take it)
    Found onAhead;                        // +0x374
    Found onAround;                       // +0x384
    int32_t m394 = 0;                     // +0x394: how many actors 0x004A8F40 found in front of Link
    int32_t m398 = 0;                     // +0x398: how many there is room for
    HitNode** m39C = nullptr;             // +0x39C: them
    HitNode* m3A0 = nullptr;              // +0x3A0: the nodes no longer in use, linked through each one's first word
    HitNode* m3A4 = nullptr;              // +0x3A4: the nodes
    HitNode nodes[kFound];                // +0x3A8
    HitNode* pointers[kFound] = {};       // +0x528: as the heap had them in the original until they are used
    Found onGuarded;                      // +0x5A8
    Found on362198;                       // +0x5B8
    const ActorReaction* m5C8[2] = {};    // +0x5C8: the first two of his kind's
    uint8_t m5D0 = 0;                     // +0x5D0
    uint8_t m5D1 = 0;                     // +0x5D1
    int8_t m5D2 = 0;                      // +0x5D2: what 0x00362104 answers
};

// 0x0052EEA4: whether his hearts are low for how many he has.
bool heartsLow(const Player& player);

}  // namespace player
}  // namespace albw

#endif
