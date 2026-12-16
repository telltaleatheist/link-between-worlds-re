#include "lighting.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace albw_gfx {

namespace {

Vec3f operator+(Vec3f a, Vec3f b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3f operator-(Vec3f a, Vec3f b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3f operator*(Vec3f a, float s) { return {a.x * s, a.y * s, a.z * s}; }
Vec3f operator*(Vec3f a, Vec3f b) { return {a.x * b.x, a.y * b.y, a.z * b.z}; }
float dot(Vec3f a, Vec3f b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3f cross(Vec3f a, Vec3f b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length2(Vec3f a) { return dot(a, a); }
// A zero vector stays zero (the sources divide by zero there).
Vec3f normalized(Vec3f a) {
    float l = std::sqrt(length2(a));
    return l == 0.0f ? Vec3f() : a * (1.0f / l);
}

float minifloat(uint32_t raw, int M, int E) {
    const uint32_t sign = raw >> (M + E) & 1, exp = raw >> M & ((1u << E) - 1), man = raw & ((1u << M) - 1);
    const int bias = (1 << (E - 1)) - 1;
    float v;
    if (exp == 0) v = std::ldexp((float)man, 1 - bias - M);
    else if (exp == (1u << E) - 1) v = man ? NAN : INFINITY;
    else v = std::ldexp((float)(man | 1u << M), (int)exp - bias - M);
    return sign ? -v : v;
}

// Rotate v by the unit quaternion q: v + 2 * cross(q.xyz, cross(q.xyz, v) + v * q.w).
Vec3f rotate(const float q[4], Vec3f v) {
    Vec3f qv = {q[0], q[1], q[2]};
    return v + cross(qv, cross(qv, v) + v * q[3]) * 2.0f;
}

float to_unit(float v) { return std::min(std::max(v, 0.0f), 1.0f); }
uint8_t to_byte(float v) { return (uint8_t)(to_unit(v) * 255.0f); }

Vec3f color_vec(Color10 c) { return {c.r / 255.0f, c.g / 255.0f, c.b / 255.0f}; }

// Which tables a configuration has.
bool supported(uint8_t cfg, int sampler) {
    switch (sampler) {
        case kLutD0: return cfg != kLightConfig1;
        case kLutD1: return cfg != kLightConfig0 && cfg != kLightConfig1 && cfg != kLightConfig5;
        case kLutSpot: return cfg != kLightConfig2 && cfg != kLightConfig3;
        case kLutFresnel: return cfg != kLightConfig0 && cfg != kLightConfig2 && cfg != kLightConfig4;
        case kLutReflectR: return cfg != kLightConfig3;
        case kLutReflectG: case kLutReflectB: return cfg == kLightConfig4 || cfg == kLightConfig5 || cfg == kLightConfig8;
        default: return false;
    }
}

}  // namespace

float f16_to_float(uint32_t raw) { return minifloat(raw, 10, 5); }
float f20_to_float(uint32_t raw) { return minifloat(raw, 12, 7); }

float lut_scale_value(uint8_t code) {
    switch (code) {
        case 0: return 1.0f;
        case 1: return 2.0f;
        case 2: return 4.0f;
        case 3: return 8.0f;
        case 6: return 0.25f;
        case 7: return 0.5f;
        default: return 0.0f;
    }
}

float lut_entry_value(uint32_t e) { return (float)(e & 0xFFF) / 4095.0f; }
float lut_entry_step(uint32_t e) {
    const float d = (float)(e >> 12 & 0x7FF) / 2047.0f;
    return (e >> 23 & 1) ? -d : d;
}

void lut_position(bool absolute, bool two_sided, float x, uint8_t* index, float* fraction) {
    if (absolute) {
        x = two_sided ? std::fabs(x) : std::max(x, 0.0f);
        const float flr = std::floor(x * 256.0f);
        *index = (uint8_t)std::min(std::max(flr, 0.0f), 255.0f);
        *fraction = x * 256.0f - (float)*index;
    } else {
        const float flr = std::floor(x * 128.0f);
        const int8_t s = (int8_t)std::min(std::max(flr, -128.0f), 127.0f);
        *fraction = x * 128.0f - (float)s;
        *index = (uint8_t)s;
    }
}

float lut_sample(const uint32_t entries[256], bool absolute, bool two_sided, float x) {
    uint8_t i;
    float f;
    lut_position(absolute, two_sided, x, &i, &f);
    return lut_entry_value(entries[i]) + lut_entry_step(entries[i]) * f;
}

void LightingLuts::write(uint32_t config_word, const uint32_t* words, unsigned count) {
    const uint32_t index = config_word & 0xFF, type = config_word >> 8 & 0x1F;
    if (type >= 24) return;
    for (unsigned i = 0; i < count; i++) entry[type][(index + i) % 256] = words[i];
}

LightingConfig LightingConfig::from_registers(const uint32_t r[0xC0]) {
    LightingConfig c;
    for (int n = 0; n < 8; n++) {
        const uint32_t* w = r + 0x10 * n;
        LightSource& l = c.light[n];
        l.specular0 = Color10::from_word(w[0]); l.specular1 = Color10::from_word(w[1]);
        l.diffuse = Color10::from_word(w[2]); l.ambient = Color10::from_word(w[3]);
        l.position[0] = (uint16_t)w[4]; l.position[1] = (uint16_t)(w[4] >> 16); l.position[2] = (uint16_t)w[5];
        auto s13 = [](uint32_t v) { return (int16_t)((int32_t)((v & 0x1FFF) << 19) >> 19); };
        l.spot[0] = s13(w[6]); l.spot[1] = s13(w[6] >> 16); l.spot[2] = s13(w[7]);
        l.directional = w[9] & 1; l.two_sided_diffuse = w[9] >> 1 & 1; l.geometric_factor0 = w[9] >> 2 & 1; l.geometric_factor1 = w[9] >> 3 & 1;
        l.dist_atten_bias = w[10] & 0xFFFFF; l.dist_atten_scale = w[11] & 0xFFFFF;
    }
    c.global_ambient = Color10::from_word(r[0x80]);
    c.max_light_index = (uint8_t)(r[0x82] & 7);
    const uint32_t c0 = r[0x83], c1 = r[0x84];
    c.enable_shadow = c0 & 1; c.enable_primary_alpha = c0 >> 2 & 1; c.enable_secondary_alpha = c0 >> 3 & 1;
    c.config = (uint8_t)(c0 >> 4 & 15);
    c.shadow_primary = c0 >> 16 & 1; c.shadow_secondary = c0 >> 17 & 1; c.shadow_invert = c0 >> 18 & 1; c.shadow_alpha = c0 >> 19 & 1;
    c.bump_selector = (uint8_t)(c0 >> 22 & 3); c.shadow_selector = (uint8_t)(c0 >> 24 & 3);
    c.clamp_highlights = c0 >> 27 & 1; c.bump_mode = (uint8_t)(c0 >> 28 & 3); c.disable_bump_renorm = c0 >> 30 & 1;
    c.disable_shadow = (uint8_t)c1; c.disable_spot_atten = (uint8_t)(c1 >> 8); c.disable_dist_atten = (uint8_t)(c1 >> 24);
    c.disable_lut_d0 = c1 >> 16 & 1; c.disable_lut_d1 = c1 >> 17 & 1; c.disable_lut_fr = c1 >> 19 & 1;
    c.disable_lut_rr = c1 >> 20 & 1; c.disable_lut_rg = c1 >> 21 & 1; c.disable_lut_rb = c1 >> 22 & 1;
    for (int k = 0; k < 7; k++) {
        c.absolute_input[k] = !(r[0x90] >> (4 * k + 1) & 1);
        c.input[k] = (uint8_t)(r[0x91] >> (4 * k) & 7);
        c.scale[k] = (uint8_t)(r[0x92] >> (4 * k) & 7);
    }
    for (int n = 0; n < 8; n++) c.light_enable[n] = (uint8_t)(r[0x99] >> (4 * n) & 7);
    return c;
}

LightingResult light(const LightingConfig& cfg, const LightingLuts& luts, const Fragment& frag) {
    float shadow[4] = {1, 1, 1, 1};
    if (cfg.enable_shadow) {
        const Rgba& t = frag.texture[cfg.shadow_selector & 3];
        shadow[0] = t.r / 255.0f; shadow[1] = t.g / 255.0f; shadow[2] = t.b / 255.0f; shadow[3] = t.a / 255.0f;
        if (cfg.shadow_invert) for (float& s : shadow) s = 1.0f - s;
    }

    Vec3f surface_normal = {0, 0, 1}, surface_tangent = {1, 0, 0};
    if (cfg.bump_mode != kBumpNone) {
        const Rgba& t = frag.texture[cfg.bump_selector & 3];
        Vec3f p = {t.r / 127.5f - 1.0f, t.g / 127.5f - 1.0f, t.b / 127.5f - 1.0f};
        if (cfg.bump_mode == kBumpNormalMap) {
            if (!cfg.disable_bump_renorm) p.z = std::sqrt(std::max(1.0f - (p.x * p.x + p.y * p.y), 0.0f));
            surface_normal = p;
            surface_tangent = {1, 0, 0};
        } else if (cfg.bump_mode == kBumpTangentMap) {
            surface_normal = {0, 0, 1};
            surface_tangent = p;
        }
    }
    const Vec3f normal = rotate(frag.quaternion, surface_normal), tangent = rotate(frag.quaternion, surface_tangent);

    float diffuse_sum[4] = {0, 0, 0, 1}, specular_sum[4] = {0, 0, 0, 1};
    const Vec3f view = frag.view;

    for (unsigned slot = 0; slot <= cfg.max_light_index; slot++) {
        const unsigned num = cfg.light_enable[slot] & 7;
        const LightSource& L = cfg.light[num];
        const Vec3f position = {f16_to_float(L.position[0]), f16_to_float(L.position[1]), f16_to_float(L.position[2])};
        const Vec3f unnormalized = L.directional ? position : position + view;
        const Vec3f light_vector = normalized(unnormalized);
        const float light_length = std::sqrt(length2(unnormalized));
        const Vec3f norm_view = normalized(view);
        const Vec3f half_vector = norm_view + light_vector;

        float dist_atten = 1.0f;
        if (!(cfg.disable_dist_atten >> num & 1)) {
            const float scale = f20_to_float(L.dist_atten_scale), bias = f20_to_float(L.dist_atten_bias);
            const float loc = std::min(std::max(scale * light_length + bias, 0.0f), 1.0f);
            const uint8_t index = (uint8_t)std::min(std::max(std::floor(loc * 256.0f), 0.0f), 255.0f);
            const uint32_t e = luts.entry[kLutDistance + num][index];
            dist_atten = lut_entry_value(e) + lut_entry_step(e) * (loc * 256.0f - (float)index);
        }

        auto get = [&](int table, int sampler) {
            float result = 0.0f;
            switch (cfg.input[table]) {
                case kInNH: result = dot(normal, normalized(half_vector)); break;
                case kInVH: result = dot(norm_view, normalized(half_vector)); break;
                case kInNV: result = dot(normal, norm_view); break;
                case kInLN: result = dot(light_vector, normal); break;
                case kInSP: {
                    const Vec3f spot = {(float)L.spot[0], (float)L.spot[1], (float)L.spot[2]};
                    result = dot(light_vector, spot * (1.0f / 2047.0f));
                    break;
                }
                case kInCP:
                    if (cfg.config == kLightConfig8) {
                        const Vec3f nh = normalized(half_vector);
                        result = dot(nh - normal * dot(normal, nh), tangent);
                    }
                    break;
                default: break;
            }
            return lut_scale_value(cfg.scale[table]) * lut_sample(luts.entry[sampler], cfg.absolute_input[table], L.two_sided_diffuse, result);
        };

        float spot_atten = 1.0f;
        if (!(cfg.disable_spot_atten >> num & 1) && supported(cfg.config, kLutSpot)) spot_atten = get(kSlotSpot, kLutSpot + num);

        float d0 = 1.0f;
        if (!cfg.disable_lut_d0 && supported(cfg.config, kLutD0)) d0 = get(kSlotD0, kLutD0);
        Vec3f specular0 = color_vec(L.specular0) * d0;

        Vec3f refl;
        refl.x = (!cfg.disable_lut_rr && supported(cfg.config, kLutReflectR)) ? get(kSlotReflectR, kLutReflectR) : 1.0f;
        refl.y = (!cfg.disable_lut_rg && supported(cfg.config, kLutReflectG)) ? get(kSlotReflectG, kLutReflectG) : refl.x;
        refl.z = (!cfg.disable_lut_rb && supported(cfg.config, kLutReflectB)) ? get(kSlotReflectB, kLutReflectB) : refl.x;

        float d1 = 1.0f;
        if (!cfg.disable_lut_d1 && supported(cfg.config, kLutD1)) d1 = get(kSlotD1, kLutD1);
        Vec3f specular1 = refl * color_vec(L.specular1) * d1;

        // Only the last light slot applies the fresnel factor.
        if (slot == cfg.max_light_index && !cfg.disable_lut_fr && supported(cfg.config, kLutFresnel)) {
            const float v = get(kSlotFresnel, kLutFresnel);
            if (cfg.enable_primary_alpha) diffuse_sum[3] = v;
            if (cfg.enable_secondary_alpha) specular_sum[3] = v;
        }

        float dp = dot(light_vector, normal);
        dp = L.two_sided_diffuse ? std::fabs(dp) : std::max(dp, 0.0f);
        const float clamp_hl = (cfg.clamp_highlights && dp == 0.0f) ? 0.0f : 1.0f;

        if (L.geometric_factor0 || L.geometric_factor1) {
            const float hh = length2(half_vector);
            const float geo = hh == 0.0f ? 0.0f : std::min(dp / hh, 1.0f);
            if (L.geometric_factor0) specular0 = specular0 * geo;
            if (L.geometric_factor1) specular1 = specular1 * geo;
        }

        const bool no_shadow = cfg.disable_shadow >> num & 1;
        const Vec3f sh = {shadow[0], shadow[1], shadow[2]}, one = {1, 1, 1};
        const Vec3f shadow_primary = (cfg.shadow_primary && !no_shadow) ? sh : one;
        const Vec3f shadow_secondary = (cfg.shadow_secondary && !no_shadow) ? sh : one;

        const Vec3f diffuse = (color_vec(L.diffuse) * dp * shadow_primary + color_vec(L.ambient)) * (dist_atten * spot_atten);
        const Vec3f specular = (specular0 + specular1) * (clamp_hl * dist_atten * spot_atten) * shadow_secondary;
        diffuse_sum[0] += diffuse.x; diffuse_sum[1] += diffuse.y; diffuse_sum[2] += diffuse.z;
        specular_sum[0] += specular.x; specular_sum[1] += specular.y; specular_sum[2] += specular.z;
    }

    if (cfg.shadow_alpha) {
        if (cfg.enable_primary_alpha) diffuse_sum[3] *= shadow[3];
        if (cfg.enable_secondary_alpha) specular_sum[3] *= shadow[3];
    }
    const Vec3f ga = color_vec(cfg.global_ambient);
    diffuse_sum[0] += ga.x; diffuse_sum[1] += ga.y; diffuse_sum[2] += ga.z;

    LightingResult out;
    out.primary = {to_byte(diffuse_sum[0]), to_byte(diffuse_sum[1]), to_byte(diffuse_sum[2]), to_byte(diffuse_sum[3])};
    out.secondary = {to_byte(specular_sum[0]), to_byte(specular_sum[1]), to_byte(specular_sum[2]), to_byte(specular_sum[3])};
    return out;
}

}  // namespace albw_gfx
