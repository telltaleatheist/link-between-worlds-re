// Kind 0 of Link's state actions (docs/link.md, "Kind 0: standing, walking and jumping"): states 0 to 10, Wait, Move,
// Jump, KokkoJump, HammerJump, HammerJumpBig, HammerJumpBigLanding, Landing, Flutter, DashStagger and IceStagger.
// Its vtable is 0x006E3098.
#ifndef ALBW_GAME_PLAYER_ACTION_WAIT_H
#define ALBW_GAME_PLAYER_ACTION_WAIT_H

#include <cstdint>

#include "game/player/state_action.h"

namespace albw {
class Actor00726954;
namespace sound {
class SoundSystem;
}

namespace player {

class StateMachineHost;
class PlayerPart5F8;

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
    // 0x00349214 (vtable +0x14): each frame. With `flag` clear, in Wait, Move, DashStagger or IceStagger, the items,
    // the action button and the item buttons may ask for another state first; then the state's own step: turning,
    // walking, the jump, the landings and the falls.
    void frame(int16_t state, uint32_t flag);
    // 0x00349190 (only the frame calls it): Jump, or KokkoJump when the actor at the Player's +0x620 is of kind 0x71
    // or 0x72 (the words at 0x00693224 and 0x00693228) by 0x00588BE4.
    void requestJump();
    // 0x0034934C to 0x0034A4E8, the frame's items and buttons: true when the frame ends there.
    bool items();
    // 0x00348558 (only the frame calls it): the action button. What is in front of Link (0x00361A20) and what each
    // actor offers (its vtable +0x4C) pick the machine's +0x20; the button (bit 0 of the input word) asks for its
    // state: grabbing, lifting, throwing, doors, talking, reading, pulling, being taken along. True when asked.
    bool interact();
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
void jumpSound(StateMachineHost& host, sound::SoundSystem* sound);
// The functions only 0x00348558 calls (docs/link.md, "The action button"); 0x00361A20 and 0x00362104 sit among the
// +0x608 object's functions, 0x005462EC among the item checks.
// 0x00553720: whether kind `kind` can be done now: 8 and 9 by 0x0052E620 and 0x0052E83C, the rest by the Player's
// +0x5B0, 0x00552FC0 and the Player's +0x620 as the kind's flags say.
bool canAct(StateAction& action, uint32_t kind);
// 0x00361A20: the actors in front of Link, found again by 0x004A8F40 into the receiver's +0x394 (the old ones let go
// to +0x3A0 first) and put in order when more than one; true when any.
bool findInFront(StateMachineHost& host, HitReceiver& receiver);
// 0x00362104: the receiver's +0x5D2 cleared, 0x004A8F40 asked with its +0x384 and +0x130, and +0x5D2 answered.
int32_t check362104(StateMachineHost& host, HitReceiver& receiver);
// 0x0054A588: the actor's +0x4A9 against 0x00588BF0's answer: 0 and yes, or 1 and no.
bool check54A588(StateMachineHost& host, Actor00726954* actor);
// 0x005462EC: the +0x5F8 part's +0x10 above 0 (NaN is not).
bool aboveZero(const PlayerPart5F8* part);
// 0x004EBA20: the sound object's +0x7C set.
void setSound7C(sound::SoundSystem* sound);

}  // namespace player
}  // namespace albw

#endif
