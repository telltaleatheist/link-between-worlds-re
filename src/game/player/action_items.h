// Six small kinds of Link's state actions (docs/link.md, "The item kinds"): the shield (kind 3), the Fire Rod (4), the
// bow (5), the boomerang (10), the Sand Rod (12) and the Ice Rod (13). Each has a waiting state, where Link turns toward
// a way taken from the stick, and a shot. Their vtable +0x18, +0x1C and +0x20 are the action
// base's (0x002D5A34, 0x002D57F8, 0x002D5AD8).
#ifndef ALBW_GAME_PLAYER_ACTION_ITEMS_H
#define ALBW_GAME_PLAYER_ACTION_ITEMS_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

class StateMachineHost;
struct FoundActor;

// Kind 3: 0x31 ShieldUp, 0x32 ShieldWait. Vtable 0x006E30C8.
class ShieldAction : public StateAction {
public:
    ShieldAction(Player* player_, StateMachine* machine_);   // 0x0034B1C0
    ~ShieldAction() = default;                                 // 0x0034B1D8: the base's
    ShieldAction(const ShieldAction&) = delete;
    ShieldAction& operator=(const ShieldAction&) = delete;
    void enter(const StateChange&) {}                          // 0x0034AFD0: nothing
    void frame(int16_t state, uint32_t flag);                  // 0x0034AFD4
    void hit() {}
};

// Kind 4: 0x33 FireShotWait, 0x34 FireShot. Vtable 0x006E49B4.
class FireRodAction : public StateAction {
public:
    FireRodAction(Player* player_, StateMachine* machine_);   // 0x00366118
    ~FireRodAction();                                          // 0x0036613C
    FireRodAction(const FireRodAction&) = delete;
    FireRodAction& operator=(const FireRodAction&) = delete;
    void enter(const StateChange& change);                     // 0x00365E40
    void frame(int16_t state, uint32_t flag);                  // 0x00365EE0
    void hit() {}

    uint8_t m70 = 0;   // +0x70: cleared by the constructor, read by nothing here
    uint8_t m71 = 0;   // +0x71: the button let go while waiting (0x0054CAB4)
};

// Kind 5: 0x35 BowWait, 0x36 BowShot. Vtable 0x006DA434.
class BowAction : public StateAction {
public:
    BowAction(Player* player_, StateMachine* machine_);   // 0x0028E3D0
    ~BowAction() = default;                                // 0x002D5D38: the base's
    BowAction(const BowAction&) = delete;
    BowAction& operator=(const BowAction&) = delete;
    void enter(const StateChange& change);                 // 0x0028E084
    void frame(int16_t state, uint32_t flag);              // 0x0028E210
    void hit() {}

    EffectSlot* m70;      // +0x70: his arrow's slot (+0x644) when it is of that class (0x00726E8C), else null
    uint8_t m74 = 0;      // +0x74: the button let go while waiting (0x0054CA3C)
    float m78 = 0.0f;     // +0x78, +0x7C, +0x80: cleared by the constructor, read by nothing here
    float m7C = 0.0f;
    float m80 = 0.0f;
};

// Kind 10: 0x4A BoomerangWait, 0x4B BoomerangShot. Vtable 0x006E6D18.
class BoomerangAction : public StateAction {
public:
    BoomerangAction(Player* player_, StateMachine* machine_);   // 0x0038B648
    ~BoomerangAction() = default;                                // 0x0038B66C: the base's
    BoomerangAction(const BoomerangAction&) = delete;
    BoomerangAction& operator=(const BoomerangAction&) = delete;
    void enter(const StateChange& change);                       // 0x0038B424
    void frame(int16_t state, uint32_t flag);                    // 0x0038B4C0
    void hit() {}

    EffectSlot* m70;   // +0x70: the Player's +0x654, read by nothing here
};

// Kind 12: 0x53 SandRodWait, 0x54 SandRodShot, 0x55 SandRodDestroy. Vtable 0x006E49E4.
class SandRodAction : public StateAction {
public:
    SandRodAction(Player* player_, StateMachine* machine_);   // 0x003665B4
    ~SandRodAction();                                          // 0x003665D4
    SandRodAction(const SandRodAction&) = delete;
    SandRodAction& operator=(const SandRodAction&) = delete;
    void enter(const StateChange& change);                     // 0x00366158
    void frame(int16_t state, uint32_t flag);                  // 0x003662C8
    void hit() {}

    uint32_t m70 = 0;   // +0x70: cleared by the constructor, read by nothing here
};

// Kind 13: 0x56 IceRodWait, 0x57 IceRodShot. Vtable 0x006E3068.
class IceRodAction : public StateAction {
public:
    IceRodAction(Player* player_, StateMachine* machine_);   // 0x00347F08
    ~IceRodAction();                                          // 0x00347F28
    IceRodAction(const IceRodAction&) = delete;
    IceRodAction& operator=(const IceRodAction&) = delete;
    void enter(const StateChange& change);                    // 0x00347B98
    void frame(int16_t state, uint32_t flag);                 // 0x00347D08
    void hit() {}
};

// What 0x004C4AF4 is given to make an actor (0x2C4 bytes on its caller's stack). 0x002DFFC0 clears +0x1C, +0x20, +0x24,
// +0x48, +0x4C and +0x2C0, then 0x002DFF7C clears all of it, sets the four halfwords at +0x50 to -1 and the scale to
// sead's Vector3f::ones (0x007A9254). The members are the ones set here; every other byte stays zero.
struct ActorSpawn {
    void* profile = nullptr;    // +0x00: 0x0019B04C's answer
    float position[3] = {};     // +0x04
    float scale[3] = {1.0f, 1.0f, 1.0f};   // +0x10
    uint32_t m1C = 0;           // +0x1C
    uint32_t angle = 0;         // +0x20
    uint32_t m24 = 0;           // +0x24
    float m44 = 0.0f;           // +0x44
    uint32_t m48 = 0;           // +0x48
    uint32_t m4C = 0;           // +0x4C: the number of the actor that made it
    int16_t m50[4] = {-1, -1, -1, -1};   // +0x50 to +0x56
    uint32_t m2C0 = 0;          // +0x2C0: flags
};
// 0x002DFF7C on a block already made: every member back to the above.
void clearActorSpawn(ActorSpawn& spawn);

// 0x001DB5B4 (only the boomerang's frame calls it): the boomerang made at a joint of the Player's model (0x0053ED3C),
// `angle` its way, unless one is out (the actor numbered by the Player's +0x62C) or, with the Player's +0x440 at 3,
// three of kind 0x37 are; true when made. Its number is kept at the Player's +0x62C.
bool throwBoomerang(StateMachineHost& host, Player* player, uint32_t angle);
// 0x0051131C (only the Ice Rod's enter calls it): the Ice Rod's shot made at `position` going `angle`, its +0x44 1.0
// when `strong`; answers its number.
uint32_t shootIceRod(StateMachineHost& host, const float* position, uint32_t angle, bool strong);
// 0x001488B8 (only the Sand Rod's enter calls it): 0x00148724 with a first argument of 0.
uint32_t raiseSand(StateMachineHost& host, float* position, uint32_t angle, uint32_t id, int32_t strong);

}  // namespace player
}  // namespace albw

#endif
