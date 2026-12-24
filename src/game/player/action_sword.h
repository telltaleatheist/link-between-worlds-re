// Kind 2 of Link's state actions (docs/link.md, "The 25 kinds"): states 0x2A to 0x30, the sword's: CutRF, a swing; SwordBrace, drawn back; SwordWalk,
// held as he walks; SwordCompete, as it meets something while it is held; SwordRolling and SwordSpecialRolling, the spins; SwordDrinkPurple. Its vtable is 0x006E0754.
#ifndef ALBW_GAME_PLAYER_ACTION_SWORD_H
#define ALBW_GAME_PLAYER_ACTION_SWORD_H

#include <cstdint>

#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/common/way_math.h"
#include "game/effect/effect_links.h"
#include "game/player/state_action.h"

namespace albw {
namespace player {

class EffectSlot;

class SwordAction : public StateAction {
public:
    static constexpr uint32_t k3dsSize = 0x1CC;
    static constexpr uint32_t kTargetAt = 0xE4;   // where the target is in it

    SwordAction(Player* player_, StateMachine* machine_);   // 0x0032079C
    ~SwordAction();                                         // 0x003209BC (vtable +0x08)
    SwordAction(const SwordAction&) = delete;
    SwordAction& operator=(const SwordAction&) = delete;

    void enter(const StateChange& change);      // 0x0031E54C (vtable +0x10)
    void frame(int16_t state, uint32_t flag);   // 0x0031F000 (vtable +0x14)
    void hit() {}                               // vtable +0x20: the base's (0x002D5AD8), which does nothing
    // 0x0031EBA0: told of who touches what the sword cuts with, before they are; whether it counts.
    int32_t touches(const LineAnswer* answer);

    EffectSlot* sword;                  // +0x70: the Player's +0x630, the model in his hand
    int8_t m74 = -1;                    // +0x74: the row of the table of swings (0x006A3680), which has one; -1 for none
    CylinderShape shape;                // +0x78: what it cuts with, placed at every step it cuts
    CollisionTarget target;             // +0xE4: who is touched by it is asked of this
    float m148 = 0.0f;                  // +0x148: how much of the swing's or the spin's motion is over, from 0 to 1
    float m14C = 0.0f;                  // +0x14C: the same at the step before
    int32_t m150 = -1;                  // +0x150: the joint "Hit" of the sword's model, its point
    uint8_t m154 = 0;                   // +0x154: `target` is in the collision
    uint8_t m155 = 0;                   // +0x155: set, and he may fall while he has it out; nothing in this kind sets it
    uint8_t m156 = 0;                   // +0x156: what it met last has bit 0 of LineAnswer::m24 clear
    uint8_t m157 = 0;                   // +0x157: 0 at every step; nothing in this kind sets it
    uint8_t m158 = 0;                   // +0x158: set, and he turns in a spin while +0x160 is not 0; nothing in this kind sets it
    int32_t m15C = 0;                   // +0x15C: the steps left it cuts for
    int32_t m160 = 0;                   // +0x160: the steps left he stands still for; nothing in this kind starts it
    float m164[3];                      // +0x164: the scale the sword's model had
    float m170[3];                      // +0x170: its scale now, on its way to +0x164 or half as big again
    int32_t m17C = 0;                   // +0x17C: the steps the sword has been held for
    float m180[3] = {};                 // +0x180: added to his speed once +0x160 is over
    EffectPlayed swing;                 // +0x18C: the effect of a swing
    EffectPlayed spin;                  // +0x194: of a spin
    EffectPlayed charge;                // +0x19C: of the sword held ("Chargre")
    EffectPlayed charged;               // +0x1A4: of the sword held for long enough ("ChargreTerritory", "ChargreTerritoryEX")
    LineDelegate<SwordAction> told;     // +0x1AC: `touches`, asked by `target`
    int32_t m1BC = 0;                   // +0x1BC: the steps left a swing stands still for, -1 once they are over
    float m1C0[2] = {1.0f, 0.0f};       // +0x1C0: how wide a spin cuts, and how fast that grows
    float m1C8;                         // +0x1C8: how high he stood as the action began
};

}  // namespace player
}  // namespace albw

#endif
