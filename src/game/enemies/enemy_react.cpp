// An enemy (enemy.h): which reaction a hit gives, and which way (docs/enemies.md, "Which reaction a hit gives"), decompiled by hand.
#include "game/enemies/enemy_react.h"

#include "crt/arm_arith.h"
#include "game/collision/shape.h"
#include "game/common/float_leaves.h"
#include "game/common/object_0070bb18.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/link_read.h"
#include "game/engine/vec_math.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "game/graphics/render_singleton.h"

namespace albw {
namespace enemies {

using links::there;

ReactParts gReactParts = {
    [](Enemy& enemy, const float place[3], int32_t weapon) { Reactions::showGuarded(enemy, place, weapon); },
    [](Reactions& reactions) { reactions.stopEffects(); },
    [](Blow& blow, float m2C, const HitRecord& hit, const float way[3], uint8_t m27, uint32_t m34) { blow.take(m2C, hit, way, m27, m34); },
    [](Reactions& reactions, const Blow& blow, int32_t a, int32_t b) { reactions.takeBlow(blow, a, b); },
    [](Enemy& enemy) { enemy.stopHurting(); },
    [](Actor006F64F4& actor, const char* name, const float place[3]) {
        const float at[3] = {place[0], place[1], place[2]};
        actor.playSoundAt(sead::SafeString(name), at, nullptr);
    },
};

namespace {

// The kinds of hit (hitWeaponName).
enum Weapon : int32_t {
    kObject, kFirePillar, kIcePillar, kMagic, kShield, kSword, kSwordBeam, kArrow, kHammer, kHookshot, kBoomerang, kTornado, kShockWave,
    kLamp, kNet, kBomb, kBomber, kBody,
    kStun = 18,   // past the eighteen
    kNothing = 0x1F,
};
enum Element : int32_t { kFire = 1, kSand, kIce };

// The lists of targets a hit can come from (kTargetLists).
constexpr uint32_t kFromEnemyItem = 3, kFromPlayerItem = 12;

// Of the enemy's m59C.
constexpr uint32_t kNoLaunch = 0x20000, kNoStun = 0x40000, kSpecialDeath = 0x8000000, kNotHeld = 0x20000000;
// Of its m5A0: it is frozen, its models tinted.
constexpr uint32_t kFrozen = 0x200000;

constexpr int16_t kOverkill = -4;   // life left, at most, for the special death

uint32_t sword(const HitRecord& hit) { return hit.m38 >> 26 & 3; }
uint32_t part(const HitRecord& hit) { return hit.m38 >> 28; }

void run(Counter& counter, uint32_t frames) {
    counter.now = 0;
    counter.limit = frames;
    counter.step = frames != 0 ? 1.0f / float(frames) : 0.0f;
}

// `b` to `a`, level and one long.
void level(float out[3], const float a[3], const float b[3]) {
    vec3_sub(out, a, b);
    out[1] = 0.0f;
    vec3_normalize(out);
}

// `way` and as much more of `more` as `times` says, one long.
void both(float out[3], const float way[3], const float more[3], float times) {
    float scaled[3];
    vec3_scale(scaled, more, times);
    vec3_add(out, way, scaled);
    vec3_normalize(out);
}

}  // namespace

// 0x004F9880
void Enemy::reflectSound(int32_t weapon, Actor006F64F4* actor, const float place[3], int32_t a) {
    const char* name;
    if (a != 0) {
        name = weapon == kHookshot ? "SE_HookShot_REFLECT" : weapon == kBoomerang ? "SE_Boomerang_REFLECT" : nullptr;
    } else {
        name = weapon == kSword ? "SE_EN_REFLECT_SWORD" : weapon == kHammer ? "SE_EN_REFLECT_HAMMER" : weapon == kNet ? "SE_EN_REFLECT_NET" : nullptr;
    }
    if (name)
        gReactParts.sound(*actor, name, place);
}

// 0x004FA174. FIX (A), here and below: what isn't there is read through null in the original.
void Enemy::wayOf(float out[3], const float place[3], const HitRecord* hit, uint32_t reaction, uint32_t list, const float from[3], int32_t weapon,
                  uint32_t part) {
    const Object0070FB60& link = there(Object0070FB60::sInstance, 0x004FA1B4);
    const auto fromLink = [&](float v[3]) { level(v, place, &there(link.m1C, 0x00115C74)); };
    const auto ahead = [&](float v[3], uint32_t at) {   // the way Link looks
        way_along(v, there(link.m24, at), 1.0f);
        v[1] = 0.0f;
    };
    switch (reaction) {
    case Reactions::kHammerShockFreeze:
    case Reactions::kLaunch:
    case Reactions::kSinkingSand:
    case Reactions::kIceFreeze:
    case Reactions::kFall:
    case Reactions::kFallNoStruggle:
    case Reactions::kFallToWater:
    case Reactions::kFallToWaterNoStruggle:
    case Reactions::kFallToLava:
    case Reactions::kFallToLavaNoStruggle:
    case Reactions::kFallToSinkingSand:
    case Reactions::kFallToSinkingSandNoStruggle:
        out[0] = out[1] = out[2] = 0.0f;
        return;
    case Reactions::kBoomerangHookshotFreeze:
    case Reactions::kSandRodFaint:
    case Reactions::kDalianFaint:
    case Reactions::kDrinkPurple:
        fromLink(out);
        return;
    case Reactions::kZeroKnockBack:
    case Reactions::kSmallKnockBack:
    case Reactions::kKnockBack:
    case Reactions::kBigKnockBack:
    case Reactions::kIceKnockBack:
    case Reactions::kSpecialDieKnockBack:
        break;
    default:
        level(out, place, from);
        return;
    }
    float looks[3], away[3];
    if (reaction == Reactions::kIceKnockBack) {
        ahead(looks, 0x004FA2A0);
        fromLink(away);
        both(out, looks, away, 1.25f);
        return;
    }
    if (weapon == kSword && part == 3) {
        ahead(looks, 0x004FA354);
        level(away, place, from);
        both(out, looks, away, 2.0f);
        return;
    }
    if (weapon == kHookshot || weapon == kBoomerang) {
        fromLink(out);
        return;
    }
    if (weapon == kBomb) {
        level(out, place, from);
        return;
    }
    if (list == kFromPlayerItem || list == kFromEnemyItem) {
        const float* const way = there(hit, 0x004FA458).hit.way;
        if (!(way[0] == 0.0f && way[2] == 0.0f)) {
            float along[3] = {way[0], 0.0f, way[2]};
            vec3_normalize(along);
            level(away, place, from);
            both(out, away, along, 2.5f);
            return;
        }
        if (list == kFromEnemyItem) {
            level(out, place, from);
            return;
        }
    }
    ahead(looks, 0x004FA488);
    fromLink(away);
    both(out, looks, away, 2.0f);
}

// 0x004FB4FC
uint32_t Enemy::reactionTo(const HitRecord& hit, int32_t) {
    using R = Reactions;
    if (hit.m00 == 0)
        return R::kNone;
    const uint32_t damage = hit.hit.m10;
    const auto frozen = [this] { return (m5A0 & kFrozen) != 0; };
    const auto iced = [&] { return damage == 0 ? R::kSmallKnockBack : m895 == 2 ? R::kIceFreeze : R::kIceKnockBack; };
    uint32_t reaction = R::kNone;
    switch (int8_t(hit.hit.m1)) {
    case kFirePillar:
        reaction = R::kLaunch;
        break;
    case kIcePillar:
        reaction = iced();
        break;
    case kMagic:
        if (hit.hit.m3 == kFire) {
            reaction = R::kLaunch;
        } else if (hit.hit.m3 == kSand) {   // whatever of it can be seen
            const float middle[3] = {m3D0[0], m3D0[1] + wallRadiusWanted, m3D0[2]};
            if ((frozen() && damage == 0) || !display::RenderSingleton::ballInView(display::RenderSingleton::sInstance, middle, wallRadiusWanted))
                return R::kNone;
            reaction = R::kSandRodFaint;
        } else {
            reaction = R::kSmallKnockBack;
        }
        break;
    case kShield:
    case kBody:
        break;
    case kSword: {
        const uint32_t p = part(hit);
        if (p == 0 && damage != 0 && (m59C & kSpecialDeath) && sword(hit) != 0 && lifeMost <= lifeBefore && life <= kOverkill)
            reaction = R::kSpecialDieKnockBack;
        else
            reaction = step_index(damage != 0 ? R::kKnockBack : R::kSmallKnockBack, p == 1 ? -1 : p == 2 || p == 4 ? 1 : 0, 0);
        break;
    }
    case kHammer:
        if (damage == 0)
            reaction = R::kKnockBack;
        else if (m848 != 0 || mode == 5 || life > 0 || m894 == 4)
            reaction = R::kBigKnockBack;
        else
            reaction = m894 == 0 ? R::kHammerFlatDie : R::kHammerBreak;
        break;
    case kHookshot:
    case kBoomerang: {
        if (life <= 0) {
            reaction = R::kSmallKnockBack;
            break;
        }
        bool guards = frozen();
        if (guards) {
            if (damage != 0) {
                reaction = R::kKnockBack;
                break;
            }
        } else {
            const Shape* const shape = m4B5 != 0 ? hittingShape2 : hittingShape;
            const uint32_t surface = shape ? uint32_t(shape->flags & 0x7E0) >> 5 : 0;
            const bool hard = surface == 5 || surface == 7 || surface == 9;
            if (!hard && damage == 0)
                guards = there(reactions, 0x004FB71C).state.current == R::kBoomerangHookshotFreeze;
            if (!guards) {
                reaction = hard || (damage != 0 && (m59C & kNotHeld)) ? R::kSmallKnockBack : R::kBoomerangHookshotFreeze;
                break;
            }
        }
        gReactParts.showGuarded(*this, hit.place, int8_t(hit.hit.m1));
        if (hit.hit.m1 == kSword)
            Object70BB18::flashSword(hit.place, sword(hit));
        reflectSound(int8_t(hit.hit.m1), this, m3D0, 1);
        waitAfter(int8_t(hit.hit.m1), int8_t(hit.hit.m3));
        break;
    }
    case kTornado:
        if (!frozen() || damage != 0)
            reaction = R::kTornadoFreeze;
        break;
    case kShockWave:
        if (mode != 2 && mode != 3 && (!frozen() || damage != 0))
            reaction = R::kHammerShockFreeze;
        break;
    case kLamp:
        reaction = R::kSmallKnockBack;
        break;
    case kNet:
        reaction = damage >= 8 ? R::kKnockBack : R::kSmallKnockBack;
        break;
    case kBomb:
        reaction = R::kBigKnockBack;
        break;
    case kBomber:
        reaction = R::kDrinkPurple;
        break;
    case kStun:
        if (!frozen())
            reaction = R::kDalianFaint;
        else if (damage != 0)
            reaction = R::kSmallKnockBack;
        break;
    default:   // a thing thrown, a sword's beam, an arrow, and what is past the kinds
        if (hit.hit.m1 == kObject && hit.hit.m3 == kIce)
            reaction = iced();
        else
            reaction = damage != 0 ? R::kKnockBack : R::kSmallKnockBack;
        break;
    }

    if (frozen() && life <= 0 && reaction != R::kIceKnockBack)
        return R::kIceBreak;
    if (reaction == R::kIceKnockBack && mode == 5)
        return R::kIceFreeze;
    if (reaction == R::kLaunch && mode != 5 && ((mode != 0 && mode != 4) || damage == 0 || life > 0))
        reaction = R::kKnockBack;
    if ((m59C & kNoStun) && reaction >= R::kHammerShockFreeze && reaction <= R::kShadowLinkFaint)
        reaction = R::kSmallKnockBack;
    if ((m59C & kNoLaunch) && (reaction == R::kLaunch || reaction == R::kTornadoFreeze || reaction == R::kHammerShockFreeze))
        reaction = R::kSmallKnockBack;
    return reaction;
}

// 0x004FBA3C
void Enemy::waitAfter(int32_t weapon, int32_t element) {
    constexpr uint32_t kUsual = 22;
    const auto own = [](int16_t frames) { return frames < 0 ? kUsual : uint32_t(frames); };
    switch (element) {
    case kFire: run(m6B8, 22); return;
    case kIce: run(m6C4, 50); return;
    case kSand: run(m724, 45); return;
    default: break;
    }
    switch (weapon) {
    case kFirePillar: run(m6B8, 22); break;
    case kIcePillar: run(m6C4, 50); break;
    case kSword:
        run(m67C, 60);
        run(m688, own(m786));
        run(m6A0, 32);
        run(m694, own(m788));
        break;
    case kSwordBeam: run(m6AC, 30); break;
    case kHammer: run(m6F4, 50); break;
    case kHookshot: run(m700, 24); break;
    case kTornado: run(m6D0, 70); break;
    case kShockWave: run(m6E8, 50); break;
    case kLamp: run(m6DC, 22); break;
    case kNet: run(m718, 50); break;
    default: break;
    }
}

// 0x004FBF58. The way it asks for at the end is not used.
void Enemy::call4FBF58() {
    takeHit(there(hit, 0x004FB508), 12, 1, 1);
    gReactParts.stopHurting(*this);
    float way[3];
    wayOf(way, m3D0, hit, Reactions::kKnockBack, hit->hit.m0, hit->place, int8_t(hit->hit.m1), part(*hit));
}

// 0x004FC244
void Enemy::takeHit(HitRecord& by, uint32_t frames, uint32_t m34, int32_t always) {
    const uint32_t reaction = reactionTo(by, 1);
    const int32_t weapon = int8_t(by.hit.m1);
    float way[3];
    wayOf(way, m3D0, hit, reaction, by.hit.m0, by.place, weapon, part(by));
    const uint32_t damage = reaction == Reactions::kAttackBack ? 0 : by.hit.m10;
    run(m658, 0);
    gReactParts.stopEffects(there(reactions, 0x005811E8));
    run(m664, 0);
    const uint32_t r = reaction & 0xFF;
    const bool seen = always == 0 || reaction == Reactions::kIceFreeze || (r >= Reactions::kZeroKnockBack && r <= Reactions::kIceKnockBack) ||
                      r == Reactions::kDrinkPurple || r == Reactions::kSpecialDieKnockBack;
    if (!seen)
        return;
    const uint32_t wait = frames != 0 ? frames : 1;
    Blow blow;
    const bool fromLink = weapon == kSword || weapon == kHammer || weapon == kHookshot || weapon == kShockWave || weapon == kLamp || weapon == kNet || weapon == kNothing;
    const float y = fromLink ? (&there(Object0070FB60::sInstance->m1C, 0x004FC4A8))[1] : m3D0[1];
    gReactParts.take(blow, y + m798, by, way, uint8_t(damage), m34);
    gReactParts.takeBlow(*reactions, blow, 1, 0);
    run(m658, wait);
    if (damage != 0) {
        const bool burns = weapon == kFirePillar || blow.element == kFire;
        gReactParts.sound(*this, burns ? "SE_EN_DAMAGE_FIRE" : "SE_EN_DAMAGE", blow.place);
        run(m664, wait);
    }
}

}  // namespace enemies
}  // namespace albw
