// Small parts the Player constructor (0x001DEA54) makes (docs/link.md, "Link's small parts"), decompiled by hand: the
// slit image at +0x61C, a model with four states, and the parts at +0x5F8, +0x5FC, +0x610 and +0x618,
// of which only the constructors are ported (docs/link.md).
//
// What they reach outside themselves goes through EffectSlotHost (effect_slots.h), as the effect slots' calls do.
#ifndef ALBW_GAME_PLAYER_PLAYER_PARTS_H
#define ALBW_GAME_PLAYER_PLAYER_PARTS_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/player/effect_slots.h"
#include "game/sead/disposer.h"

namespace albw {

namespace player {

// 0x004D02E8: bit 10 of the first halfword of each of the set's material states set (`on`) or cleared.
void setStatesShown(display::ModelInstance* set, bool on);
// 0x004CF5B0: the top byte (alpha) of the color `color` of the set's material `material`.
void setAlpha(display::ModelInstance* set, int32_t material, int32_t color, uint8_t alpha);

// +0x61C (0x002D4C30, 0x3C bytes): the third of Link's models with the animation of its file, and a state
// machine that shows and hides it: Sleep (hidden), FadeIn, Active, FadeOut (handler table 0x006A3340).
class SlitImage {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    enum State : int8_t { Sleep, FadeIn, Active, FadeOut };

    SlitImage(EffectSlotHost& host, const LinkModels& models);   // 0x002D4C30

    void enterSleep();        // 0x004D02B0, falling through into 0x004D02E8
    void enterFadeIn();       // 0x002D481C
    void executeFadeIn();     // 0x002D46AC
    void enterFadeOut();      // 0x002D4868
    void executeFadeOut();    // 0x002D4760
    void executeSleep() {}    // 0x002D46A4
    void executeActive() {}   // 0x002D46A8
    void enterActive() {}     // 0x002D4818

    // 0x002D48B4: FadeIn (`in`) or FadeOut over `frames` frames, the set placed at `mtx`; nothing when the machine is
    // in that state already.
    void start(uint32_t in, uint32_t frames, const float* mtx);
    // 0x002D4A7C: the set placed at `mtx` (its +0x80, bit 30 of its flags set) and updated.
    void place(const float* mtx);
    // 0x002D4AA8: a frame of the machine (unless +0x38), the second and third coordinators' heights of its first material (+0x110 and +0x128) moved
    // with `speed` and kept within 5 of 0, and the animation stepped and applied unless asleep.
    void step(float speed);

    StateMgr<SlitImage> state;   // +0x00
    display::ModelInstance* set = nullptr;   // +0x24
    display::ModelAnimator* anim = nullptr;   // +0x28
    uint32_t frame = 0;          // +0x2C: frames into a fade
    uint32_t fadeFrames = 0;     // +0x30: the fade's length
    float fadeStep = 1.0f;       // +0x34: how much of the fade one frame is
    uint8_t m38 = 0;             // +0x38

    EffectSlotHost* host;        // ours: the calls out of the handlers

protected:
    // Ours: a slit image with nothing made and no tables, for an owner that derives from it and gives its own.
    explicit SlitImage(EffectSlotHost& h) : host(&h) {}

private:
    // The fade's share done (0x002D46D4 to 0x002D470C, the same in 0x002D4788): 0 before the first frame or with no
    // length, 1 at the end, else frames times the step.
    float fadeDone() const;
};

// +0x5F8 (0x002D40FC, vtable 0x006DD688, 0x3C bytes): a disposer of the current heap holding two floats (600 and 1)
// and words and floats cleared. +0x2C is left as the heap gave it.
class PlayerPart5F8 : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    explicit PlayerPart5F8(uint32_t address3ds);
    float m10 = 600.0f;   // +0x10
    float m14 = 1.0f;     // +0x14
    uint32_t m18 = 0;     // +0x18
    uint32_t m1C = 0;     // +0x1C
    uint32_t m20 = 0;     // +0x20
    float m24 = 0.0f;     // +0x24
    float m28 = 0.0f;     // +0x28
    float m30[2] = {};    // +0x30: a pair cleared (0x0014D9C4), then each again
    uint8_t m38 = 0;      // +0x38
    uint8_t m39 = 0;      // +0x39
};

// +0x5FC (0x0031E4DC, vtable 0x006E0744, 0x38 bytes): a disposer of the current heap holding the Player and a part of
// the game's input singleton (its +0x340: the third controller wrapper's +0x10).
class PlayerPart5FC : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    PlayerPart5FC(EffectSlotHost& host, Player* player, uint32_t address3ds);
    Player* player;       // +0x10
    void* input;          // +0x14
    uint32_t m18 = 0;     // +0x18
    uint32_t m1C = 0;     // +0x1C
    uint32_t m20 = 0;     // +0x20
    float m24 = 0.0f;     // +0x24
    float m28 = 0.0f;     // +0x28
    uint32_t m2C = 0;     // +0x2C
    float m30 = 0.0f;     // +0x30
    float m34 = 0.0f;     // +0x34
};

// +0x618 (0x002D1348, vtable 0x006DD678, 0x34 bytes): a disposer of the current heap holding the Player's +0x614 object.
class PlayerPart618 : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x34;
    PlayerPart618(StateMachine* part, uint32_t address3ds);
    StateMachine* part;      // +0x10
    float place[3] = {};   // +0x14: where the camera looks
    float m20[3] = {};    // +0x20
    uint8_t m2C = 0;      // +0x2C
    uint8_t m2D = 0;      // +0x2D
    uint32_t m30 = 0;     // +0x30
};

struct FoundActor;

// 0x0035D69C (vtable 0x006E3FAC): a base holding a word of its owner's (+0x2CC).
class PlayerPartBase {
public:
    explicit PlayerPartBase(const Player* owner);
    virtual ~PlayerPartBase() = default;
    uint32_t m04 = 0;     // +0x04
    uint32_t m08 = 0;     // +0x08
    uint32_t m0C;         // +0x0C: the owner's +0x2CC
    uint8_t m10 = 0;      // +0x10: nonzero, his way turns to face it
    uint32_t m14 = 0;     // +0x14
    FoundActor* m18 = nullptr;   // +0x18: what he looks at; nothing when null or this
};

// +0x610 (0x0038F174, vtable 0x006E6DA8, 0x20 bytes): the base, and the Player.
class PlayerPart610 : public PlayerPartBase {
public:
    static constexpr uint32_t k3dsSize = 0x20;
    explicit PlayerPart610(Player* player);
    Player* player;       // +0x1C
};

}  // namespace player
}  // namespace albw

#endif
