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

#include "game/player/action_wait.h"
#include "game/player/effect_slots.h"
#include "game/player/state_action.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"

namespace albw {
namespace player {

class StateMachine;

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

// The game object's (at [0x00706E20]) +0x3DBC0 and +0x3DBC8: where 0x005841A8 starts looking for an actor of a kind,
// and what it answers when there is none.
struct ActorListEnds {
    const void* first = nullptr;   // +0x3DBC0
    const void* end = nullptr;     // +0x3DBC8
};

// What 0x001DDAF0 answers for an item (the Player's, by number), the byte kind 0's frame reads and writes.
struct PlayerItem {
    uint8_t m7 = 0;   // +0x07: usable this frame
};

// The sound object at [0x00711F50], what 0x004EAA98 reads.
struct SoundObject711F50 {
    void* m58 = nullptr;   // +0x58
};

// What 0x00688F58 builds on 0x004EAA98's stack (0x50 bytes) from a sound's name; only the sound calls read it.
struct SoundArgs688F58 {
    uint8_t bytes[0x50] = {};
};

// The object at [0x0070BB18], the byte kind 0's Landing sets.
struct Object70BB18 {
    uint8_t mFAA = 0;   // +0xFAA
};

// What 0x00377220 builds on its caller's stack (0x34 bytes) for 0x005465D0; only those two read it.
struct Probe377220 {
    uint8_t bytes[0x34] = {};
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

// The actions, one alternative per kind (the empty one only before the machine's constructor builds the first).
using ActionSlot = std::variant<std::monostate, WaitAction, StandInAction<1>, StandInAction<2>, StandInAction<3>,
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
    // The actions' calls (kind 0: action_wait.h).
    virtual const SinCosTable& sinCos() = 0;                                            // 0x006C3AB8
    virtual ActorListEnds* actorListEnds() = 0;                                         // [0x00706E20]+0x3DBC0
    virtual const void* call5841A8(uint32_t kind, const void* from) = 0;                // 0x005841A8 on [0x00706E20]
    virtual SoundObject711F50* object711F50() = 0;                                      // [0x00711F50]
    virtual void call4EA104(void* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x004EA104
    virtual void call377220(Probe377220* out, uint32_t m2CC, float f, int32_t one, int32_t one2) = 0;   // 0x00377220
    virtual int32_t call5465D0(StateAction* action, Probe377220* probe, uint32_t* angle, float a, float b) = 0;   // 0x005465D0
    virtual float call53EDAC(AnimChannel* channel) = 0;                                 // 0x0053EDAC
    virtual void call28D700(AnimChannel* channel, float a, float b) = 0;                // 0x0028D700
    virtual void call29218C(StateMachine* machine, int32_t a, uint32_t b, int32_t zero, int32_t zero2) = 0;   // 0x0029218C
    // Kind 0's frame.
    // The +0x5FC part's checks that take only the part. Each itemNPressed is the original's check of item N's button
    // (0x0054CE64 with N: bit 0x10 for the item in slot 1, 8 for slot 2, against the pressed word).
    virtual int32_t dashPressed(PlayerPart5FC* part) = 0;                                         // 0x0054C984
    virtual int32_t item10Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CCA4
    virtual int32_t item11Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CE38
    virtual int32_t item12Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CFC8
    virtual int32_t item13Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CF9C
    virtual int32_t item14Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054D020
    virtual int32_t item16Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CB5C
    virtual int32_t item17Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CD5C
    virtual int32_t item1OrBit14Pressed(PlayerPart5FC* part) = 0;                                 // 0x0054CA0C
    virtual int32_t item2Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CD04
    virtual int32_t item3Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CE94
    virtual int32_t item4Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CA88
    virtual int32_t item5Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CF70
    virtual int32_t item6Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CB88
    virtual int32_t item7Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CC78
    virtual int32_t item8Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CD30
    virtual int32_t item9Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CC00
    virtual int32_t shieldPressed(PlayerPart5FC* part) = 0;                                       // 0x0054C9CC
    virtual int32_t slot1Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054D11C
    virtual int32_t slot2Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054D108
    virtual int32_t slotOrBit1Pressed(PlayerPart5FC* part) = 0;                                   // 0x0054C9F0
    virtual int32_t call54CCD0(PlayerPart5FC* part, int32_t bottle) = 0;                // 0x0054CCD0
    virtual uint32_t call54C998(PlayerPart5FC* part, uint32_t angle) = 0;              // 0x0054C998
    virtual uint32_t inputWord(void* input) = 0;   // the word at the +0x5FC part's +0x14 object's +0x00
    virtual PlayerItem* item(Player* player, int32_t number) = 0;                       // 0x001DDAF0
    // The checks of the Player's +0x5F8 for item N: ten functions with the same code (its +0x10, a float, at least 0.0).
    virtual int32_t item10Ready(void* m5F8) = 0;                                            // 0x0054632C
    virtual int32_t item11Ready(void* m5F8) = 0;                                            // 0x005463CC
    virtual int32_t item2Ready(void* m5F8) = 0;                                             // 0x005462AC
    virtual int32_t item3Ready(void* m5F8) = 0;                                             // 0x005463EC
    virtual int32_t item4Ready(void* m5F8) = 0;                                             // 0x0054630C
    virtual int32_t item5Ready(void* m5F8) = 0;                                             // 0x0054640C
    virtual int32_t item6Ready(void* m5F8) = 0;                                             // 0x005462CC
    virtual int32_t item7Ready(void* m5F8) = 0;                                             // 0x005463AC
    virtual int32_t item8Ready(void* m5F8) = 0;                                             // 0x0054634C
    virtual int32_t item9Ready(void* m5F8) = 0;                                             // 0x0054638C
    virtual int32_t call1DD3A0(Player* player) = 0;                                     // 0x001DD3A0
    virtual int32_t call52E2B8(Player* player) = 0;                                     // 0x0052E2B8
    virtual int32_t call537C14(Player* player, int32_t number) = 0;    // 0x00537C14 on the Player's +0x40C
    virtual int32_t call587F74(void* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x00587F74
    virtual void* object7142C8() = 0;                                                   // [0x007142C8]
    virtual void call519D38(void* object) = 0;                                          // 0x00519D38
    virtual void call4E9BEC(void* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x004E9BEC
    virtual void call2DF0B0(void* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x002DF0B0
    virtual void call4EB418(void* sound, int32_t zero, int32_t one) = 0;               // 0x004EB418
    virtual void call4EB5E8(void* sound) = 0;                                           // 0x004EB5E8
    virtual void call4A1B9C(uint32_t m344, const char* text) = 0;   // 0x004A1B9C (its first argument, on the stack)
    virtual void call14E500(void* m58, const sead::SafeString& name, int32_t zero) = 0;   // 0x0014E500
    virtual void call688F58(SoundArgs688F58* out, const sead::SafeString& name) = 0;    // 0x00688F58
    virtual void call4EBC10(void* sound, SoundArgs688F58* args) = 0;                    // 0x004EBC10
    virtual void call150A84(void* m58, SoundArgs688F58* args, int32_t zero) = 0;        // 0x00150A84
    virtual uint32_t call5466E8(StateAction* action, uint32_t* angle, uint32_t from) = 0;   // 0x005466E8
    virtual int32_t call53F5E0(StateMachine* machine) = 0;                              // 0x0053F5E0
    virtual int32_t call54000C(StateMachine* machine) = 0;                              // 0x0054000C
    virtual int32_t call53F958(StateMachine* machine) = 0;                              // 0x0053F958
    virtual void call2919DC(StateMachine* machine) = 0;                                 // 0x002919DC
    virtual uint32_t call588BE4(FoundActor* actor) = 0;                                 // 0x00588BE4
    virtual bool isActorType725B28(FoundActor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x00725B28
    virtual int32_t call2D55E8(StateAction* action) = 0;                                // 0x002D55E8
    virtual void call2D5AB0(StateAction* action) = 0;                                   // 0x002D5AB0
    virtual int32_t call2D5A38(StateAction* action) = 0;                                // 0x002D5A38
    virtual void call2D5350(StateAction* action, int32_t flag, int32_t seven, float speed) = 0;   // 0x002D5350
    virtual int32_t call1DCD60(Player* player, uint32_t* angle, float f) = 0;           // 0x001DCD60
    virtual void call1DC3C4(Player* player, const float* v, int32_t zero) = 0;          // 0x001DC3C4
    virtual float call53EE30(AnimChannel* channel) = 0;                                 // 0x0053EE30
    virtual void call28D7A4(AnimChannel* channel, float f) = 0;                         // 0x0028D7A4
    virtual float call2900EC(StateMachine* machine, int32_t flag) = 0;                  // 0x002900EC
    virtual Object70BB18* object70BB18() = 0;                                           // [0x0070BB18]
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
