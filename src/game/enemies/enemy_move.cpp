// An enemy (enemy.h): it moves, stands on ground and against walls. Decompiled by hand; docs/enemies.md, "How one moves".
#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "game/engine/vec_math.h"

namespace albw {
namespace enemies {

namespace {

// Bits of `m59C`.
constexpr uint32_t kStands = 0x10, kPushedByOthers = 0x20, kFar = 0x400000, kSinks = 0x1000000;
// Bits of `m5A0`: 24 while it is moved out of what is over it; what metGround noted, and bit 18, which it notes too.
constexpr uint32_t kRises = 0x1000000, kNoted = 0x0140C724, kNotedHeld = 0x40000;
constexpr uint32_t kFaces5And6 = 0x60;   // of the types of face
constexpr float kLeastWallRadius = 0.2f, kLeastRisingRadius = 0.55f;

void clear(float v[3]) { v[0] = v[1] = v[2] = 0.0f; }

}  // namespace

// 0x004F48F0
void Enemy::moveBySpeed() {
    if (!reactions)   // FIX (A): docs/fixes.md
        originalFaults(0x004F4908, "an enemy with no reactions: the state that runs read through null");
    float way[3];
    vec3_add(way, m7A8, reactions->state.current ? reactions->m3C : m3DC);
    vec3_add(m3D0, m3D0, way);
    if (reactions->state.current)
        return;
    m3E8 += uint32_t(turnSpeed);
    m500 = int32_t(uint32_t(m500) + uint32_t(m504));
}

// 0x004F7D3C
void Enemy::easeWall() {
    if (m657 == 0 && m656 != 0 && albw_f32_bits_s(wallRadiusWanted) > albw_f32_bits_s(kLeastWallRadius)) {
        wallRadius = kLeastWallRadius;
        wallMiddle[0] = wallMiddle[2] = 0.0f;
        wallMiddle[1] = kLeastWallRadius;
    }
    const float wanted = wallRadiusWanted;
    float radius = wallRadius;
    if (albw_fcmp_eq(wanted, radius))
        return;
    if (albw_fcmp_hs(radius, wanted)) {
        radius = albw_vfp_mls(radius, wanted, 0.08f);
        radius = albw_fcmp_gt(radius, wanted) ? radius : wanted;
    } else {
        radius = albw_vfp_mla(radius, wanted, 0.08f);
        radius = albw_fcmp_gt(radius, wanted) ? wanted : radius;
    }
    wallRadius = radius;
    wallMiddle[0] = wallMiddle[2] = 0.0f;
    wallMiddle[1] = radius;
}

// Of 0x004F5588: the ball of its walls against the ground and the walls.
void Enemy::standOn() {
    float way[3];
    vec3_sub(way, m3D0, m368);
    // Which of two functions that do the same is called; and while it rises, whether faces of the types 5 and 6 stop it whatever `m58C` says
    const bool far = (m59C & kFar) || !albw_fcmp_eq(wallRadiusWanted, wallRadius) || !albw_fcmp_le(m3D0[1] - m368[1], wallRadius * 0.7f);
    float middle[3], push[3];

    // As it rises, first a ball that is not small: what is over it
    if (albw_fcmp_gt(m3D0[1], m368[1])) {
        m849 = 0;
        m5A0 |= kRises;
        const float radius = albw_f32_bits_s(wallRadius) >= albw_f32_bits_s(kLeastRisingRadius) ? wallRadius : kLeastRisingRadius;
        clear(middle);
        middle[1] = radius;
        if ((pointsSet & 1) && albw_fcmp_gt(points[0].place[1], 0.0f))
            middle[1] = radius + points[0].place[1];
        clear(push);
        if (far ? moveBall14F5A8(radius, push, middle, m58C | kFaces5And6) : moveBall14EEC8(radius, push, middle, m58C))
            vec3_add(m3D0, m3D0, push);
        m39C &= ~2u;
        m5A0 &= ~(kNoted | kNotedHeld);
    }
    m5A0 &= ~kRises;

    // A ball about each of its points that is set, which moves it level only
    const bool hasPoints = pointsSet != 0;
    if (hasPoints) {
        m849 = 1;
        for (uint32_t i = 0; i < 2; ++i) {
            if (!(pointsSet >> i & 1))
                continue;
            const PointSlot& point = points[i];
            m5A0 |= kNotedHeld | 0x500;
            const float radius = point.value;
            middle[0] = point.place[0];
            middle[1] = point.place[1] + radius;
            middle[2] = point.place[2];
            if (!albw_fcmp_hi(m3D0[1], m368[1])) {
                // One less than 2 high that reaches higher than that: no higher
                const float high = albw_f32_canon(radius * 2.0f);
                if (albw_f32_bits_s(high) < albw_f32_bits_s(2.0f) &&
                    albw_f32_bits_s(albw_f32_canon(point.place[1] + high)) > albw_f32_bits_s(2.0f) && albw_fcmp_gt(2.0f - radius, radius))
                    middle[1] = 2.0f - radius;
            }
            clear(push);
            if (moveBall14EEC8(radius, push, middle, m58C & ~kFaces5And6)) {
                push[1] = 0.0f;
                vec3_add(m3D0, m3D0, push);
            }
        }
        m39C &= ~2u;
        m5A0 &= ~(kNoted | kNotedHeld | 0x500);
    }
    m8B4 = 1;
    m849 = 0;

    // Then the ball of its walls, which adds to what the points found
    clear(push);
    const uint32_t mask = m58C | kFaces5And6;
    const bool met = hasPoints ? far ? moveBall1503F4(wallRadius, push, wallMiddle, mask) : moveBall14FFEC(wallRadius, push, wallMiddle, mask)
                               : far ? moveBall14F5A8(wallRadius, push, wallMiddle, mask) : moveBall14EEC8(wallRadius, push, wallMiddle, mask);
    if (met)
        vec3_add(m3D0, m3D0, push);
    // One that was going down is not left higher than it was
    if ((m5A0 & kNotedHeld) && met && mode != 2 && albw_fcmp_gt(0.0f, way[1]) && albw_fcmp_gt(m3D0[1], m368[1]))
        m3D0[1] = m368[1];
}

// 0x004F5588
void Enemy::standOnGround() {
    for (int i = 0; i < 3; ++i)
        m4D0[i] = m3D0[i];
    m5A4 = m5A0;
    m89E = 0;
    clearGround();
    m5A0 = (m5A0 & ~(kNoted | kNotedHeld | 0x800000)) | 0x10000;
    easeWall();
    clear(m590);
    clear(m7A8);
    m79C[2] = 0.0f;
    m8B4 = 0;

    if (m59C & (kStands | kPushedByOthers)) {
        if ((m59C & kPushedByOthers) && !albw_fcmp_eq(m4CC, 0.0f)) {
            // Pushed out of others, level
            const auto pushedOut = [this](Shape* shape) {
                float push[3] = {0.0f, 0.0f, 0.0f};
                if (!pushOut(push, shape, m448, m588, nullptr, nullptr))
                    return;
                push[1] = 0.0f;
                vec3_scale(push, push, m4CC);
                vec3_add(m3D0, m3D0, push);
            };
            pushedOut(hittingShape);
            if (hittingShape2)
                pushedOut(hittingShape2);
        }
        if (m59C & kStands)
            standOn();
    }

    if (!(m5A0 & 0x100)) {
        m76C = 0;
    } else {
        if (albw_fcmp_gt(m3D0[1], m368[1]))
            m5A0 |= 0x200;
        if (m76C < 0x80)
            ++m76C;
    }
    if (!(m59C & kSinks)) {
        m57C = 0.0f;
    } else {
        m580 = m5A0 & 0x8000 ? -0.25f : 0.0f;
        if (!albw_fcmp_eq(m580, m57C))
            m57C = albw_vfp_mla(m57C, m580 - m57C, 0.1f);
    }
    if (isBelowWorld())
        dyingFrame(0);
    vec3_sub(m8A8, m3D0, m368);
    m5A0 &= ~0x10000000u;
}

}  // namespace enemies
}  // namespace albw
