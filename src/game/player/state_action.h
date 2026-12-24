// A state action of Link's state machine (state_machine.h; docs/link.md, "Link's state machine"): the base every kind
// builds on (0x002D5C70), the request that asks for a change of state and the parameters that come with it, and the
// stand-in for a kind whose action is not ported.
#ifndef ALBW_GAME_PLAYER_STATE_ACTION_H
#define ALBW_GAME_PLAYER_STATE_ACTION_H

#include <cstdint>
#include <cstring>

#include "game/common/not_ported.h"
#include "game/player/effect_slots.h"

namespace albw {
struct StageEntrance;
namespace player {

class StateMachine;
class HitReceiver;
class PlayerPart5FC;
class PlayerPart604;
struct FoundActor;
struct WallWay;

// The 32 bytes that come with a request (an action's +0x08, and the change's copy at its +0x08), in the original's byte
// order (little-endian). They are read and written only through these, by their offset in the block (the action's
// offset less 8), so the block's form is the same on every host; each request's own shape is the asker's and the
// enter handler's.
struct RequestParams {
    uint8_t bytes[32] = {};

    uint32_t get32(int at) const {
        return uint32_t(bytes[at]) | uint32_t(bytes[at + 1]) << 8 | uint32_t(bytes[at + 2]) << 16 |
               uint32_t(bytes[at + 3]) << 24;
    }
    void put32(int at, uint32_t v) {
        bytes[at] = uint8_t(v);
        bytes[at + 1] = uint8_t(v >> 8);
        bytes[at + 2] = uint8_t(v >> 16);
        bytes[at + 3] = uint8_t(v >> 24);
    }
    float getF(int at) const {
        const uint32_t w = get32(at);
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    void putF(int at, float f) {
        uint32_t w;
        std::memcpy(&w, &f, 4);
        put32(at, w);
    }
    // UraOmoteOut's actor: the 3DS keeps it in the word at +0x04 (0x0029126C sends it); ours keeps it here, typed,
    // and the word stays 0 (FIX (A), docs/fixes.md).
    FoundActor* actor = nullptr;
    // WarpFloorOut's place, the word at +0x0C in the same way.
    const StageEntrance* place = nullptr;
    uint8_t get8(int at) const { return bytes[at]; }
    void put8(int at, uint8_t v) { bytes[at] = v; }
};

// What a state action's enter handler (its vtable +0x10) is given: 0x002908B8 builds it on its stack.
struct StateChange {
    int16_t from = 0;          // +0x00: the state Link was in
    int16_t to = 0;            // +0x02: the state he goes to
    uint8_t fromKind = 0;      // +0x04
    uint8_t toKind = 0;        // +0x05
    RequestParams params;      // +0x08: what the asker wrote after its request (0x002D55D0)
};

// The base of every state action (0x002D5C70; its destructor 0x002D5D3C does nothing).
class StateAction {
public:
    // 0x002D5C70: given the machine's +0x4C (the Player, then the machine).
    StateAction(Player* player_, StateMachine* machine_);

    int16_t request = -2;      // +0x04: the state asked for, -2 when none (0x002D55D0)
    RequestParams params;      // +0x08: what comes with the request
    Player* player;            // +0x28
    StateMachine* machine;     // +0x2C
    float* position;           // +0x30: the Player's +0x3D0
    float* m34;                // +0x34: the Player's +0x3DC
    float* m38;                // +0x38: the Player's +0x59C
    uint32_t* angle;           // +0x3C: the Player's +0x3E8
    WallWay* m40;              // +0x40: the Player's +0x5AC
    uint32_t* m44;             // +0x44: the Player's +0x620
    PlayerPart5FC* m48;        // +0x48: the Player's +0x5FC
    LinkModel* model;              // +0x4C: the Player's +0x600
    PlayerPart604* m50;            // +0x50: the Player's +0x604
    HitReceiver* m54;          // +0x54: the Player's +0x608
    uint32_t m58;              // +0x58: the Player's +0x3E8 as it was
    uint32_t m5C;              // +0x5C: the same
    float m60 = 0.0f;          // +0x60: the word at 0x002D5D30 (0); 0x002D5ADC adds to it
};

// 0x002D55D0: asks the action for `state`. A number from 0xFFFFFFFE up asks nothing and answers null; any other is
// kept as a halfword (so 0x10000 and up wrap) and the answer is where the request's parameters go.
RequestParams* requestState(StateAction& action, uint32_t state);
// 0x002D5320: no state asked for, the parameters cleared.
void clearRequest(StateAction& action);

// Where a stand-in kind is reached. In the game nothing is set and a stand-in stops the program with notPorted at
// its handler's address; the tests set one to see the calls in order.
class StandInLog {
public:
    virtual ~StandInLog() = default;
    virtual void built(uint32_t constructor) = 0;
    virtual void left(uint32_t destructor) = 0;
    virtual void entered(uint32_t handler, const StateChange& change) = 0;
    virtual void framed(uint32_t handler, int16_t state, uint32_t flag) = 0;
    virtual void hit(uint32_t handler) = 0;
};
extern StandInLog* g_standInLog;

// What is read of a kind that is not ported, by what is.
template <int Kind>
struct StandInFields {};
template <>
struct StandInFields<1> {
    float mA4[12] = {};   // +0xA4: where what has him holds him
    uint8_t mD6 = 0;      // +0xD6: set, in state 0x22 (DamageGrab) he is
    uint8_t mD7 = 0;      // +0xD7: set, in 0x23 and 0x26 (a Like Like has him)
};
template <>
struct StandInFields<2> {
    int32_t m160 = 0;     // +0x160: not 0, and he does not stay exactly where he is
};
template <>
struct StandInFields<6> {
    int32_t m144 = 0;     // +0x144: the same
};
template <>
struct StandInFields<9> {   // DashBreak's
    float m78 = 0.0f;   // +0x78: how high he stood when he ran into what threw him back
    float m80 = 0.0f;   // +0x80: how high he is in the hop back
};
template <>
struct StandInFields<23> {
    uint32_t m168 = 0;   // +0x168: 11, and he holds the bell as he waits for the message
};

// A kind of state whose action is not ported: its addresses are the original's constructor and vtable slots.
template <int Kind>
class StandInAction : public StateAction, public StandInFields<Kind> {
public:
    StandInAction(Player* player_, StateMachine* machine_);
    ~StandInAction();
    StandInAction(const StandInAction&) = delete;
    StandInAction& operator=(const StandInAction&) = delete;
    void enter(const StateChange& change);           // vtable +0x10
    void frame(int16_t state, uint32_t flag);         // vtable +0x14
    void hit();                                       // vtable +0x20 (the base's, 0x002D5AD8, does nothing)
    void pose();                                      // vtable +0x1C, of kind 1 (0x003647C4)
};

template <>
void StandInAction<1>::pose();   // player_door.cpp

}  // namespace player
}  // namespace albw

#endif
