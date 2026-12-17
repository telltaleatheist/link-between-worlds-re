// Tests of the save-slot progress reader (src/platform/system/save_progress). Slots are made up from the layout in docs/saves.md: no game file is
// read. Expected values are worked by hand from that layout.
#include <cstdio>
#include <cstring>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "../../src/platform/system/save_progress.h"
#include "../../src/platform/system/shadow_links.h"
#include "../native/quiet_faults.h"

using namespace albw_system;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what) do { g_checks++; if (!(cond)) { g_failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); } } while (0)

static std::vector<uint8_t> blank_slot() {
    std::vector<uint8_t> s(kSlotSize, 0);
    s[kPlayerBlock + 0] = 12; s[kPlayerBlock + 1] = 12;             // a new game: 3 hearts
    s[kPlayerBlock + 8 + 31] = 2;                                    // the clothes' default
    return s;
}
static void seal(std::vector<uint8_t>& s) {
    uint32_t c = save_crc32(s.data(), kSlotPart1Crc);
    for (int i = 0; i < 4; i++) s[kSlotPart1Crc + i] = (uint8_t)(c >> (8 * i));
}
static Progress read(std::vector<uint8_t> s) {
    seal(s);
    Progress p;
    CHECK(read_slot_progress(s.data(), s.size(), &p) == SlotStatus::Ok, "a sealed slot reads");
    return p;
}

static void test_crc() {
    const uint8_t v[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(save_crc32(v, 9) == 0xCBF43926u, "the standard CRC-32 check value");
    CHECK(save_crc32(v, 0) == 0, "the CRC of nothing");
}

static void test_hearts() {
    struct { int q, hearts; } cases[] = {{12, 3}, {16, 4}, {40, 10}, {76, 19}, {80, 20}, {84, 20}, {255, 20}, {0, 3}, {11, 3}, {13, 3}, {47, 11}};
    for (auto& c : cases) {
        auto s = blank_slot();
        s[kPlayerBlock + 1] = (uint8_t)c.q;
        Progress p = read(s);
        char what[64];
        snprintf(what, sizeof what, "max life %d quarters is %d hearts", c.q, c.hearts);
        CHECK(p.max_hearts == c.hearts, what);
    }
    auto s = blank_slot();
    s[kPlayerBlock + 0] = 200;     // the current life never counts
    CHECK(read(s).max_hearts == 3, "current life does not change max hearts");
}

static void test_items() {
    // each battle item id reads from block + 8 + id
    for (int i = 0; i < kBattleItems; i++) {
        int id = kBattleItemIds[i];
        struct { int v, level; } cases[] = {{0, 0}, {1, 1}, {2, 1}, {3, 2}, {4, 2}, {5, 2}, {6, 0}, {7, 0}, {255, 0}};
        for (auto& c : cases) {
            auto s = blank_slot();
            s[kPlayerBlock + 8 + id] = (uint8_t)c.v;
            Progress p = read(s);
            char what[80];
            snprintf(what, sizeof what, "item id %d value %d is level %d", id, c.v, c.level);
            CHECK(p.item_level[i] == c.level, what);
            for (int j = 0; j < kBattleItems; j++) if (j != i) CHECK(p.item_level[j] == 0, "another item is not touched");
        }
    }
    // a byte that is not a battle item changes no item
    auto s = blank_slot();
    for (int id : {0, 10, 11, 12, 13, 14, 18, 30, 31, 44}) s[kPlayerBlock + 8 + id] = 3;
    Progress p = read(s);
    for (int j = 0; j < kBattleItems; j++) CHECK(p.item_level[j] == 0, "items outside the battle table are ignored");
}

static void test_gear() {
    struct { int v, tier; } cases[] = {{0, 0}, {1, 0}, {2, 0}, {3, 1}, {4, 2}, {5, 2}, {6, 0}, {200, 0}};
    for (auto& c : cases) {
        auto s = blank_slot();
        s[kPlayerBlock + 8 + 0] = (uint8_t)c.v;
        CHECK(read(s).sword == c.tier, "sword tier from item 0");
        CHECK(read(s).armor == 0, "the clothes are not the sword");
        s = blank_slot();
        s[kPlayerBlock + 8 + 31] = (uint8_t)c.v;
        CHECK(read(s).armor == c.tier, "armor tier from item 31");
        CHECK(read(s).sword == 0, "the sword is not the clothes");
    }
}

static void test_hostile() {
    Progress p;
    p.max_hearts = 99;
    auto s = blank_slot();
    seal(s);
    CHECK(read_slot_progress(nullptr, 0, &p) == SlotStatus::WrongSize && p.max_hearts == 3, "no bytes: a fresh game's progress");
    CHECK(read_slot_progress(s.data(), s.size() - 1, &p) == SlotStatus::WrongSize, "one byte short");
    std::vector<uint8_t> big(s.begin(), s.end()); big.push_back(0);
    CHECK(read_slot_progress(big.data(), big.size(), &p) == SlotStatus::WrongSize, "one byte long");
    s[kPlayerBlock + 1] = 80;       // changed after sealing: the checksum no longer matches
    p.max_hearts = 99;
    CHECK(read_slot_progress(s.data(), s.size(), &p) == SlotStatus::BadChecksum && p.max_hearts == 3, "a damaged slot reads as a fresh game");
    CHECK(read_slot_progress(s.data(), s.size(), &p, false) == SlotStatus::Ok && p.max_hearts == 20, "the checksum can be skipped");
    s = blank_slot(); seal(s);
    s[0xE00] = 0x55; s[0x1500] = 0x55;   // the other two parts are not this reader's
    CHECK(read_slot_progress(s.data(), s.size(), &p) == SlotStatus::Ok, "bytes after the first part do not count against it");
    // every possible byte in every field of the block, on a slot whose checksum is skipped: always in range
    for (int v = 0; v < 256; v++) {
        s = blank_slot();
        for (size_t i = 0; i < 0x1A0; i++) s[kPlayerBlock + i] = (uint8_t)(v + i * 7);
        read_slot_progress(s.data(), s.size(), &p, false);
        CHECK(p.max_hearts >= 3 && p.max_hearts <= 20 && p.sword >= 0 && p.sword <= 2 && p.armor >= 0 && p.armor <= 2, "values stay in range");
        for (int j = 0; j < kBattleItems; j++) CHECK(p.item_level[j] <= 2, "item levels stay in range");
    }
}

static void test_source() {
    auto s = blank_slot();
    s[kPlayerBlock + 1] = 60;
    s[kPlayerBlock + 8 + kBattleItemIds[2]] = 3;
    seal(s);
    int fetched = 0;
    auto src = make_progress_source([&](std::vector<uint8_t>* out) { fetched++; *out = s; return true; });
    Progress p = src();
    CHECK(p.max_hearts == 15 && p.item_level[2] == 2 && fetched == 1, "the source reads the current slot each time");
    s[kPlayerBlock + 1] = 80; seal(s);
    CHECK(src().max_hearts == 20 && fetched == 2, "and sees a later change");
    auto none = make_progress_source([](std::vector<uint8_t>*) { return false; });
    CHECK(none().max_hearts == 3, "no slot: a fresh game");
    auto null_fetch = make_progress_source(nullptr);
    CHECK(null_fetch().max_hearts == 3, "no fetch: a fresh game");
    // it feeds the matching: a 20-heart player is matched with 18 to 20 hearts
    Challenger ch = make_challenger(src(), 5, 1, u"Test");
    CHECK(ch.fields.hearts >= 18 && ch.fields.hearts <= 20, "a challenger matches the read hearts");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc == 2 && !strcmp(argv[1], "--crc")) {      // reads bytes on stdin, prints the game's CRC-32 of them (for the test against the original)
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);   // the bytes are data: no text-mode translation
#endif
        std::vector<uint8_t> in; int ch;
        while ((ch = getchar()) != EOF) in.push_back((uint8_t)ch);
        printf("%08x\n", save_crc32(in.data(), in.size()));
        return 0;
    }
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {{"saveprog_crc", test_crc}, {"saveprog_hearts", test_hearts}, {"saveprog_items", test_items},
                              {"saveprog_gear", test_gear}, {"saveprog_hostile", test_hostile}, {"saveprog_source", test_source}};
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("save_progress_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
