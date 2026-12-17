// Tests of the fragment lighting reference (src/platform/gfx/lighting). Every expected value is worked out by hand in the comments from
// the rules in lighting.h and docs/lighting.md. Colors are 10-bit words where 255 is 1.0, so a color k gives k / 255 and the result byte
// is the truncated product (k comes back as k). No game bytes.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

#include "../../src/platform/gfx/lighting/lighting.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static bool near(float a, float b, float eps = 1e-5f) { return std::fabs(a - b) <= eps; }
static Rgba px(int r, int g, int b, int a) { Rgba p; p.r = (uint8_t)r; p.g = (uint8_t)g; p.b = (uint8_t)b; p.a = (uint8_t)a; return p; }

// 16-bit floats used below: 1.0 = 0x3C00, 2.0 = 0x4000, 0.5 = 0x3800, -1.0 = 0xBC00, 0 = 0.
static const uint16_t F1 = 0x3C00, F2 = 0x4000, FM1 = 0xBC00;
// 20-bit floats: 1.0 = 63 << 12, 0.5 = 62 << 12, 0.25 = 61 << 12.
static const uint32_t G_HALF = 62u << 12, G_QUARTER = 61u << 12;

static Color10 col(int r, int g, int b) { Color10 c; c.r = (uint16_t)r; c.g = (uint16_t)g; c.b = (uint16_t)b; return c; }

// One directional light pointing along (x, y, z) with a red diffuse color of 255; no table is used (every table is disabled), no
// attenuation, config 0. The fragment has the identity frame (normal +z, tangent +x) and the viewer along +z.
static LightingConfig base(float x, float y, float z) {
    LightingConfig c;
    c.max_light_index = 0;
    c.disable_lut_d0 = c.disable_lut_d1 = c.disable_lut_fr = c.disable_lut_rr = c.disable_lut_rg = c.disable_lut_rb = true;
    c.disable_spot_atten = 0xFF;
    c.disable_dist_atten = 0xFF;
    LightSource& l = c.light[0];
    l.directional = true;
    auto h = [](float v) -> uint16_t { return v == 0 ? 0 : v == 1 ? F1 : v == -1 ? FM1 : v == 2 ? F2 : 0; };
    l.position[0] = h(x); l.position[1] = h(y); l.position[2] = h(z);
    l.diffuse = col(255, 0, 0);
    return c;
}
static Fragment frag(float vx = 0, float vy = 0, float vz = 1) {
    Fragment f;
    f.view.x = vx; f.view.y = vy; f.view.z = vz;
    return f;
}
static LightingResult run(const LightingConfig& c, const LightingLuts& l, const Fragment& f) { return light(c, l, f); }
static LightingResult run(const LightingConfig& c) { LightingLuts l; return light(c, l, frag()); }

// A table of 256 entries that is 0 below `from` and 1.0 from there on (value 4095, step 0).
static void step_table(LightingLuts& l, int id, int from) {
    for (int i = 0; i < 256; i++) l.entry[id][i] = i < from ? 0 : 4095;
}
static void flat_table(LightingLuts& l, int id, uint32_t entry) {
    for (int i = 0; i < 256; i++) l.entry[id][i] = entry;
}

// One light of each kind. Directional along +z: L . N = 1, so red 255 -> 255; the alphas start at 1.0 -> 255; nothing else lights.
// Directional along (1, 0, 1): L = (1, 0, 1) / sqrt 2, L . N = 0.70710678, red 255 * 0.70710678 = 180.31 -> 180.
// A point light adds the view vector: position (1, 0, 0) + view (0, 0, 1) = (1, 0, 1), the same 180; position (0, 0, 1) + (0, 0, 1) = (0, 0, 2) -> +z, 255.
// Ambient: a light's ambient 100 in green is added whatever the angle: 100 -> 100. Global ambient 40 in blue, 40. Colors above 255 count: red 510 = 2.0, clamped to 255.
static void test_lt_diffuse_kinds() {
    LightingResult r = run(base(0, 0, 1));
    CHECK(r.primary == px(255, 0, 0, 255) && r.secondary == px(0, 0, 0, 255), "directional +z: red 255, alphas 255");
    CHECK(run(base(1, 0, 1)).primary == px(180, 0, 0, 255), "directional at 45 degrees: 255 / sqrt 2 = 180");
    LightingConfig p = base(1, 0, 0);
    p.light[0].directional = false;
    CHECK(run(p).primary == px(180, 0, 0, 255), "point light: position + view");
    p = base(0, 0, 1);
    p.light[0].directional = false;
    CHECK(run(p).primary == px(255, 0, 0, 255), "point light straight on");
    LightingConfig a = base(1, 0, 0);          // L . N = 0: only the ambients show
    a.light[0].ambient = col(0, 100, 0);
    a.global_ambient = col(0, 0, 40);
    CHECK(run(a).primary == px(0, 100, 40, 255), "light ambient and global ambient");
    LightingConfig big = base(0, 0, 1);
    big.light[0].diffuse = col(510, 0, 0);
    CHECK(run(big).primary.r == 255, "a color above 255 clamps");
    // Specular colors with no table are added whole: spec0 (200, 0, 0) + spec1 (0, 55, 0) -> (200, 55, 0).
    LightingConfig s = base(0, 0, 1);
    s.light[0].specular0 = col(200, 0, 0); s.light[0].specular1 = col(0, 55, 0);
    CHECK(run(s).secondary == px(200, 55, 0, 255), "both specular terms");
}

// Two-sided: the light behind the surface (L = -z, L . N = -1). One-sided clamps the dot to 0: red 0. Two-sided takes |L . N| = 1: 255.
// At (1, 0, -1): |-0.70710678| -> 180.
static void test_lt_two_sided() {
    CHECK(run(base(0, 0, -1)).primary.r == 0, "one-sided: behind the surface gives 0");
    LightingConfig c = base(0, 0, -1);
    c.light[0].two_sided_diffuse = true;
    CHECK(run(c).primary.r == 255, "two-sided: |-1| = 1");
    c = base(1, 0, -1);
    c.light[0].two_sided_diffuse = true;
    CHECK(run(c).primary.r == 180, "two-sided at 45 degrees");
}

// Each table input. The first distribution table (D0, absolute indexing) is a step: 0 below index 192, 1.0 from 192 up, so it answers
// "is this input at least 0.75". Specular 0 is white. N = +z in every case. The geometries (view V, light L):
//   NH: V = (1, 0, 1), L = (-1, 0, 1): the half vector is +z: N.H = 1; V.H, N.V, L.N = 0.7071
//   VH: V = L = +x: V.H = 1; N.H, N.V, L.N = 0
//   NV: V = +z, L = +x: N.V = 1; N.H = V.H = 0.7071, L.N = 0
//   LN: V = +x, L = +z: L.N = 1; N.V = 0, N.H = V.H = 0.7071
// so input X answers 255 in its own geometry and 0 in the other three.
static float geometry_light[4][3] = {{-1, 0, 1}, {1, 0, 0}, {1, 0, 0}, {0, 0, 1}};
static float geometry_view[4][3] = {{1, 0, 1}, {1, 0, 0}, {0, 0, 1}, {1, 0, 0}};
static int specular_red(int input, int geometry, bool config8 = false) {
    LightingConfig c = base(geometry_light[geometry][0], geometry_light[geometry][1], geometry_light[geometry][2]);
    c.config = config8 ? kLightConfig8 : kLightConfig0;
    c.light[0].diffuse = col(0, 0, 0);
    c.light[0].specular0 = col(255, 255, 255);
    c.disable_lut_d0 = false;
    c.input[kSlotD0] = (uint8_t)input;
    LightingLuts l;
    step_table(l, kLutD0, 192);
    return run(c, l, frag(geometry_view[geometry][0], geometry_view[geometry][1], geometry_view[geometry][2])).secondary.r;
}
static void test_lt_table_inputs() {
    const int inputs[4] = {kInNH, kInVH, kInNV, kInLN};
    for (int i = 0; i < 4; i++)
        for (int g = 0; g < 4; g++) {
            char what[80];
            snprintf(what, sizeof what, "input %d in geometry %d", inputs[i], g);
            CHECK(specular_red(inputs[i], g) == (i == g ? 255 : 0), what);
        }
    // The spotlight input: L . (spot direction / 2047). Direction +z (2047): L = +z gives 1, L = +x gives 0. The step is at 128.
    for (int geo = 0; geo < 2; geo++) {
        LightingConfig c = base(geo ? 1.f : 0.f, 0, geo ? 0.f : 1.f);
        c.light[0].diffuse = col(0, 0, 0); c.light[0].specular0 = col(255, 255, 255);
        c.light[0].spot[2] = 2047;
        c.disable_lut_d0 = false; c.input[kSlotD0] = kInSP;
        LightingLuts l; step_table(l, kLutD0, 128);
        CHECK(run(c, l, frag()).secondary.r == (geo ? 0 : 255), "spot input");
    }
    // The tangent input exists only in configuration 8. V = +z, L = +x: H = (0.7071, 0, 0.7071); across N it is (0.7071, 0, 0); along the default tangent +x: 0.7071 >= 0.5.
    LightingConfig c = base(1, 0, 0);
    c.light[0].diffuse = col(0, 0, 0); c.light[0].specular0 = col(255, 255, 255);
    c.disable_lut_d0 = false; c.input[kSlotD0] = kInCP;
    LightingLuts l; step_table(l, kLutD0, 128);
    c.config = kLightConfig8;
    CHECK(run(c, l, frag()).secondary.r == 255, "CP input in configuration 8");
    c.config = kLightConfig0;
    CHECK(run(c, l, frag()).secondary.r == 0, "CP input reads 0 outside configuration 8");
    // Half vector along N: L = V = +z: projection 0, below the step.
    LightingConfig c2 = base(0, 0, 1);
    c2.light[0].diffuse = col(0, 0, 0); c2.light[0].specular0 = col(255, 255, 255);
    c2.disable_lut_d0 = false; c2.input[kSlotD0] = kInCP; c2.config = kLightConfig8;
    CHECK(run(c2, l, frag()).secondary.r == 0, "CP input is 0 with the half vector along the normal");
}

// Table positions and values. Absolute: |x| (or max(x, 0) for a one-sided light) * 256, floored, 0..255; the rest is the fraction.
//   x = 0 -> 0, 0; x = 1 -> 255 with fraction 1 (256 - 255); x = 0.5 -> 128, 0; x = 128.25 / 256 -> 128, 0.25; x = -0.25 two-sided -> 64, 0; one-sided -> 0, 0.
//   x = 2 (an unnormalized normal) -> 255, 512 - 255 = 257: the fraction is not clamped.
// Signed: x * 128 floored, -128..127, stored as two's complement. x = 0 -> 0; x = 1 -> floor 128 -> 127, fraction 1; x = -1 -> -128 -> 128, 0;
//   x = -0.5 -> -64 -> 192; x = 1/128 -> 1, 0; x = -1/256 -> x * 128 = -0.5 -> floor -1 -> 255, fraction -0.5 + 1 = 0.5; x = -2 -> -128 -> 128, -256 + 128 = -128.
static void test_lt_lut_indexing() {
    uint8_t i; float f;
    lut_position(true, true, 0, &i, &f);               CHECK(i == 0 && f == 0, "abs 0");
    lut_position(true, true, 1, &i, &f);               CHECK(i == 255 && f == 1, "abs 1: index 255, fraction 1");
    lut_position(true, true, 0.5f, &i, &f);            CHECK(i == 128 && f == 0, "abs 0.5");
    lut_position(true, true, 128.25f / 256, &i, &f);   CHECK(i == 128 && f == 0.25f, "abs 128.25 / 256");
    lut_position(true, true, -0.25f, &i, &f);          CHECK(i == 64 && f == 0, "abs two-sided -0.25");
    lut_position(true, false, -0.25f, &i, &f);         CHECK(i == 0 && f == 0, "abs one-sided -0.25");
    lut_position(true, true, 2, &i, &f);               CHECK(i == 255 && f == 257, "abs 2 does not clamp its fraction");
    lut_position(false, true, 0, &i, &f);              CHECK(i == 0 && f == 0, "signed 0");
    lut_position(false, true, 1, &i, &f);              CHECK(i == 127 && f == 1, "signed 1");
    lut_position(false, true, -1, &i, &f);             CHECK(i == 128 && f == 0, "signed -1");
    lut_position(false, true, -0.5f, &i, &f);          CHECK(i == 192 && f == 0, "signed -0.5");
    lut_position(false, true, 1.0f / 128, &i, &f);     CHECK(i == 1 && f == 0, "signed 1 / 128");
    lut_position(false, true, -1.0f / 256, &i, &f);    CHECK(i == 255 && f == 0.5f, "signed -1 / 256: index 255, fraction 0.5");
    lut_position(false, false, -0.5f, &i, &f);         CHECK(i == 192, "signed ignores the light's sidedness");
    lut_position(false, true, -2, &i, &f);             CHECK(i == 128 && f == -128, "signed -2");

    // Entries: value 12 bits / 4095, step 11 bits / 2047, bit 23 its sign.
    CHECK(near(lut_entry_value(4095), 1.0f, 0) && near(lut_entry_value(0), 0, 0), "entry value");
    CHECK(near(lut_entry_step(2047u << 12), 1.0f, 0) && near(lut_entry_step(1u << 23 | 1024u << 12), -1024.0f / 2047, 0), "entry step and its sign");
    // Interpolation: entry 10 = value 1000, step +1.0; at fraction 0.5: 1000 / 4095 + 0.5 = 0.74420.
    // Entry 11 = value 4095, step -1024 / 2047 (= -0.50024); at fraction 0.5: 1 - 0.25012 = 0.74988.
    uint32_t t[256] = {};
    t[10] = 1000u | 2047u << 12;
    t[11] = 4095u | 1u << 23 | 1024u << 12;
    t[255] = 0u | 2047u << 12;
    CHECK(near(lut_sample(t, true, true, 10.5f / 256), 1000.0f / 4095 + 0.5f), "interpolates upward");
    CHECK(near(lut_sample(t, true, true, 11.5f / 256), 1.0f - 0.5f * 1024 / 2047), "interpolates downward (sign-magnitude)");
    CHECK(near(lut_sample(t, true, true, 1.0f), 1.0f, 0), "x = 1 reads entry 255 plus its whole step: 0 + 1.0");
    CHECK(near(lut_sample(t, true, true, 10.0f / 256), 1000.0f / 4095, 1e-6f), "on an entry: its value");
    // The scale codes.
    CHECK(lut_scale_value(0) == 1 && lut_scale_value(1) == 2 && lut_scale_value(2) == 4 && lut_scale_value(3) == 8, "scales up");
    CHECK(lut_scale_value(6) == 0.25f && lut_scale_value(7) == 0.5f && lut_scale_value(4) == 0 && lut_scale_value(5) == 0, "scales down, and the two that give 0");
    // In the loop: spec0 white * D0 = 0.5 (entry value 2048, 0.50012) with scale x2 -> 1.0005, clamp 255; scale 1/4 -> 0.12503 * 255 = 31.88 -> 31.
    LightingConfig c = base(0, 0, 1);
    c.light[0].diffuse = col(0, 0, 0); c.light[0].specular0 = col(255, 0, 0);
    c.disable_lut_d0 = false;
    LightingLuts l; flat_table(l, kLutD0, 2048);
    CHECK(run(c, l, frag()).secondary.r == 127, "table value 2048: 0.50012 * 255 = 127.5 -> 127");
    c.scale[kSlotD0] = 1;
    CHECK(run(c, l, frag()).secondary.r == 255, "x2 clamps");
    c.scale[kSlotD0] = 6;
    CHECK(run(c, l, frag()).secondary.r == 31, "x1/4 -> 31");
    c.scale[kSlotD0] = 4;
    CHECK(run(c, l, frag()).secondary.r == 0, "scale code 4 gives 0");
}

// Signed and absolute in the loop: the light-normal input with the light behind (L . N = -1, two-sided so abs reads 1).
// Signed table: 0 below index 128 (positive inputs), 1.0 from 128 on (negative inputs): -1 -> index 128 -> full: 255; +1 -> index 127, fraction 1: 0 + 0 = 0.
static void test_lt_signed_in_loop() {
    LightingLuts l; step_table(l, kLutD0, 128);
    LightingConfig c = base(0, 0, -1);
    c.light[0].diffuse = col(0, 0, 0); c.light[0].specular0 = col(255, 255, 255);
    c.disable_lut_d0 = false; c.input[kSlotD0] = kInLN; c.absolute_input[kSlotD0] = false;
    CHECK(run(c, l, frag()).secondary.r == 255, "signed: L.N = -1 reads the upper half");
    LightingConfig up = base(0, 0, 1);
    up.light[0].diffuse = col(0, 0, 0); up.light[0].specular0 = col(255, 255, 255);
    up.disable_lut_d0 = false; up.input[kSlotD0] = kInLN; up.absolute_input[kSlotD0] = false;
    CHECK(run(up, l, frag()).secondary.r == 0, "signed: L.N = +1 reads the lower half");
    // Absolute with the light behind: one-sided -> max(-1, 0) = 0 -> index 0 -> 0 (and the dot product clamp kills nothing: clamp is off). Two-sided: |-1| = 1 -> index 255 -> 255.
    LightingLuts a; step_table(a, kLutD0, 128);
    c.absolute_input[kSlotD0] = true;
    CHECK(run(c, a, frag()).secondary.r == 0, "absolute, one-sided: negative reads 0");
    c.light[0].two_sided_diffuse = true;
    CHECK(run(c, a, frag()).secondary.r == 255, "absolute, two-sided: |x|");
}

// Spotlight: the spot table (id 8 + light) multiplies diffuse and specular. Direction +z (2047): L = +z -> input 1 -> index 255 -> entry 255.
// Table entries all 4095 (1.0): diffuse 255. Direction -z: input -1: one-sided abs -> 0 -> index 0: table entry 0 = 0 -> 0. Two-sided -> |-1| = 1 -> full again.
// Scale code 6 (x 1/4) on a full table: 0.25 * 255 = 63.75 -> 63.
// Distance attenuation (table 16 + light): index from scale * |L| + bias. Directional light (0, 0, 2): |L| = 2. Scale 0.25: 0.5 -> index 128, fraction 0.
//   Entry 127 = 4095, entry 128 = 2048 (0.50012): 0.50012 * 255 = 127.5 -> 127. Bias 0.5 + 0.25 / 256 (raw (62 << 12) | 8), scale 0: 128.25 -> index 128,
//   fraction 0.25; entry 128 = value 0, step 1.0 -> 0.25 -> 63.75 -> 63.
static void test_lt_spot_distance() {
    LightingLuts l; flat_table(l, kLutSpot, 4095);
    LightingConfig c = base(0, 0, 1);
    c.disable_spot_atten = 0;
    c.input[kSlotSpot] = kInSP;
    c.light[0].spot[2] = 2047;
    CHECK(run(c, l, frag()).primary.r == 255, "spot: aimed at the fragment");
    c.scale[kSlotSpot] = 6;
    CHECK(run(c, l, frag()).primary.r == 63, "spot scale 1/4");
    c.scale[kSlotSpot] = 0;
    c.light[0].spot[2] = -2047;
    LightingLuts z; for (int i = 1; i < 256; i++) z.entry[kLutSpot][i] = 4095;       // entry 0 stays 0
    CHECK(run(c, z, frag()).primary.r == 0, "spot: pointing away, one-sided: input clamps to 0, entry 0");
    c.light[0].two_sided_diffuse = true;
    CHECK(run(c, z, frag()).primary.r == 255, "spot: pointing away, two-sided reads |x|");
    c.light[0].two_sided_diffuse = false;
    c.disable_spot_atten = 1;
    CHECK(run(c, z, frag()).primary.r == 255, "spot attenuation disabled for this light");
    // Light 1 in slot 0: the table and the disable bit are those of light 1.
    LightingConfig m = base(0, 0, 1);
    m.light[1] = m.light[0]; m.light[0].diffuse = col(0, 255, 0);
    m.light_enable[0] = 1;
    m.disable_spot_atten = (uint8_t)~2u;            // only light 1 has spot attenuation
    m.input[kSlotSpot] = kInSP; m.light[1].spot[2] = 2047;
    LightingLuts s1; flat_table(s1, kLutSpot + 1, 4095);
    CHECK(run(m, s1, frag()).primary.r == 255, "the spot table of the enabled light's own number (table 9, not table 8)");
    LightingLuts s0; flat_table(s0, kLutSpot, 4095);
    CHECK(run(m, s0, frag()).primary.r == 0, "table 8 is light 0's");
    // Distance attenuation in slot 0 = light 1: table 17.
    LightingConfig dm = base(0, 0, 1);
    dm.light[1] = dm.light[0];
    dm.light_enable[0] = 1;
    dm.disable_dist_atten = (uint8_t)~2u;
    dm.light[1].dist_atten_bias = 0;
    LightingLuts dl1; flat_table(dl1, kLutDistance + 1, 4095);
    CHECK(run(dm, dl1, frag()).primary.r == 255, "distance table 17 for light 1");
    LightingLuts dl0; flat_table(dl0, kLutDistance, 4095);
    CHECK(run(dm, dl0, frag()).primary.r == 0, "table 16 is light 0's");
    // Distance attenuation also scales the specular term: spec 255 * 0.50012 = 127.5 -> 127.
    LightingConfig ds = base(0, 0, 1);
    ds.light[0].diffuse = col(0, 0, 0); ds.light[0].specular0 = col(255, 0, 0);
    ds.disable_dist_atten = 0;
    LightingLuts dsl; flat_table(dsl, kLutDistance, 2048);
    CHECK(run(ds, dsl, frag()).secondary.r == 127, "distance attenuation on specular");
    // The spot direction is over 2047: 2047 gives exactly 1.0 (index 255, fraction 1): a table of "0 + step 1.0" returns the fraction: 254 or 255 of 255.
    LightingConfig sp = base(0, 0, 1);
    sp.light[0].diffuse = col(255, 0, 0);
    sp.disable_spot_atten = 0; sp.input[kSlotSpot] = kInSP; sp.light[0].spot[2] = 2047;
    LightingLuts spl; spl.entry[kLutSpot][255] = 0u | 2047u << 12;
    CHECK(run(sp, spl, frag()).primary.r >= 254, "spot direction 2047 is 1.0, not 2047 / 2048");

    LightingConfig d = base(0, 0, 2);
    d.disable_dist_atten = 0;
    d.light[0].dist_atten_scale = G_QUARTER;
    LightingLuts dl;
    for (int i = 0; i < 128; i++) dl.entry[kLutDistance][i] = 4095;
    for (int i = 128; i < 256; i++) dl.entry[kLutDistance][i] = 2048;
    CHECK(run(d, dl, frag()).primary.r == 127, "distance: 0.25 * 2 = 0.5 -> index 128");
    LightingConfig e = base(0, 0, 1);
    e.disable_dist_atten = 0;
    e.light[0].dist_atten_scale = 0;
    e.light[0].dist_atten_bias = G_HALF | 8;
    LightingLuts el; el.entry[kLutDistance][128] = 0u | 2047u << 12;
    CHECK(run(e, el, frag()).primary.r == 63, "distance: fraction 0.25 of a step of 1.0");
    e.disable_dist_atten = 1;
    CHECK(run(e, el, frag()).primary.r == 255, "distance attenuation disabled");
    // Beyond the table: scale * |L| + bias above 1 clamps to the last entry (255) at fraction 1: entry 255 = value 0, step 1.0 -> 1.0.
    LightingConfig f = base(0, 0, 2);
    f.disable_dist_atten = 0;
    f.light[0].dist_atten_scale = 63u << 12;       // 1.0 * 2 = 2 -> clamp 1
    LightingLuts fl; fl.entry[kLutDistance][255] = 0u | 2047u << 12;
    CHECK(run(f, fl, frag()).primary.r == 255, "distance clamps to the last entry with its whole step");
}

// Clamp highlights: with the light edge-on (L . N = 0) the specular term still shows (white 255) unless clamp highlights is set, which
// zeroes it whenever the diffuse dot product is 0. With the light straight on both give 255. A light behind a one-sided surface has
// dot 0 and is cut; two-sided, |-1| = 1, it stays.
static void test_lt_clamp_highlights() {
    auto spec = [](float x, float y, float z, bool clamp, bool two) {
        LightingConfig c = base(x, y, z);
        c.light[0].specular0 = col(255, 255, 255);
        c.clamp_highlights = clamp;
        c.light[0].two_sided_diffuse = two;
        return run(c).secondary.r;
    };
    CHECK(spec(1, 0, 0, false, false) == 255, "edge-on, no clamp: specular shows");
    CHECK(spec(1, 0, 0, true, false) == 0, "edge-on, clamp: cut");
    CHECK(spec(0, 0, 1, true, false) == 255, "straight on, clamp: kept");
    CHECK(spec(0, 0, -1, true, false) == 0, "behind, one-sided, clamp: cut");
    CHECK(spec(0, 0, -1, true, true) == 255, "behind, two-sided, clamp: kept");
    CHECK(spec(0, 0, -1, false, false) == 255, "behind, no clamp: kept");
}

// Geometric factor: min(dp / |H|^2, 1) on specular 0 and/or 1. V = +z, L = (1, 0, 1)/sqrt 2: H = (0.7071, 0, 1.7071), |H|^2 = 0.5 + 2.9142 = 3.4142,
// dp = 0.7071 -> 0.20711; 255 * 0.20711 = 52.8 -> 52. Straight on: |H|^2 = 4, dp = 1 -> 0.25 -> 63.75 -> 63.
// The factor stops at 1: V = (1, 0, -1) (normalized 0.7071, 0, -0.7071), L = +z: H = (0.7071, 0, 0.2929), |H|^2 = 0.5858, dp = 1 -> 1.707 -> 1: a specular 100 stays 100
// (without the min it would be 170). A view opposite the light gives H = 0: the factor is 0.
static void test_lt_geometric() {
    auto spec = [](float lx, float lz, bool g0, bool g1, int s0, int s1, float vx = 0, float vz = 1) {
        LightingConfig c = base(lx, 0, lz);
        c.light[0].diffuse = col(0, 0, 0);
        c.light[0].specular0 = col(s0, 0, 0); c.light[0].specular1 = col(s1, 0, 0);
        c.light[0].geometric_factor0 = g0; c.light[0].geometric_factor1 = g1;
        LightingLuts l;
        return light(c, l, frag(vx, 0, vz)).secondary.r;
    };
    CHECK(spec(1, 1, true, false, 255, 0) == 52, "geometric factor 0 on specular 0: 52");
    CHECK(spec(1, 1, false, false, 255, 0) == 255, "no flag: full");
    CHECK(spec(1, 1, false, true, 255, 0) == 255, "flag 1 does not touch specular 0");
    CHECK(spec(1, 1, false, true, 0, 255) == 52, "geometric factor 1 on specular 1");
    CHECK(spec(1, 1, true, false, 0, 255) == 255, "flag 0 does not touch specular 1");
    CHECK(spec(0, 1, true, false, 255, 0) == 63, "straight on: 1 / 4");
    CHECK(spec(0, 1, true, false, 100, 0, 1, -1) == 100, "the factor stops at 1");
    CHECK(spec(0, 1, true, false, 100, 0, 0, -1) == 0, "H = 0 gives a factor of 0");
}

// Bump. The texel is read as x = r / 127.5 - 1 (and y, z likewise). Normal map with renormalization: z = sqrt(max(1 - x^2 - y^2, 0)).
//   Texel (128, 128, 255): x = y = 0.0039216, z = sqrt(1 - 3.0759e-5) = 0.99998462: light +z: 255 * 0.99998462 = 254.996 -> 254 (flat: 255).
//   Texel (255, 128, 190) with renormalization off: (1, 0.0039, 0.4902) is used as it is; light +z: dot 0.4902; diffuse 100 -> 49.02 -> 49.
//   The same texel with renormalization on: x = 1, y = 0.0039: 1 - 1 - 1.5e-5 < 0 -> z = 0 -> dot 0 -> 0.
// Tangent map: the normal stays +z and the tangent becomes the texel: (0, 128, 128) -> (-1, ...): with the light along +x, V = +z (H across N = +0.7071 x), CP = -0.7071;
//   signed D0 table by CP: floor(-90.5) = -91 -> index 165: in the upper half -> 255. The default tangent +x gives +0.7071 -> index 90 -> 0.
static void test_lt_bump() {
    LightingConfig c = base(0, 0, 1);
    CHECK(run(c).primary.r == 255, "flat");
    Fragment f = frag();
    f.texture[1] = px(128, 128, 255, 0);
    c.bump_mode = kBumpNormalMap; c.bump_selector = 1;
    LightingLuts none;
    CHECK(light(c, none, f).primary.r == 254, "normal map, renormalized: 254");
    c.bump_selector = 0;
    CHECK(light(c, none, f).primary.r == 0, "the selector picks the texture (texture 0 is black: x = y = -1, z = 0 -> dot 0)");
    Fragment gy = frag(); gy.texture[0] = px(128, 0, 0, 0);       // x = 0.0039, y = -1: z = 0 only if y counts
    c.bump_selector = 0;
    CHECK(light(c, none, gy).primary.r == 0, "renormalization uses y as well as x");
    LightingConfig d = base(0, 0, 1);
    d.light[0].diffuse = col(100, 0, 0);
    d.bump_mode = kBumpNormalMap;
    d.disable_bump_renorm = true;
    Fragment g = frag();
    g.texture[0] = px(255, 128, 190, 0);
    CHECK(light(d, none, g).primary.r == 49, "normal map, not renormalized: 49");
    d.disable_bump_renorm = false;
    CHECK(light(d, none, g).primary.r == 0, "normal map, renormalized: z = 0");

    LightingConfig t = base(1, 0, 0);
    t.light[0].diffuse = col(0, 0, 0); t.light[0].specular0 = col(255, 255, 255);
    t.config = kLightConfig8; t.disable_lut_d0 = false; t.input[kSlotD0] = kInCP; t.absolute_input[kSlotD0] = false;
    LightingLuts l; step_table(l, kLutD0, 128);
    CHECK(light(t, l, frag()).secondary.r == 0, "default tangent: CP = +0.7071 reads the lower half");
    t.bump_mode = kBumpTangentMap;
    Fragment h = frag();
    h.texture[0] = px(0, 128, 128, 0);
    CHECK(light(t, l, h).secondary.r == 255, "tangent map: tangent -x reads the upper half");
    // A tangent map leaves the normal alone: the diffuse term is unchanged.
    LightingConfig u = base(0, 0, 1);
    u.bump_mode = kBumpTangentMap;
    CHECK(light(u, none, h).primary.r == 255, "tangent map does not move the normal");
    // The frame: the quaternion (0, s, 0, s) with s = 0.70710678 turns +z into +x (worked in docs/lighting.md). The light (1, 0, 1) then gives 0.7071 -> 180; the light +z gives 0.
    LightingConfig q = base(1, 0, 1);
    Fragment r = frag();
    r.quaternion[0] = 0; r.quaternion[1] = 0.70710678f; r.quaternion[2] = 0; r.quaternion[3] = 0.70710678f;
    CHECK(light(q, none, r).primary.r == 180, "rotated frame: the normal is +x");
    CHECK(light(base(0, 0, 1), none, r).primary.r == 0, "rotated frame: +z is edge-on");
}

// Eight lights. Each directional +z with a diffuse of 51 (0.2) in red: eight make 1.6, clamped to 255; three make 0.6 -> 153.
// Slots: light_enable maps slot -> light. Slots 0..2 -> lights 5, 2, 7 with red 51, green 102, blue 51; the other lights are 255 white and must not show: (51, 102, 51).
static void test_lt_eight_lights() {
    LightingConfig c = base(0, 0, 1);
    for (int n = 0; n < 8; n++) { c.light[n] = c.light[0]; c.light[n].diffuse = col(51, 0, 0); }
    LightingLuts l;
    c.max_light_index = 7;
    CHECK(run(c, l, frag()).primary.r == 255, "eight lights clamp");
    c.max_light_index = 2;
    CHECK(run(c, l, frag()).primary.r == 153, "three lights: 0.6 -> 153");
    c.max_light_index = 0;
    CHECK(run(c, l, frag()).primary.r == 51, "one light: 51");
    LightingConfig m = base(0, 0, 1);
    for (int n = 0; n < 8; n++) { m.light[n] = m.light[0]; m.light[n].diffuse = col(255, 255, 255); }
    m.light[5].diffuse = col(51, 0, 0); m.light[2].diffuse = col(0, 102, 0); m.light[7].diffuse = col(0, 0, 51);
    const uint8_t order[8] = {5, 2, 7, 0, 1, 3, 4, 6};
    for (int n = 0; n < 8; n++) m.light_enable[n] = order[n];
    m.max_light_index = 2;
    CHECK(run(m, l, frag()).primary == px(51, 102, 51, 255), "slots pick their own lights");
    m.max_light_index = 1;
    CHECK(run(m, l, frag()).primary == px(51, 102, 0, 255), "two slots");
}

// Fresnel: only the last slot applies it, and only to the alphas whose enable bits are set. Two lights, L = +z (slot 0) and L = +x (slot 1); the fresnel
// table takes L.N as an absolute input and is a step at 128: slot 0 would give 1.0, slot 1 gives 0.
// Configuration 0 has no fresnel table: the alphas stay 255. Shadow: texture 1 = (0, 255, 255, 128), selector 1: the primary red is multiplied by 0 -> 0, the
// secondary is not (shadow_secondary off); inverted, the multiplier is 1. The disable bit of the light removes it. Alpha shadow multiplies the fresnel alpha:
// fresnel 1.0 * (128 / 255) * 255 = 128.
// Reflect tables: configuration 8, RR a constant 2048 (0.50012), RG constant 4095, RB disabled (so it copies RR): spec1 white * (0.5, 1, 0.5) -> (127, 255, 127).
// Configuration 3 has no RR table: the reflection is 1 whatever the table holds: 255. Configuration 1 has no D0: the D0 table is not read. Configuration 2 has no spot table.
static void test_lt_fresnel_shadow_config() {
    LightingConfig c = base(0, 0, 1);
    c.max_light_index = 1;
    c.light[1] = c.light[0]; c.light[1].position[0] = F1; c.light[1].position[2] = 0;
    c.config = kLightConfig8; c.disable_lut_fr = false; c.input[kSlotFresnel] = kInLN;
    c.enable_primary_alpha = true;
    LightingLuts l; step_table(l, kLutFresnel, 128);
    LightingResult r = run(c, l, frag());
    CHECK(r.primary.a == 0 && r.secondary.a == 255, "fresnel from the last slot (0), primary alpha only");
    c.enable_secondary_alpha = true;
    CHECK(run(c, l, frag()).secondary.a == 0, "secondary alpha too");
    c.enable_primary_alpha = c.enable_secondary_alpha = false;
    CHECK(run(c, l, frag()).primary.a == 255, "neither enable bit: the alphas stay");
    c.enable_primary_alpha = true; c.config = kLightConfig0;
    CHECK(run(c, l, frag()).primary.a == 255, "configuration 0 has no fresnel table");
    // With the single light straight on, the fresnel value is 1.0: alpha 255; with a shadow alpha of 128/255 it becomes 128.
    LightingConfig s = base(0, 0, 1);
    s.config = kLightConfig8; s.disable_lut_fr = false; s.input[kSlotFresnel] = kInLN; s.enable_primary_alpha = true;
    s.enable_shadow = true; s.shadow_selector = 1; s.shadow_alpha = true;
    Fragment f = frag(); f.texture[1] = px(0, 255, 255, 128);
    CHECK(light(s, l, f).primary.a == 128, "alpha shadow: 1.0 * 128 / 255");
    s.enable_primary_alpha = false; s.enable_secondary_alpha = true;
    LightingResult sa = light(s, l, f);
    CHECK(sa.secondary.a == 128 && sa.primary.a == 255, "alpha shadow on the secondary alpha only");
    s.enable_primary_alpha = true; s.enable_secondary_alpha = false;
    s.shadow_alpha = false; s.shadow_primary = true;
    CHECK(light(s, l, f).primary.r == 0, "shadow on the primary color: red * 0");
    s.shadow_invert = true;
    CHECK(light(s, l, f).primary.r == 255, "inverted shadow: red * 1");
    s.shadow_invert = false; s.disable_shadow = 1;
    CHECK(light(s, l, f).primary.r == 255, "shadow disabled for the light");
    s.disable_shadow = 0; s.light[0].specular0 = col(200, 200, 0);
    CHECK(light(s, l, f).secondary.r == 200, "shadow_secondary off: specular untouched");
    s.shadow_secondary = true;
    CHECK(light(s, l, f).secondary.r == 0 && light(s, l, f).secondary.g == 200, "shadow_secondary on: red * 0, green * 1");

    LightingConfig g = base(0, 0, 1);
    g.light[0].diffuse = col(0, 0, 0); g.light[0].specular0 = col(0, 0, 0); g.light[0].specular1 = col(255, 255, 255);
    g.config = kLightConfig8; g.disable_lut_rr = false; g.disable_lut_rg = false;
    LightingLuts t;
    flat_table(t, kLutReflectR, 2048); flat_table(t, kLutReflectG, 4095); flat_table(t, kLutReflectB, 0);
    CHECK(run(g, t, frag()).secondary == px(127, 255, 127, 255), "reflect: RB disabled copies RR");
    g.disable_lut_rb = false;
    CHECK(run(g, t, frag()).secondary == px(127, 255, 0, 255), "reflect: RB enabled");
    g.config = kLightConfig4; g.disable_lut_rg = true; g.disable_lut_rb = true;
    CHECK(run(g, t, frag()).secondary == px(127, 127, 127, 255), "RG and RB disabled both copy RR");
    g.config = kLightConfig3;
    CHECK(run(g, t, frag()).secondary.r == 255, "configuration 3 has no RR table: the reflection is 1");
    // Configuration 1 has no D0 table: with D0 enabled and all zero the specular 0 stays whole.
    LightingConfig h = base(0, 0, 1);
    h.light[0].diffuse = col(0, 0, 0); h.light[0].specular0 = col(255, 0, 0);
    h.disable_lut_d0 = false;
    LightingLuts zero;
    h.config = kLightConfig0;
    CHECK(run(h, zero, frag()).secondary.r == 0, "configuration 0 reads D0 (all zero): 0");
    h.config = kLightConfig1;
    CHECK(run(h, zero, frag()).secondary.r == 255, "configuration 1 has no D0 table");
    // Configuration 2 has no spot table; 0 has.
    LightingConfig k = base(0, 0, 1);
    k.disable_spot_atten = 0; k.input[kSlotSpot] = kInSP; k.light[0].spot[2] = 2047;
    k.config = kLightConfig0;
    CHECK(run(k, zero, frag()).primary.r == 0, "configuration 0: the spot table (zero) cuts the light");
    k.config = kLightConfig2;
    CHECK(run(k, zero, frag()).primary.r == 255, "configuration 2 has no spot table");
    k.config = kLightConfig3;
    CHECK(run(k, zero, frag()).primary.r == 255, "configuration 3 has no spot table");
    // D1: configurations 0, 1 and 5 have no D1 table; 2 and 8 have it (an all-zero table cuts specular 1).
    LightingConfig d1 = base(0, 0, 1);
    d1.light[0].diffuse = col(0, 0, 0); d1.light[0].specular1 = col(255, 0, 0);
    d1.disable_lut_d1 = false;
    for (int id : {0, 1, 5}) { d1.config = (uint8_t)id; CHECK(run(d1, zero, frag()).secondary.r == 255, "no D1 table in this configuration"); }
    for (int id : {2, 3, 4, 6, 8}) { d1.config = (uint8_t)id; CHECK(run(d1, zero, frag()).secondary.r == 0, "D1 table in this configuration"); }
    // Fresnel: configurations 0, 2 and 4 have none; 1, 3, 5, 6 and 8 have it (the all-zero table makes the alpha 0).
    LightingConfig fr = base(0, 0, 1);
    fr.disable_lut_fr = false; fr.enable_primary_alpha = true; fr.input[kSlotFresnel] = kInLN;
    for (int id : {0, 2, 4}) { fr.config = (uint8_t)id; CHECK(run(fr, zero, frag()).primary.a == 255, "no fresnel table in this configuration"); }
    for (int id : {1, 3, 5, 6, 8}) { fr.config = (uint8_t)id; CHECK(run(fr, zero, frag()).primary.a == 0, "fresnel table in this configuration"); }
}

// The registers. Light 3 starts at word 0x30 of the block, global ambient at 0x80, and so on (docs/lighting.md has the map).
static void test_lt_registers() {
    uint32_t r[0xC0] = {};
    uint32_t* w = r + 0x30;
    w[0] = 255u << 20 | 1u << 10 | 2u; w[2] = 1023u << 20;
    w[4] = (uint32_t)F1 | (uint32_t)FM1 << 16; w[5] = F2;
    w[6] = 0x1FFFu | (uint32_t)2047 << 16; w[7] = 0x1000u;          // spot x = -1 (13-bit 0x1FFF), y = 2047, z = -4096
    w[9] = 0xF; w[10] = 0xFFFFF; w[11] = G_HALF;
    r[0x80] = 7u << 20 | 8u << 10 | 9u;
    r[0x82] = 5;
    r[0x83] = 1u | 1u << 2 | 1u << 3 | 8u << 4 | 1u << 16 | 1u << 17 | 1u << 18 | 1u << 19 | 2u << 22 | 3u << 24 | 1u << 27 | 2u << 28 | 1u << 30;
    r[0x84] = 0x81u | 0x42u << 8 | 1u << 16 | 1u << 19 | 1u << 22 | 0x24u << 24;
    r[0x90] = 1u << (4 * 1 + 1) | 1u << (4 * 6 + 1);                // the "disable" bits of D1 and RR: those two are signed
    r[0x91] = 5u << 0 | 3u << 8 | 4u << 24;
    r[0x92] = 6u << 4 | 2u << 12;
    r[0x99] = 0x76543210u ^ 0x00000F0Fu;
    LightingConfig c = LightingConfig::from_registers(r);
    const LightSource& l = c.light[3];
    CHECK(l.specular0.r == 255 && l.specular0.g == 1 && l.specular0.b == 2 && l.diffuse.r == 1023, "colors");
    CHECK(l.position[0] == F1 && l.position[1] == FM1 && l.position[2] == F2, "position words");
    CHECK(l.spot[0] == -1 && l.spot[1] == 2047 && l.spot[2] == -4096, "13-bit signed spot direction");
    CHECK(l.directional && l.two_sided_diffuse && l.geometric_factor0 && l.geometric_factor1 && l.dist_atten_bias == 0xFFFFF && l.dist_atten_scale == G_HALF, "light flags, 20-bit words");
    CHECK(c.global_ambient.r == 7 && c.global_ambient.g == 8 && c.global_ambient.b == 9 && c.max_light_index == 5, "ambient and light count");
    CHECK(c.enable_shadow && c.enable_primary_alpha && c.enable_secondary_alpha && c.config == 8 && c.shadow_primary && c.shadow_secondary && c.shadow_invert && c.shadow_alpha, "config 0 low bits");
    CHECK(c.bump_selector == 2 && c.shadow_selector == 3 && c.clamp_highlights && c.bump_mode == kBumpTangentMap && c.disable_bump_renorm, "config 0 high bits");
    CHECK(c.disable_shadow == 0x81 && c.disable_spot_atten == 0x42 && c.disable_dist_atten == 0x24, "per-light disable masks");
    CHECK(c.disable_lut_d0 && !c.disable_lut_d1 && c.disable_lut_fr && c.disable_lut_rb && !c.disable_lut_rr && !c.disable_lut_rg, "table disable bits");
    CHECK(c.absolute_input[kSlotD0] && !c.absolute_input[kSlotD1] && !c.absolute_input[kSlotReflectR] && c.absolute_input[kSlotSpot], "the register's bit is 'not absolute'");
    CHECK(c.input[kSlotD0] == 5 && c.input[kSlotSpot] == 3 && c.input[kSlotReflectR] == 4 && c.input[kSlotD1] == 0, "inputs");
    CHECK(c.scale[kSlotD1] == 6 && c.scale[kSlotFresnel] == 2 && c.scale[kSlotD0] == 0, "scales");
    CHECK(c.light_enable[0] == (0x76543210u ^ 0xF0Fu) % 8 && c.light_enable[1] == (((0x76543210u ^ 0xF0Fu) >> 4) & 7), "light slots");
    // Floats: 16-bit 1.0, -1.0, 2.0, 0.5, the smallest denormal 2^-24; 20-bit 1.0, 0.25 and the infinity.
    CHECK(f16_to_float(0x3C00) == 1 && f16_to_float(0xBC00) == -1 && f16_to_float(0x4000) == 2 && f16_to_float(0x3800) == 0.5f && f16_to_float(1) == std::ldexp(1.0f, -24), "16-bit floats");
    CHECK(f20_to_float(63u << 12) == 1 && f20_to_float(G_QUARTER) == 0.25f && f20_to_float(63u << 12 | 0x800) == 1.5f && std::isinf(f20_to_float(127u << 12)), "20-bit floats");
    // Table writes: type 3 (fresnel), starting at index 254, three words wrap to 0.
    LightingLuts luts;
    const uint32_t d[3] = {11, 22, 33};
    luts.write(3u << 8 | 254u, d, 3);
    CHECK(luts.entry[3][254] == 11 && luts.entry[3][255] == 22 && luts.entry[3][0] == 33, "table writes wrap at 256");
    luts.write(17u << 8 | 4u, d, 1);
    CHECK(luts.entry[17][4] == 11 && luts.entry[1][4] == 0, "table 17 is its own table");
    luts.write(25u << 8 | 4u, d, 1);
    CHECK(luts.entry[9][4] == 0 && luts.entry[1][4] == 0, "tables 24 and above do not exist: the write is dropped");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct { const char* name; void (*fn)(); } all[] = {
        {"lt_diffuse_kinds", test_lt_diffuse_kinds}, {"lt_two_sided", test_lt_two_sided}, {"lt_table_inputs", test_lt_table_inputs},
        {"lt_lut_indexing", test_lt_lut_indexing}, {"lt_signed_in_loop", test_lt_signed_in_loop}, {"lt_spot_distance", test_lt_spot_distance},
        {"lt_clamp_highlights", test_lt_clamp_highlights}, {"lt_geometric", test_lt_geometric}, {"lt_bump", test_lt_bump},
        {"lt_eight_lights", test_lt_eight_lights}, {"lt_fresnel_shadow_config", test_lt_fresnel_shadow_config}, {"lt_registers", test_lt_registers},
    };
    int ran = 0;
    for (auto& t : all) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) want = true;
        if (!want) continue;
        int before = g_failed;
        t.fn();
        ran++;
        printf("%s %s\n", g_failed == before ? "PASS" : "FAIL", t.name);
    }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !ran ? 1 : 0;
}
