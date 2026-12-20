// Link's effect slots (docs/link.md, "The effect slots"), decompiled by hand: the small objects the Player constructor
// (0x001DEA54) makes at +0x630 on, each holding a particle effect (an nw::eft emitter set) that its update puts on one of
// Link's model joints. This file has the base class and the eleven slots at +0x630 to +0x658.
//
// What the slots reach outside themselves (the effect manager, the emitter sets, Link's model and the model animations)
// is not ported yet: they reach it through EffectSlotHost, whose calls are the original's functions by address. The
// structures below hold only the fields the slots read or write, each with its offset in the original's object.
#ifndef ALBW_GAME_PLAYER_EFFECT_SLOTS_H
#define ALBW_GAME_PLAYER_EFFECT_SLOTS_H

#include <cstdint>

namespace albw {

struct SinCosTable;

namespace player {

struct Mtx34 {
    float m[12];
};

// sead::SafeString as the slots build it on their stack (vtable 0x006F5988 and the text).
struct SafeName {
    const char* text;
};

// nw::eft's emitter set data the set's +0x20 points at.
struct EmitterSetData {
    int32_t emitters = 0;   // +0x04
};

// What the set's +0x24 points at.
struct EmitterSetRes {
    Mtx34* matrices = nullptr;         // +0x14: one per emitter (0x30 bytes each)
};

// nw::eft's EmitterSet, the fields the slots touch.
struct EmitterSet {
    EmitterSetData* data = nullptr;    // +0x20
    EmitterSetRes* res = nullptr;      // +0x24
    uint8_t alive = 0;                 // +0x30
    uint32_t m74 = 0, m78 = 0, m7C = 0;   // +0x74, +0x78, +0x7C
    Mtx34 mtx{};                       // +0x80: where it is drawn
    uint32_t flags = 0;                // +0x164: bit 30 set when the matrix is given
};

// The effect manager's table of effect resources ([0x00711010]+0x10): one word per effect, at its offset.
struct EffectTable {
    uint32_t m1C, m20, m24, m28, m2C, m30, m34, m38, m3C, m40, m44, m48, m4C, m50, m54;
    uint32_t m408, m424;   // +0x408, +0x424
};

// What 0x002C2C9C fills on the caller's stack (0x40 bytes) and 0x002C2D00 makes an emitter set from: the fields the
// slots set between the two.
struct EffectCreateArg {
    const char* m0C = nullptr;   // +0x0C
    uint32_t m18 = 0;            // +0x18: bit 0 set by every slot
    uint8_t m1C = 0;             // +0x1C: set to 1 by every slot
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

// A model of Link's (the Player's +0x600): the slots only hand it to the host.
struct Model;

// The Player's object at +0x40C, every slot's owner (its +0x08).
struct PlayerState {
    int32_t m28 = 0;   // +0x28 (Player +0x434)
    int32_t m2C = 0;   // +0x2C (Player +0x438)
};

// The Player's object at +0x614.
struct Player614 {
    uint32_t m9C = 0;   // +0x9C
};

// The Player (0x748 bytes), the fields the slots read.
struct Player {
    float m3D4 = 0;               // +0x3D4
    uint32_t m3E8 = 0;            // +0x3E8: an angle
    Model* model = nullptr;       // +0x600
    Player614* m614 = nullptr;    // +0x614
};

// The calls out of the slots, each the original's function at its address.
class EffectSlotHost {
public:
    virtual ~EffectSlotHost() = default;
    virtual const EffectTable* effectTable() = 0;                                        // [0x00711010]+0x10
    virtual void initCreateArg(EffectCreateArg* arg, uint32_t effect) = 0;              // 0x002C2C9C
    virtual EmitterSet* createEmitterSet(EffectCreateArg* arg) = 0;                     // 0x002C2D00
    virtual const uint32_t* emitterWord(EmitterSet* set, int32_t emitter, int32_t word) = 0;   // 0x00584CA8
    virtual void setEmitterValue(EmitterSet* set, int32_t emitter, int32_t a, const void* b) = 0;   // 0x004CF5DC
    virtual void fadeEmitterSet(EmitterSet* set, int32_t a, int32_t b) = 0;             // 0x004CF478
    virtual void updateEmitterSet(EmitterSet* set) = 0;                                 // 0x004CEAF0
    virtual int32_t emitterIndex(EmitterSet* set, const SafeName& name) = 0;            // 0x00564A78
    virtual void* emitterByName(EmitterSet* set, const SafeName& name) = 0;             // 0x00584C14
    virtual const Mtx34* jointMatrix90(Model* model) = 0;                               // 0x0053ED3C
    virtual const Mtx34* jointMatrix94(Model* model) = 0;                               // 0x0053ED74
    virtual int32_t stateLevel(PlayerState* state) = 0;                                 // 0x00537B48
    virtual void* actorProfile(uint32_t id) = 0;                                        // 0x0019B04C
    virtual uint32_t playerProfileId() = 0;                                             // [0x006930E0]
    virtual void* allocate(uint32_t size) = 0;                                          // 0x0010BAB4
    virtual ModelAnim* makeModelAnim(void* memory, int32_t a, int32_t b) = 0;          // 0x0016A2FC with 0x00725974
    virtual void bindAnim(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) = 0;   // 0x00169688
    virtual void setAnimRange(ModelAnim* anim, int32_t a, int32_t b, int32_t c) = 0;   // 0x0016A02C
    virtual void* makeAnimRate(int32_t a, int32_t b, int32_t c) = 0;                    // 0x002C11E8 on a stack object
    virtual void setAnimRate(ModelAnim* anim, void* rate) = 0;                          // 0x0016898C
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

// The eleven, by their vtables. Each one's create (slot 2) and update (slot 4) are its own; the rest is the base's.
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

// The slots with one set on a joint: +0x634 (0x006E88C4; 0x0055E378, 0x003A5990, 0x003A59E8), +0x638 (0x006E8914;
// 0x0055E4E0, 0x003A5AB8, 0x003A5B10), +0x63C (0x006E7FC0; 0x0055D3B0, 0x0039FA78, 0x0039FAD0), +0x640 (0x006E495C;
// 0x00556ED8, 0x00363978, 0x003639D0) and +0x648 (0x006E7F98; 0x0055D2FC, 0x0039F9D4, 0x0039FA3C): the effect's
// offset in the table, the joint (0x90 for 0x0053ED3C, 0x94 for 0x0053ED74) and the name +0x0C (0x0039F9D4's).
class EffectSlotJoint : public EffectSlot {
public:
    // The five, by where the Player keeps them (each one's vtable in the original beside it).
    enum class Kind : uint8_t {
        Slot634,   // vtable 0x006E88C4
        Slot638,   // vtable 0x006E8914
        Slot63C,   // vtable 0x006E7FC0
        Bow,       // +0x640, vtable 0x006E495C: the bow the arrow slot (+0x644) takes its emitter from
        Hammer,    // +0x648, vtable 0x006E7F98: its effect is named "HammerA"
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

// 0x004D8AEC: a matrix turning `angle` round y, placed at `at`.
void mtx34_rotate_y_at(const SinCosTable& table, Mtx34* out, uint32_t angle, const float at[3]);

}  // namespace player
}  // namespace albw

#endif
