// Link's own frame (0x001DE420), decompiled by hand: the item buttons, how far he is in a wall, the gauge, the stick, his weight, where he
// looks, the low-hearts sound and the effect "Run", around his machine's frame and his step. docs/link.md, "Link's own frame".
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/app/game_input.h"
#include "game/common/angle_leaves.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/play_camera.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_system.h"
#include "game/engine/vec_math.h"
#include "game/globals/globals.h"
#include "game/player/effect_slots.h"
#include "game/player/hit_receiver.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"
#include "game/sead/mathf.h"
#include "game/sound/sound_system.h"

namespace albw {

using sound::SoundSystem;

namespace player {

namespace {

constexpr uint32_t kOne = 0x3F800000;   // 1.0

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's frame works on is not there: used through null");
    return *object;
}

// `value` moved toward `goal` by `step`; true once it is there. A NaN on either side is there at once.
bool approach(float& value, float goal, float step) {
    const float now = value;
    if (albw_fcmp_hs(now, goal)) {
        if (albw_fcmp_le(now, goal))
            return true;
        const float next = albw_f32_canon(now - step);
        if (!albw_fcmp_ls(next, goal) && albw_fcmp_le(next, now)) {
            value = next;
            return false;
        }
    } else {
        const float next = albw_f32_canon(now + step);
        if (!albw_fcmp_ls(goal, next) && !albw_fcmp_gt(now, next)) {
            value = next;
            return false;
        }
    }
    value = goal;
    return true;
}

// What asks for a state (0x0028F7B0).
RequestParams* ask(StateMachine* machine, uint32_t state) {
    StateMachine& m = there(machine, 0x0028F7B0);
    there(m.slot, 0x002D55D8);
    return requestState(m.action(), state);
}

void hold(const char* name) { SoundSystem::holdNamed(SoundSystem::sInstance, sead::SafeString(name), nullptr); }
void start(const char* name) { SoundSystem::startChecked(SoundSystem::sInstance, sead::SafeString(name), nullptr); }

// Whether it still goes on, as it was started: by its two flags, or by its set of emitters, still its own and with one alive.
bool goesOn(const EffectPlayed& played) {
    const PoolEntry40* const e = played.entry;
    if (!e || e->number != played.id)
        return false;
    return (e->m3C & 0x44) != 0 || (e->set && e->id == e->set->generation && e->set->liveEmitters > 0);
}

// `played` an effect of that name now, in place of what it was; with no effects of his, nothing.
void startIn(EffectPlayed& played, EffectLink* effects, const char* name) {
    if (!effects) {
        played = EffectPlayed();
        return;
    }
    if (played.entry && played.entry->number == played.id)
        gEffectLinkParts.endEffect(*played.entry);
    played = startEffect(*effects, name);
}

// How few quarters of a heart are few, by how many he can have.
uint8_t fewHearts(uint8_t most) {
    switch (most) {
    case 0x0C: return 4;
    case 0x10:
    case 0x14: return 6;
    case 0x18:
    case 0x1C: return 8;
    case 0x20:
    case 0x24: return 10;
    default: return 12;
    }
}

}  // namespace

// --- what the frame asks his machine ---

// 0x0053F4BC
bool StateMachine::gaugeStill() const { return there(Object0070B728::sInstance, 0x0053F4C4).m44 || stateHas(0x40, 0x0053F4DC); }

// 0x0053F998
bool StateMachine::gaugePutsOut() const { return stateHas(0x80, 0x0053F9A4); }

// 0x0053F910
bool StateMachine::stateFlag2() const { return stateHas(2, 0x0053F91C); }

// 0x00540048
bool StateMachine::takesItems() const { return current < 0x4D || current > 0x52 || current == 0x51; }

// 0x0053F98C
int16_t StateMachine::asked() {
    there(slot, 0x0053F990);
    return action().request;
}

// --- his buttons ---

// 0x001DDAF0
ButtonSlot* Player::slotOf(int32_t item) {
    for (ButtonSlot& slot : m694)
        if (slot.m05 == item)
            return &slot;
    return nullptr;
}

// 0x002D4460
void ButtonSlot::take() {
    const int8_t item = int8_t(m06);
    if (item == -2)
        return;
    const bool may = item == -1 || (number == 0 ? item == 0 : (number == 1 || number == 2) && item >= 1 && item <= 0x16);
    if (may) {
        const ButtonSlot* const has = item != -1 && player ? player->slotOf(item) : nullptr;
        if (!has || has == this || m08 || m09)
            m05 = item;
    }
    m06 = 0xFE;
    m08 = 0;
    m09 = 0;
}

// --- the wall ---

// 0x0052E620
bool Player::wallAhead(int32_t anyway) {
    if (m6C5 || m6C7)
        return false;
    if (!there(Object0070B728::sInstance, 0x00584BB0).flag(0xFA))   // 0x00537C3C
        return false;
    if (albw_f32_bits(m59C[3]) != kOne)
        return false;
    if (!anyway) {
        const PlayerPart604& moves = there(m604, 0x0052E67C);
        if (!(moves.ground.flags & 9) && moves.m168 == 0 && albw_fcmp_lo(m3DC[1], 0.0f))
            return false;
        if (gPlayerParts.nothingUnder(*this, m3D0, 1.0f, 1))
            return false;
    }
    const PlayerPart604& moves = there(m604, 0x0052E6CC);
    if ((moves.ground.m04 & 0x80) && moves.ground.kind == 0xC)
        return false;
    const PlayerContacts& found = there(m5F4, 0x0052E6EC);
    if (found.m3BAE != 1)
        return false;
    if (anyway)
        return true;
    float out[3];
    std::memcpy(out, found.m3B64, sizeof out);
    if (!albw_fcmp_eq(out[1], 0.0f)) {
        out[1] = 0.0f;
        vec3_normalize(out);
    }
    const float radius = (moves.ground.m04 & 2) && moves.ground.kind == 0xC ? 0.15f : 0.1f;
    float at[3];
    vec3_scale(at, out, 0.1f);
    vec3_add(at, at, found.m3B40);
    return !gPlayerParts.nothingUnder(*this, at, radius, 1);
}

// 0x001DCE44
bool Player::askWall(bool empty, int32_t anyway) {
    if (wallAhead(anyway)) {
        const PlayerContacts& found = *m5F4;
        RequestParams* const p = ask(m614, 0x67);
        if (!p)
            return false;
        for (int i = 0; i < 3; ++i) {
            p->putF(4 * i, found.m3B64[i]);
            p->putF(0xC + 4 * i, found.m3B40[i]);
        }
        p->put32(0x18, found.m3BA4);
    } else {
        if (albw_f32_bits(m59C[3]) == kOne || m5AC.m00[1] != 0)
            return false;
        if (there(m614, 0x0053F98C).asked() == 0x5F)
            return false;
        if (!ask(m614, empty ? 0x69 : 0x68))
            return false;
    }
    there(m618, 0x001DCF14).m30 = 0;
    return true;
}

// 0x002D12F8
void PlayerPart618::step() {
    std::memcpy(m20, place, sizeof m20);
    m2D = m2C;
    if (m30 != 0)
        --m30;
    else
        m2C = gPlayerParts.placeAsked(there(part, 0x0053F758), place);
}

// --- the gauge ---

// 0x002D3CD4. The original is also told whether he has the item 0x26, and doesn't look.
bool PlayerPart5F8::step(const WallWay& wall, bool out, bool still) {
    if (still)
        return false;
    if (int32_t(m20) > 0) {   // a tenth of the way, one at least
        const float before = m2C;
        float far = albw_f32_canon((m28 - before) * 0.1f);
        if (albw_fcmp_le(far, 0.0f))
            far = -far;
        if (albw_fcmp_lo(far, 1.0f))
            far = 1.0f;
        else if (albw_fcmp_gt(far, FLT_MAX))
            far = FLT_MAX;
        if (approach(m2C, m28, far)) {
            m20 = 0;
            start("SE_S_MAGIC_RECOVER_FIN");
        } else {
            m10 = albw_f32_canon(m10 + (m2C - before));
            hold("SE_S_MAGIC_RECOVER");
        }
        return false;
    }
    if (!wall.flat()) {
        if (m39) {
            m10 = albw_f32_canon(m10 - m14);
            if (!albw_fcmp_gt(m10, 0.0f))
                m10 = 0.0f;
            return false;
        }
        if (m1C != 0) {
            if (int32_t(m1C) > 0)
                --m1C;
            return false;
        }
        m10 = albw_f32_canon(m10 + 1.0f);
        if (albw_fcmp_lo(most(), m10))
            m10 = most();
        m18 = 0;
        return false;
    }
    bool isEmpty = false;
    if (wall.m00[1] == 0) {
        if (albw_fcmp_hi(m10, m14)) {
            m10 = albw_f32_canon(m10 - m14);
        } else if (out) {
            isEmpty = true;
            m10 = 0.0f;
        }
    }
    const float held = albw_fcmp_gt(m10, most()) ? most() : m10;
    const int32_t share = albw_f32_bits_s(albw_f32_canon(1.0f / most() * held));
    if (share <= 0x3DCCCCCD) {   // 0.1
        if ((m18 & 7) == 0)
            start("SE_S_MAGIC_WARNING_FAST");
    } else if (share <= 0x3E99999A) {   // 0.3
        if ((m18 & 0xF) == 0)
            start("SE_S_MAGIC_WARNING");
    }
    ++m18;
    return isEmpty;
}

// --- the stick ---

// 0x0054D04C
void PlayerPart5FC::read(const float stick[2], float& far, uint32_t& way, uint32_t& angle) const {
    if (m18 != 0) {
        far = 0.0f;
    } else {
        far = albw_f32_canon(__builtin_sqrtf(albw_vfp_mla(stick[0] * stick[0], stick[1], stick[1])));
        if (albw_f32_bits_s(far) > int32_t(kOne))
            far = 1.0f;
        if (m1C != 0 && m1C <= m20)
            far = albw_f32_canon(float(m20 - m1C) / float(m20) * far);
    }
    angle = sead::angleIdx(stick[0], stick[1]) + 0x40000000u;
    way = there(there(PlayCamera::sInstance, 0x0054D0E8).view, 0x0054D0EC).yaw + angle;
}

// 0x0031E324
void PlayerPart5FC::step(const WallWay& wall) {
    uint32_t steep, level;   // 0x00710DB4 and 0x00710DB8: 75 and 45 degrees
    std::memcpy(&steep, g_00710DA8 + 0xC, 4);
    std::memcpy(&level, g_00710DA8 + 0x10, 4);
    if (m18 != 0)
        --m18;
    if (m1C != 0)
        --m1C;
    m28 = 0.0f;
    const auto& pad = there(static_cast<const sead::ControllerBase*>(input), 0x0031E388);
    const float stick[2] = {albw_f32_canon(pad.leftStick[0] + m30), albw_f32_canon(pad.leftStick[1] + m34)};
    uint32_t angle = 0;
    if (!wall.flat()) {
        read(stick, m24, m2C, angle);
        return;
    }
    m24 = 0.0f;
    if (!albw_fcmp_eq(stick[0], 0.0f)) {
        read(stick, m24, m2C, angle);
        const uint32_t off = angle_size(int32_t(angle) < 0 ? angle + 0x40000000u : angle - 0x40000000u);   // from the level
        if (off >= steep)
            m24 = 0.0f;
        else if (off > level)
            m24 = albw_f32_canon(m24 * (float(steep) != float(level) ? (float(off) - float(steep)) / (float(level) - float(steep)) : 0.0f));
        const uint32_t along = sead::angleIdx(wall.m08[2], wall.m08[0]);
        if (!albw_fcmp_le(stick[0], 0.0f)) {
            m28 = m24;
            m2C = along + 0x40000000u;
        } else {
            m28 = -m24;
            m2C = along + 0xC0000000u;
        }
    }
    m30 = 0.0f;
    m34 = 0.0f;
}

// --- his weight ---

// 0x003426E4
void PlayerPart604::fall() {
    if (wall->flat()) {
        speed[1] = 0.0f;
        return;
    }
    const bool stands = (ground.flags & 1) && (!(ground.flags & 2) || (ground.flags & 4));
    speed[1] = albw_f32_canon(speed[1] - (stands ? 1.0f : m158[1]) * 0.025f);
    if (albw_f32_bits(speed[1]) >= 0xBF000000u)
        speed[1] = -0.5f;
}

// --- where he looks ---

// 0x001DD1D8
void Player::look() {
    LinkModel& body = there(model, m6BF ? 0x0053ECB4 : 0x0028C920);
    if (!m6BF) {
        body.lookAt(false, m3D0, 0.15f, 0.5f);
        return;
    }
    float at[3];
    std::memcpy(at, m70C, sizeof at);
    const float* const joint = reinterpret_cast<const float*>(gameSlotHost().jointMatrix88(&body));
    const float head[3] = {joint[3], joint[7], joint[11]};
    const float low = albw_f32_canon(head[1] + 0.25f);
    if (albw_fcmp_le(m70C[1], low))   // for the next frame: this one goes by what it was
        m70C[1] = low;
    float to[3];
    vec3_sub(to, at, head);
    float ahead[3];
    way_along(ahead, m3E8, __builtin_sqrtf(albw_vfp_mla(albw_vfp_mla(to[0] * to[0], to[1], to[1]), to[2], to[2])));
    ahead[1] = 0.0f;
    float held[3];
    gPlayerParts.holdWay(held, ahead, to, 1.0f, 0.87266463f, 0);   // 50 degrees
    vec3_add(at, held, head);
    body.lookAt(true, at, m718, 0.5f);
}

// 0x001DDDF0. It answers 0 whatever it does.
void Player::offerLook(const float place[3], uint32_t how, float pull) {
    if (place[0] != place[0] || place[1] != place[1] || place[2] != place[2])   // not numbers
        return;
    const player::StateMachine& machine = there(m614, 0x001DDE34);
    const int16_t state = machine.current;
    if (state == 2 || state == 7 || how == 0)
        return;
    const bool still = state == 0 || state == 0x31 || state == 0x32;
    if (how == 1 && (!still || machine.frames <= 15))
        return;
    if (how == 2 && !still && state != 1)
        return;
    if ((how == 1 || how == 2) && state == 0 && heartsLow(*this))
        return;

    const bool looks = m6BF != 0;
    float ahead[3], to[3];
    way_along(ahead, m3E8, 1.0f);
    ahead[1] = 0.0f;
    vec3_sub(to, place, m3D0);
    vec3_normalize(to);
    const float along = albw_vfp_mla(albw_vfp_mla(ahead[0] * to[0], ahead[1], to[1]), ahead[2], to[2]);
    if (albw_f32_bits(albw_f32_canon(along)) >= 0xBDB27EB6u)   // the cosine of 95 degrees and less
        return;
    m6BF = 1;
    if (looks) {
        const auto away = [this](const float at[3]) {
            const float x = at[0] - m3D0[0], z = at[2] - m3D0[2];
            return __builtin_sqrtf(albw_vfp_mla(x * x, z, z));
        };
        if (albw_fcmp_le(away(m70C), away(place)))
            return;
    }
    std::memcpy(m70C, place, sizeof m70C);
    m718 = pull;
}

// 0x001DCF58
void Player::runEffect() {
    const PlayerPart604& moves = there(m604, 0x001DCF74);
    const bool on = ((moves.ground.flags & 9) || moves.m168) && gPlayerParts.stateKind(*m614) != 8 && m614->current != 0x46;
    if (!on) {
        if (goesOn(run)) {
            run.entry->m3C = (run.entry->m3C & ~0x44u) | 8;
            run.entry->letSetGo();
        }
        return;
    }
    if (!goesOn(run))
        startIn(run, effects.m20, "Run");
}

// 0x001DDB70
void Player::splashIn(bool on, int32_t what) {
    if (!on) {
        if (splash.entry && splash.entry->number == splash.id)
            gEffectLinkParts.endEffect(*splash.entry);
        return;
    }
    if (goesOn(splash))
        return;
    if (what == 0xC)
        startIn(splash, effects.m20, "Splash");
    else if (what == 6)
        startIn(splash, effects.m20, "SplashSand");
}

// --- the frame ---

// 0x001DE420
void Player::calc() {
    if (m6BB) {
        gPlayerParts.stepMachine(there(m614, 0x00362838), m608, 1);
        return;
    }
    m71C = m3E8;
    if (m620 != 0) {
        const auto* const holds = dynamic_cast<const Actor007260D0*>(Object00706E20::find(Object00706E20::sInstance, m620));
        if (!holds || holds->m4F1 == 0)
            m620 = 0;
    }
    StateMachine& machine = there(m614, 0x00540048);
    if (machine.takesItems())
        for (ButtonSlot& slot : m694)
            slot.take();
    approach(m5AC.m04, m59C[3], 0.5f);

    const bool still = machine.gaugeStill();
    if (there(m5F8, 0x002D3CEC).step(m5AC, machine.gaugePutsOut(), still))
        askWall(true, 0);
    Object0070B728& events = *Object0070B728::sInstance;
    const bool busy = events.m44 != nullptr;
    there(m5FC, 0x0031E338).step(m5AC);
    PlayerPart604& moves = there(m604, 0x003426E4);
    moves.fall();
    moves.m158[1] = 1.0f;
    m59C[0] = m59C[1] = m59C[2] = 0.0f;
    look();

    gPlayerParts.stepMachine(machine, m608, busy);
    const bool flag2 = machine.stateFlag2();
    gPlayerParts.step(moves, flag2, machine.m20 == 8);
    there(m608, 0x00361C48).step();
    gPlayerParts.show(*this);
    there(m618, 0x002D12FC).step();
    if (m598 != 0 && m598 <= fewHearts(m599) && !events.m44 && m6C3 == 0)
        hold("SE_S_HART_WARNING");
    runEffect();
    machine.mBC[0xCD - 0xBC] = 1;
    gPlayerParts.updateCE(machine);

    // An event that has just taken him stops him, but for some states of going down.
    const bool had = m6C2 != 0;
    const bool taken = events.m44 && events.m44 != machine.parts[4];
    m6C2 = taken;
    const int16_t state = machine.current;
    const bool goesDown = events.m44 && events.m44 == machine.parts[2] &&
                          (state == 0x24 || state == 0x1A || (state >= 0x11 && state <= 0x14) || state == 0x18);
    if (!had && taken && !goesDown)
        m3DC[0] = m3DC[1] = m3DC[2] = 0.0f;
    m6BF = 0;
    m6C7 = 0;

    const Room& room = there(Object00709DF8::sInstance, 0x001DE88C).room;
    if ((room.kind == 0 && room.number == 0x2A) || (room.kind == 5 && room.number == 9) || (room.kind == 4 && room.number == 0xE) ||
        (room.kind == 2 && room.number == 0 && events.flag(0xF2)))
        machine.m7C = 1;
    else if (room.kind == 0x16 && room.number == 2)
        machine.mBC[0xCD - 0xBC] = 0;
}

}  // namespace player
}  // namespace albw
