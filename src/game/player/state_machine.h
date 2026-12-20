// Link's state machine (docs/link.md, "Link's state machine"), decompiled by hand: the object at Player +0x614
// (0x002933AC, 0x17C bytes) that keeps the state Link is in (one of the 178 in player_states.h), the action that runs
// it, and the change from one state to another.
//
// The original builds each action in place, in a 0x1CC-byte buffer at +0x48, through a table of member-function
// pointers (0x006A33C8), one for each of the 25 kinds of state. Ours holds it in a std::variant over the 25 kinds
// (decision #847: native objects): a change of kind destroys the old action and builds the new one in the variant,
// in the original's order. The actions' own handlers are ported kind by kind; until then a kind is a stand-in that
// stops the program at that kind's handler (notPorted).
//
// What the machine reaches outside itself goes through StateMachineHost, whose calls are the original's functions by
// address.
#ifndef ALBW_GAME_PLAYER_STATE_MACHINE_H
#define ALBW_GAME_PLAYER_STATE_MACHINE_H

#include <cstdint>
#include <variant>

#include "game/player/effect_slots.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"

namespace albw {
namespace player {

class StateMachine;

// What a state action's enter handler (its vtable +0x10) is given: 0x002908B8 builds it on its stack.
struct StateChange {
    int16_t from = 0;          // +0x00: the state Link was in
    int16_t to = 0;            // +0x02: the state he goes to
    uint8_t fromKind = 0;      // +0x04
    uint8_t toKind = 0;        // +0x05
    uint32_t params[8] = {};   // +0x08: what the asker wrote after its request (0x002D55D0)
};

// The base of every state action (0x002D5C70; its destructor 0x002D5D3C does nothing).
class StateAction {
public:
    // 0x002D5C70: given the machine's +0x4C (the Player, then the machine).
    StateAction(Player* player_, StateMachine* machine_);

    int16_t request = -2;      // +0x04: the state asked for, -2 when none (0x002D55D0)
    uint32_t params[8] = {};   // +0x08: what comes with the request
    Player* player;            // +0x28
    StateMachine* machine;     // +0x2C
    float* position;           // +0x30: the Player's +0x3D0
    float* m34;                // +0x34: the Player's +0x3DC
    uint8_t* m38;              // +0x38: the Player's +0x59C
    uint32_t* angle;           // +0x3C: the Player's +0x3E8
    uint8_t* m40;              // +0x40: the Player's +0x5AC
    uint32_t* m44;             // +0x44: the Player's +0x620
    PlayerPart5FC* m48;        // +0x48: the Player's +0x5FC
    Model* model;              // +0x4C: the Player's +0x600
    void* m50;                 // +0x50: the Player's +0x604
    void* m54;                 // +0x54: the Player's +0x608
    uint32_t m58;              // +0x58: the Player's +0x3E8 as it was
    uint32_t m5C;              // +0x5C: the same
    uint32_t m60 = 0;          // +0x60: the word at 0x002D5D30
};

// 0x002D55D0: asks the action for `state`. A number from 0xFFFFFFFE up asks nothing and answers null; any other is
// kept as a halfword (so 0x10000 and up wrap) and the answer is where the request's parameters go.
uint32_t* requestState(StateAction& action, uint32_t state);

// Where a stand-in kind is reached. In the game nothing is set and a stand-in stops the program with notPorted at
// its handler's address; the tests set one to see the calls in order.
class StandInLog {
public:
    virtual ~StandInLog() = default;
    virtual void built(uint32_t constructor) = 0;
    virtual void left(uint32_t destructor) = 0;
    virtual void entered(uint32_t handler, const StateChange& change) = 0;
};
extern StandInLog* g_standInLog;

// A kind of state whose action is not ported: its addresses are the original's constructor and vtable slots.
template <int Kind>
class StandInAction : public StateAction {
public:
    StandInAction(Player* player_, StateMachine* machine_);
    ~StandInAction();
    StandInAction(const StandInAction&) = delete;
    StandInAction& operator=(const StandInAction&) = delete;
    void enter(const StateChange& change);   // vtable +0x10
};

// The actions, one alternative per kind (the empty one only before the machine's constructor builds the first).
using ActionSlot = std::variant<std::monostate, StandInAction<0>, StandInAction<1>, StandInAction<2>, StandInAction<3>,
                                StandInAction<4>, StandInAction<5>, StandInAction<6>, StandInAction<7>,
                                StandInAction<8>, StandInAction<9>, StandInAction<10>, StandInAction<11>,
                                StandInAction<12>, StandInAction<13>, StandInAction<14>, StandInAction<15>,
                                StandInAction<16>, StandInAction<17>, StandInAction<18>, StandInAction<19>,
                                StandInAction<20>, StandInAction<21>, StandInAction<22>, StandInAction<23>,
                                StandInAction<24>>;

// The calls out of the machine, each the original's function at its address.
class StateMachineHost {
public:
    virtual ~StateMachineHost() = default;
    // The constructor's parts.
    virtual void* allocate(uint32_t size) = 0;                                          // 0x0010BAB4
    virtual void* makeCameraEvent(void* memory, const sead::SafeString& name) = 0;      // 0x001663BC (name, 0, 0, 1)
    virtual void* makePart2FCDA0(void* memory) = 0;                                     // 0x002FCDA0 (0, 0)
    virtual void* makePart502E5C(void* memory) = 0;                                     // 0x00502E5C
    virtual void* makePart1B687C(void* memory) = 0;                                     // 0x001B687C
    virtual void* makePart2FDFE8(void* memory) = 0;                                     // 0x002FDFE8
    virtual void* makePart230174(void* memory) = 0;                                     // 0x00230174
    virtual void* makePart2FCFC8(void* memory) = 0;                                     // 0x002FCFC8
    // The change of state.
    virtual int32_t machineAnim(StateMachine* machine) = 0;                             // 0x0053F7CC
    virtual void* actor3DBBC() = 0;                                                     // 0x0052FBA0 on [0x00706E20]+0x3DBBC
    virtual bool isRateActor(void* actor) = 0;      // the actor's vtable +0x00, given the type object [0x007260D0]
    virtual float actorRate(void* actor) = 0;       // the actor's vtable +0x60
    virtual void playAnim(AnimChannel* channel, int32_t anim, int32_t one, bool blend, int32_t frames) = 0;   // 0x0028D580
    virtual int32_t call52E920(Player* player, int32_t state) = 0;                      // 0x0052E920
    virtual void call28C8EC(Model* model, int32_t zero) = 0;                            // 0x0028C8EC
    virtual void logState(float zero, uint8_t* at, const sead::SafeString& name, int32_t two) = 0;   // 0x0010DBBC
};

// The Player's +0x614 (0x17C bytes on the 3DS).
class StateMachine : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x17C;

    // 0x002933AC
    StateMachine(StateMachineHost& host, Player* player_, uint32_t address3ds);
    StateMachine(const StateMachine&) = delete;
    StateMachine& operator=(const StateMachine&) = delete;

    // 0x002908B8: carries out the action's request, if it has one: 0 when none, else 1.
    int32_t changeState();

    // The action now (the original's +0x48).
    StateAction& action();
    // The kinds' table (0x006A33C8): builds kind `kind`'s action in place of the one there.
    void buildAction(uint8_t kind);

    StateMachineHost& host;
    Player* player;                  // +0x10
    PlayerPart5FC* m14;              // +0x14: the Player's +0x5FC
    Model* model;                    // +0x18: the Player's +0x600
    void* m1C;                       // +0x1C: the Player's +0x604
    uint8_t m20 = 0;                 // +0x20 (0x00362834 sets +0x20 to +0x3C)
    uint32_t m24 = 0;                // +0x24
    uint32_t m28 = 0;                // +0x28
    uint32_t m2C = 0;                // +0x2C
    int32_t m3C = -1;                // +0x3C
    int16_t previous = -1;           // +0x40: the state before
    int16_t current = 0;             // +0x42: the state now (Wait)
    uint32_t frames = 0;             // +0x44: frames in this state
    ActionSlot slot;                 // +0x48: a pointer to the 0x1CC-byte buffer on the 3DS
    Player* m4C;                     // +0x4C: what each action's constructor is given: the Player,
    StateMachine* m50;               // +0x50: then the machine
    Player* m54;                     // +0x54 (0x00377354)
    Player* m58;                     // +0x58
    uint32_t m5C = 0;                // +0x5C
    void* parts[7] = {};             // +0x60 to +0x78
    uint8_t m7C = 0, m7E = 0, m7F = 0, m80 = 0;   // +0x7C, +0x7E, +0x7F, +0x80
    uint8_t m84 = 0;                 // +0x84
    uint32_t m88 = 0;                // +0x88
    float m8C = 0.0f;                // +0x8C
    uint32_t m90 = 0, m94 = 0x178;   // +0x90: the two words at 0x006A33C0
    StateMachine* m98;               // +0x98
    float m9C = 1.0f, mA0 = 0.0f;    // +0x9C (0x0014D9C4 clears it and +0xA0 first)
    uint32_t mA4 = 0, mA8 = 0;       // +0xA4, +0xA8
    float mAC = 0.0f;                // +0xAC
    uint8_t mB0 = 0;                 // +0xB0
    float mB4 = 0.5f, mB8 = 0.5f;    // +0xB4, +0xB8
    uint8_t mBC[0x15] = {};          // +0xBC to +0xD0
    uint32_t mD4 = 0;                // +0xD4
    // +0xD8 and +0x114: two of the same 0x3C-byte record.
    struct Record {
        uint8_t b[4] = {};               // +0x00 to +0x03
        float f[6] = {};                 // +0x04 to +0x18
        uint32_t m1C = 0;                // +0x1C
        int16_t m20 = 0;                 // +0x20
        int16_t m22[3] = {-1, -1, -1};   // +0x22 to +0x26
        uint32_t m28 = 0;                // +0x28
        float m38 = 0.0f;                // +0x38
    };
    Record mD8, m114;                // +0xD8, +0x114
    uint8_t m150 = 0, m154 = 0;      // +0x150, +0x154
    uint32_t m158 = 0;               // +0x158
    uint16_t m15C = 0;               // +0x15C
    uint8_t m15E = 0, m160 = 8, m161 = 0, m164 = 0;   // +0x15E, +0x160, +0x161, +0x164
    uint32_t m168 = 0;               // +0x168
    uint16_t m16C = 0;               // +0x16C
    uint8_t m16E = 0;                // +0x16E
    float m170[3] = {};              // +0x170 to +0x178
};

}  // namespace player
}  // namespace albw

#endif
