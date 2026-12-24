// Link's effect slots (docs/link.md, "The effect slots"), decompiled by hand: the small objects the Player constructor
// (0x001DEA54) makes at +0x630 on, each holding a model instance (0x002C2D00; docs/bch.md, "A model's instances") that its
// update puts on one of Link's model joints. This file has the base class and all of them, +0x630 to +0x690.
//
// What the slots reach outside themselves (Link's models, the model instances and their animations) they reach through
// EffectSlotHost, whose calls are the original's functions by address.
#ifndef ALBW_GAME_PLAYER_EFFECT_SLOTS_H
#define ALBW_GAME_PLAYER_EFFECT_SLOTS_H

#include <cstdint>

#include "game/sdk/h3d_pose.h"

namespace albw {

template <class Owner>
class StateMgr;

struct SinCosTable;
class LinkModel;
class LinkModels;
struct ActorProfile;
namespace display {
class BchAnimation;
class BchModel;
class BchResource;
class ModelAnimator;
class ModelInstance;
struct AnimatorRequest;
struct BchSkeleton;
struct ModelInstanceArg;
}  // namespace display

namespace player {

// A 3x4 matrix.
struct Mtx34 {
    float m[12];
};

// sead::SafeString as the slots build it on their stack (vtable 0x006F5988 and the text).
struct SafeName {
    const char* text;
};

class StateMachine;
class Player;
struct PlayerItems;
class SlitImage;

// What 0x002C1658 answers for the model at the Player's +0x604's +0x28's +0x08: entries of three points (0x24 bytes each).
struct PointTriples {
    int32_t count = 0;              // +0x00
    float (*list)[9] = nullptr;     // +0x08
};

// The calls out of the slots, each the original's function at its address.
class EffectSlotHost {
public:
    virtual ~EffectSlotHost() = default;
    virtual const LinkModels* linkModels() = 0;                                          // [0x00711010]+0x10
    virtual void initCreateArg(display::ModelInstanceArg* arg, display::BchModel* model) = 0;   // 0x002C2C9C
    virtual display::ModelInstance* createInstance(display::ModelInstanceArg* arg) = 0;  // 0x002C2D00
    virtual const uint32_t* stateWord(display::ModelInstance* set, int32_t material, int32_t word) = 0;   // 0x00584CA8
    virtual void setStateWord(display::ModelInstance* set, int32_t material, int32_t a, const void* b) = 0;   // 0x004CF5DC
    virtual void setShown(display::ModelInstance* set, int32_t shown, int32_t b) = 0;    // 0x004CF478 (`b` is not read)
    virtual void placeJoints(display::ModelInstance* set) = 0;                           // 0x004CEAF0
    virtual int32_t joint(display::ModelInstance* set, const SafeName& name) = 0;        // 0x00564A78
    virtual int32_t meshNamed(display::ModelInstance* set, const SafeName& name) = 0;    // 0x00584C14
    // A joint's matrix in Link's model: each getter reads the joint's number at its offset in the model.
    virtual const Mtx34* jointMatrix80(LinkModel* model) = 0;                            // 0x0053ECF8
    virtual const Mtx34* jointMatrix88(LinkModel* model) = 0;                            // 0x0053ECB4
    virtual const Mtx34* jointMatrix90(LinkModel* model) = 0;                            // 0x0053ED3C
    virtual const Mtx34* jointMatrix94(LinkModel* model) = 0;                            // 0x0053ED74
    virtual const Mtx34* jointMatrix9C(LinkModel* model) = 0;                            // 0x0053ED14
    virtual const Mtx34* jointMatrixA0(LinkModel* model) = 0;                            // 0x0053ED58
    virtual int32_t stateLevel(PlayerItems* items) = 0;                                  // 0x00537B48
    virtual const ActorProfile* actorProfile(uint32_t id) = 0;                           // 0x0019B04C
    virtual uint32_t playerProfileId() = 0;                                              // [0x006930E0]
    virtual void* allocate(uint32_t size) = 0;                                           // 0x0010BAB4, for an animator
    // 0x0016A2FC; the slots give sead's empty string (0x00725974), the slit image its name.
    virtual display::ModelAnimator* makeAnimator(void* memory, int32_t count, const SafeName& name, int32_t plays) = 0;
    virtual void setAnimation(display::ModelAnimator* anim, int32_t i, display::BchAnimation* animation) = 0;   // 0x0016A2A4
    virtual void setJoints(display::ModelAnimator* anim, int32_t i, const SafeName& name,
                           const display::BchResource* file) = 0;                        // 0x00169688
    virtual void setMaterials(display::ModelAnimator* anim, int32_t i, const SafeName& name,
                              const display::BchResource* file) = 0;                     // 0x00169608
    virtual void setUpAnimator(display::ModelAnimator* anim, int32_t tracks, int32_t frames, display::ModelInstance* set) = 0;   // 0x0016A02C
    virtual display::AnimatorRequest makeRequest(int32_t number, int32_t frames, uint8_t keep) = 0;   // 0x002C11E8
    virtual void playAgain(display::ModelAnimator* anim, const display::AnimatorRequest& request) = 0;   // 0x0016898C
    virtual void ask(display::ModelAnimator* anim, const display::AnimatorRequest& request) = 0;   // 0x001692F8
    virtual void call4CEA18(display::ModelInstance* set, int32_t a, int32_t b) = 0;      // 0x004CEA18
    virtual void restJoints(display::BchModel* model, display::BchSkeleton* skeleton) = 0;   // 0x00566750
    virtual void drawList2(display::ModelInstance* set, int32_t on, int32_t index) = 0;  // 0x004CF864
    // The game's input singleton ([0x007124F0]): the next number of its generator (+0x660, 0x00111A64) and its +0x340.
    virtual uint32_t inputRandomU32() = 0;
    virtual void* inputPart340() = 0;
    virtual void stepAnimator(display::ModelAnimator* anim) = 0;                         // 0x00169A80
    virtual void applyAnimator(display::ModelAnimator* anim, display::ModelInstance* set, int32_t always) = 0;   // 0x00168E9C
    virtual const SinCosTable& sinCos() = 0;                                             // 0x006C3AB8
};

// 0x002D43C8 (vtable 0x006DD698): a slot of `owner`, holding no set, its three state words -1 (0x003E6760 each).
class EffectSlot {
public:
    EffectSlot(PlayerItems* owner);
    virtual ~EffectSlot() = default;
    // Slot 0 (0x0054642C here): whether `type` is the slot's runtime type or one it derives from.
    virtual bool isType(const void* type) const;
    virtual void create(EffectSlotHost& host);                    // slot 2, 0x002D4388: nothing
    virtual void clear();                                         // slot 3, 0x002D4390: the set let go
    virtual void update(EffectSlotHost& host, Player& player);    // slot 4, 0x002D438C: nothing
    // Slot 5, 0x002D429C: `a` and `b` given to every material of the set (0x004CF5DC).
    virtual void setValue(EffectSlotHost& host, int32_t a, const void* b);
    // Slot 7, 0x002D433C: state word `k` given back to every material as it was read at the create.
    virtual void restoreWord(EffectSlotHost& host, int32_t k);

    void show(EffectSlotHost& host, int32_t shown);   // 0x002D4188: its set shown or not
    void lightBy(int32_t kind, int32_t light);        // 0x002D41B0: what Link stands on: its set's colors
    void setLit(bool on);                             // 0x002D4210: its set's materials drawn with a color laid over them

    // 0x002D42E8: the first material's state's words 0, 1 and 2 (0x00584CA8) kept.
    void keepWords(EffectSlotHost& host);

    // The type objects (0x0072680C: sead's root; each class's own below).
    static const void* rootType();

    display::ModelInstance* set = nullptr;    // +0x04
    PlayerItems* owner;           // +0x08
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
    display::ModelInstance* sets[4] = {};   // +0x1C
};

// The slots with one set on a joint, each with its model's number among Link's, its joint getter, and for some a name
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
        Bow,       // +0x640, vtable 0x006E495C: the bow the arrow slot (+0x644) takes its joint from
        Hammer,    // +0x648, vtable 0x006E7F98: its model is named "HammerA"
        Slot660,   // vtable 0x006E992C
        Slot668,   // vtable 0x006E58B8
        Slot66C,   // vtable 0x006EA6D8
        Slot670,   // vtable 0x006E9DD4
        Slot674,   // vtable 0x006EAA68
        Slot680,   // vtable 0x006E88EC: made twice by the Player constructor, both stored here (docs/link.md)
        Slot68C,   // vtable 0x006E6CC8
        Slot690,   // vtable 0x006E7F70
    };
    EffectSlotJoint(PlayerItems* owner, Kind kind);
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type(Kind kind);
    Kind kind;
    uint8_t eaten = 0;   // +0x1C, of +0x670 and +0x674 alone, the fruits: he has eaten it, and it is not shown
};

// +0x644 (0x006E6CA0; 0x0055B54C, 0x0038B0D0, 0x0038B15C): the arrow, on the bow's "Arrow_pos" joint.
class EffectSlot6E6CA0 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    EffectSlot* bow = nullptr;   // +0x1C: the slot at +0x640 when it is 0x006E495C's (the Player constructor's check)
    int32_t joint = -1;          // +0x20: -1 from the Player constructor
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
    display::ModelAnimator* anim = nullptr;   // +0x1C
};

// +0x650 (0x006E8F7C; 0x0055F040, 0x003AE590, 0x003AE634): the hookshot's, with its "hook" mesh.
class EffectSlot6E8F7C : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    int32_t hook = -1;   // +0x1C: a mesh's place; -1 from the Player constructor
};

// +0x654 (0x006E9904; 0x0055F6D8, 0x003B54E0, 0x003B5688): the boomerang's, with a model animation.
class EffectSlot6E9904 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    display::ModelAnimator* anim = nullptr;   // +0x1C
};

// +0x658 (0x006E7FE8; 0x0055D464, 0x0039FB0C, 0x0039FB94): two sets, picked by the owner's +0x2C.
class EffectSlot6E7FE8 : public EffectSlot {
public:
    using EffectSlot::EffectSlot;
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    display::ModelInstance* sets[4] = {};    // +0x1C: two made; +0x24 and +0x28 read as sets 2 and 3
};

// +0x65C (0x006E9954; 0x0055F840, 0x003B5840, 0x003B5A18): the lamp's ("Kandelaar_Attack"). Its "Rot_jnt" joint is
// turned by an angle that chases the way the lamp swings, by what the set asks as its joints are placed (0x003B5790).
class EffectSlotLamp;
struct LampJointCall final : display::H3dJointCall {   // vtable 0x006EF844
    explicit LampJointCall(EffectSlotLamp* of) : owner(of) {}
    // 0x003B5790: for the slot's joint, its matrix turned by the slot's angle round y, and where it lands kept.
    int32_t placed(display::BchSkeleton& skeleton, int32_t joint) override;
    EffectSlotLamp* owner;            // +0x04
    int32_t joint = -1;               // +0x08
    EffectSlotHost* host = nullptr;   // ours: who makes the sine table's calls, from the slot's create
};
class EffectSlotLamp : public EffectSlot {
public:
    explicit EffectSlotLamp(PlayerItems* owner) : EffectSlot(owner), callback{this} {}
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    LampJointCall callback;          // +0x1C
    display::ModelAnimator* anim = nullptr;        // +0x28
    uint8_t joint94 = 0;              // +0x2C: the joint, 0x0053ED74's when set, else 0x0053ECF8's
    int32_t joint = -1;               // +0x30: "Rot_jnt"
    int32_t angle[2] = {};            // +0x34: the angle and its speed (0x00324610)
    float pos[3] = {};                // +0x3C: where the joint is, from the callback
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
    display::ModelAnimator* anim = nullptr;   // +0x1C
};

// +0x67C and +0x678 (0x006EA700; 0x00560390, 0x003C01BC, 0x003C0228): one of a pair, told apart by +0x1C (0 at +0x67C,
// 1 at +0x678), each with its own model and joint.
class EffectSlotPair : public EffectSlot {
public:
    EffectSlotPair(PlayerItems* owner, uint8_t side) : EffectSlot(owner), side(side) {}
    bool isType(const void* type) const override;
    void create(EffectSlotHost& host) override;
    void update(EffectSlotHost& host, Player& player) override;
    static const void* type();
    uint8_t side;                // +0x1C
};

// +0x684 and +0x688 (0x006E6C78; 0x0055B498, 0x0038AF80, 0x0038AFEC): a pair told apart by +0x1C (1 at +0x684, 0 at
// +0x688), whose size fades from 0.8 while the set is alive.
class EffectSlotFade : public EffectSlot {
public:
    EffectSlotFade(PlayerItems* owner, uint8_t side) : EffectSlot(owner), side(side) {}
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
