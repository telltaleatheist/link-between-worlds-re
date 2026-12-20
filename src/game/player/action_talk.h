// Kind 21 of Link's state actions (docs/link.md, "Talking, reading and following a path"): 0x91 Talk, 0x92 Read,
// 0x93 Look, 0x94 Check, 0x95 Touch, 0x96 AnmFromFlow and 0x97 FlowRailMove. Vtable 0x006DD810; its +0x18, +0x1C and
// +0x20 are the action base's (0x002D5A34, 0x002D57F8, 0x002D5AD8).
#ifndef ALBW_GAME_PLAYER_ACTION_TALK_H
#define ALBW_GAME_PLAYER_ACTION_TALK_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

struct PlayerRail;

class TalkAction : public StateAction {
public:
    TalkAction(Player* player_, StateMachine* machine_);   // 0x002DE8E4
    ~TalkAction();                                          // 0x002DE970
    TalkAction(const TalkAction&) = delete;
    TalkAction& operator=(const TalkAction&) = delete;
    void enter(const StateChange& change);                  // 0x002DD5B0
    void frame(int16_t state, uint32_t flag);               // 0x002DDEFC
    void hit() {}

    PlayerRail* rail;          // +0x70: the Player's +0x6E4
    uint32_t m74 = 0;          // +0x74: the number of the actor Link talks to
    uint32_t m78 = 0;          // +0x78: frames the place looked at has stayed the same
    float m7C[3] = {};         // +0x7C: the place looked at last frame
    uint8_t m88 = 0;           // +0x88: set, the state ends at once (written outside this kind: not checked where)
    uint8_t m89 = 0;           // +0x89: entered from kind 0x13
    uint8_t m8A = 0;           // +0x8A: AnmFromFlow is in its second animation
    uint8_t m8B = 1;           // +0x8B: the sword is put away first
    int16_t m8C = -1;          // +0x8C: AnmFromFlow's first animation (none: -1)
    int16_t m8E = -1;          // +0x8E: its second
    int16_t m90 = -1;          // +0x90: the state asked for when the animation or the rail ends (none: -1)
    float m94 = 0.0f;          // +0x94: the speed along the rail
    uint8_t m98 = 0;           // +0x98: how the speed changes (0 walk, 1 run, 2 to +0xA0)
    int32_t m9C = -1;          // +0x9C: FlowRailMove's animation step (negative: by the speed)
    float mA0 = 0.0f;          // +0xA0: the speed asked for
    float mA4 = 0.0f;          // +0xA4: the height Link is drawn toward
    uint8_t mA8 = 0;           // +0xA8: set, Link's height is drawn toward +0xA4

private:
    void playAnim(int32_t anim);   // 0x002DD4B0
    void lookAtTarget();           // 0x002DD8F8
    void putSwordAway();           // 0x002DDBA0
    void railAnim(float speed);    // 0x002DDCE0
    void talkFrame(int16_t state);
};

// 0x001E6720 (only kind 21's enter calls it): the place of the rail's first point, when the rail has one: true then.
bool railPlace(const PlayerRail* rail, float out[3]);

}  // namespace player
}  // namespace albw

#endif
