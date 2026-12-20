// Kind 0 of Link's state actions (docs/link.md, "Kind 0: standing, walking and jumping"): states 0 to 10, Wait, Move,
// Jump, KokkoJump, HammerJump, HammerJumpBig, HammerJumpBigLanding, Landing, Flutter, DashStagger and IceStagger.
// Its vtable is 0x006E3098; the frame handler (+0x14, 0x00349214) is a stand-in.
#ifndef ALBW_GAME_PLAYER_ACTION_WAIT_H
#define ALBW_GAME_PLAYER_ACTION_WAIT_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
namespace player {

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
    // 0x00349214 (vtable +0x14), a stand-in.
    void frame(int16_t state, uint32_t flag);
    // vtable +0x20: the base's (0x002D5AD8), which does nothing.
    void hit() {}
    // 0x0034914C (vtable +0x18): when +0x74 is set, 0x0029218C on the machine with +0x78 and +0x7C, then they are
    // cleared.
    void slot18();

    uint8_t m70 = 0;           // +0x70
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

}  // namespace player
}  // namespace albw

#endif
