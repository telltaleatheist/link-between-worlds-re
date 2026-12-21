// Kind 14 of Link's state actions (docs/link.md, "Entering and leaving areas"): 0x58 StageIn, 0x59 StageInFalling,
// 0x5A StageInSwim, 0x5B StageInTornadeJump, 0x5C StageOut, 0x5D StageOutFalling, 0x5E StageOutTornade, 0x5F
// ZeldaScroll, 0x60 LayerScroll, 0x61 UraOmoteIn and 0x62 UraOmoteOut (the fissure, "Crossing through a fissure")
// and the stairs, 0x63 StairUpOut to 0x66 StairDownIn ("Stairs and scrolling"), with the kind's constructor,
// destructor and vtable +0x18. Vtable 0x006E8964; its +0x1C and +0x20 are the action base's.
#ifndef ALBW_GAME_PLAYER_ACTION_STAGE_H
#define ALBW_GAME_PLAYER_ACTION_STAGE_H

#include <cstdint>

#include "game/player/player_parts.h"
#include "game/player/state_action.h"

namespace albw {
namespace player {

struct FoundActor;
struct SlitAnim;

// The +0xF0 handle (0x002E1BB4 sets it up, 0x002E1B70 lets it go): a value and, at +0x06, a halfword.
struct StageHandle {
    uint32_t m0 = 0;   // +0x00
    uint16_t m4 = 0;   // +0x04: 0x002E1BB4 leaves it
    uint16_t m6 = 0;   // +0x06
};

class StageAction : public StateAction {
public:
    StageAction(Player* player_, StateMachine* machine_);   // 0x003A9BC8
    ~StageAction();                                         // 0x003A9CAC
    StageAction(const StageAction&) = delete;
    StageAction& operator=(const StageAction&) = delete;
    void enter(const StateChange& change);                  // 0x003A5EA4
    void frame(int16_t state, uint32_t flag);               // 0x003A7A14
    void slot18();                                          // 0x003A7730 (vtable +0x18)
    void hit() {}

    // 0x003A762C: Link walked toward +0x70 at `speed` (stopped, and true, once he is that close), his way turned
    // toward it to the nearest eighth unless `keepWay`.
    bool walkToward(float speed, uint32_t keepWay);
    // 0x003A78A8: whether the part at the machine's +0x70 lets him go (0x002FD11C); with the stick at rest, his speed
    // across the ground cleared.
    bool partLetsGo();
    // 0x003A7928: the stairs' walk toward `at` at 0.02 across the ground, `ySpeed` up; with `stop` and within 0.02
    // (the gap's bits compared), stopped there, and true.
    bool stairWalk(const float* at, uint32_t stop, float ySpeed);
    // ZeldaScroll's target (+0x70): Link's place moved along the machine's +0x88 by its +0x8C.
    void scrollTarget();
    // ZeldaScroll's push backward (+0x8D, and the byte at +0x40): the +0x5F4's +0x3B4C against the way to the target.
    void scrollPush();
    // UraOmoteOut's matrix for the slit image: the +0x5F4's axes at +0x3B4C turned (docs/link.md) and its place.
    void slitMatrix(float out[12]);

    float m70[3] = {};             // +0x70: where Link walks to (StageIn), or from (StageOut)
    float m7C[3] = {};             // +0x7C: where the tornado's jump starts
    uint8_t m88 = 0;               // +0x88
    uint8_t m89 = 0;               // +0x89: set when StageOut follows kind 8 (Link's speed's y kept)
    uint8_t m8A = 0;               // +0x8A
    uint8_t m8B = 0;               // +0x8B: StageInFalling's landing text sent
    uint8_t m8C = 0;               // +0x8C: set when ZeldaScroll follows Jump (state 7 at its end)
    int8_t m8D = 0;                // +0x8D: ZeldaScroll's push is backward (the turned vector against the way)
    SlitImage* m90;                // +0x90: the Player's +0x61C
    uint32_t m94 = 0;              // +0x94: UraOmoteOut keeps the Player's +0x5C0
    FoundActor* m98 = nullptr;     // +0x98: UraOmoteOut's actor (the request's +0x04); 0x005416A0 is asked about it in +0x18
    SlitAnim* m9C = nullptr;       // +0x9C: UraOmoteOut's animation, when it plays one
    float mA0 = 0.0f, mA4 = 0.0f, mA8 = 1.0f, mAC = 0.0f;   // +0xA0 to +0xAC: its frame, the last, its speed, its length
    uint32_t mB0 = 0;              // +0xB0: its times round
    uint8_t mB4 = 0;               // +0xB4: it loops
    uint8_t mB8 = 0, mB9 = 0, mBA = 0, mBB = 1;   // +0xB8 to +0xBB (+0xBA goes with the request for state 7)
    uint32_t mBC = 0;              // +0xBC: an actor's number, for +0xE0
    float mC0[3] = {};             // +0xC0: the stairs' start (StairUpIn and StairDownIn: +0xC4 their climb)
    float mCC[3] = {};             // +0xCC: the stairs' actor's place, then the end
    uint32_t mD8 = 0, mDC = 0;     // +0xD8: the stairs' turn; +0xDC: the stairs' way
    uint8_t mE0 = 0, mE1 = 0, mE2 = 0;   // +0xE0 to +0xE2
    uint8_t mE4 = 0;               // +0xE4: StageIn walks Link in (0x005400C4), StageOut always
    uint32_t mE8 = 0;              // +0xE8: StageIn's frames
    uint8_t mEC = 0;               // +0xEC: a row of the area's table found
    uint16_t mEE = 0;              // +0xEE: its index
    StageHandle mF0;               // +0xF0
};

}  // namespace player
}  // namespace albw

#endif
