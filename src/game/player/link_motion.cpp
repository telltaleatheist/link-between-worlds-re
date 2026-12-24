// What plays Link's drawn model (player_model.h): which motion, a step of it, his flashing, and the whole of a step; and what his
// state machine is asked about it. Decompiled by hand. docs/link.md, "How Link moves".
#include <cstddef>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/engine/sin_cos_table.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/player_states.h"
#include "game/player/state_machine.h"
#include "game/sdk/h3d_model.h"

namespace albw {

using display::AnimatorPlay;
using display::AnimatorRequest;

namespace {

// FIX (A), here and at each originalFaults below: a read through null, or outside a table, stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's motions ask is not there: used through null");
    return *object;
}

// Motions by their numbers (docs/link.md): those he plays standing about.
enum : int32_t {
    kWait = 0x00,
    kWaitS = 0x01,
    kWaitK = 0x02,
    kWaitAtoFight = 0x03,
    kWaitFight = 0x04,
    kWaitAtoB = 0x4F,
    kWaitB = 0x50,
    kGrabWait = 0x59,
    kSwimWait = 0x63,
    kAppleBite = 0x87,
};
constexpr int32_t kNoChange = -2, kNone = -1;

struct Version {
    int32_t plain, held;
};
constexpr Version kWithShield[] = {{0x00, 0x01}, {0x05, 0x06}, {0x07, 0x08}, {0x0A, 0x0B}, {0x16, 0x17},
                                   {0x18, 0x19}, {0x1A, 0x1B}, {0x1C, 0x1D}, {0x1E, 0x1F}, {0x20, 0x21}};
constexpr Version kWithLamp[] = {{0x00, 0x02}, {0x07, 0x09}, {0x0A, 0x0C}};

template <std::size_t N>
int32_t versionOf(const Version (&versions)[N], int32_t n) {
    for (const Version& v : versions)
        if (v.plain == n)
            return v.held;
    return n;
}

const LinkMotionRow& rowOf(int32_t n, uint32_t at) {
    if (uint32_t(n) >= uint32_t(kLinkMotions))
        originalFaults(at, "a motion outside the table of Link's motions");
    return gameTables().linkMotions[n];
}

// State -1's row is the 16 bytes before the table (player_states.h): kind 0xFF, every flag set.
uint8_t kindOf(int32_t state, uint32_t at) {
    if (state == -1)
        return uint8_t(player::kStatics711198[0]);
    if (state < 0 || state >= player::kStateCount)
        originalFaults(at, "a state outside the state table");
    return player::kStates[state].kind;
}

// The colors (the words at 0x0070FB7C, 0x0070FB84 and 0x0070FB88, their bytes turned round), without the first's and second's alpha.
constexpr uint32_t kRed = 0x000000FF, kGlow = 0x00008A6A, kGlowEdge = 0xFFF07FE6;
constexpr uint32_t kWaveStep = 0x10000000;   // 0x0070FB80: 16 frames a wave

// `color` with the alpha of the wave at `angle`, between a half and all of it.
uint32_t waving(uint32_t color, uint32_t angle) {
    float sine, cosine;
    angle_table_pair(gameTables().sinCos, &sine, &cosine, angle);
    return color | albw_f32_to_u32(albw_vfp_mla(0.75f, sine, 0.25f) * 255.0f) << 24;
}

}  // namespace

// --- what his state machine is asked ---

namespace player {

// 0x0054000C
bool StateMachine::shieldInHand() const {
    if (mBC[7] != 0)   // +0xC3
        return false;
    const Player& him = there(player, 0x0054001C);
    return him.part40C.m28[1] != 0 && !him.m5AC.flat() && m84 == 0;
}

// 0x0053F958
bool StateMachine::shieldMayFollow() const {
    const Player& him = there(player, 0x0053F95C);
    return him.part40C.m28[1] != 0 && albw_f32_bits(him.m5AC.m04) == 0x3F800000u && mBC[0xD] != 0;   // +0xC9
}

// 0x0053F164
bool StateMachine::item24InHand() const {
    const Player& him = there(player, 0x0053F16C);
    if (him.part40C.m28[0x24] == 0 || him.part40C.m28[0] != 0 || him.m620 != 0)
        return false;
    const uint8_t kind = kindOf(current, 0x0053F1A0);
    return (current >= 0 && !(kStates[current].flags & 0x200)) || kind == 0x15;
}

// 0x0052E8B4, which runs on into 0x0052E8BC
bool StateMachine::lampAtHand() const {
    const Player& him = there(player, 0x0052E8D4);
    for (const ButtonSlot& button : him.m694)
        if (button.m05 == 12)
            return there(him.m614, 0x0052E8F8).current != 0x9C;
    return false;
}

// 0x0052E920. The machine it asks is the Player's +0x614.
bool StateMachine::carries(const Player& player, int32_t state) {
    if (player.m620 == 0)
        return false;
    if (state == 0xB2)
        state = there(player.m614, 0x0053FF10).current;
    return kindOf(state, 0x0053FF18) != 0x13;
}

// 0x0053FF0C
bool StateMachine::getsThing(int32_t state) const { return kindOf(state == 0xB2 ? current : state, 0x0053FF18) == 0x13; }

}  // namespace player

// --- a motion ---

// 0x0028D580
void LinkModel::Motion::ask(int32_t n, uint8_t again, uint8_t fade, int32_t frames) {
    const player::StateMachine& machine = there(owner, 0x0054000C);
    if (machine.shieldInHand() || machine.item24InHand())
        n = versionOf(kWithShield, n);
    else if (machine.lampAtHand())
        n = versionOf(kWithLamp, n);
    if (n == kNoChange)
        return;
    if (n == kNone) {
        m14 = kNone;
        return;
    }
    if (number == n && rowOf(n, 0x0028D6B0).loops) {
        if (m14 == kNoChange)
            return;
        m14 = kNoChange;
        m05 = 0;
        m06 = 0;
        return;
    }
    m14 = int16_t(n);
    m08 = frames;
    m05 = again;
    m06 = fade;
}

// 0x0028D820. FIX (A): "btm_" and the name are put together in a buffer of the game's own (0x007AF228); ours is made each time.
void LinkModel::Motion::step(float wall, bool held) {
    const bool starts = m05 != 0 || (m14 != kNoChange && m14 != number);
    if (starts && m14 == kNone) {
        animator->ask(AnimatorRequest(kNone, 10, 0));   // 0x001692F8
        number = m14;
    } else if (starts) {
        const LinkMotionRow& row = rowOf(m14, 0x0028D8B8);
        AnimatorRequest request(m14, m06 ? m08 : 0, 0);
        AnimatorRequest::Play& play = request.plays[0];
        play.from = albw_fcmp_ls(0.0f, row.from) ? row.from : 0.0f;
        play.rate = row.rate;
        play.last = albw_fcmp_ge(row.last, 0.0f) ? row.last : -1.0f;
        play.loop = int8_t(row.loops);
        animator->ask(request);
        if (effects && upper) {
            effects->play(LinkModels::motionName(m14), play.from, ActorEffects::kFrom);
        } else if (effects) {
            sead::FixedSafeString<64> name;
            name.copy(sead::SafeString("btm_"));
            name.append(LinkModels::motionName(m14));
            effects->play(sead::SafeString(name.cstr()), play.from, ActorEffects::kState);
        }
        number = m14;
    }
    if (!held)
        animator->step();   // 0x00169A80
    if (effects)
        effects->logFrame(upper ? 0 : 1, animator->plays0.ptr->m08);

    // In the wall the rate is 0 and twice itself in turn while the joints are written, which don't depend on it.
    const float rate = animator->plays0.ptr->m10;
    if (albw_fcmp_eq(wall, 0.0f)) {
        if (starts)
            m18 = 0;
        else
            animator->plays0.ptr->m10 = ++m18 & 1 ? 0.0f : rate * 2.0f;
    }
    m14 = kNoChange;
    m05 = 0;
    m06 = 0;
    animator->apply(*instance, 0);   // 0x00168E9C
    animator->plays0.ptr->m10 = rate;
}

// 0x0028D700
void LinkModel::Motion::setFrame(float at, float rate) {
    for (int32_t i = 0; i < animator->plays0.num; ++i) {
        AnimatorPlay& play = animator->plays0.ptr[i];
        const bool fromEnd = arm_fcmp(rate, 0.0f).lt() && arm_fcmp(at, 0.0f).eq();
        play.m08 = play.m0C = fromEnd ? play.m14 : at;
        play.m10 = rate;
        play.m18 = 0;
        play.m26 = 1;
        play.m25 = 1;
    }
}

// 0x0028D7B4
void LinkModel::Motion::endFade() {
    animator->m88 = 0.0f;
    animator->m8C = 1.0f;
    m06 = 0;
}

// 0x0053EE30
float LinkModel::Motion::frame() const { return animator->plays0.ptr->m08; }

// 0x0053EDAC
float LinkModel::Motion::lastFrame() const { return animator->plays0.ptr->m14; }

// 0x0053EDBC
bool LinkModel::Motion::ended() const {
    const AnimatorPlay& play = *animator->plays0.ptr;
    if (play.m1C != 0)
        return false;
    if (albw_fcmp_lt(play.m10, 0.0f))
        return albw_fcmp_ls(play.m08, 0.0f);
    return albw_fcmp_eq(play.m08, play.m14);
}

// 0x0053F7CC
int32_t LinkModel::standing(const player::StateMachine& machine) const {
    if (machine.mBC[9] != 0)   // +0xC5
        return kAppleBite;
    const player::Player& him = there(machine.player, 0x0053F7E8);
    const player::PlayerPart604& stands = there(him.m604, 0x0053F7EC);
    if ((stands.ground.m04 & 0x80) && stands.ground.kind == 0xC)
        return kSwimWait;
    if (player::StateMachine::carries(him, 0xB2))
        return kGrabWait;
    if (player::heartsLow(him) && !there(Object0070B728::sInstance, 0x0053F838).m44) {
        if (lower.number == kWaitAtoB)
            return lower.ended() ? kWaitB : kNoChange;
        return lower.number == kWaitB ? kWaitB : kWaitAtoB;
    }
    const int8_t place = there(Object00709DF8::sInstance, 0x0053F850).room.kind;
    if (him.m6BD == 0 && place != 7 && place != 0x25)
        return kWait;
    if (lower.number == kWaitAtoFight)
        return lower.ended() ? kWaitFight : kNoChange;
    if (machine.mBC[8] != 0 && (lower.number == kWait || lower.number == kWaitS || lower.number == kWaitK))   // +0xC4
        return kWaitAtoFight;
    return kWaitFight;
}

// --- his colors ---

// 0x004CF5DC for every material: a word of its state past +0x24.
void LinkModel::colorAll(int32_t word, uint32_t color) {
    const int32_t count = int32_t(instance->states->count);
    for (int32_t i = 0; i < count; ++i)
        *instance->stateWord(i, word) = color;
}

// 0x0028C788
void LinkModel::setLit(bool on) { instance->setLit(on, 0x0028C798); }

// 0x0028C1B0
void LinkModel::flash() {
    if (mF8 == -1)
        return;
    if (mF8 >= 5 && mF8 <= 0x28)
        colorAll(2, waving(kRed, mF4));
    mF4 += kWaveStep;
    if (++mF8 > 0x28) {
        plainColor(2);
        setLit(false);
        mF8 = -1;
    }
}

// 0x0028C4F8
void LinkModel::glow(bool on) {
    if (on != (mCC != 0)) {
        if (on)
            setLit(true);
        plainColor(2);
        if (on)
            mF4 = 0x80000000;
        else
            setLit(false);
    }
    mCC = on;
}

// 0x0028C5D0
void LinkModel::stepGlow() {
    if (!mCC)
        return;
    setLit(true);
    colorAll(2, waving(kGlow, mF4));
    colorAll(1, kGlowEdge);
    mF4 += kWaveStep;
}

// 0x0028C8A0
void LinkModel::plainColor(int32_t word) { colorAll(word, bodyColors[word]); }

// 0x0028C8EC
void LinkModel::face(uint32_t version) {
    display::ModelAnimator& face = *parts[kFace];
    AnimatorPlay& play = *face.plays0.ptr;
    const float frame = float(version);
    if (!albw_fcmp_eq(play.m08, frame)) {
        play.m08 = frame;
        play.m26 = 1;
    }
    face.step();
}

// 0x0028C76C
void LinkModel::show() {
    instance->m134 = albw_f32_bits(1.0f);
    m100 = 1.0f;
    m104 = 1.0f;
}

// 0x0028C068
void LinkModel::step(const float scale[3], uint32_t yaw, const float position[3], float wall) {
    float size[3], place[3];
    vec3_scale(size, scale, mFC);
    vec3_add(place, position, mB0);
    instance->flags |= 0x40000000;
    mtx34_standing(instance->matrix80, mAC, yaw, place);
    for (int i = 0; i < 3; ++i)
        instance->scale[i] = size[i];
    upper.step(wall, mC8 != 0);
    lower.step(wall, mC8 != 0);
    flash();
    stepGlow();
    for (display::ModelAnimator* part : parts)
        part->apply(*instance, 0);
    const float seen = albw_f32_from_bits(instance->m134);
    instance->m134 = albw_f32_bits(albw_vfp_mla(seen, m100 * m104 - seen, 0.1f));
    second->m134 = instance->m134;
}

}  // namespace albw
