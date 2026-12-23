// What the game's builders of GPU lists tell our renderer, against the words they write (docs/draw-record.md): each is run on made-up settings,
// its words read into registers, and every register compared with the state the record comes to (words_check.h). That the words are the
// original's is the differential tests' (render_pica_commands and the like). Only settings the 3DS has are made up: with others the words run
// into one another. `told_tests <name>` runs one; prints a line per failed check and "N checks, M failed".
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <random>

#include "../../src/game/graphics/display.h"
#include "../../src/game/graphics/state_commands.h"
#include "../../src/game/graphics/viewport.h"
#include "../../src/game/sdk/gr_render_parts.h"
#include "../../src/game/sdk/gr_shader.h"
#include "../../src/game/sdk/gr_shader_full.h"
#include "../../src/game/sdk/gr_texture.h"
#include "../../src/game/sdk/gr_vertex.h"
#include "../../src/game/sdk/gx.h"
#include "../native/quiet_faults.h"
#include "words_check.h"

using namespace albw_gfx::record;
using albw::display::StateBlock;

static int g_checks = 0, g_failed = 0;

static std::mt19937 g_random(395);
static uint32_t below(uint32_t n) { return uint32_t(g_random() % n); }
static uint8_t one(uint32_t n) { return uint8_t(below(n)); }
static float number() {
    static const float kSome[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 1e-30f, -1e-30f, 1e20f, 0.25f, 0.999999f};
    return below(3) ? kSome[below(10)] : (float(below(20001)) - 10000.0f) / 997.0f;
}

// `build` writes from the pointer it is given and answers the end. Its words, on the registers and the state the ones before left.
struct Both {
    albw_tests::WordsCheck words;
    Recorder recorder;
    std::vector<std::string> run(const std::function<uint32_t*(uint32_t*)>& build) {
        std::vector<uint32_t> out(4096);
        told = &recorder;
        const uint32_t* const end = build(out.data());
        told = nullptr;
        words.feed(out.data(), size_t(end - out.data()));
        recorder.draw(Draw());
        recorder.close();
        const Frame f = recorder.end_frame();
        return words.compare(f);
    }
};

static void check(const char* what, const std::vector<std::string>& said) {
    ++g_checks;
    if (said.empty())
        return;
    ++g_failed;
    if (g_failed <= 40)
        printf("FAILED %s: %s%s\n", what, said[0].c_str(), said.size() > 1 ? (" and " + std::to_string(said.size() - 1) + " more").c_str() : "");
}

// A state block with settings the 3DS has, its parts' pointers to itself.
static StateBlock block() {
    StateBlock s;
    s.m00 = one(2);
    s.m01 = one(5);
    s.m02 = one(5);
    for (uint8_t* p : {&s.m03, &s.m04, &s.m05, &s.m06})
        *p = one(15);
    for (uint8_t* p : {&s.m07, &s.m08, &s.m09, &s.m0A})
        *p = one(256);
    s.m10 = one(2);
    s.m11 = one(16);
    s.m18 = one(4) == 0;
    s.m19 = one(2);
    s.m1C = number();
    s.m24 = number();
    s.m28 = number();
    s.m30 = one(2);
    s.m31 = one(256);
    s.m32 = one(8);
    s.m38 = one(2);
    s.m39 = below(3) ? one(256) : 0;
    s.m3C = one(8);
    s.m40 = one(256);
    s.m44 = one(256);
    for (uint8_t* p : {&s.m48, &s.m49, &s.m4A})
        *p = one(8);
    s.m50 = below(3) ? one(16) : below(2) ? 0xF : 0;
    s.m54 = one(2);
    s.m55 = one(2);
    s.m56 = one(8);
    s.m5C = one(2);
    s.m5D = one(2);
    s.m5E = one(2);
    s.m64 = below(2) ? 0.0f : number();
    s.m68 = one(2);
    s.m6C = number();
    s.m70 = number();
    s.m74 = number();
    s.m78 = below(2) ? 24 : 16;
    return s;
}

static void point(StateBlock& s) { s.m0C = s.m14 = s.m2C = s.m34 = s.m4C = s.m58 = s.m60 = s.m7C = &s; }

static void state() {
    using namespace albw::display;
    using Writer = uint32_t* (*)(const StateBlock&, uint32_t*, bool);
    const std::pair<const char*, Writer> kParts[] = {{"cull", cullCommands}, {"blend", blendCommands}, {"logic operation", logicOpCommands}, {"alpha test", alphaTestCommands},
                                                     {"stencil", stencilCommands}, {"depth", depthCommands}, {"what is written", writeMaskCommands}};
    Both all;   // one after another, so that what one leaves alone has to stay
    for (int i = 0; i < 400; ++i) {
        StateBlock s = block();
        point(s);
        for (const auto& [name, write] : kParts) {
            const bool more = one(2);
            const auto build = [&, write = write](uint32_t* out) { return write(s, out, more); };
            Both alone;
            check(name, alone.run(build));
            check((std::string(name) + ", after others").c_str(), all.run(build));
        }
        const bool more = one(2), head = one(2);
        check("a shadow's output", all.run([&](uint32_t* out) { return depthRangeCommands(s, out, more, head); }));
        check("depth map", all.run([&](uint32_t* out) { return depthMapCommands(s, out); }));
        Both whole;
        check("a whole block", whole.run([&](uint32_t* out) { return stateBlockCommands(s, out, head); }));
        check("a whole block, after others", all.run([&](uint32_t* out) { return stateBlockCommands(s, out, head); }));
        if (i % 20 == 0)
            check("the default state, after others", all.run([&](uint32_t* out) { return stateDefaultCommands(out, head); }));
    }
    Both fresh;
    check("the default state", fresh.run([&](uint32_t* out) { return stateDefaultCommands(out, true); }));
}

static void fixed() {
    using namespace albw::display;
    for (uint32_t flag = 0; flag < 2; ++flag)
        for (uint32_t value = 0; value < 4; ++value) {
            Both b;
            check("the shape", b.run([&](uint32_t* out) { return fixedCommands(out, flag, value); }));
        }
    for (int head = 0; head < 2; ++head) {
        Both a, b;
        check("textures off", a.run([&](uint32_t* out) { return lightingHeadCommands(out, head); }));
        check("lights off", b.run([&](uint32_t* out) { return lightingEnableCommands(out, head); }));
    }
    Both b;
    check("a shader's state", b.run([&](uint32_t* out) { return shaderStateCommands(out); }));
}

static void combiner() {
    Both all;
    for (int i = 0; i < 400; ++i) {
        nn::gr::Combiner c;
        for (nn::gr::CombinerStage& s : c.stages) {
            s.m00 = one(10);
            s.m09 = one(10);
            for (int k = 0; k < 3; ++k) {
                s.m04[k] = one(16);
                s.m0D[k] = one(16);
                s.m01[k] = one(14);
                s.m0A[k] = one(8);
            }
            s.m07 = one(3);
            s.m10 = one(3);
            s.m08 = one(2);
            s.m11 = one(2);
            for (uint8_t& v : s.m12)
                v = one(256);
        }
        for (uint8_t& v : c.m90)
            v = one(256);
        check("the combiner", all.run([&](uint32_t* out) { return albw::display::combinerCommands(c, out); }));
    }
}

static void textures() {
    using namespace nn::gr;
    Both all;
    for (int i = 0; i < 600; ++i) {
        UnitSet set;
        Unit* const units[3] = {&set.first.unit, &set.second.unit, &set.others[0].unit};
        for (Unit* u : units) {
            u->m00 = 0x18000000 + below(0x600000) / 8 * 8;
            u->m04 = uint16_t(8u << below(8));
            u->m06 = uint16_t(8u << below(8));
            u->m08 = one(14);
            u->m09 = one(4);
            u->m0A = one(4);
            u->m0B = one(2);
            u->m0C = one(6);
            const float kBias[] = {0.0f, 0.5f, -0.75f, -16.0f, -20.0f, 15.99f, 16.0f, 40.0f, 1.0f / 256.0f, -1.0f / 256.0f};
            u->m10 = kBias[below(10)];
            u->m14[0] = one(8);
            u->m14[1] = one(8);
            for (int k = 2; k < 6; ++k)
                u->m14[k] = one(256);
        }
        set.first.kind = one(6);
        for (uint32_t& face : set.first.m20)
            face = 0x18000000 + below(0x600000) / 8 * 8;
        set.first.m34 = 0x18000000 + below(0x600000) / 8 * 8;
        set.second.kind = one(2);
        set.others[0].kind = one(2);
        set.others[0].m1D = one(2);
        const bool clear = one(2);
        check("the textures", all.run([&](uint32_t* out) { return writeTextureCommands(set, out, clear); }));
        check("one texture", all.run([&](uint32_t* out) {
            return i % 3 == 0 ? writeTexture0(set.first, out, clear) : i % 3 == 1 ? writeTexture1(set.second, out, clear) : writeTexture2(set.others[0], out, clear);
        }));
    }
}

// Made-up vertices: some arrays of one or several inputs, some constants, no input twice.
static void vertices() {
    using namespace nn::gr;
    static const uint32_t kBytes[16] = {1, 1, 2, 4, 2, 2, 4, 8, 3, 3, 6, 12, 4, 4, 8, 16};
    Both all;
    all.run([](uint32_t* out) { return albw::display::shaderStateCommands(out); });
    for (int i = 0; i < 600; ++i) {
        Vertex v;
        std::vector<int> free = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
        std::shuffle(free.begin(), free.end(), g_random);
        const auto take = [&] {
            const int r = free.back();
            free.pop_back();
            return r;
        };
        for (uint32_t a = below(4), at = 0; a > 0 && free.size() > 3; --a, at += 1 + below(3)) {
            LoadArray& array = v.arrays[at];
            array.address = 0x18000000 + 16 * below(0x10000);
            const uint32_t elements = 1 + below(3);
            for (uint32_t k = 0; k < elements; ++k) {
                array.types[k] = one(16);
                array.bytes[k] = kBytes[array.types[k]];
                array.regs[k] = take();
                v.enabled[array.regs[k]] = 1;
            }
            if (below(3) == 0) {   // some bytes left out at the end
                array.types[elements] = 3;
                array.bytes[elements] = 4 * (1 + below(4));
            }
        }
        for (uint32_t c = below(4) + (free.size() == 12); c > 0 && !free.empty(); --c) {
            const int r = take();
            v.enabled[r] = 1;
            v.consts[r].set = 1;
            for (float& f : v.consts[r].values)
                f = number();
        }
        check("the inputs", all.run([&](uint32_t* out) {
            out[11] = 0;
            return v.makeEnableCommands(out);
        }));
        IndexStream stream;
        stream.address = 0x18000000 + 2 * below(0x10000);
        stream.count = 3 + below(300);
        stream.bytes = one(2);
        check("a shape", all.run([&](uint32_t* out) { return makeDrawCommands(out, stream); }));
        check("the inputs taken back", all.run([&](uint32_t* out) { return v.makeDisableCommands(out); }));
    }
}

// A made-up binary: `count` shaders, the last a geometry shader when `geometry`, with constants of every kind.
static std::vector<uint8_t> binary(uint32_t count, bool geometry) {
    std::vector<uint8_t> b(8 + 4 * count);
    const auto put = [&](size_t at, uint32_t v) { std::memcpy(&b[at], &v, 4); };
    put(0, 0x424C5644);
    put(4, count);
    const size_t dvlp = b.size();
    const uint32_t code = 40 + below(600), descriptors = 1 + below(40);
    b.resize(dvlp + 0x28 + 4 * code + 8 * descriptors);
    put(dvlp + 8, 0x28);
    put(dvlp + 0xC, code);
    put(dvlp + 0x10, 0x28 + 4 * code);
    put(dvlp + 0x14, descriptors);
    for (size_t at = dvlp + 0x28; at < b.size(); at += 4)
        put(at, g_random());
    for (uint32_t i = 0; i < count; ++i) {
        const size_t d = b.size();
        put(8 + 4 * i, uint32_t(d));
        const uint32_t constants = below(20), outputs = 1 + below(5);
        b.resize(d + 0x40 + 0x14 * constants + 8 * outputs);
        const bool isGeometry = geometry && i == count - 1;
        b[d + 6] = isGeometry;
        put(d + 8, below(code));
        b[d + 0x14] = isGeometry ? one(3) : 0;
        put(d + 0x18, 0x40);
        put(d + 0x1C, constants);
        put(d + 0x28, 0x40 + 0x14 * constants);
        put(d + 0x2C, outputs);
        for (uint32_t c = 0; c < constants; ++c) {
            const size_t e = d + 0x40 + 0x14 * c;
            const uint32_t kind = below(4) ? 2 : below(2);
            const uint32_t reg = kind == 2 ? below(96) : kind == 1 ? below(4) : below(16);
            put(e, kind | reg << 16);
            for (int k = 0; k < 4; ++k)
                put(e + 4 + 4 * k, kind == 2 ? (below(5) ? g_random() & 0xFFFFFF : 0) : kind == 1 && k < 3 ? below(256) : kind == 0 && k == 0 ? below(2) : 0);
        }
        for (uint32_t o = 0; o < outputs; ++o) {
            put(d + 0x40 + 0x14 * constants + 8 * o, below(7) | o << 16);
            put(d + 0x40 + 0x14 * constants + 8 * o + 4, 1 + below(15));
        }
    }
    return b;
}

static void shaders() {
    using namespace nn::gr;
    Both all;
    for (int i = 0; i < 150; ++i) {
        const bool geometry = one(2);
        const uint32_t count = 1 + geometry + below(3);
        const std::vector<uint8_t> b = binary(count, geometry);
        const int32_t vertex = int32_t(below(count - geometry)), last = geometry && below(3) ? int32_t(count - 1) : -1;
        nn::gr::Shader small;
        std::vector<uint32_t> work(small.workBytes(b.data(), b.size()) / 4);
        nn::gr::Shader shader;
        shader.setUp(b.data(), b.size(), vertex, last, work.data(), work.size());
        check("a shader and its code", all.run([&](uint32_t* out) { return shader.writeFullCommands(out); }));
        const bool mode = one(2);
        check("a shader", all.run([&](uint32_t* out) { return shader.writeShaderCommands(out, mode); }));
        const auto full = std::make_unique<FullShader>();
        full->setUp(b.data(), uint32_t(b.size()), vertex, last);
        const auto put = [](const std::vector<uint32_t>& words, uint32_t* out) { return std::copy(words.begin(), words.end(), out); };
        check("the larger object's shader and its code", all.run([&](uint32_t* out) {
            std::vector<uint32_t> words;
            full->makeFullCommand(words);
            return put(words, out);
        }));
        check("the larger object's shader", all.run([&](uint32_t* out) {
            std::vector<uint32_t> words;
            full->makeShaderCommand(words, mode);
            return put(words, out);
        }));
    }
}

static void screens() {
    using namespace albw::display;
    Both all;
    for (int i = 0; i < 400; ++i) {
        albw::display::Scissor s;
        s.enabled = one(2);
        s.x = int32_t(below(300)) - 40;
        s.y = int32_t(below(500)) - 40;
        s.w = int32_t(below(300));
        s.h = int32_t(below(500));
        s.limitX = 0xF0;
        s.limitY = 0x190;
        check("the scissor", all.run([&](uint32_t* out) { return scissorCommands(s, out); }));
        const uint32_t rect[4] = {below(100), below(100), 1 + below(400), 1 + below(400)};
        check("the viewport", all.run([&](uint32_t* out) {
            albw::viewport_commands(reinterpret_cast<const uint8_t*>(rect), out);
            return out + 10;
        }));
        sead::ScreenSetup screen;
        screen.m00 = 0x1F000000 + 16 * below(0x10000);
        screen.m04 = decltype(screen.m04)(below(2) ? 0 : 2 + below(3));
        screen.m24 = 0x1F000000 + 16 * below(0x10000);
        screen.m28 = decltype(screen.m28)(below(3) ? 3 : below(2) ? 2 : 0);
        screen.m40 = decltype(screen.m40)(8 * (1 + below(60)));
        screen.m44 = decltype(screen.m44)(8 * (1 + below(60)));
        const uint32_t flags = below(8);
        const bool first = one(2);
        check("the screen's buffers", all.run([&](uint32_t* out) { return writeScreenCommands(screen, out, flags, first); }));
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const std::map<std::string, void (*)()> kTests = {{"state", state}, {"fixed", fixed}, {"combiner", combiner}, {"textures", textures},
                                                       {"vertices", vertices}, {"shaders", shaders}, {"screens", screens}};
    const auto it = kTests.find(argc > 1 ? argv[1] : "");
    if (it != kTests.end())
        it->second();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
