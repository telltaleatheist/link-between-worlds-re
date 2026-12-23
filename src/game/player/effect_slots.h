// Link's effect slots (docs/link.md, "The effect slots"), decompiled by hand: the small objects the Player constructor
// (0x001DEA54) makes at +0x630 on, each holding a model instance (0x002C2D00; docs/bch.md, "A model's instances",
// named here an emitter set) that its update puts on one of Link's model joints. This file has the base class and
// all of them, +0x630 to +0x690.
//
// What the slots reach outside themselves (the effect manager, the model instances, Link's model and the model
// animations) is not ported yet: they reach it through EffectSlotHost, whose calls are the original's functions by
// address. The structures below hold only the fields the slots read or write, each with its offset in the original's
// object.
#ifndef ALBW_GAME_PLAYER_EFFECT_SLOTS_H
#define ALBW_GAME_PLAYER_EFFECT_SLOTS_H

#include <cstdint>

namespace albw {

template <class Owner>
class StateMgr;

struct SinCosTable;
struct ActorProfile;
namespace display {
class ModelInstance;
}

namespace player {

struct Mtx34 {
    float m[12];
};

// sead::SafeString as the slots build it on their stack (vtable 0x006F5988 and the text).
struct SafeName {
    const char* text;
};

// One emitter's data in the set's data (0x154 bytes each): a material state of the model instance (BchMaterialState).
struct EmitterData {
    uint16_t flags = 0;          // +0x00: bit 10 shows it (0x004D02E8); the slit image's step sets 0x6000 in the first's
    uint8_t m02[0x22] = {};
    uint32_t colors[2] = {};     // +0x24: colour words, alpha in the top byte (0x004CF5B0)
    uint8_t m2C[0xE4] = {};
    float m110 = 0.0f;           // +0x110: the slit image's step moves the first emitter's (0x002D4AA8)
    uint8_t m114[0x14] = {};
    float m128 = 0.0f;           // +0x128: the same, more slowly
    uint8_t m12C[0x28] = {};
};

// The data the set's +0x20 points at: the model instance's material states (8 bytes: the states and their count).
struct EmitterSetData {
    EmitterData* list = nullptr;   // +0x00
    int32_t emitters = 0;          // +0x04
};

// One emitter's entry in the set's resource (0x40 bytes each).
struct EmitterEntry {
    uint32_t flags = 0;                // +0x00: bit 4 set by the lamp's slot on its "Rot_jnt" emitter
    uint8_t rest[0x3C] = {};
};

// What the set's +0x24 points at.
struct EmitterSetRes {
    EmitterEntry* entries = nullptr;   // +0x0C: one per emitter
    Mtx34* matrices = nullptr;         // +0x14: one per emitter (0x30 bytes each)
};

// What the set's +0x50 points at: the lamp's slot hands its +0x08 to 0x00566750.
struct EmitterSetPart50 {
    void* m08 = nullptr;               // +0x08
};

struct EmitterCallback;

// nw::eft's EmitterSet, the fields the slots touch.
struct EmitterSet {
    EmitterSetData* data = nullptr;    // +0x20
    EmitterSetRes* res = nullptr;      // +0x24
    uint8_t alive = 0;                 // +0x30
    EmitterSetPart50* m50 = nullptr;   // +0x50
    uint32_t m74 = 0, m78 = 0, m7C = 0;   // +0x74, +0x78, +0x7C
    Mtx34 mtx{};                       // +0x80: where it is drawn
    uint32_t flags = 0;                // +0x164: bit 30 set when the matrix is given; bit 19 by two slots' creates
    EmitterCallback* callback = nullptr;   // +0x16C: the lamp's slot's emitter callback
};

// An effect resource as the slit image reads it through the table's +0x18.
struct EffectRes {
    uint32_t count = 0;            // +0xD4
    const uint32_t* list = nullptr;   // +0xDC
};
struct EffectResHandle {
    const EffectRes* res = nullptr;   // +0x00
};

// The effect manager's table of effect resources ([0x00711010]+0x10): one word per effect, at its offset.
struct EffectTable {
    const EffectResHandle* m18;   // +0x18: the slit image's (a pointer, where the others are words)
    uint32_t m1C, m20, m24, m28, m2C, m30, m34, m38, m3C, m40, m44, m48, m4C, m50, m54, m58, m5C, m60, m64, m68, m6C,
        m70, m74, m78, m7C, m80, m84, m88, m8C;
    uint32_t m408, m424, m428;   // +0x408, +0x424, +0x428
};

// What 0x002C2C9C fills on the caller's stack (0x40 bytes) and 0x002C2D00 makes a model instance from
// (ModelInstanceArg in src/game/graphics/model_instance.h): the fields the slots set between the two.
struct EffectCreateArg {
    const char* m04 = nullptr;   // +0x04: a SafeString's text (its vtable at +0x00)
    const char* m0C = nullptr;   // +0x0C: the same (+0x08)
    const void* m10 = nullptr;   // +0x10: the effect, where the create info is filled by its maker
    uint32_t m14 = 0;            // +0x14
    uint32_t m18 = 0;            // +0x18: bit 0 set by every slot
    uint8_t m1C = 0;             // +0x1C: set to 1 by every slot
    uint8_t m1D = 0;             // +0x1D
    uint32_t m20 = 0, m24 = 0, m28 = 0, m2C = 0, m30 = 0, m34 = 0;   // +0x20 to +0x34
    uint8_t m38 = 0;             // +0x38
    uint8_t m39 = 0;             // +0x39
};

// A model animation object (0xA8 bytes, made by 0x0016A2FC): the frames the boomerang's slot resets.
struct AnimFrame {
    float m08, m0C, m10;         // +0x08, +0x0C, +0x10
    float m14;                   // +0x14
    uint32_t m18;                // +0x18
    uint8_t m25, m26;            // +0x25, +0x26
};
struct ModelAnim {
    int32_t frames = 0;          // +0x0C
    AnimFrame* frame = nullptr;  // +0x14 (0x28 bytes each)
};

// The animation rate object 0x002C11E8 makes on the caller's stack (the slit image fills one itself): the lamp's slot
// clears its +0x54.
struct AnimRate {
    uint32_t m00 = 0, m04 = 0;   // +0x00, +0x04
    uint32_t* m08 = nullptr;     // +0x08: the slit image's points at +0x0C
    uint32_t m0C = 0;            // +0x0C
    float m10 = 0, m14 = 0, m18 = 0, m1C = 0;   // +0x10 to +0x1C
    uint32_t m20 = 0;            // +0x20
    uint32_t m54 = 0;            // +0x54
    uint8_t m58 = 0;             // +0x58
};

class StateMachine;
class PlayerPart5F8;
class PlayerPart5FC;
class HitReceiver;
struct Player5F4;
// The Player's +0x618: kind 14's stairs raise its +0x30 to 1 each frame.
struct Player618 {
    uint32_t m30 = 0;   // +0x30
};
class SlitImage;
struct FoundActor;

// What 0x002C1658 answers for the Player's +0x604's +0x28's +0x08: entries of three points (0x24 bytes each).
struct PointTriples {
    int32_t count = 0;              // +0x00
    float (*list)[9] = nullptr;     // +0x08
};
// The Player's +0x604's +0x28's +0x08: the fissure's crossing gives its +0x1F0 a matrix.
struct Player604Part28Part8 {
    float m1F0[12] = {};            // +0x1F0
};
// The Player's +0x604's +0x28.
struct Player604Part28 {
    Player604Part28Part8* m8 = nullptr;   // +0x08
};

// One of the two animation channels of the Player's +0x600 object (at its +0x3C and +0x5C): the state machine's
// change of state starts Link's animations on them (0x0028D580). Their first word is the state machine.
struct AnimChannel {
    StateMachine* owner = nullptr;   // +0x00
    int16_t m14 = 0;                 // +0x14 (the +0x3C channel's is the object's +0x50; kind 0's Wait reads it)
    uint16_t m16 = 0;                // +0x16: the animation playing (the +0x3C channel's is the object's +0x52)
};

// A model of Link's (the Player's +0x600). The slots only hand it to the host; the state machine reads its channels.
struct Model {
    const display::ModelInstance* instance = nullptr;   // +0x10
    AnimChannel m3C;   // +0x3C
    AnimChannel m5C;   // +0x5C
    uint32_t centerJoint = 0;   // +0x80: "center" among the model's joints
    uint32_t headJoint = 0;     // +0x88: "head_jnt"
    uint8_t mC8 = 0;   // +0xC8: kind 0 sets it when a landing finds the ground gone
    float mFC = 0;     // +0xFC: the state machine sets it to 1.0 with each hit it turns into a damage state
};

// The Player's object at +0x604, the fields Link's state machine reads.
struct Player604 {
    Player604Part28* m28 = nullptr;   // +0x28: kind 14's destructor hands it to 0x002D3110
    float m54 = 0.0f;          // +0x54: half of how far in front of a painting what can hit it stands (HitReceiver::step)
    uint8_t m166 = 0;          // +0x166: kind 14 clears it each frame and sets it when it ends
    uint8_t m52A = 0;          // +0x52A: the fissure's crossing sets it
    uint8_t m52C = 0;          // +0x52C: ZeldaScroll sets it each frame
    uint8_t m16B = 0;          // +0x16B: nonzero, Link stands where he burns (0x0028FA44)
    uint8_t m168 = 0;          // +0x168: with +0x324's bits 1 and 8 clear and this 0, BoomerangWait ends
    float m170[3] = {};        // +0x170: a vector, compared with the way Link faces
    uint8_t m324 = 0;          // +0x324: flags (bits 1 and 8: BoomerangWait goes on)
    uint32_t m328 = 0;         // +0x328: flags (0x80: with +0x33C, Link is in deep water)
    uint8_t m33C = 0;          // +0x33C
    uint8_t m4B8 = 0;          // +0x4B8: nonzero, Link falls (state 0x11)
    float m4F4 = 0;            // +0x4F4: with +0x4F8, set by 0x003408A4 at the end of kind 0's frame
    uint32_t m4F8 = 0;         // +0x4F8
    float m510[3] = {};        // +0x510: a push kind 0's KokkoJump sets
    uint8_t m528 = 0;          // +0x528
    uint8_t m52B = 0;          // +0x52B: kind 0 sets it when Link jumps (0x00347FE8) and clears it when he leaves
};

// The Player's object at +0x40C, every slot's owner (its +0x08).
struct PlayerState {
    int32_t m28 = 0;   // +0x28 (Player +0x434)
    int32_t m2C = 0;   // +0x2C (Player +0x438)
};

// What the machine's +0x48 points to: the action that runs his state, as DashBreak's is read (0x0054012C).
struct Player614Action {
    const float* position = nullptr;   // +0x30: the Player's +0x3D0
    float m78 = 0.0f;                  // +0x78: how high he stood when he ran into what threw him back
    float m80 = 0.0f;                  // +0x80: how high he is in the hop back
};
// The Player's object at +0x614.
struct Player614 {
    uint16_t m42 = 0;   // +0x42: his state's number (player_states.h)
    uint32_t m44 = 0;   // +0x44: how many frames it has run
    const Player614Action* m48 = nullptr;   // +0x48
    uint32_t m9C = 0;   // +0x9C
};

// An actor profile as 0x0019B04C answers it: the bottle's slot reads its +0x1EC.
struct ActorProfile {
    uint32_t m1EC = 0;   // +0x1EC
};

// The Player's +0x610: what Link looks at (kind 21's 0x002DD8F8).
struct Player610 {
    uint8_t m10 = 0;               // +0x10: nonzero, Link's way turns to face it
    FoundActor* m18 = nullptr;     // +0x18: the actor looked at; none when null or this object itself
};

// A point of a rail (kind 21's 0x001E6720 reads its place).
struct RailPoint {
    float m18[3] = {};             // +0x18
};
// A rail: its points and their count.
struct Rail {
    uint32_t m20 = 0;              // +0x20: how many points (none: 0)
    RailPoint** m28 = nullptr;     // +0x28: the points
};
// The Player's +0x6E4: the rail Link follows (kind 21's FlowRailMove).
struct PlayerRail {
    Rail* m00 = nullptr;           // +0x00
    int8_t m20 = 0;                // +0x20: negative, no point
};

// One of the Player's three item buttons (12 bytes).
struct ButtonSlot {
    int8_t m05 = -1;   // +0x05: the item's number
};

// The Player (0x728 bytes, made by 0x0060456C), the fields the slots read.
struct Player {
    uint32_t m2CC = 0;            // +0x2CC: his number among the actors
    const albw::ActorProfile* profile = nullptr;   // +0x2D0
    uint8_t m324[0x20] = {};      // +0x324: what 0x0010DBBC is given with a state's name
    uint32_t m344 = 0;            // +0x344: nonzero, each change of state hands its name to 0x0010DBBC
    float m3D0[3] = {};           // +0x3D0: Link's position (each state action keeps a pointer to it)
    float m3DC[3] = {};           // +0x3DC: a vector (the lamp's slot compares its length with the last frame's)
    uint32_t m3E8 = 0;            // +0x3E8: an angle
    uint8_t m40C[4] = {};         // +0x40C: what 0x00537C14 is given for a bottle's contents
    uint32_t m434 = 0;            // +0x434
    uint32_t m438 = 0;            // +0x438
    uint32_t m440 = 0;            // +0x440: the boomerang's actor kind (1: 0x36, 3: 0x37, else 0x35)
    uint32_t m444 = 0;            // +0x444: 3, the bow shoots three arrows
    uint32_t m450 = 0;            // +0x450: 3 and up, 0x00148724's last argument is 1
    uint32_t m454 = 0;            // +0x454: 3 and up, 0x0018B874's fourth argument is 1
    uint32_t m458 = 0;            // +0x458: 3 and up, the Ice Rod's shot's +0x44 is 1.0
    uint32_t m4B4 = 0;            // +0x4B4
    uint32_t m4C4 = 0;            // +0x4C4: item 0x24's number
    uint8_t m598 = 0;             // +0x598: zero, a hit is not taken
    uint8_t m599 = 0;             // +0x599: how many quarters of a heart he can have
    float m59C[4] = {};           // +0x59C: a speed (each state action keeps a pointer to it)
    uint8_t m5AC[4] = {};         // +0x5AC: each state action keeps a pointer to it
    uint32_t m5B0 = 0;            // +0x5B0: a float, compared with 1.0 as a word
    float m5B4[3] = {};           // +0x5B4: UraOmoteIn sets it to (-1, 0, 0) at its frame 0x5F
    uint32_t m5C0 = 0;            // +0x5C0: UraOmoteOut keeps it at its +0x94
    Player5F4* m5F4 = nullptr;    // +0x5F4
    PlayerPart5F8* m5F8 = nullptr;   // +0x5F8: what kind 0's item checks are given (its +0x10)
    PlayerPart5FC* m5FC = nullptr;   // +0x5FC
    Model* model = nullptr;       // +0x600
    Player604* m604 = nullptr;    // +0x604
    HitReceiver* m608 = nullptr;  // +0x608
    Player610* m610 = nullptr;    // +0x610
    Player614* m614 = nullptr;    // +0x614
    Player618* m618 = nullptr;    // +0x618: kind 14's stairs keep its +0x30 at least 1
    SlitImage* m61C = nullptr;    // +0x61C: the slit image (player_parts.h)
    uint32_t m620 = 0;            // +0x620: an actor's number
    uint32_t m624 = 0;            // +0x624: another actor's number (the Sand Rod's sand)
    uint32_t m628 = 0;            // +0x628: the Ice Rod's shot's number
    uint32_t m62C = 0;            // +0x62C: the boomerang's number
    FoundActor* m644 = nullptr;   // +0x644: the bow (an actor)
    uint32_t m654 = 0;            // +0x654
    ButtonSlot m694[3];           // +0x694
    uint8_t m69B = 0;             // +0x69B
    int8_t m6A5 = 0;              // +0x6A5
    uint8_t m6A7 = 0;             // +0x6A7
    int8_t m6B1 = 0;              // +0x6B1
    uint8_t m6B3 = 0;             // +0x6B3
    uint8_t m6BD = 0;             // +0x6BD
    uint8_t m6BF = 0;             // +0x6BF: set, kind 21 leaves Link's look as it is when he has nothing to look at
    uint8_t m6C1 = 0;             // +0x6C1
    uint8_t m6C6 = 0;             // +0x6C6
    PlayerRail m6E4;              // +0x6E4
};

// The calls out of the slots, each the original's function at its address.
class EffectSlotHost {
public:
    virtual ~EffectSlotHost() = default;
    virtual const EffectTable* effectTable() = 0;                                        // [0x00711010]+0x10
    virtual void initCreateArg(EffectCreateArg* arg, uint32_t effect) = 0;              // 0x002C2C9C
    virtual EmitterSet* createEmitterSet(EffectCreateArg* arg) = 0;                     // 0x002C2D00: a model instance
    virtual const uint32_t* emitterWord(EmitterSet* set, int32_t emitter, int32_t word) = 0;   // 0x00584CA8
    virtual void setEmitterValue(EmitterSet* set, int32_t emitter, int32_t a, const void* b) = 0;   // 0x004CF5DC
    virtual void fadeEmitterSet(EmitterSet* set, int32_t a, int32_t b) = 0;             // 0x004CF478 (shown: a)
    virtual void updateEmitterSet(EmitterSet* set) = 0;                                 // 0x004CEAF0
    virtual int32_t emitterIndex(EmitterSet* set, const SafeName& name) = 0;            // 0x00564A78
    virtual void* emitterByName(EmitterSet* set, const SafeName& name) = 0;             // 0x00584C14
    // A joint's matrix in the model: each getter reads the joint's index at its offset in the model.
    virtual const Mtx34* jointMatrix80(Model* model) = 0;                               // 0x0053ECF8
    virtual const Mtx34* jointMatrix88(Model* model) = 0;                               // 0x0053ECB4
    virtual const Mtx34* jointMatrix90(Model* model) = 0;                               // 0x0053ED3C
    virtual const Mtx34* jointMatrix94(Model* model) = 0;                               // 0x0053ED74
    virtual const Mtx34* jointMatrix9C(Model* model) = 0;                               // 0x0053ED14
    virtual const Mtx34* jointMatrixA0(Model* model) = 0;                               // 0x0053ED58
    virtual int32_t stateLevel(PlayerState* state) = 0;                                 // 0x00537B48
    virtual void* actorProfile(uint32_t id) = 0;                                        // 0x0019B04C
    virtual uint32_t playerProfileId() = 0;                                             // [0x006930E0]
    virtual void* allocate(uint32_t size) = 0;                                          // 0x0010BAB4
    // 0x0016A2FC; the slots give sead's empty string (0x00725974), the slit image its name.
    virtual ModelAnim* makeModelAnim(void* memory, int32_t a, const SafeName& name, int32_t b) = 0;
    virtual void bindAnimRes(ModelAnim* anim, int32_t a, uint32_t res) = 0;              // 0x0016A2A4
    virtual void bindAnim(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) = 0;   // 0x00169688
    virtual void bindAnim2(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) = 0;  // 0x00169608
    virtual void setAnimRange(ModelAnim* anim, int32_t a, int32_t b, const void* c) = 0;   // 0x0016A02C
    virtual AnimRate* makeAnimRate(int32_t a, int32_t b, int32_t c) = 0;                // 0x002C11E8 on a stack object
    virtual void setAnimRate(ModelAnim* anim, AnimRate* rate) = 0;                      // 0x0016898C
    virtual void setAnimRate2(ModelAnim* anim, AnimRate* rate) = 0;                     // 0x001692F8
    virtual void setSetFlags(EmitterSet* set, int32_t a, int32_t b) = 0;                // 0x004CEA18
    virtual void call566750(void* a, EmitterSetRes* res) = 0;                           // 0x00566750
    virtual void call4CF864(EmitterSet* set, int32_t a, int32_t b) = 0;                 // 0x004CF864
    // The game's input singleton ([0x007124F0]): the next number of its generator (+0x660, 0x00111A64) and its +0x340.
    virtual uint32_t inputRandomU32() = 0;
    virtual void* inputPart340() = 0;
    virtual void stepAnim(ModelAnim* anim) = 0;                                         // 0x00169A80
    virtual void applyAnim(ModelAnim* anim, EmitterSet* set, int32_t a) = 0;            // 0x00168E9C
    virtual const SinCosTable& sinCos() = 0;                                            // 0x006C3AB8
};

// 0x002D43C8 (vtable 0x006DD698): a slot of `owner`, holding no set, its three emitter words -1 (0x003E6760 each).
class EffectSlot {
public:
    EffectSlot(PlayerState* owner);
    virtual ~EffectSlot() = default;
    // Slot 0 (0x0054642C here): whether `type` is the slot's runtime type or one it derives from.
    virtual bool isType(const void* type) const;
    virtual void create(EffectSlotHost& host);                    // slot 2, 0x002D4388: nothing
    virtual void clear();                                         // slot 3, 0x002D4390: the set let go
    virtual void update(EffectSlotHost& host, Player& player);    // slot 4, 0x002D438C: nothing
    // Slot 5, 0x002D429C: `a` and `b` given to every emitter of the set (0x004CF5DC).
    virtual void setValue(EffectSlotHost& host, int32_t a, const void* b);
    // Slot 7, 0x002D433C: emitter word `k` given back to every emitter as it was read at the create.
    virtual void restoreWord(EffectSlotHost& host, int32_t k);

    // 0x002D42E8: emitter 0's words 0, 1 and 2 (0x00584CA8) kept.
    void keepWords(EffectSlotHost& host);

    // The type objects (0x0072680C: sead's root; each class's own below).
    static const void* rootType();

    EmitterSet* set = nullptr;    // +0x04
    PlayerState* owner;           // +0x08
    uint32_t words[3];            // +0x0C
    uint8_t m18 = 0;              // +0x18
};

// The slots, by their vtables. Each one's create (slot 2) and update (slot 4) are its own; the rest is the base's.
// isType (slot 0) checks the class's own type object, then the root's; each class's address is listed with it.

// +0x630 (0x006E6CF0; 0x0055B6B4, 0x0038B298, 0x0038B384): four sets, one for each of the owner's levels.
class EffectSlot6E6CF0 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    EmitterSet* sets[4] = {};   // +0x1C
};

// The slots with one set on a joint, each with its effect's offset in the table, its joint getter, and for some a name
// (+0x0C of the create info) or flags given at the create. Each one's type check, create and update:
//   +0x634 0x0055E378, 0x003A5990, 0x003A59E8     +0x638 0x0055E4E0, 0x003A5AB8, 0x003A5B10
//   +0x63C 0x0055D3B0, 0x0039FA78, 0x0039FAD0     +0x640 0x00556ED8, 0x00363978, 0x003639D0
//   +0x648 0x0055D2FC, 0x0039F9D4, 0x0039FA3C     +0x660 0x0055F78C, 0x003B56FC, 0x003B5754
//   +0x668 0x005591B4, 0x00377364, 0x003773BC     +0x66C 0x005602DC, 0x003C0128, 0x003C0180
//   +0x670 0x0055FEB0, 0x003BB6CC, 0x003BB730     +0x674 0x005606A8, 0x003C1EEC, 0x003C1F50
//   +0x680 0x0055E42C, 0x003A5A24, 0x003A5A7C     +0x68C 0x0055B600, 0x0038B204, 0x0038B25C
//   +0x690 0x0055D248, 0x0039F940, 0x0039F998
class EffectSlotJoint : public EffectSlot {
public:
    // The five, by where the Player keeps them (each one's vtable in the original beside it).
    enum class Kind : uint8_t {
        Slot634,   // vtable 0x006E88C4
        Slot638,   // vtable 0x006E8914
        Slot63C,   // vtable 0x006E7FC0
        Bow,       // +0x640, vtable 0x006E495C: the bow the arrow slot (+0x644) takes its emitter from
        Hammer,    // +0x648, vtable 0x006E7F98: its effect is named "HammerA"
        Slot660,   // vtable 0x006E992C
        Slot668,   // vtable 0x006E58B8
        Slot66C,   // vtable 0x006EA6D8
        Slot670,   // vtable 0x006E9DD4
        Slot674,   // vtable 0x006EAA68
        Slot680,   // vtable 0x006E88EC: made twice by the Player constructor, both stored here (docs/link.md)
        Slot68C,   // vtable 0x006E6CC8
        Slot690,   // vtable 0x006E7F70
    };
    EffectSlotJoint(PlayerState* owner, Kind kind);
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type(Kind kind);
    Kind kind;
};

// +0x644 (0x006E6CA0; 0x0055B54C, 0x0038B0D0, 0x0038B15C): the arrow's effect, on the bow's "Arrow_pos" emitter.
class EffectSlot6E6CA0 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    EffectSlot* bow = nullptr;   // +0x1C: the slot at +0x640 when it is 0x006E495C's (the Player constructor's check)
    int32_t emitter = -1;        // +0x20: -1 from the Player constructor
    float where[3] = {};         // +0x24
};

// +0x64C (0x006E893C; 0x0055E594, 0x003A5B4C, 0x003A5C50): the tornado rod's, with a model animation.
class EffectSlot6E893C : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    ModelAnim* anim = nullptr;   // +0x1C
};

// +0x650 (0x006E8F7C; 0x0055F040, 0x003AE590, 0x003AE634): the hookshot's, with its "hook" emitter.
class EffectSlot6E8F7C : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    void* hook = reinterpret_cast<void*>(UINTPTR_MAX);   // +0x1C: -1 from the Player constructor
};

// +0x654 (0x006E9904; 0x0055F6D8, 0x003B54E0, 0x003B5688): the boomerang's, with a model animation.
class EffectSlot6E9904 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    ModelAnim* anim = nullptr;   // +0x1C
};

// +0x658 (0x006E7FE8; 0x0055D464, 0x0039FB0C, 0x0039FB94): two sets, picked by the owner's +0x2C.
class EffectSlot6E7FE8 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    EmitterSet* sets[4] = {};    // +0x1C: two made; +0x24 and +0x28 read as sets 2 and 3
};

// +0x65C (0x006E9954; 0x0055F840, 0x003B5840, 0x003B5A18): the lamp's ("Kandelaar_Attack"). Its "Rot_jnt" emitter is
// turned by an angle that chases the way the lamp swings, through an emitter callback (0x003B5790) the set calls.
class EffectSlotLamp;
struct EmitterCallback {
    // vtable 0x006EF844 at +0x00
    EffectSlotLamp* owner;    // +0x04
    int32_t emitter = -1;     // +0x08
    // 0x003B5790: for the slot's emitter, its matrix turned by the slot's angle round y, and where it lands kept.
    int32_t call(EffectSlotHost& host, int32_t emitter);
};
class EffectSlotLamp : public EffectSlot {
public:
    explicit EffectSlotLamp(PlayerState* owner) : EffectSlot(owner), callback{this} {}
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    EmitterCallback callback;         // +0x1C
    ModelAnim* anim = nullptr;        // +0x28
    uint8_t joint94 = 0;              // +0x2C: the joint, 0x0053ED74's when set, else 0x0053ECF8's
    int32_t emitter = -1;             // +0x30: "Rot_jnt"
    int32_t angle[2] = {};            // +0x34: the angle and its speed (0x00324610)
    float pos[3] = {};                // +0x3C: where the emitter is, from the callback
    float last[3] = {};               // +0x48: pos before this frame's set update
    float prev[3] = {};               // +0x54: the Player's +0x3DC last frame
};

// +0x664 (0x006E7F48; 0x0055D194, 0x0039F260, 0x0039F548): the bottle's ("Bottle"), with a model animation.
class EffectSlotBottle : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    ModelAnim* anim = nullptr;   // +0x1C
};

// +0x67C and +0x678 (0x006EA700; 0x00560390, 0x003C01BC, 0x003C0228): one of a pair, told apart by +0x1C (0 at +0x67C,
// 1 at +0x678), each with its own effect and joint.
class EffectSlotPair : public EffectSlot {
public:
    EffectSlotPair(PlayerState* owner, uint8_t side) : EffectSlot(owner), side(side) {}
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    uint8_t side;                // +0x1C
};

// +0x684 and +0x688 (0x006E6C78; 0x0055B498, 0x0038AF80, 0x0038AFEC): a pair told apart by +0x1C (1 at +0x684, 0 at
// +0x688), whose effect's size fades from 0.8 while the set is alive.
class EffectSlotFade : public EffectSlot {
public:
    EffectSlotFade(PlayerState* owner, uint8_t side) : EffectSlot(owner), side(side) {}
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    uint8_t side;                    // +0x1C
    float spring[2] = {1.0f, 0.0f};  // +0x20: the size and its speed (0x0014D9B4 in the Player constructor)
    int32_t frames = 0;              // +0x28: frames alive
};

// 0x004D7F70: `v` turned round y by `angle` (x and z).
void vec3_rotate_y(const SinCosTable& table, float v[3], uint32_t angle);
// 0x00324610: an angle and its speed chasing `target`: the speed takes `rate` of the distance, the angle moves by the
// speed, then the speed is kept at `drag` of itself.
void angle_chase(int32_t s[2], const int32_t* target, float rate, float drag);

// 0x004D8AEC: a matrix turning `angle` round y, placed at `at`.
void mtx34_rotate_y_at(const SinCosTable& table, Mtx34* out, uint32_t angle, const float at[3]);

}  // namespace player
}  // namespace albw

#endif
