// Our shaders' own arithmetic (src/platform/gfx/renderer/shaders) run here as C++, with no graphics card, beside what it stands in for: the
// game's shaders for layouts and texts and for plain shapes in the interpreter (shader.h; read from the player's dump, ALBW_DUMP), and the combiner reference
// (combiner.h). docs/renderer.md, "The game's shaders".
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <random>

#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../../src/platform/gfx/combiner/combiner.h"
#include "../../src/platform/gfx/record/draw_record.h"
#include "../../src/platform/gfx/shader/shader.h"
#include "../native/quiet_faults.h"
#include "hlsl_for_cpp.h"

using namespace albw_gfx::shader;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                       \
    do {                                                                        \
        g_checks++;                                                             \
        if (!(cond)) {                                                          \
            g_failed++;                                                         \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, std::string(what).c_str()); \
        }                                                                       \
    } while (0)

namespace hlsl {
static Uniforms* g_uniforms;
static float4 row(int n) { const float* v = g_uniforms->f[n].v; return {v[3], v[2], v[1], v[0]}; }   // as record.hlsl's row() gives it
static bool layout_switch(int n) { return g_uniforms->b[n]; }
#include "../../src/platform/gfx/renderer/shaders/layout_vertex.hlsli"
static float4 shape_row(int n) { const float* v = g_uniforms->f[n].v; return {v[0], v[1], v[2], v[3]}; }
#include "../../src/platform/gfx/renderer/shaders/shape_vertex.hlsli"

static albw_gfx::CombinerConfig* g_combiner;
static int4 combiner_stage(int n) {
    const auto& s = g_combiner->stage[n];
    const auto packed = [](const uint8_t* a, int last) { return a[0] | a[1] << 4 | a[2] << 8 | last << 12; };
    return {packed(s.color_source, s.color_op), packed(s.color_operand, s.color_scale), packed(s.alpha_source, s.alpha_op), packed(s.alpha_operand, s.alpha_scale)};
}
static int4 of(albw_gfx::Rgba c) { return {c.r, c.g, c.b, c.a}; }
static int4 combiner_constant(int n) { return of(g_combiner->stage[n].constant); }
static int4 combiner_kept() { return of(g_combiner->buffer_color); }
static int combiner_keeps() { return g_combiner->buffer_update_color | g_combiner->buffer_update_alpha << 4; }
#include "../../src/platform/gfx/renderer/shaders/combiner.hlsli"
}  // namespace hlsl

// The game's nwfont2_RectDrawerShader: the one program of 228 words in the RegionBoot archive.
static bool game_shader(Program* out) {
    const char* const dump = std::getenv("ALBW_DUMP");
    albw_fs::RomFs fs;
    const auto file = dump && fs.open(dump) ? fs.open_file("/US/RegionBoot.szs") : nullptr;
    if (!file)
        return false;
    std::vector<uint8_t> packed(size_t(file->size()));
    const auto plain = std::make_shared<std::vector<uint8_t>>();
    albw_fs::Sarc archive;
    if (file->read_at(0, packed.data(), packed.size()) != packed.size() || albw_fs::yaz0_decompress(packed.data(), packed.size(), 128u << 20, plain.get()) != albw_fs::Yaz0Status::Ok || !archive.open(plain))
        return false;
    for (const albw_fs::SarcEntry& e : archive.entries())
        if (read_dvlb(archive.data(e), size_t(e.size), out) == Status::Ok && out->code.size() == 228)
            return true;
    return false;
}

static void layout_shader() {
    Program game;
    const bool have = game_shader(&game);
    CHECK(have, "ALBW_DUMP names no dump with the game's shader");
    if (!have)
        return;
    std::mt19937 r(1);
    const auto pick = [&](int n) { return int(r() % uint32_t(n)); };
    const auto among = [&](float a, float b) { return a + (b - a) * float(r() % 4097) / 4096.0f; };
    Uniforms u;
    hlsl::g_uniforms = &u;
    int bad = 0, kinds[2] = {0, 0};
    std::string first;
    for (int n = 0; n < 40000; ++n) {
        u = Uniforms();
        u.load_constants(game.entries[0]);
        const auto set = [&](int k, float a, float b, float c, float d) {
            const float q[4] = {d, c, b, a};
            u.set_float(k, q);
        };
        for (int k = 0; k < 96; ++k)
            if (k != 5) {   // the shader's own constants
                const float a = among(-2, 2), b = among(-2, 2), c = among(-2, 2), d = among(-2, 2);
                set(k, a, b, c, d);
            }
        if (pick(2))
            set(4, 0, 0, 0, 0);
        for (int k = 6; k < 9; ++k) {   // one over a texture's size
            const float a = 1.0f / float(8 << pick(6)), b = 1.0f / float(8 << pick(6));
            set(k, a, b, 1, 1);
        }
        for (int k = 0; k < 7; ++k)
            u.b[k] = k == 0 ? pick(2) : pick(4) == 0;
        ++kinds[u.b[0]];
        // The rectangle's record, as the game writes one: which rows its matrix and textures are in and its flags, in whole numbers and fractions.
        const int record = pick(20), matrix = pick(20), size = pick(50);
        const float flags = float(pick(256)) / 256.0f, half = float(pick(2)) * 0.5f, third = float(pick(50)) + float(pick(64)) / 64.0f;
        const float fourth = pick(3) ? float(1 + pick(50)) : among(0, 1);
        set(9 + record, float(matrix) + flags, float(size) + half, third, fourth);
        for (int corner = 0; corner < 4; ++corner) {
            Vec4 in[kInputs], out[kOutputs];
            const float q[4] = {float(record), float(corner), float(corner & 1), corner & 2 ? -1.0f : 0.0f};
            std::copy(q, q + 4, in[0].v);
            if (run(game, game.entries[0], u, in, out) != Status::Ok) {
                CHECK(false, "the game's shader doesn't end");
                return;
            }
            const auto p = hlsl::layout_vertex({q[0], q[1], q[2], q[3]});
            const float ours[14] = {p.position.x, p.position.y, p.position.z, p.position.w, p.color.x, p.color.y, p.color.z,
                                    p.color.w,    p.uv[0].x,    p.uv[0].y,    p.uv[1].x,    p.uv[1].y, p.uv[2].x, p.uv[2].y};
            float want[14];
            for (int k = 0; k < 4; ++k) {
                want[k] = out[0].v[k];
                want[4 + k] = out[1].v[k];
            }
            for (int k = 0; k < 3; ++k) {
                want[8 + 2 * k] = out[2 + k].v[0];
                want[9 + 2 * k] = out[2 + k].v[1];
            }
            for (int k = 0; k < 14; ++k)   // the 3DS keeps 16 bits of a number's digits where we keep 23, and sums that nearly cancel show it
                if (ours[k] != want[k] && !(std::isnan(ours[k]) && std::isnan(want[k])) && !(std::fabs(ours[k] - want[k]) / (1 + std::fabs(want[k])) < 4e-3f) && bad++ == 0)
                    first = "case " + std::to_string(n) + " corner " + std::to_string(corner) + " number " + std::to_string(k) + ": " + std::to_string(ours[k]) + ", not " + std::to_string(want[k]);
        }
    }
    CHECK(kinds[0] > 1000 && kinds[1] > 1000, "both of its ways, a layout's rectangle and a letter");
    CHECK(bad == 0, std::to_string(bad) + " of 2240000 numbers differ; " + first);
}

static void shape_shader() {
    Program game;
    const char* const dump = std::getenv("ALBW_DUMP");
    albw_fs::RomFs fs;
    const auto file = dump && fs.open(dump) ? fs.open_file("/World/Shader/primitive_renderer_ctr.bsm") : nullptr;
    std::vector<uint8_t> bytes(file ? size_t(file->size()) : 0);
    const bool have = file && file->read_at(0, bytes.data(), bytes.size()) == bytes.size() && read_dvlb(bytes.data(), bytes.size(), &game) == Status::Ok;
    CHECK(have, "ALBW_DUMP names no dump with the game's shader");
    if (!have)
        return;
    std::mt19937 r(3);
    const auto among = [&](float a, float b) { return a + (b - a) * float(r() % 4097) / 4096.0f; };
    Uniforms u;
    hlsl::g_uniforms = &u;
    int bad = 0;
    std::string first;
    for (int n = 0; n < 40000; ++n) {
        u = Uniforms();
        u.load_constants(game.entries[0]);
        for (int k = 0; k < 12; ++k) {
            const float q[4] = {among(-2, 2), among(-2, 2), among(-2, 2), among(-2, 2)};
            u.set_float(k, q);
        }
        Vec4 in[kInputs], out[kOutputs];
        for (int i = 0; i < 3; ++i)   // what no array gives is 0, 0 and 1, and the shader reads some of it
            for (int k = 0; k < 4; ++k)
                in[i].v[k] = k < 3 - i ? among(-2, 2) : float(k == 3);
        if (run(game, game.entries[0], u, in, out) != Status::Ok) {
            CHECK(false, "the game's shader doesn't end");
            return;
        }
        const auto of = [&](int i) { return hlsl::float4(in[i].v[0], in[i].v[1], in[i].v[2], in[i].v[3]); };
        const auto p = hlsl::shape_vertex(of(0), of(1), of(2));
        const float ours[10] = {p.position.x, p.position.y, p.position.z, p.position.w, p.color.x, p.color.y, p.color.z, p.color.w, p.uv.x, p.uv.y};
        for (int k = 0; k < 10; ++k) {
            const float want = out[k / 4].v[k % 4];
            if (!(std::fabs(ours[k] - want) / (1 + std::fabs(want)) < 4e-3f) && bad++ == 0)
                first = "case " + std::to_string(n) + " number " + std::to_string(k) + ": " + std::to_string(ours[k]) + ", not " + std::to_string(want);
        }
    }
    CHECK(bad == 0, std::to_string(bad) + " of 400000 numbers differ; " + first);
}

static void combiner_shader() {
    std::mt19937 r(2);
    const auto pick = [&](int n) { return uint8_t(r() % uint32_t(n)); };
    const auto color = [&] {
        const uint32_t v = r();
        return albw_gfx::Rgba{uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    };
    albw_gfx::CombinerConfig c;
    hlsl::g_combiner = &c;
    int bad = 0, first = -1;
    for (int n = 0; n < 300000; ++n) {
        for (auto& s : c.stage) {   // every number the 3DS can be given, those that mean nothing too
            for (int k = 0; k < 3; ++k) {
                s.color_source[k] = pick(16);
                s.alpha_source[k] = pick(16);
                s.color_operand[k] = pick(16);
                s.alpha_operand[k] = pick(8);
            }
            s.color_op = pick(16);
            s.alpha_op = pick(16);
            s.constant = color();
            s.color_scale = pick(4);
            s.alpha_scale = pick(4);
        }
        c.buffer_update_color = pick(16);
        c.buffer_update_alpha = pick(16);
        c.buffer_color = color();
        albw_gfx::CombinerInputs in;
        hlsl::CombinerIn ours;
        ours.primary = hlsl::of(in.primary = color());
        ours.fragment_primary = hlsl::of(in.fragment_primary = color());
        ours.fragment_secondary = hlsl::of(in.fragment_secondary = color());
        for (int k = 0; k < 3; ++k)
            ours.texture[k] = hlsl::of(in.texture[k] = color());
        const albw_gfx::Rgba want = combine(c, in);
        const hlsl::int4 got = hlsl::combine_pixel(ours);
        if ((want.r != got.x || want.g != got.y || want.b != got.z || want.a != got.w) && bad++ == 0)
            first = n;
    }
    CHECK(bad == 0, std::to_string(bad) + " of 300000 pixels differ, the first in case " + std::to_string(first));

    using albw_gfx::record::Compare;
    static const struct { Compare rule; bool less, equal, more; } kRules[] = {
        {Compare::Never, false, false, false}, {Compare::Always, true, true, true}, {Compare::Equal, false, true, false}, {Compare::NotEqual, true, false, true},
        {Compare::Less, true, false, false}, {Compare::LessOrEqual, true, true, false}, {Compare::Greater, false, false, true}, {Compare::GreaterOrEqual, false, true, true}};
    for (const auto& rule : kRules)
        CHECK(hlsl::alpha_passes(int(rule.rule), 99, 100) == rule.less && hlsl::alpha_passes(int(rule.rule), 100, 100) == rule.equal &&
                  hlsl::alpha_passes(int(rule.rule), 101, 100) == rule.more, "the alpha test's rule " + std::to_string(int(rule.rule)));
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    static const struct {
        const char* name;
        void (*run)();
    } kTests[] = {{"layout_shader", layout_shader}, {"shape_shader", shape_shader}, {"combiner_shader", combiner_shader}};
    for (const auto& t : kTests)
        if (argc > 1 && !std::strcmp(argv[1], t.name))
            t.run();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
