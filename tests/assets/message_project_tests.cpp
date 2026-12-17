// Tests of msbp_read_colors (src/platform/assets/message_project): the CLR1 section of the game's message project file, on made-up files and every
// refusal. No game byte is here.
#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/assets/message_project.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;
typedef std::vector<uint8_t> Bytes;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static void put32(Bytes& b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = (uint8_t)(v >> (8 * i)); }

// A project file: header, then the sections given as (magic, body), each padded to 16 bytes.
static Bytes make_project(const std::vector<std::pair<std::string, Bytes>>& secs) {
    Bytes b(0x20, 0);
    memcpy(&b[0], "MsgPrjBn", 8);
    b[8] = 0xFF; b[9] = 0xFE;
    b[0x0E] = (uint8_t)secs.size();
    for (const auto& s : secs) {
        const size_t at = b.size();
        b.resize(at + 16 + s.second.size(), 0);
        memcpy(&b[at], s.first.data(), 4);
        put32(b, at + 4, (uint32_t)s.second.size());
        if (!s.second.empty()) memcpy(&b[at + 16], s.second.data(), s.second.size());
        b.resize((b.size() + 15) & ~(size_t)15, 0);
    }
    return b;
}

static Bytes clr1(const std::vector<std::array<uint8_t, 4>>& colors) {
    Bytes b(4, 0);
    put32(b, 0, (uint32_t)colors.size());
    for (const auto& c : colors) b.insert(b.end(), c.begin(), c.end());
    return b;
}

static void test_mp_read() {
    std::vector<MsgColor> out;
    std::string why;
    const Bytes other = {1, 2, 3, 4, 5};
    const Bytes f = make_project({{"CLB1", other}, {"CLR1", clr1({{10, 20, 30, 40}, {50, 60, 70, 80}, {1, 2, 3, 4}})}, {"TAG2", other}});
    CHECK(msbp_read_colors(f.data(), f.size(), &out, &why) && out.size() == 3, "three colors are read, past a section that is not the color list");
    CHECK(out.size() == 3 && out[1].r == 50 && out[1].g == 60 && out[1].b == 70 && out[1].a == 80, "red, green, blue, alpha in that order");
    CHECK(out.size() == 3 && out[2].r == 1 && out[2].g == 2 && out[2].b == 3 && out[2].a == 4, "and the alpha is the fourth byte");
    const Bytes none = make_project({{"CLR1", clr1({})}});
    CHECK(msbp_read_colors(none.data(), none.size(), &out, &why) && out.empty(), "an empty list is a list");
}

static void test_mp_refusals() {
    std::vector<MsgColor> out;
    std::string why;
    const Bytes good = make_project({{"CLR1", clr1({{1, 2, 3, 4}, {5, 6, 7, 8}})}});
    CHECK(msbp_read_colors(good.data(), 0x10, &out, &why) == false && out.empty(), "a file shorter than its header is refused");
    Bytes b = good; b[0] = 'X';
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why), "another magic is refused");
    b = good; b[8] = 0xFE; b[9] = 0xFF;
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why), "a big-endian file is refused");
    b = good; put32(b, 0x20 + 4, 0x7FFFFFF0);
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why) && out.empty(), "a section that runs past the end is refused");
    b = good; put32(b, 0x20 + 16, 1000);
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why) && out.empty(), "more colors than the section holds are refused");
    b = good; put32(b, 0x20 + 4, 2);
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why), "a color section too small for its count is refused");
    b = good; put32(b, 0x20 + 16, 0xFFFFFFFF);
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why), "a count that would wrap is refused");
    const Bytes nolist = make_project({{"CLB1", Bytes{1, 2, 3, 4}}});
    CHECK(!msbp_read_colors(nolist.data(), nolist.size(), &out, &why) && why.find("color") != std::string::npos, "a file with no color section is refused in words");
    b = nolist; b[0x0E] = 9;
    CHECK(!msbp_read_colors(b.data(), b.size(), &out, &why) && why.find("cut short") != std::string::npos, "a section count that runs past the end is refused");
    // every prefix of a good file: a refusal or a clean read, never a crash
    bool ok = true;
    for (size_t n = 0; n <= good.size(); n++) { std::vector<MsgColor> o; std::string w; msbp_read_colors(good.data(), n, &o, &w); ok = ok && (o.size() == 0 || o.size() == 2); }
    CHECK(ok, "every prefix of a good file is read or refused");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"mp_read", test_mp_read}, {"mp_refusals", test_mp_refusals}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("message_project_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
