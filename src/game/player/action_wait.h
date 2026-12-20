// Kind 0 of Link's state actions (docs/link.md, "Kind 0: standing, walking and jumping"): states 0 to 10, Wait, Move,
// Jump, KokkoJump, HammerJump, HammerJumpBig, HammerJumpBigLanding, Landing, Flutter, DashStagger and IceStagger.
// Its vtable is 0x006E3098.
#ifndef ALBW_GAME_PLAYER_ACTION_WAIT_H
#define ALBW_GAME_PLAYER_ACTION_WAIT_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

class StateMachineHost;
struct SoundObject711F50;

class WaitAction : public StateAction {
public:
    // 0x0034AF60
    WaitAction(Player* player_, StateMachine* machine_);
    // 0x0034AFB4 (vtable +0x08)
    ~WaitAction();
    WaitAction(const WaitAction&) = delete;
    WaitAction& operator=(const WaitAction&) = delete;

    // 0x00347FE8 (vtable +0x10): the state entered. Jump and KokkoJump turn the jump's way to the nearest eighth and
    // pick its speed by 0x005468EC's answers; the hammer jumps go the way their asker gives.
    void enter(const StateChange& change);
    // 0x00349214 (vtable +0x14): each frame. With `flag` clear, in Wait, Move, DashStagger or IceStagger, the items
    // and their buttons may ask for another state first (0x00348558, a stand-in, comes between); then the state's
    // own step: turning, walking, the jump, the landings and the falls.
    void frame(int16_t state, uint32_t flag);
    // 0x00349190 (only the frame calls it): Jump, or KokkoJump when the actor at the Player's +0x620 is of kind 0x71
    // or 0x72 (the words at 0x00693224 and 0x00693228) by 0x00588BE4.
    void requestJump();
    // 0x0034934C to 0x0034A4E8, the frame's items and buttons: true when the frame ends there.
    bool items();
    // vtable +0x20: the base's (0x002D5AD8), which does nothing.
    void hit() {}
    // 0x0034914C (vtable +0x18): when +0x74 is set, 0x0029218C on the machine with +0x78 and +0x7C, then they are
    // cleared.
    void slot18();

    uint8_t m70 = 0;           // +0x70: the landings' sound played
    uint8_t m71 = 0;           // +0x71: on landing, the Player's +0x3E0 (the speed's y) below -0.25, compared as a word
    uint8_t m74 = 0;           // +0x74
    int32_t m78 = -1;          // +0x78
    uint32_t m7C = 0;          // +0x7C
    uint32_t m80;              // +0x80: the way a jump goes (the Player's +0x3E8 when built)
    uint32_t m84;              // +0x84: the same when built
    float m88 = 0.0f;          // +0x88: the height a jump starts from
};

// 0x005468EC (only kind 0's enter calls it, 7 times): 0x00377220 builds a probe from the Player's +0x2CC, then
// 0x005465D0 answers for the two distances along `angle` (what it tests: not checked).
int32_t canLeap(StateAction& action, uint32_t* angle, float a, float b);

// 0x002D5ADC: the way the stick points (0x0054C998) taken at once or turned toward, and the walking speed (0x002900EC,
// with +0x60 growing by 0.0004 a frame up to 0.0185 above 0.0931) times `scale` set at the Player's +0x59C; answers
// the speed. It sits in the action base's address range, but only kind 0's frame calls it (0x0034A658, 0x0034ADCC).
float steer(StateAction& action, float scale);

// 0x004EAA98 (only kind 0's enter calls it): the jump's sounds on the sound object at [0x00711F50].
void jumpSound(StateMachineHost& host, SoundObject711F50* sound);

}  // namespace player
}  // namespace albw

#endif
