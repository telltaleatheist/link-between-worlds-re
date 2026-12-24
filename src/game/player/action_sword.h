// Kind 2 of Link's state actions (docs/link.md, "The sword"): states 0x2A to 0x30: CutRF, a swing; SwordBrace, drawn back; SwordWalk, held as he
// walks; SwordCompete, as it meets something while it is held; SwordRolling and SwordSpecialRolling, the spins; SwordDrinkPurple, the potion whose
// blast takes the sword's strength. Its vtable is 0x006E0754.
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
class StateMachineHost;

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
    uint8_t m155 = 0;                   // +0x155: set as he is pushed back (0x0031EDC4): he may fall while he has it out
    uint8_t m156 = 0;                   // +0x156: what it met last has bit 0 of LineAnswer::m24 clear
    uint8_t m157 = 0;                   // +0x157: 0 at every step; 0x0031EFF0 sets it, and no state reads it
    uint8_t m158 = 0;                   // +0x158: set by what pushes him back, and he turns in a spin while +0x160 is not 0
    int32_t m15C = 0;                   // +0x15C: the steps left it cuts for
    int32_t m160 = 0;                   // +0x160: the steps left he is pushed back for, 20 at first (0x0031EDC4)
    float m164[3];                      // +0x164: the scale the sword's model had
    float m170[3];                      // +0x170: its scale now, on its way to +0x164, or to three tenths of it at a wall
    int32_t m17C = 0;                   // +0x17C: the steps the sword has been held for; a spin from 45 on
    float m180[3] = {};                 // +0x180: how he is pushed back: added to his speed once
    EffectPlayed swing;                 // +0x18C: the effect of a swing ("SwordCut")
    EffectPlayed spin;                  // +0x194: of a spin ("RollCut")
    EffectPlayed charge;                // +0x19C: of the sword held ("Chargre")
    EffectPlayed charged;               // +0x1A4: of the sword held for long enough ("ChargreTerritory", "ChargreTerritoryEX")
    LineDelegate<SwordAction> told;     // +0x1AC: `touches`, asked by `target`
    int32_t m1BC = 0;                   // +0x1BC: the steps left a swing stands still for, -1 once they are over
    float m1C0[2] = {0.01f, 0.0f};      // +0x1C0: how wide the special spin cuts, and how fast that grows
    float m1C8;                         // +0x1C8: how high he stood as the action began

private:
    int32_t level() const;                      // how good his sword is (0x00537B48)
    bool held() const;                          // its button is down
    bool pressed() const;                       // it was pressed just now
    bool onGround() const;                      // he stands on something, or is taken along
    bool nothingUnder() const;                  // there is nothing under him to stand on
    bool asHigh() const;                        // he is about as high as when he began
    void standOrMove();                         // the state 1 asked for while the stick is pushed, else 0
    bool atWall(float length);                  // 0x005467E4: something hard that far before his head
    void cut(bool on);                          // 0x0031E87C: `target` put in the collision, or taken out
    void placeSwing();                          // 0x0031E9A8: the effect of a swing put where he stands
    void placeCharge();                         // 0x0031E8D8: the effect of the sword held put at his hand
    void putShape(float size);                  // the shape put a little before his hand, toward the sword's point
    void setLevel(int32_t to);                  // 0x003521F0 on his effects
    void squareUp();
    void hang();

    void frameSwing(uint32_t flag);         // CutRF
    void endSwing(uint32_t state);          // that state asked for, and the effect let go of
    void frameBrace();                      // SwordBrace
    void frameWalk();                       // SwordWalk
    void frameCompete();                    // SwordCompete
    void frameSpin(uint32_t flag);          // SwordRolling
    void frameSpecialSpin(uint32_t flag);   // SwordSpecialRolling
    bool endSpin();                         // a spin is over, and what follows asked for
    bool leaveSpin(float left);             // the same, with no more than `left` frames to go and the stick pushed
    void timeSpin();                        // how much of it is over, and when it cuts
    void framePotion();                     // SwordDrinkPurple
};

// 0x001DB784: the beam of the sword, sent out ahead of him: a sword good enough for one, and 31 steps since the last. Whether one was made.
bool sendBeam(StateMachineHost& host, Player& player);

}  // namespace player
}  // namespace albw

#endif
