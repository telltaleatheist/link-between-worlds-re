// An enemy's reactions to a hit (reactions.h): what they share, decompiled by hand. docs/enemies.md, "What the states share".
#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/app/engine_singleton.h"
#include "game/effect/effect_system.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "game/engine/euler_angles.h"
#include "game/engine/vec_math.h"
#include "game/sead/mathf.h"
#include "game/sound/sound_parts.h"

namespace albw {
namespace enemies {

ReactionParts gReactionParts = {
    [](const float[3], float*, uint32_t) -> uint32_t { notPorted(0x00392E48); },
    [](const Reactions::EffectHandle& handle) -> bool { return handle.goes(); },
    [](ActorEffects& effects, Reactions::EffectHandle& handle, const char* name) { handle.startIn(effects.m20, name); },
    [](PoolEntry40& effect, const float matrix[12]) { effect.place(matrix); },
    [](PoolEntry40& effect, const float place[3]) { effect.putAt(place); },
    [](Enemy& enemy, const char* name) { sound::startActorSound(&enemy, sead::SafeString(name), nullptr); },
    [](Enemy& enemy, const char* name, const Blow& blow) { enemy.playSoundAt(sead::SafeString(name), blow.place, nullptr); },
    [](Blow& blow, float height, const HitRecord& hit, const float* way, uint8_t a, uint32_t b) { blow.take(height, hit, way, a, b); },
    [](display::LightCtrl* light, uint32_t kind, const float place[3]) {
        if (!light)   // FIX (A): the original reads through null
            originalFaults(0x0026F4F0, "no first light: its state read through null");
        light->start(uint8_t(kind), place);
    },
    [](const float place[3], uint8_t which) { Object70BB18::flashSword(place, which); },
    [](Reactions& r) -> uint32_t { return r.startFall(1, nullptr, 0, 0); },
    [](Reactions& r, const Blow& blow, int32_t a, int32_t b) { r.takeBlow(blow, a, b); },
    [](Enemy& enemy) { enemy.hurtNoOne(); },
    [](Enemy& enemy) { enemy.hurtAgain(); },
    [](Enemy& enemy, int32_t which, int32_t frames, int32_t always) { enemy.playOnce(which, frames, always); },
    [](Enemy& enemy) { enemy.poseNow(); },
    [](Enemy& enemy, int32_t which) { enemy.colorModels(which); },
    [](Enemy& enemy, float* speed) { enemy.call4FB0D8(speed); },
};

namespace {

// Where Link is (0x00520FC0, and the same read in place). FIX (A): with no object the original reads through null, at `pc`.
const float* linkPlace(uint32_t pc) {
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(pc, "no object at 0x0070FB60: where Link is read through null");
    return link->m1C;
}

// The reactions of an enemy, for what is asked of it from outside. FIX (A): without any the original writes through null, at `pc`.
Reactions& reactionsOf(Enemy& enemy, uint32_t pc) {
    if (!enemy.reactions)
        originalFaults(pc, "an enemy with no reactions: written through null");
    return *enemy.reactions;
}

// FIX (A): with no light singleton the original reads through null, at `pc`.
display::LightCtrl* firstLight(uint32_t pc) {
    const Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)
        originalFaults(pc, "no light singleton: its first light read through null");
    return lights->lights[0];
}

// 0x0014FAE0: the light's kind 5 at `place`.
void flashBlow(const float place[3]) { gReactionParts.flash(firstLight(0x0014FAF0), 5, place); }

// 0x0014FC2C: its kind 0 or 1; nothing for another.
void flashSword(const float place[3], uint8_t which) {
    if (which == 0)
        gReactionParts.flash(firstLight(0x0014FC5C), 0, place);
    else if (which == 1)
        gReactionParts.flash(firstLight(0x0014FC50), 1, place);
}

// An effect called for into a handle of the caller's, and whether the handle then has one.
PoolEntry40* effectOf(const Reactions::EffectHandle& handle) {
    return handle.own() ? handle.entry : nullptr;
}

// An effect by `name` of the enemy's, placed at `place` turned by `angle` about y (0x0049216C).
void effectTurned(Enemy& enemy, const char* name, uint32_t angle, const float place[3]) {
    Reactions::EffectHandle handle;
    gReactionParts.playKept(enemy.effects, handle, name);
    const uint32_t angles[3] = {0, angle, 0};
    float matrix[12];
    mtx34_from_euler_pitch_y_translation(gameTables().sinCos, matrix, angles, place);
    if (PoolEntry40* const effect = effectOf(handle))
        gReactionParts.placeEffect(*effect, matrix);
}

}  // namespace

// 0x0058A77C
float Enemy::heightFor(int32_t weapon) const {
    switch (weapon) {
    case 5:
    case 8:
    case 9:
    case 12:
    case 13:
    case 14:
    case 31:
        return linkPlace(0x0058A7C4)[1] + m798;
    default:
        return m3D0[1] + m798;
    }
}

// 0x002ABD44
void Reactions::startNone() {
    enemy->m5A0 |= 1;
    blow.element = 0;
    blow.m2A = enemy->m5A0 & 0x80 ? 0 : 1;
    enemy->m5A0 |= 0x80;
    enemy->slot60(kNone, blow);
    enemy->m89C = 0;
}

// 0x002AB92C
void Reactions::endNone(int32_t) { enemy->slot64(kNone, blow); }

// 0x002AB248
uint32_t Reactions::call2AB248(const float place[3], float* deep, uint32_t a) {
    float height = 0.0f;
    const uint32_t kind = gReactionParts.waterAt(place, &height, a);
    if (deep)
        *deep = height - place[1];
    return kind < 5 ? kind : 4;
}

// 0x002AB2D8
uint32_t Reactions::isHeldOff(const uint16_t& weapons, int32_t weapon) {
    static const struct {
        uint16_t bit;
        uint8_t weapon;
    } kBits[] = {{1, 5},     {2, 6},     {0x80, 13},   {0x20, 8},    {0x1000, 10}, {4, 7},      {0x10, 0},   {0x100, 3},
                 {0x200, 1}, {0x400, 14}, {0x40, 11},  {8, 9},       {0x800, 15},  {0x2000, 16}, {0x4000, 31}};
    for (const auto& row : kBits)
        if (weapons & row.bit && weapon == row.weapon)
            return 1;
    return 0;
}

// 0x002AB3E0: while it is stunned. `m274`, how strong that shows, rises over the first 0.15 of it and falls over the last 0.3; by it
// the enemy turns (a turn a second at full) and leans (by `m77E` degrees, 10 when that is below 0). The two marks are compared as the
// float's bits, signed.
void Reactions::call2AB3E0() {
    if (m268.now >= m268.limit)
        return;
    if (call2B1470())
        return;
    const uint32_t limit = m268.limit;
    const float total = float(limit);
    float done = 0.0f;
    if (limit != 0 && m268.now != 0)
        done = limit <= m268.now ? 1.0f : float(m268.now) * m268.step;
    const int8_t degrees = int8_t(enemy->m77E);
    const float lean = float(degrees >= 0 ? int32_t(degrees) * 0x00B60B60 : 0x071C71C0);
    if (albw_f32_bits_s(done) < albw_f32_bits_s(0.15f)) {
        int32_t frames = albw_f32_to_s32((0.15f - done) * total);
        if (frames <= 1)
            frames = 1;
        m274 = albw_vfp_mla(m274, 1.0f - m274, 1.0f / float(frames));
    } else if (albw_f32_bits_s(0.7f) >= albw_f32_bits_s(done)) {
        m274 = 1.0f;
    } else {
        int32_t frames = albw_f32_to_s32((1.0f - done) * total);
        if (frames <= 1)
            frames = 1;
        m274 = albw_vfp_mla(m274, 0.0f - m274, 1.0f / float(frames));
    }
    m278 = int32_t(uint32_t(m278) - uint32_t(albw_f32_to_s32(m274 * albw_f32_from_bits(0x4C888888u))));   // 1/60 of a turn
    m27C = albw_f32_to_s32(m274 * lean);
    if (m268.now < m268.limit)
        ++m268.now;
    if (enemy->mode != 2 && enemy->m59C & 0x10 && enemy->m77F == 0) {
        // 0x004F8964, with 0x004F898C's 0.12: it falls faster, to 0.2 a frame.
        float speed = m3C[1] - 0.12f;
        if (-0.2f > speed)
            speed = -0.2f;
        m3C[1] = speed;
        gReactionParts.fallSpeed(*enemy, &m3C[1]);
    }
    if (m268.now >= m268.limit)
        call2ABDB0(0);
    else
        gReactionParts.sound(*enemy, "SE_EN_FAINT");
}

// 0x002ABDB0
void Reactions::call2ABDB0(int32_t a) {
    m268 = {0, 0, 0.0f};
    m274 = 0.0f;
    m278 = 0;
    m27C = 0;
    if (a)
        gReactionParts.hurtAgain(*enemy);
}

// 0x002ABDE8
bool Reactions::start(uint32_t reaction, const HitRecord* hit, const float* way, uint8_t a, uint32_t b, int32_t now) {
    const uint8_t runs = uint8_t(state.current);
    if (reaction == 0) {
        if (runs == 0)
            return false;
        state.changeState(0);
        return true;
    }
    if (now == 0) {
        if (reaction >= kStates)
            return false;
        // From the falls on a state takes no other, and AttackBack is taken over the states up to it alone.
        if (runs != 0 && (runs >= kFall || (reaction == kAttackBack && runs > kAttackBack)))
            return false;
    }
    if (!hit)   // FIX (A): the original reads through null
        originalFaults(0x002ABE88, "a reaction started by no hit: read through null");
    gReactionParts.takeHit(blowNow, enemy->heightFor(int8_t(hit->hit.m1)), *hit, way, a, b);
    if (reaction >= kStates)   // FIX (A): docs/fixes.md
        originalFaults(0x00662538, "a reaction that is none of the 33 started: its function read outside the tables");
    state.changeState(int8_t(reaction));
    return true;
}

// 0x002ABEC8
void Reactions::playDamageSounds(Enemy& enemy, const Blow& blow) {
    const int8_t weapon = int8_t(blow.weapon), element = int8_t(blow.element);
    const char* name = "SE_EN_DAMAGE";
    if (weapon == 1 || element == 1)
        name = "SE_EN_DAMAGE_FIRE";
    else if (weapon == 11)
        name = "SE_EN_DAMAGE_TORNADE";
    else if (weapon == 2)
        name = "SE_EN_DAMAGE_ICE";
    gReactionParts.soundOfBlow(enemy, name, blow);
}

// 0x002AC2D4: the first is stopped at once; the other two's particles are told to fade.
void Reactions::stopEffects() {
    if (gReactionParts.effectAlive(effects[0])) {
        if (PoolEntry40* const effect = effectOf(effects[0])) {
            effect->m3C = (effect->m3C & ~0x44u) | 8;
            effect->letSetGo();
        }
    }
    for (int i = 1; i < 3; ++i) {
        if (!gReactionParts.effectAlive(effects[i]))
            continue;
        if (PoolEntry40* const effect = effectOf(effects[i])) {
            effect::Slot288* const set = effect->set;
            if (set && effect->id == set->generation && set->liveEmitters > 0)
                set->fades = 1;
            effect->m3C = (effect->m3C & ~4u) | 8;
        }
    }
}

// 0x002AC858
void Reactions::call2AC858(float a) {
    float push[3] = {m3C[0], 0.0f, m3C[2]};
    vec3_normalize(push);
    const float* const wall = enemy->m590;
    for (int i = 0; i < 3; i += 2) {
        if (!(push[i] * wall[i] < 0.0f))
            continue;
        const float into = albw_fcmp_le(wall[i], 0.0f) ? -wall[i] : wall[i];
        m3C[i] *= albw_vfp_mla(a, 1.0f - a, 1.0f - into);
    }
}

// 0x002ACC68
bool Reactions::isInWater(const float place[3]) { return call2AB248(place, nullptr, 0) != 4; }

// 0x002ACC88
void Reactions::showBlow(const Blow& blow) {
    const float place[3] = {blow.place[0], blow.place[1], blow.place[2]};
    const bool marked = blow.m27 != 0;
    switch (int8_t(blow.weapon)) {
    case 0:
    case 8:
        if (blow.element != 1 && marked)
            flashBlow(place);
        break;
    case 5:
    case 16:
        if (marked)
            flashSword(place, blow.m28);
        else
            gReactionParts.flashRebound(place, blow.m28);
        break;
    default:
        break;
    }
}

// 0x002ACD14
void Reactions::call2ACD14(int32_t a, int32_t b) {
    if (enemy->mode == 5)
        b = 0;
    if ((enemy->mode == 0 || enemy->mode == 5) && uint32_t(uint8_t(state.current)) - uint32_t(kFall) > 7u)
        gReactionParts.fallSpeed(*enemy, &m3C[1]);
    if (m28.now >= m28.limit) {
        if (a && gReactionParts.fall(*this))
            return;
        if (b) {
            state.changeState(kComeback);
        } else {
            blow.clear();
            state.changeState(kNone);
        }
    } else if (m38 & 8) {
        enemy->m5A0 |= 0x04000000;
    }
    call2AB3E0();
}

// 0x002ACDFC, which runs on into 0x002ACE00
uint32_t Reactions::call2ACDFC() { return call2ACE00(); }

// 0x002ACE00
uint32_t Reactions::call2ACE00() { return 0xB4; }

// 0x002AD550
void Reactions::startStun(int32_t frames, int32_t a) {
    if (gReactionParts.effectAlive(effects[0]))
        return;
    gReactionParts.playKept(enemy->effects, effects[0], "ReactStun");
    const float step = frames ? 1.0f / float(uint32_t(frames)) : 0.0f;
    m268 = {0, uint32_t(frames), step};
    m274 = 0.0f;
    m278 = 0;
    m27C = 0;
    if (frames) {
        if (int8_t(enemy->m77D) >= 0)
            gReactionParts.playOnce(*enemy, int8_t(enemy->m77D), -1, 1);
        gReactionParts.hurtNoOne(*enemy);
        enemy->set4CC4FB024();
    }
    if (a)
        enemy->m73C = {0, uint32_t(frames), step};
}

// 0x002AD658
void Reactions::tellEnd(uint32_t reaction, uint32_t, uint8_t weapon, uint8_t element, int32_t b) {
    Blow told = blow;
    told.element = element;
    told.weapon = weapon;
    enemy->slot64(reaction, told);
    if (b)
        gReactionParts.colorModels(*enemy, 1);
}

// 0x002ADE0C: with no life left and weapon 0 it stays where it is, as it is.
void Reactions::takeLife(int32_t weapon) {
    const bool dead = enemy->life <= 0 && weapon == 0;
    if (!dead)
        m48[0] = m48[1] = m48[2] = 1.0f;
    m3C[0] = m3C[1] = m3C[2] = 0.0f;
    m6C = 0;
    m68 = 0;
    if (!dead)
        m70[0] = m70[1] = m70[2] = 0.0f;   // 0x007A9260: sead's zero vector
    if (enemy->m658.now >= enemy->m658.limit)
        stopEffects();
    m38 = 0;
    if (!dead)
        enemy->m59C = m3A & 0x10 ? enemy->m59C | 0x800u : enemy->m59C & ~0x800u;
    if (enemy->life > 0)
        enemy->m4CC = m88;
    else
        enemy->set4CC4FB024();
    enemy->m5A0 = (enemy->m5A0 & ~0xC0000000u) | 0x2000u;
    enemy->m58C = m8C;
    if (!dead)
        enemy->heightFromAbove = mA0;
    call2ABDB0(1);
}

// 0x002ADFE4
void Reactions::tellStart(uint32_t reaction, uint8_t weapon, uint8_t element, uint32_t a) {
    Blow told = blow;
    told.weapon = weapon;
    told.element = element;
    told.m2A = enemy->m5A0 & 0x80 ? 0 : 1;
    enemy->m5A0 |= 0x80;
    enemy->slot60(reaction, told);
    if (reaction == 0)
        enemy->m89C = 0;
    else if (enemy->life <= 0)
        enemy->m89C = 1;
    gReactionParts.takeBlow(*this, told, 1, int32_t(a));
    m88 = enemy->m4CC;
    m8C = enemy->m58C;
}

// 0x002AE594, with 0x0058A378 inline: at the blow's place, at the height noted in it, turned as its `m18` goes.
void Reactions::showHit(Enemy& enemy, const Blow& blow) {
    const float place[3] = {blow.place[0], blow.m2C, blow.place[2]};
    effectTurned(enemy, "ReactStab", sead::angleIdx(blow.m18[2], blow.m18[0]), place);
}

// 0x002AE620
void Reactions::showHitAt(Enemy& enemy, const Blow& blow, const float* over) {
    const float* const link = linkPlace(0x002AE640);
    float place[3] = {blow.place[0], blow.m2C, blow.place[2]};
    if (over) {
        place[0] = over[0];
        place[2] = over[2];
    }
    float way[3];
    vec3_sub(way, link, place);
    way[1] = 0.0f;
    vec3_normalize(way);
    effectTurned(enemy, "ReactCut", sead::angleIdx(way[2], way[0]), place);
}

// 0x002AE72C
void Reactions::showGuard(Enemy& enemy, const float place[3]) {
    EffectHandle handle;
    gReactionParts.playKept(enemy.effects, handle, "ReactInvalid");
    if (PoolEntry40* const effect = effectOf(handle))
        gReactionParts.placeEffectAt(*effect, place);
}

// 0x002AE780
void Reactions::begin() {
    blow = blowNow;
    m24 = 0;
    if (state.previous != 0 && uint8_t(state.current) == kHammerFlatDie)   // after anything but None
        m3A |= 1;
    else
        m3A &= uint8_t(~1u);
    m38 = blow.m27 ? 8 : 0;
    m6C = 0;
    m68 = 0;
    m70[0] = m70[1] = m70[2] = 0.0f;   // 0x007A9260: sead's zero vector
    m28 = {0, 0, 0.0f};
    m2C0 = 0;
    m90 = enemy->m3E8;
    const float* const link = linkPlace(0x00520FC8);
    for (int i = 0; i < 3; ++i)
        m94[i] = link[i];
    mA0 = enemy->heightFromAbove;
    call2AED24();
    enemy->m5A0 &= ~0x2000u;
    m3A = uint8_t(enemy->m59C & 0x800 ? m3A | 0x10 : m3A & ~0x10);
    enemy->m5A0 = (enemy->m5A0 | 0x40000000u) & ~0x80000000u;
    if (blow.weapon == 8)
        enemy->m6E8 = {0, 90, 1.0f / 90.0f};
}

// 0x002AED24
void Reactions::call2AED24() {
    mA4 = enemy->m853 == 0 && enemy->mode != 5 && enemy->m73C.now < enemy->m73C.limit ? 1 : 0;
}

// 0x002AED68, which runs on into 0x002AED70
void Reactions::set2AED68(Enemy& enemy, uint16_t to) { reactionsOf(enemy, 0x002AED74).set2AED70(to); }

// 0x002AF530
void Reactions::showGuarded(Enemy& enemy, const float place[3], int32_t weapon) {
    float at[3] = {place[0], place[1], place[2]};
    at[1] = enemy.heightFor(weapon);
    showGuard(enemy, at);
}

// 0x002AF5FC, which runs on into 0x002AF604
void Reactions::set2AF5FC(Enemy& enemy, uint16_t a, int32_t b) { reactionsOf(enemy, 0x002AF60C).set2AF604(a, b); }

// 0x002AF830; 0x002AF82C runs on into it
const Color& Reactions::tintFirst() {
    static constexpr Color kTint{0xFF, 0x7F, 0x3F, 0x7F};   // 0x0070AEE8
    return kTint;
}

// 0x002AF840; 0x002AF83C runs on into it
const Color& Reactions::tintSecond() {
    static constexpr Color kTint{0xFF, 0xFF, 0xCC, 0x93};   // 0x0070AEEC
    return kTint;
}

// 0x002AFEC4, which runs on into 0x002AFECC
void Reactions::set2AFEC4(Enemy& enemy, int32_t a, int32_t b) { reactionsOf(enemy, 0x002AFEDC).set2AFECC(a, b); }

// 0x002B05F0: the start the knocked back states share. IceKnockBack by the weapons 2, 18, 19 or 31
// leaves it tinted, and by another takes the tint off.
void Reactions::startAsBlow(int32_t reaction, int32_t weapon) {
    if (enemy->mode == 5)
        for (int i = 0; i < 3; ++i)
            enemy->m3DC[i] = m3C[i];
    takeLife(weapon);
    enemy->m655 = enemy->m654;
    gReactionParts.hurtAgain(*enemy);
    int32_t color = 1;
    if (reaction == kIceKnockBack && (weapon == 0x12 || weapon == 0x13 || weapon == 2 || weapon == 0x1F)) {
        enemy->tint();
        color = 0;
    } else if (reaction == kIceKnockBack) {
        enemy->untint();
    }
    tellEnd(uint32_t(reaction), uint32_t(weapon), blow.weapon, blow.element, color);
}

// 0x002B06B8
void Reactions::set2B06B8(float a, float b, uint8_t c, uint8_t d, int32_t e, int32_t f, uint8_t g, uint16_t h) {
    m1F4.m51 = c;
    m1F4.m54 = e >= 0 ? uint8_t(e) : 4;
    m1F4.m52 = d;
    m1F4.m60 |= h;
    m1F4.m53 = f > 0 ? uint8_t(f) : 12;
    m1F4.m56 = g;
    m1F4.m58 = albw_fcmp_lt(a, 0.0f) ? 0.3f : a;   // a NaN is taken as less than 0
    m1F4.m5C = albw_fcmp_lt(b, 0.0f) ? 0.0f : b;
    m1F4.m57 = m1F4.m54 == 0 ? 1 : 0;
}

// 0x002B1440, which runs on into 0x002B1448
void Reactions::set2B1440(Enemy& enemy, int32_t a, uint16_t b, uint8_t c) { reactionsOf(enemy, 0x002B1454).set2B1448(a, b, c); }

// 0x002B1470: the fall is looked for every fourth frame, and at once in IceFreeze, in some rooms, and for mode 5.
uint32_t Reactions::call2B1470() {
    if (enemy->m5A0 & 0x400000)
        return 0;
    const EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)   // FIX (A): the original reads through null
        originalFaults(0x002B148C, "no engine singleton at 0x00712468: the frame count read through null");
    if ((engine->m10 & 3) != 2 && uint8_t(state.current) != kIceFreeze && !(enemy->m59C & 0x80000000u) && !enemy->m8B5 && !enemy->m8B8 &&
        !enemy->m89D && enemy->mode != 5)
        return 0;
    return gReactionParts.fall(*this) ? 1 : 0;
}

// 0x002B1510, which falls into 0x002B1514
void Reactions::showCut(Enemy& enemy, const float place[3], float by) {
    const float* const link = linkPlace(0x002B153C);
    float at[3] = {place[0], place[1] + 1.0f, place[2]};
    float way[3];
    vec3_sub(way, link, at);
    way[1] = 0.0f;
    vec3_normalize(way);
    float step[3];
    vec3_scale(step, way, by);
    vec3_add(at, at, step);
    effectTurned(enemy, "ReactCut", sead::angleIdx(way[2], way[0]), at);
}

// 0x002B1644: the end the knocked back states share.
void Reactions::endAsBlow(uint32_t a, uint32_t weapon) {
    if (m64) {
        m64 = 0;
        gReactionParts.poseNow(*enemy);
        enemy->m59C &= ~1u;
        enemy->parts.showModels(0);
        enemy->m59C &= ~2u;
        enemy->parts.showShadows(0);
    }
    takeLife(int32_t(weapon));
    gReactionParts.hurtNoOne(*enemy);
    enemy->m655 = enemy->m654;
    tellEnd(a, weapon, blow.weapon, blow.element, 1);
}

// 0x002B1FB4, which runs on into 0x002B1FBC
void Reactions::set2B1FB4(Enemy& enemy, int32_t a, uint16_t b) { reactionsOf(enemy, 0x002B1FC4).set2B1FBC(a, b); }

// 0x002B1FDC, which runs on into 0x002B1FE4
void Reactions::set2B1FDC(Enemy& enemy, int32_t a) { reactionsOf(enemy, 0x002B1FEC).set2B1FE4(a); }

// 0x002B1FE4
void Reactions::set2B1FE4(int32_t a) { m1F4.m55 = a < 0 ? 2 : uint8_t(a); }

// 0x002B1FF4, which runs on into 0x002B1FFC
void Reactions::set2B1FF4(Enemy& enemy, int32_t a) { reactionsOf(enemy, 0x002B2004).set2B1FFC(a); }

// 0x002B200C, which runs on into 0x002B2010
uint32_t Reactions::call2B200C() { return number2B2010(); }

// 0x002B2018
bool Reactions::runState() {
    if (m3A & 1)
        state.executeState(0x002B2064);
    m3A |= 1;
    return state.current != 0;
}

}  // namespace enemies
}  // namespace albw
