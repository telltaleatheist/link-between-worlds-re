// What the handlers' own code for moving and writing a particle has in common (effect_parts.h), decompiled by hand.
#include "game/effect/effect_parts.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_particles.h"
#include "game/engine/mtx_math.h"

namespace albw {
namespace effect {

void turnTo(ParticleSlot* p, const float motion[3]) {
    bool moves = false;
    for (int k = 0; k < 3; ++k)
        moves = moves || albw_f32_bits_s(std::fabs(motion[k])) > 0x38D1B717;   // 0.0001; compared as integers, so a NaN moves
    if (moves)
        for (int k = 0; k < 3; ++k)
            p->startVelocity[k] = (motion[k] - p->startVelocity[k]) + p->startVelocity[k];
    mtx34_transform_vector(p->offset, p->worldScaled, p->startVelocity);
}

// The second and third parts of each sum are added first.
void placeInWorld(float out[3], const float m[12], const float v[3]) {
    for (int r = 0; r < 3; ++r) {
        const float* const row = m + 4 * r;
        out[r] = albw_f32_canon(albw_vfp_mla(row[1] * v[1], row[2], v[2]) + albw_vfp_mla(row[3], row[0], v[0]));
    }
}

void put(uint32_t* at, float x) {
    x = albw_f32_canon(x);
    std::memcpy(at, &x, 4);
}
void putBackward(uint32_t* at, const void* words, int n) {
    for (int k = 0; k < n; ++k)
        std::memcpy(at + k, static_cast<const uint8_t*>(words) + 4 * (n - 1 - k), 4);
}

uint32_t* writeBlock(const ParticleSlot* p, const float worldScaled[12], uint32_t at) {
    const ParticleDraw& draw = gParticleDraw;
    uint32_t* const out = draw.at;
    if (!out)   // FIX (A)
        originalFaults(at, "no place for a particle's commands: written through null");
    out[0] = (1 + 10 * draw.waiting) | 0x80000000;   // where the shader has this quad of the eight: ten registers each
    out[1] = 0x000F02C0;
    out[3] = 0x000F02C1 | ((draw.m0C << 22) - 0x100000);
    putBackward(out + 4, p->colors[draw.constantColor], 3);
    putBackward(out + 7, &p->m8C, 1);
    putBackward(out + 8, &p->m70, 1);
    putBackward(out + 11, &p->m7C[2], 2);
    put(out + 13, p->cell[1] - p->m7C[1]);
    put(out + 14, p->cell[0] + p->m7C[0]);
    float place[3];
    placeInWorld(place, worldScaled, p->position);
    putBackward(out + 20, place, 3);
    out[23] = 0;
    putBackward(out + 28, p->angle, 3);
    return out;
}

}  // namespace effect
}  // namespace albw
