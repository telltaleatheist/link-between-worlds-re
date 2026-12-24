// An enemy (enemy.h): what may hit it, and what is noted of the ground and of a hit. Decompiled by hand; docs/enemies.md, "What the ground
// says".
#include "crt/arm_arith.h"
#include "game/actor/actor_profile.h"
#include "game/common/met_actors.h"
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/engine/vec_math.h"

namespace albw {
namespace enemies {

namespace {

constexpr uint32_t kSandKind = 0x19, kLevel = 0x3F7EB852;   // 0.995
// Kinds of hit (hitWeaponName) and elements (ActorReaction::element).
enum Hit : int8_t { kFirePillar = 1, kIcePillar = 2, kMagic = 3, kSword = 5, kSwordBeam = 6, kHammer = 8, kHookshot = 9, kBoomerang = 0xA, kTornado = 0xB, kShockWave = 0xC, kInsectnet = 0xE };
enum Element : int8_t { kFire = 1, kSand = 2, kIce = 3 };

int32_t bitsOf(float v) { return albw_f32_bits_s(v); }

// How far a way goes up or down, compared as whole numbers: a number that does not compare is made the other sign too.
bool isLevel(float up) { return bitsOf(albw_fcmp_le(up, 0.0f) ? -up : up) > int32_t(kLevel); }

}  // namespace

// 0x004F4A68
int32_t Enemy::metGround(const LineAnswer* answer) {
    const float up = answer->normal[1];
    const uint32_t type = answer->type(), surface = answer->surface();
    // As it is moved out of what is over it, only a face that looks down counts
    if (albw_f32_bits(up) > 0xBF733333u)   // -0.95
        m5A0 |= 0x800000;
    else if (m5A0 & 0x1000000)
        return 0;
    if (m8B6 && surface == 0x13 && type == 4 && mode == 2)
        return 0;
    effects.setGround(int32_t(surface));

    // Noted; and the first edge (types 3 to 6) it meets is kept: which way it looks
    const auto note = [&](bool edges) {
        const bool had = (m39C & 0x78) != 0;   // 0x00521018
        noteGround(m39C, *answer);
        if (!edges || had || !(m39C & 0x78))
            return;
        for (int i = 0; i < 3; ++i)
            m590[i] = answer->normal[i];
        vec3_normalize(m590);
    };
    if (type == 6) {
        if (surface == 0xF || surface == 0x18) {
            note(true);
            return 1;
        }
    } else if (m8B4 && bitsOf(up) >= bitsOf(0.99f) && m848 == 0) {
        // A wide one that stood on ground the frame before does not step up on a floor 0.15 or more over where it was
        if (mode != 2 && (m5A4 & 0x400000) && bitsOf(wallRadius) > bitsOf(0.5f) && albw_fcmp_ls(m368[1] + 0.15f, answer->place[1]))
            return 0;
    }

    Object00706E20* const actors = Object00706E20::sInstance;
    if (m849) {
        const Actor* const on = Object00706E20::find(actors, answer->number);
        if (on && on->kind() == kSandKind && mode != 5)
            return 0;
    }
    if (!(m5A0 & 0x500)) {
        if (Actor* const on = Object00706E20::find(actors, answer->number)) {
            if (on->kind() == ActorBelt::kKind) {
                static_cast<const ActorBelt*>(on)->speed(m7A8);
            } else if (answer->isGround(false)) {
                if (const auto* const sand = dynamic_cast<const Actor00726388*>(on)) {
                    m5A0 |= 0x100;
                    for (int i = 0; i < 3; ++i)
                        m770[i] = sand->m3D0[i];
                }
                if (dynamic_cast<const Actor00726B3C*>(on))
                    m5A0 |= 0x400;
            }
        }
    }

    // A pool: only from above
    if (surface == 0xB || surface == 0xC || (surface == 6 && type == 7)) {
        const bool level = isLevel(up);
        if (!level && surface != 0xB)
            return 0;
        if (level)
            m5A0 |= surface == 0xB ? 0x20 : surface == 6 ? 4 : type == 7 ? 0x4000 : 0x8000;
        note(false);
        return 1;
    }
    if (m657 && (type == 6 || surface == 0x12)) {
        m89E = 1;
        return 0;
    }
    if (type == 6 && bitsOf(up) > bitsOf(0.8f))
        return 0;
    if (!(m58C & 1u << type) || type == 7)
        return 0;
    if (!(m5A0 & 0x40000) && albw_f32_bits(up) - 0x3A831270u < 0x0496872Au)   // from 0.001 to 0.6: a slope
        m5A0 |= 0x40000;
    note(true);
    if (answer->isGround(false) && type != 0xA && type != 0xB)
        m5A0 |= 0x400000;
    return 1;
}

// 0x0034C8F0
bool HitRecord::take(const ActorReaction* reaction, const LineAnswer& contact) {
    if (!contact.hit)
        return true;
    const HitInfo& by = *contact.hit;
    const int8_t kind = int8_t(by.m1);
    uint32_t taken = 0;
    if (reaction) {
        taken = uint32_t(kind) > kHitWeapons ? 1 : uint8_t(reaction->taken[uint32_t(kind) < kHitWeapons ? kind : 0]);
        if (taken == 0)
            return false;
    }
    m00 |= albw_lsl(1, by.m1);
    if (kind > int8_t(hit.m1))
        return true;
    number = contact.number;
    for (int i = 0; i < 3; ++i) {
        m08[i] = contact.normal[i];
        place[i] = contact.place[i];
        m3C[i] = contact.at[i];
    }
    hit = by;
    m38 = contact.part;
    if (taken == 1)
        hit.m10 = 0;
    return true;
}

namespace {

// The hook that hit, told that it caught in something: false when none did, or when that hook goes on.
bool hookCaught(const LineAnswer& contact) {
    if (!contact.hit || contact.hit->m1 != kHookshot)
        return false;
    auto* const hook = dynamic_cast<ActorHookshot*>(Object00706E20::find(Object00706E20::sInstance, contact.number));
    return hook && hook->caught();
}

}  // namespace

// 0x004F7784
int32_t HitPart::noteHit(const LineAnswer* contact) {
    if (!hit)
        return 0;
    if (!reaction)
        return 1;
    if (!hit->take(reaction, *contact))
        return 0;
    if (auto* const icicle = dynamic_cast<ActorIcicle*>(Object00706E20::find(Object00706E20::sInstance, contact->number))) {
        icicle->breakUp(1);
        return 1;
    }
    return hookCaught(*contact);
}

// 0x004F7E8C
int32_t Enemy::noteHit(const LineAnswer* contact) {
    if (!hit)   // FIX (A): docs/fixes.md
        originalFaults(0x004F7EAC, "an enemy with no record of what hit it: written through null");
    *hit = lastHit;
    hitBy = contact->number;
    m4B5 = m4B4;
    Actor* const by = Object00706E20::find(Object00706E20::sInstance, contact->number);
    if (auto* const icicle = dynamic_cast<ActorIcicle*>(by)) {
        icicle->breakUp(1);
        return 0;
    }
    if (m59C & 0x2000000) {
        if (auto* const fire = dynamic_cast<ActorFireBall*>(by)) {
            fire->hitSomething();
            return 0;
        }
    }
    if (hookCaught(*contact))
        m79C = m7A0 = contact->number;
    return 0;
}

// 0x004F8254
int32_t Enemy::mayBeHit(const LineAnswer* contact) {
    if (const HitInfo* const by = contact->hit) {
        if (m670.runs() && by->m1 != 0x1F)
            return 0;
        const int8_t kind = int8_t(by->m1), element = int8_t(by->m3);
        const uint32_t blow = contact->part >> 28;
        // These are asked by what they are; the rest, and these when their own count doesn't run, by the element too
        switch (kind) {
        case kInsectnet:
            if (m718.runs())
                return 0;
            break;
        case kHammer:
            if (m6F4.runs())
                return 0;
            break;
        case kHookshot:
            if (m700.runs())
                return 0;
            break;
        case kSword:
            if ((m67C.runs() && (blow == 2 || blow == 4)) || (m688.runs() && blow == 0) || (m6A0.runs() && blow == 3) || (m694.runs() && blow == 1))
                return 0;
            break;
        case kMagic:
            if (element == kSand && ((m59C & 0x800000) || m724.runs()))
                return 0;
            break;
        default:
            break;
        }
        const Counter* const count = kind == kFirePillar || element == kFire ? &m6B8
                                     : kind == kIcePillar || element == kIce ? &m6C4
                                     : kind == kTornado                      ? &m6D0
                                     : kind == kSwordBeam                    ? &m6AC
                                     : kind == kShockWave                    ? &m6E8
                                     : kind == kBoomerang                    ? &m70C
                                                                             : nullptr;
        if (count && count->runs())
            return 0;
    }
    if (m852) {
        const Actor* const by = Object00706E20::find(Object00706E20::sInstance, contact->number);
        if (by && !by->profile)   // FIX (A): docs/fixes.md
            originalFaults(0x004F84C4, "touched by an actor with no +0x2D0");
        if (by && by->profile->id == profile->id)
            return 0;
    }
    if (contact->hit) {
        const int8_t kind = int8_t(contact->hit->m1);
        if ((kind == kShockWave && m8A0 && m8A0 == contact->number) || (kind == kTornado && m8A4 && m8A4 == contact->number))
            return 0;
        if (kind == kBoomerang)
            m70C = {0, 10, 0.1f};
    }
    if (!hit)   // FIX (A): docs/fixes.md
        originalFaults(0x004F855C, "an enemy with no record of what hit it: read through null");
    lastHit = *hit;
    return lastHit.take(m4B0, *contact);
}

}  // namespace enemies
}  // namespace albw
