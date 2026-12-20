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
#include <cstring>
#include <variant>

#include "game/player/effect_slots.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"

namespace albw {
namespace player {

class StateMachine;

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

// What hit Link, as the Player's +0x608 object's +0x350 points to it (0x002927A0 reads it).
struct HitInfo {
    uint8_t m0 = 0;      // +0x00
    uint8_t m1 = 0;      // +0x01: what hit (9: ice, 0xA: the boomerang's pull, 0xB: a tornado, 0xC: a hammer, 0xD: fire)
    int8_t kind = 0;     // +0x02: how hard (-1 a push, 0 to 2 the three damage sizes, 3 to 9 the special ones)
    uint8_t m3 = 0;      // +0x03
    uint16_t m10 = 0;    // +0x10: the damage
    float m14 = 0;       // +0x14: the push when a shield took the hit
};

// The Player's object at +0x608, the hit Link takes this frame (+0x33C to +0x370 of it).
struct HitReceiver {
    float m340[3] = {};          // +0x340: where the hit came from
    uint32_t m34C = 0;           // +0x34C: the number of the actor that hit
    HitInfo* m350 = nullptr;     // +0x350: the hit, null when none
    float m354[3] = {};          // +0x354: a push (a hit of kind -1)
    float m360[3] = {};          // +0x360: the hit's direction, zero when none
    uint32_t m370 = 0;           // +0x370: flags (8: a shield may take it)
};

// An actor as 0x0052FBA0 finds it by its number.
struct FoundActor {
    uint32_t m50 = 0;   // +0x50
};

// The objects three globals point to, the members the machine reads.
struct Object70B728 {   // [0x0070B728]
    void* m44 = nullptr;   // +0x44: an actor Link is busy with (none: null)
};
struct Object70C8E0 {   // [0x0070C8E0]
    void* m38 = nullptr;   // +0x38: what 0x0053B3E8 is asked
};
struct Object708998Part18 {
    uint32_t m188 = 0;   // +0x188
};
struct Object708998 {   // [0x00708998]
    Object708998Part18* m18 = nullptr;   // +0x18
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

// A kind of state whose action is not ported: its addresses are the original's constructor and vtable slots.
template <int Kind>
class StandInAction : public StateAction {
public:
    StandInAction(Player* player_, StateMachine* machine_);
    ~StandInAction();
    StandInAction(const StandInAction&) = delete;
    StandInAction& operator=(const StandInAction&) = delete;
    void enter(const StateChange& change);           // vtable +0x10
    void frame(int16_t state, uint32_t flag);         // vtable +0x14
    void hit();                                       // vtable +0x20 (the base's, 0x002D5AD8, does nothing)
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
    virtual FoundActor* actorById(uint32_t id) = 0;                                     // 0x0052FBA0 on [0x00706E20]+0x3DBBC
    virtual bool isRateActor(FoundActor* actor) = 0;   // the actor's vtable +0x00, given the type object [0x007260D0]
    virtual float actorRate(FoundActor* actor) = 0;    // the actor's vtable +0x60
    virtual void playAnim(AnimChannel* channel, int32_t anim, int32_t one, bool blend, int32_t frames) = 0;   // 0x0028D580
    virtual int32_t call52E920(Player* player, int32_t state) = 0;                      // 0x0052E920
    virtual void call28C8EC(Model* model, int32_t zero) = 0;                            // 0x0028C8EC
    virtual void logState(float zero, uint8_t* at, const sead::SafeString& name, int32_t two) = 0;   // 0x0010DBBC
    // Each frame.
    virtual Object70B728* object70B728() = 0;                                           // [0x0070B728]
    virtual Object70C8E0* object70C8E0() = 0;                                           // [0x0070C8E0]
    virtual Object708998* object708998() = 0;                                           // [0x00708998]
    virtual int32_t call52E8A0(Player* player) = 0;                                     // 0x0052E8A0
    virtual int32_t call52EE58(Player* player) = 0;                                     // 0x0052EE58
    virtual int32_t call52E5E4(Player* player) = 0;                                     // 0x0052E5E4
    virtual int32_t call584A38(Object70B728* object, void* part) = 0;                   // 0x00584A38
    virtual int32_t call552FC0(Player604* object) = 0;                                  // 0x00552FC0
    virtual int32_t call5530A4(Player604* object) = 0;                                  // 0x005530A4
    virtual int32_t call5591A0(void* at54) = 0;                                         // 0x005591A0 (the machine's +0x54)
    virtual int32_t call53B3E8(void* object, int32_t* out, float* position) = 0;        // 0x0053B3E8
    virtual int32_t call361910(HitReceiver* hits) = 0;                                  // 0x00361910
    virtual int32_t call3617B0(HitReceiver* hits, int32_t one, int32_t b) = 0;          // 0x003617B0
    virtual uint32_t call4D80EC(float* position, const float* from, uint32_t angle) = 0;   // 0x004D80EC
    virtual void call4D80A4(float* out, uint32_t angle, float length) = 0;              // 0x004D80A4
    virtual uint32_t call68C690(const float* direction) = 0;                            // 0x0068C690
    virtual uint32_t call58E2B8(int32_t* angle) = 0;                                    // 0x0058E2B8
    virtual int32_t call53F2D4(StateMachine* machine, const float* direction, const float* from, uint32_t flags) = 0;   // 0x0053F2D4
    virtual int32_t call52E7D8(Player* player, int32_t damage) = 0;                     // 0x0052E7D8
    virtual int32_t call1DD48C(Player* player, int32_t value, int32_t one) = 0;         // 0x001DD48C
    virtual int32_t call53EDBC(AnimChannel* channel) = 0;                               // 0x0053EDBC
    virtual void call2FD11C(void* part, int32_t zero) = 0;                              // 0x002FD11C
    virtual void call1E8A70(Object708998Part18* object) = 0;                            // 0x001E8A70
    virtual void call28FE68(void* at98) = 0;                                            // 0x0028FE68 (the machine's +0x98)
    virtual void call377308(void* at54, uint32_t flag) = 0;                             // 0x00377308 (the machine's +0x54)
    virtual bool isActorType7261E8(void* actor) = 0;   // the actor's vtable +0x08, given the type object [0x007261E8]
    virtual bool isActorType725EF8(void* actor) = 0;   // the same, given [0x00725EF8]
    // What the machine reads of objects whose code is outside it.
    virtual uint8_t part70Byte7C(void* part) = 0;      // the part at the machine's +0x70: its +0x7C
    virtual uint16_t objectD4Half2E(void* object) = 0; // the object at the machine's +0xD4: its +0x2E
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
    // 0x002927A0: each frame, given the Player's +0x608 (the hit this frame) and a flag: runs the state, or asks for
    // the state a hit, a fall or a burn puts Link in, then changes state.
    void update(HitReceiver* hits, uint32_t flag);
    // 0x0028FA44: on ground that burns, asks for the fire damage state (0x1F in front, 0x20 behind): 1 when asked.
    int32_t burn();
    // 0x002904F8: sets +0xCE from the state Link is in (called from the Player's calc, 0x001DE420).
    void updateCE();
    // 0x0053FD30 (11 callers)
    bool check53FD30(uint32_t flag);
    // 0x00362834: +0x20 to +0x2C cleared, +0x3C to -1.
    void resetM20();

    // The action now (the original's +0x48).
    StateAction& action();
    // The kinds' table (0x006A33C8): builds kind `kind`'s action in place of the one there.
    void buildAction(uint8_t kind);

    StateMachineHost& host;
    Player* player;                  // +0x10
    PlayerPart5FC* m14;              // +0x14: the Player's +0x5FC
    Model* model;                    // +0x18: the Player's +0x600
    Player604* m1C;                  // +0x1C: the Player's +0x604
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
    uint32_t m90 = 0;                // +0x90: with +0x94, the two words at 0x006A33C0 (0, 0x178)
    uint8_t m94 = 0x78, m95 = 1, m96 = 0, m97 = 0;   // +0x94 to +0x97
    StateMachine* m98;               // +0x98
    float m9C = 1.0f, mA0 = 0.0f;    // +0x9C (0x0014D9C4 clears it and +0xA0 first)
    uint32_t mA4 = 0, mA8 = 0;       // +0xA4, +0xA8
    float mAC = 0.0f;                // +0xAC
    uint8_t mB0 = 0;                 // +0xB0
    float mB4 = 0.5f, mB8 = 0.5f;    // +0xB4, +0xB8
    uint8_t mBC[0x15] = {};          // +0xBC to +0xD0
    void* mD4 = nullptr;             // +0xD4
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
