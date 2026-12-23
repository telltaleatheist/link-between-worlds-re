// Small parts the Player constructor makes (player_parts.h; docs/link.md, "Link's small parts"), decompiled by hand.
#include "game/player/player_parts.h"

#include <cstring>

#include "../../crt/arm_arith.h"
#include "../../crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/player/link_models.h"
#include "game/player/player.h"

namespace albw {
namespace player {

using display::AnimatorPlay;
using display::AnimatorRequest;
using display::ModelInstance;
using display::ModelInstanceArg;

namespace {

// The rounding up to a whole number the slit image's code inlines (0x002D4714 to 0x002D473C, and the same at 0x002D47CC
// and 0x002D5294): the VFP's conversion (toward zero), one more when that dropped a part and the number is 0 or more.
// NaN gives 0.
int32_t ceilS32(float x) {
    int32_t i = albw_f32_to_s32(x);
    if (!(float(i) == x) && 0.0f <= x)
        i = int32_t(uint32_t(i) + 1u);
    return i;
}

}  // namespace

// 0x004D02E8
void setStatesShown(ModelInstance* set, bool on) {
    if (!set || !set->states)
        originalFaults(0x004D02E8, "a model with no states");
    for (uint32_t i = 0; i < set->states->count; ++i) {
        uint16_t& flags = set->states->states[i].flags;
        flags = on ? uint16_t(flags | 0x400) : uint16_t(flags & ~0x400);
    }
}

// 0x004CF5B0
void setAlpha(ModelInstance* set, int32_t material, int32_t color, uint8_t alpha) {
    if (!set || !set->states)
        originalFaults(0x004CF5B0, "a model with no states");
    uint32_t& word = set->states->states[material].m24[color];
    word = (word & 0x00FFFFFFu) | uint32_t(alpha) << 24;
}

// ---- the slit image ----

// 0x002D4C30. The create info is filled here rather than by 0x002C2C9C, its strings empty (0x006C57E0). The animation
// starts at a random frame up to the first frame's end, drawn from the game's input singleton's generator.
SlitImage::SlitImage(EffectSlotHost& h, const LinkModels& models) : host(&h) {
    display::BchModel* const model = models.models[2];
    if (!model)
        originalFaults(0x002D4C88, "no slit image model");
    const display::BchResource* const file = model->resource;

    ModelInstanceArg arg(model);
    arg.flags = 1;
    arg.type = 1;
    arg.mode = 1;
    set = h.createInstance(&arg);
    if (!set)
        originalFaults(0x002D4CE4, "no slit image set");
    set->flags |= 0x90000u;
    set->flags |= 1u;
    h.setShown(set, 0, 0);

    void* memory = h.allocate(0xA8);
    anim = memory ? h.makeAnimator(memory, 1, SafeName{"SlitImage"}, 1) : nullptr;   // 0x002D500C
    if (!file)
        originalFaults(0x002D4D40, "no slit image resource");
    h.setAnimation(anim, 0, file->animations.ptrNum > 0 ? static_cast<display::BchAnimation*>(file->animations.ptrs[0]) : nullptr);
    h.setUpAnimator(anim, -1, -1, set);
    AnimatorRequest request;   // as 0x002C11E8 makes it, inlined
    request.count = 1;
    request.plays[0].number = 0;
    request.frames = 10;
    h.playAgain(anim, request);

    // The machine (its handlers at 0x006A3340): the tables and names from the current heap, then Sleep.
    state.owner = this;
    state.allocTables(4, nullptr, nullptr, 0x002D4E18, 0x002D4E7C);
    state.allocNames(4);
    state.setStateName(Sleep, sead::SafeString("cState_Sleep"), 0x002D4F00);       // 0x002D5028
    state.enter[Sleep] = &SlitImage::enterSleep;
    state.execute[Sleep] = &SlitImage::executeSleep;
    state.setStateName(FadeIn, sead::SafeString("cState_FadeIn"), 0x002D4FD4);     // 0x002D5038
    state.enter[FadeIn] = &SlitImage::enterFadeIn;
    state.execute[FadeIn] = &SlitImage::executeFadeIn;
    state.setStateName(Active, sead::SafeString("cState_Active"), 0x002D50E0);     // 0x002D52F4
    state.enter[Active] = &SlitImage::enterActive;
    state.execute[Active] = &SlitImage::executeActive;
    state.setStateName(FadeOut, sead::SafeString("cState_FadeOut"), 0x002D51B0);   // 0x002D5304
    state.enter[FadeOut] = &SlitImage::enterFadeOut;
    state.execute[FadeOut] = &SlitImage::executeFadeOut;
    state.changeState(Sleep);   // 0x00663BDC

    if (!anim || !anim->plays0.ptr)
        originalFaults(anim ? 0x002D5274 : 0x002D5270, "no slit image animation frames");
    const float end = anim->plays0.ptr[0].m14;
    const uint32_t r = h.inputRandomU32();
    float at = float(r) * 2.3283064e-10f;   // 2^-32 (0x2F800000)
    at = at * end;
    const float start = float(ceilS32(at));
    AnimatorPlay& first = anim->plays0.ptr[0];
    if (!(first.m08 == start)) {
        first.m08 = start;
        first.m26 = 1;
    }
}

// 0x004D02B0: the set stopped (0x004CF864 with 0 and -1, 0x004CF478 with 0 and 0) and its materials hidden.
void SlitImage::enterSleep() {
    host->drawList2(set, 0, -1);
    host->setShown(set, 0, 0);
    setStatesShown(set, false);
}

// 0x002D481C: the set started, see-through, and its materials shown.
void SlitImage::enterFadeIn() {
    host->drawList2(set, 1, -1);
    host->setShown(set, 1, 0);
    setAlpha(set, 0, 0, 0);
    setStatesShown(set, true);
}

// 0x002D4868: the same, opaque.
void SlitImage::enterFadeOut() {
    host->drawList2(set, 1, -1);
    host->setShown(set, 1, 0);
    setAlpha(set, 0, 0, 0xFF);
    setStatesShown(set, true);
}

float SlitImage::fadeDone() const {
    if (fadeFrames == 0 || frame == 0)
        return 0.0f;
    if (fadeFrames <= frame)
        return 1.0f;
    return float(frame) * fadeStep;
}

// 0x002D46AC: a frame further, or Active at the end; the first material's alpha the share done of 255, rounded up.
void SlitImage::executeFadeIn() {
    if (frame < fadeFrames)
        ++frame;
    else
        state.changeState(Active);
    setAlpha(set, 0, 0, uint8_t(ceilS32(fadeDone() * 255.0f)));
}

// 0x002D4760: a frame further, or Sleep at the end; the alpha 1 - 255 * the share done, rounded up and cut to a byte,
// which wraps to 257 - 255 * the share for any share past 0 (docs/link.md, "The slit image").
void SlitImage::executeFadeOut() {
    if (frame < fadeFrames)
        ++frame;
    else
        state.changeState(Sleep);
    const float part = fadeDone() * 255.0f;
    setAlpha(set, 0, 0, uint8_t(ceilS32(1.0f - part)));
}

void SlitImage::start(uint32_t in, uint32_t frames, const float* mtx) {
    const int8_t to = in != 0 ? FadeIn : FadeOut;
    if (state.current == to)
        return;
    state.changeState(to);
    fadeFrames = frames;
    fadeStep = frames == 0 ? 0.0f : 1.0f / float(frames);
    frame = 0;
    place(mtx);
}

void SlitImage::place(const float* mtx) {
    set->flags |= 0x40000000u;
    std::memcpy(set->matrix80, mtx, sizeof set->matrix80);   // 0x001151EC
    host->placeJoints(set);
}

void SlitImage::step(float speed) {
    if (m38 == 0) {
        (this->*state.execute[state.current])();
        ++state.count;
        if (state.timeline)
            state.timeline->logFrame(1, float(state.count));
    }
    display::BchMaterialState* const first = set->states->states;
    const float push = speed * 25.0f;
    for (int32_t i = 1; i < 3; ++i) {
        // the push held to -1..1, compared as the float's bits: a NaN goes to the end of its sign
        float p = push;
        if (albw_f32_bits(p) > 0xBF800000u)
            p = -1.0f;
        else if (albw_f32_bits_s(p) > 0x3F800000)
            p = 1.0f;
        float& value = first->coordinators[i][4];
        float v = albw_vfp_mla(value, p, i == 1 ? -0.003f : -0.0025f);
        // kept within 5 of 0 the same way
        if (albw_f32_bits_s(v) > 0x40A00000)
            v = v - 5.0f;
        else if (albw_f32_bits(v) > 0xC0A00000u)
            v = v + 5.0f;
        value = v;
        first->flags = uint16_t(first->flags | 0x6000);
    }
    if (state.current != Sleep) {
        host->stepAnimator(anim);
        host->applyAnimator(anim, set, 0);
    }
}

// ---- the parts ----

// 0x002D40FC
PlayerPart5F8::PlayerPart5F8(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

// 0x0031E4DC
PlayerPart5FC::PlayerPart5FC(EffectSlotHost& host, Player* player_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), player(player_), input(host.inputPart340()) {}

// 0x002D1348
PlayerPart618::PlayerPart618(StateMachine* part_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), part(part_) {}

// 0x0035D69C
PlayerPartBase::PlayerPartBase(const Player* owner) {
    if (!owner)
        originalFaults(0x0035D6C0, "no owner");
    m0C = owner->m2CC;
}

// 0x0038F174
PlayerPart610::PlayerPart610(Player* player_) : PlayerPartBase(player_), player(player_) {}

}  // namespace player
}  // namespace albw
