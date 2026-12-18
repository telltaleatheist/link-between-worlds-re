// The effect system's shared tables (effect_tables.h), decompiled by hand.
#include "game/effect/effect_tables.h"

#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/not_ported.h"
#include "game/crt/float_to_s64.h"
#include "game/effect/effect_heap.h"

namespace albw {
namespace effect {

Vec3* gRandomVectors = nullptr;
Vec3* gRandomDirections = nullptr;
float* gWeights = nullptr;

const SineRow* sineRows() {
    static SineRow rows[kSineRows];
    static bool made = false;
    if (!made) {
        const albw_crt::GameSineRow* game = albw_crt::game_sine_rows();
        for (int i = 0; i < 256; ++i)
            rows[i] = SineRow{game[i].sin, game[i].dsin, game[i].cos, game[i].dcos};
        rows[256] = rows[0];
        made = true;
    }
    return rows;
}

namespace {

// xorshift128 (Marsaglia): x, y, z, w as 0x003E70C8 seeds them (its literals 0x003E726C to 0x003E7278).
struct XorShift {
    uint32_t x = 0x178EAB2Cu, y = 0xE318145Eu, z = 0x45F0CDB4u, w = 0x720A056Du;
    uint32_t next() {
        const uint32_t t = x ^ (x << 11);
        x = y;
        y = z;
        z = w;
        w = w ^ (w >> 19) ^ t ^ (t >> 8);
        return w;
    }
};

// A draw made a coordinate in [-1, 1): the word as a float (rounded), times 2^-32, then 2u - 1 (vnmls: one multiply and
// one subtraction, each rounded).
float coordinate(uint32_t word) {
    const float u = float(word) * 2.3283064365386963e-10f;   // 0x2F800000
    return albw_vfp_nmls(1.0f, u, 2.0f);
}

}  // namespace

// 0x003E70C8
void makeRandomVectors(EffectHeap* heap) {
    if (!heap)
        originalFaults(0x003E70D8, "no effect heap: its vtable is read through null");
    gRandomVectors = static_cast<Vec3*>(heap->alloc(kRandomVectors * 12, 0x80, kRandomVectors * sizeof(Vec3)));
    gRandomDirections = static_cast<Vec3*>(heap->alloc(kRandomVectors * 12, 0x80, kRandomVectors * sizeof(Vec3)));
    XorShift r;
    for (uint32_t i = 0; i < kRandomVectors; ++i) {
        const uint32_t n1 = r.next(), n2 = r.next(), n3 = r.next(), n4 = r.next(), n5 = r.next(), n6 = r.next();
        if (!gRandomVectors)
            originalFaults(0x003E71F4, "no room for the random vectors: they are written through null");
        gRandomVectors[i] = Vec3{coordinate(n1), coordinate(n2), coordinate(n3)};
        const float x = coordinate(n4), y = coordinate(n5), z = coordinate(n6);
        if (!gRandomDirections)
            originalFaults(0x003E7224, "no room for the random directions: they are written through null");
        float length2 = x * x;
        length2 = albw_vfp_mla(length2, y, y);
        length2 = albw_vfp_mla(length2, z, z);
        const float scale = 1.0f / std::sqrt(length2);
        gRandomDirections[i] = Vec3{x * scale, y * scale, z * scale};
    }
}

// 0x003ECB98
void makeWeights(EffectHeap* heap) {
    if (!heap)
        originalFaults(0x003ECBA4, "no effect heap: its vtable is read through null");
    gWeights = static_cast<float*>(heap->alloc(kWeights * 4, 0x80, kWeights * sizeof(float)));
    const SineRow* rows = sineRows();
    for (uint32_t i = 0; i < kWeights; ++i) {
        // The angle in turns of 2^32: i / 128 times 2 pi (the float 3.14159012, 0x40490FD0) times 2^32 / (2 pi).
        float a = float(int32_t(i)) * 0.0078125f;
        a = a * 2.0f;
        a = a * albw_f32_from_bits(0x40490FD0u);
        a = a * albw_f32_from_bits(0x4E22F983u);
        const uint32_t turn = uint32_t(float_bits_to_s64(albw_f32_bits(a)));   // 0x00114608
        const SineRow& row = rows[turn >> 24];
        const float fraction = float(turn & 0x00FFFFFFu) * 5.9604644775390625e-08f;   // 2^-24
        const float c = albw_vfp_mla(row.cos, row.dcos, fraction);
        if (!gWeights)
            originalFaults(0x003ECC38, "no room for the weights: they are written through null");
        gWeights[i] = albw_vfp_mla(0.5f, c, 0.5f);
    }
}

}  // namespace effect
}  // namespace albw
