// The energy gauge (energy_gauge.h), decompiled by hand.
#include "game/common/energy_gauge.h"

#include <cstring>

#include "crt/arm_float.h"
#include "game/common/heart_row.h"
#include "game/common/not_ported.h"
#include "game/layout/animation.h"
#include "game/layout/layout.h"
#include "game/player/player.h"
#include "game/player/player_parts.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

constexpr uint32_t kGaugeFlag = 0xEC;   // the event flag: Link has the gauge

struct Row {
    const char* name;
    StateMgr<EnergyGauge>::Func enter, execute;
    StateMgr<EnergyGauge>::ExitFunc exit;
};
#define ALBW_STATE_ROW(name, enterAt, frameAt, exitAt) {"cState_" #name, enterAt, frameAt, exitAt},
constexpr Row kRows[EnergyGauge::kStates] = {ALBW_GAUGE_STATES(ALBW_STATE_ROW)};
#undef ALBW_STATE_ROW

void setPlay(LayoutPlay& p, LayoutHolder* layout, int16_t index, LayoutPlay::Mode mode = LayoutPlay::Forward) {
    p.layout = layout;
    p.index = index;
    p.mode = mode;
}

// Held within 0 and 1; a NaN stays one.
float clamped(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

}  // namespace

// 0x00546258: how full Link's energy is, 0 to 1: the +0x5F8 part's +0x10 over 600, or 900 with its +0x38 set.
// FIX (A): with no object, no Player or no part the original reads through null.
float Object0070FB60::energy(const Object0070FB60* link) {
    if (!link)
        originalFaults(0x00546258, "Link's energy asked for with no object of his");
    if (!link->m10)
        originalFaults(0x0054625C, "Link's energy asked for with no Link");
    const player::PlayerPart5F8* const part = link->m10->m5F8;
    if (!part)
        originalFaults(0x00546264, "Link's energy asked for with nothing that holds it");
    const float most = albw_f32_canon((part->m38 ? 15.0f : 10.0f) * 60.0f);
    float left = part->m10;
    if (left > most)
        left = most;
    return albw_f32_canon((1.0f / most) * left);
}

// 0x0031C7D4
EnergyGauge::EnergyGauge(LayoutHolder* screen, const sead::SafeString& name, uint32_t address3ds)
    : event(address3ds + 0x20, 0, 1), listener(address3ds + 0xF4, this, &EnergyGauge::eventsStepped) {
    LayoutHolder* const holder = game_new<LayoutHolder>();   // 0x00168434
    if (!holder)
        originalFaults(0x00168110, "the gauge given no layout holder");
    holder->attach(screen, name);   // 0x00168100
    m1C = holder;
    m18 |= 0x10;
    holder->allocAnims(kAnims);
    const auto bindTo = [&](Anim index, const char* anim, const char* group) {
        holder->bindAnim(index, sead::SafeString(anim), nw::lyt::findGroupByName(holder->layout->groups, group));   // 0x003FDF90
    };
    holder->bindAnim(kComeIn, sead::SafeString("In"), nullptr);   // 0x00166C20
    bindTo(kBar, "Progress", "G_Bar_00");
    bindTo(kFollow, "Progress", "G_FollowInd_00");
    static const char* const kRest[] = {"ColorConsume_Loop", "ColorConsume", "ColorFarlire", "Consume_Loop",
                                        "Consume",           "Failure",      "OnOffCaution", "Caution"};
    for (int32_t i = kColorConsumeLoop; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kRest[i - kColorConsumeLoop]), nullptr);

    setPlay(comeIn, holder, kComeIn);
    setPlay(bar, holder, kBar);
    holder->at(kBar, 0x0031CB94).loop = 1;
    setPlay(follow, holder, kFollow);
    holder->at(kFollow, 0x0031CC80).loop = 1;
    frames = holder->at(bar.index, 0x0031CCA4).frames;
    setPlay(colorLoop, holder, kColorConsumeLoop);
    setPlay(loop, holder, kConsumeLoop);
    setPlay(color, holder, kColorConsume);
    setPlay(action, holder, kConsume);
    setPlay(caution, holder, kOnOffCaution);
    setPlay(warn, holder, kCaution);

    machine.owner = this;
    machine.allocTables(kStates, nullptr, nullptr, 0x0031CD54, 0x0031CDB8);   // 0x0010BA78
    machine.allocNames(kStates);                                              // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < kStates; ++i) {
        machine.setStateName(i, sead::SafeString(kRows[i].name), 0x0010BEE4);   // 0x0010BEC4
        machine.enter[i] = kRows[i].enter;
        machine.execute[i] = kRows[i].execute;
        machine.exit[i] = kRows[i].exit;
    }
    machine.changeState(kPlus);   // 0x006653E8
}

// 0x0031C064
void EnergyGauge::show(bool on) { showRoot(*this, on); }

// 0x0031C2F4
void EnergyGauge::startIn() {
    UiNode232540::startIn();
    const Object0070B728* const events = Object0070B728::sInstance;
    if (powersUp == 1) {   // for the first time: it waits for its event
        comeIn.holdAtStart();
        powersUp = 0;
        follows = 1;
        machine.changeState(kEventStart);
    } else if (events && events->flag(kGaugeFlag)) {   // 0x00584B94
        setToLink();
        comeIn.holdAtEnd();
        follows = 1;
    } else {
        comeIn.holdAtStart();
        follows = 0;
    }
    bar.holdAtStart();
    follow.holdAtStart();
    wait = -1;
}

void EnergyGauge::setBar(float at, uint32_t reader) {
    LayoutAnim& a = m1C->at(bar.index, reader);
    a.frame = at;
    if (!a.anim)   // FIX (A)
        originalFaults(reader + 8, "a gauge's bar set with no animation");
    a.anim->frame = at;
}

// 0x0031C110
void EnergyGauge::shown() {
    if (!follows)
        return;
    before = now;
    now = Object0070FB60::energy(Object0070FB60::sInstance);
    machine.executeState(0x0031C178);
    setBar(albw_f32_canon((1.0f - clamped(now)) * frames), 0x0031C200);

    if (wait == -1) {
        if (follow.frame() < bar.frame())
            follow.setFrame(albw_f32_to_s32(frames));
        return;
    }
    if (wait <= 40) {
        ++wait;
    } else if (wait < 60) {   // the trail closes on the bar
        const float to = float(bar.frame());
        const float from = float(follow.frame());
        follow.setFrame(albw_f32_to_s32((to - from) / float(60 - wait) + from));
        ++wait;
    } else {
        follow.setFrame(albw_f32_to_s32(frames));
        wait = -1;
    }
}

// 0x0031C3A4
void EnergyGauge::setToLink() {
    const float full = Object0070FB60::energy(Object0070FB60::sInstance);
    before = full;
    now = full;
    setBar(albw_f32_canon((1.0f - clamped(full)) * frames), 0x0031C410);
    if (!(now >= 0.0f)) {   // a NaN too
        machine.changeState(kMinus);
        return;
    }
    caution.holdAtStart();
    machine.changeState(kPlus);
}

// 0x0031C754. The fall is compared as a word.
void EnergyGauge::executePlus() {
    if (cautioning && !caution.playing()) {
        warn.stop();
        cautioning = 0;
    }
    if (!(now < before))
        return;
    const float fall = before - now;
    int32_t word;
    std::memcpy(&word, &fall, 4);
    machine.changeState(word > 0x3C23D70A ? kDownOnce : kDownLoop);   // 0.01
}

// 0x0031C5E8
void EnergyGauge::enterDownLoop() {
    color.stop();
    action.stop();
    colorLoop.play(1.0f);
    loop.play(1.0f);
    wait = -1;
}

// 0x0031C464
void EnergyGauge::executeDownLoop() {
    if (!(now >= before))
        return;
    colorLoop.stop();
    loop.stop();
    color.holdAtStart();
    action.holdAtStart();
    machine.changeState(kPlus);
}

// 0x0031C634
void EnergyGauge::enterDownOnce() {
    colorLoop.stop();
    loop.stop();
    setPlay(color, m1C, kColorConsume);
    setPlay(action, m1C, kConsume);
    color.play(1.0f);
    action.play(1.0f);
    follow.setFrame(albw_f32_to_s32(albw_f32_canon((1.0f - clamped(before)) * frames)));
    wait = 0;
}

// 0x0031C4B0
void EnergyGauge::executeDownOnce() {
    if (before != now) {   // more used while the last is shown
        follow.setFrame(albw_f32_to_s32(albw_f32_canon((1.0f - clamped(before)) * frames)));
        wait = 0;
    }
    if (color.playing() || action.playing())
        return;
    machine.changeState(!(now >= 0.0f) ? kMinus : kPlus);
}

// 0x0031C590
void EnergyGauge::enterMinus() {
    setPlay(caution, m1C, kOnOffCaution);
    caution.play(1.0f);
    warn.play(1.0f);
    cautioning = 1;
}

// 0x0031C0B8
void EnergyGauge::executeMinus() {
    if (!(now >= 0.0f))
        return;
    setPlay(caution, m1C, kOnOffCaution, LayoutPlay::Backward);
    caution.play(1.0f);
    machine.changeState(kPlus);
}

// 0x0031C740
void EnergyGauge::enterEventStart() {
    Object0070B728::listen(Object0070B728::sInstance, listener);   // 0x004CD7C8
}

// 0x0031C72C
void EnergyGauge::exitEventStart(int32_t) {
    Object0070B728::unlisten(Object0070B728::sInstance, listener);   // 0x004CD878
}

// 0x0031C6F4: it asks for its event until that is taken. FIX (A): with no events the original reads through null.
void EnergyGauge::eventsStepped(Object0070B728Part44*) {
    if (!Object0070B728::sInstance)
        originalFaults(0x004CDDF4, "the gauge's event asked for with no events");
    if (Object0070B728::sInstance->ask(&event))   // 0x004CDDEC
        machine.changeState(kMaskWait);
}

}  // namespace albw
