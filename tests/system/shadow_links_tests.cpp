// Tests of the arriving Shadow Links (src/platform/system/shadow_links, src/game/streetpass/bounty_rule). Nothing of the game is read: the
// expected values are worked by hand from the rules in docs/streetpass.md. The names come from shared/strings.csv (ALBW_ROOT). The scratch
// folder comes from ALBW_WRITE_DIR (or --write-dir); without one the program refuses to run.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include "../../src/game/streetpass/bounty_rule.h"
#include "../../src/platform/fs/save_store.h"
#include "../../src/platform/system/shadow_links.h"
#include "../../src/platform/text/string_table.h"
#include "../native/quiet_faults.h"

namespace fs = std::filesystem;
using namespace albw_system;
using albw_fs::SaveStatus;
using albw_fs::SaveStore;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what) do { g_checks++; if (!(cond)) { g_failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); } } while (0)

static std::string g_root;
static std::string fresh(const char* name) {
    fs::path p = fs::u8path(g_root) / fs::u8path(name);
    std::error_code ec;
    fs::remove_all(p, ec);
    return p.u8string();
}
static const uint64_t kArrival = 15 * 60 * 60;   // 15 minutes of 1/60 s steps

static std::vector<std::u16string> names() {
    albw_text::StringTable t;
    const char* root = getenv("ALBW_ROOT");
    std::vector<std::string> p;
    t.load_file(std::string(root ? root : ".") + "/shared/strings.csv", &p);
    return load_shadow_names(t);
}

struct Rig {
    SaveStore store;
    StreetPassBox box;
    ShadowLinks sl;
    Rig(const std::string& dir, uint64_t seed = 7, const ShadowLinksConfig& c = ShadowLinksConfig(), size_t box_max = 20)
        : box(box_max), sl(c, &box, names()) {
        store.open(dir);
        box.load(&store);
        sl.load(&store, seed);
    }
};

static Progress progress_early() { return Progress(); }
static Progress progress_mid() {
    Progress p; p.max_hearts = 10; p.sword = 1; p.armor = 0; p.challenges_done = 8;
    for (int i = 0; i < 5; i++) p.item_level[i] = 1;
    return p;
}
static Progress progress_late() {
    Progress p; p.max_hearts = 20; p.sword = 2; p.armor = 2; p.challenges_done = 50;
    for (int i = 0; i < kBattleItems; i++) p.item_level[i] = 2;
    return p;
}

static void test_arrival_timing() {
    Rig r(fresh("timing"));
    r.sl.advance_to(500);                          // the baseline
    CHECK(r.sl.arrivals() == 0 && r.box.count() == 0, "the baseline brings nobody");
    r.sl.advance_to(500 + kArrival - 1);
    CHECK(r.box.count() == 0 && r.sl.remainder_steps() == kArrival - 1, "one step short of 15 minutes brings nobody");
    r.sl.advance_to(500 + kArrival);
    CHECK(r.box.count() == 1 && r.sl.arrivals() == 1 && r.sl.remainder_steps() == 0, "15 minutes of game time brings one");
    r.sl.advance_to(500 + kArrival);
    r.sl.advance_to(500 + kArrival - 10);
    CHECK(r.box.count() == 1, "a paused game, or a clock that goes back, brings nobody");
    r.sl.advance_to(500 + 4 * kArrival + 7);
    CHECK(r.box.count() == 4 && r.sl.remainder_steps() == 7, "an hour in all is four, with the part-way time kept");
    // 5 hours in uneven frames: exactly 20, none early
    Rig q(fresh("timing_long"), 9);
    uint64_t total = 0, seed = 99;
    q.sl.advance_to(0);
    bool exact = true;
    while (total < 5ull * 3600 * 60) {
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        total += 1 + (seed >> 33) % 9;
        q.sl.advance_to(total);
        if (q.sl.arrivals() != total / kArrival) exact = false;
    }
    CHECK(exact && q.sl.arrivals() == 20, "5 hours in uneven frames give exactly one arrival per 15 minutes, 20 in all");
    ShadowLinksConfig fast; fast.minutes_per_arrival = 1;
    Rig f(fresh("timing_fast"), 1, fast);
    f.sl.advance(3600);
    CHECK(f.box.count() == 1 && f.sl.steps_per_arrival() == 3600, "minutes_per_arrival counts minutes of 60 steps a second");
}

static void test_limit() {
    Rig r(fresh("limit"));
    r.sl.advance(25 * kArrival);
    CHECK(r.box.count() == 20 && r.sl.arrivals() == 20, "25 intervals of play leave 20 waiting, the Meadow's limit");
    r.sl.advance(3 * kArrival);
    CHECK(r.box.count() == 20 && r.sl.arrivals() == 20, "a full Meadow gets nobody more");
    auto ids = r.box.list_ids();
    r.box.remove(ids[0]);
    r.sl.advance(kArrival - 1);
    CHECK(r.box.count() == 19, "time spent while the Meadow was full is not banked");
    r.sl.advance(1);
    CHECK(r.box.count() == 20 && r.sl.arrivals() == 21, "a fought challenger makes room; the next interval fills it");
    ShadowLinksConfig few; few.max_signs = 3;
    Rig f(fresh("limit_cfg"), 1, few);
    f.sl.advance(10 * kArrival);
    CHECK(f.box.count() == 3, "max_signs lowers the limit");
    few.max_signs = 99;
    Rig g(fresh("limit_cap"), 1, few);
    g.sl.advance(30 * kArrival);
    CHECK(g.box.count() == 20, "max_signs cannot go above the game's 20");
}

static void test_bounty_by_hand() {
    // hearts 20 (80 quarters: (80 - 12) * 10 / 4 = 170), sword 2 -> byte 10 = 2 (100), armor 1 -> byte 11 = 1 (50), item 1 level 1 (50), item 15 (80)
    ShadowLinkFields f;
    f.hearts = 20; f.part_a = 2; f.part_b = 1; f.item_a = 1; f.mode_a = 1; f.item_b = 15; f.mode_b = 1;
    uint8_t rec[0x40];
    record_of(f, rec);
    CHECK(rec[8] == 80 && rec[10] == 2 && rec[11] == 1 && rec[0xc] == 1 && rec[0xe] == 1 && rec[0xd] == 1 && rec[0xf] == 15, "the record's bytes");
    CHECK(albw::shadow_bounty(rec) == 170 + 100 + 50 + 50 + 80, "the bounty adds up to 450 by hand");
    f.hearts = 3; f.part_a = 0; f.part_b = 0; f.item_a = 0; f.item_b = 0;
    record_of(f, rec);
    CHECK(albw::shadow_bounty(rec) == 50, "an empty record is held at the least, 50");
    f.hearts = 20; f.part_a = 2; f.part_b = 2; f.item_a = 9; f.mode_a = 2; f.item_b = 8; f.mode_b = 2; rec[1] = 1;
    record_of(f, rec); rec[1] = rec[2] = rec[3] = rec[4] = 1; rec[9] = 3;
    CHECK(albw::shadow_bounty(rec) == 999, "a record worth more is held at the most, 999");
    rec[0] = 1;
    CHECK(albw::shadow_bounty(rec) == 5, "a record with byte 0 set is the Gramps duel's 5");
    CHECK(albw::shadow_item_value(2, 9) == 100 && albw::shadow_item_value(1, 9) == 50 && albw::shadow_item_value(1, 16) == 80 && albw::shadow_item_value(2, 40) == 0,
          "item values");
}

static void tally(const Progress& p, uint64_t seed, int* lo, int* hi, double* mean, bool* inside) {
    *lo = 100000; *hi = 0; *inside = true;
    long sum = 0;
    const int N = 400;
    for (int i = 0; i < N; i++) {
        const Challenger c = make_challenger(p, seed, (uint32_t)i, u"Test");
        const ShadowLinkFields& f = c.fields;
        *lo = std::min(*lo, c.bounty); *hi = std::max(*hi, c.bounty); sum += c.bounty;
        if (c.bounty < 50 || c.bounty > 999) *inside = false;
        if (f.hearts < std::max(3, p.max_hearts - 2) || f.hearts > std::min(20, p.max_hearts + 2)) *inside = false;
        if (f.part_a < p.sword || f.part_a > std::min(2, p.sword + 1) || f.part_b < p.armor || f.part_b > std::min(2, p.armor + 1)) *inside = false;
        if (f.challenges > std::min(50, p.challenges_done + 3)) *inside = false;
        // each item is one the player owns or the first not owned
        int first_unowned = -1;
        for (int k = 0; k < kBattleItems; k++) if (p.item_level[k] == 0) { first_unowned = k; break; }
        for (int slot = 0; slot < 2; slot++) {
            const int id = slot ? f.item_b : f.item_a;
            if (!id) continue;
            int idx = -1;
            for (int k = 0; k < kBattleItems; k++) if (kBattleItemIds[k] == id) idx = k;
            if (idx < 0 || !(p.item_level[idx] > 0 || idx == first_unowned)) *inside = false;
        }
    }
    *mean = (double)sum / N;
}

static void test_matching() {
    int lo[3], hi[3]; double mean[3]; bool in[3];
    const Progress ps[3] = {progress_early(), progress_mid(), progress_late()};
    for (int k = 0; k < 3; k++) tally(ps[k], 4242, &lo[k], &hi[k], &mean[k], &in[k]);
    CHECK(in[0] && in[1] && in[2], "every challenger stays inside its window around the player's progress, with the game's 50 to 999");
    // early: hearts at most 5 (20), parts at most 1 (50 + 50), two items at most 50 each (level 1, first item only): at most 20 + 100 + 100 = 220
    CHECK(hi[0] <= 220, "a first-hour player meets nobody above 220 rupees");
    // late: hearts at least 18 (150), parts 2 and 2 (200), two items of at least 80 each: at least 510
    CHECK(lo[2] >= 510 && hi[2] <= 999, "a late-game player meets nobody below 510");
    CHECK(mean[0] < mean[1] && mean[1] < mean[2], "the bounty rises with the player's progress (early < middle < late)");
    CHECK(mean[0] < 200 && mean[2] > 520, "and the means are in their ranges");
    // the tier of the rule (below 400, 400, 700, 999) is shown to the player: all four are reachable across progress
}

static void test_validator() {
    const std::vector<std::u16string> nm = names();
    CHECK(nm.size() == 100, "the table holds 100 names");
    const Progress ps[3] = {progress_early(), progress_mid(), progress_late()};
    int checked = 0;
    bool all_ok = true, all_added = true, names_ok = true;
    SaveStore store;
    store.open(fresh("validator"));
    StreetPassBox box(20);
    box.load(&store);
    for (int k = 0; k < 3; k++) {
        for (uint32_t i = 0; i < 300; i++) {
            const Challenger c = make_challenger(ps[k], 1000 + k, i, pick_shadow_name(nm, 1000 + k, i));
            std::array<uint8_t, kBodySize> body;
            if (build_body(c.fields, &body) != AddStatus::Ok) { all_ok = false; continue; }
            if (check_body(body.data(), body.size(), true) != BodyCheck::Ok) all_ok = false;   // the port of the original validator 0x00560A68
            if (!name_ok(c.fields.name) || c.fields.name.size() > 10) names_ok = false;
            checked++;
            if (i < 3) { if (box.add_body(body) != AddStatus::Ok) all_added = false; }
            if (i < 3) { std::vector<uint64_t> ids = box.list_ids(); box.remove(ids.back()); }
        }
    }
    CHECK(checked == 900 && all_ok, "all 900 generated bodies pass the game's validator");
    CHECK(names_ok, "every generated name is 1 to 10 characters the name check accepts");
    CHECK(all_added, "and the box takes them");
}

static void test_names() {
    const std::vector<std::u16string> nm = names();
    std::set<std::u16string> seen;
    bool distinct = true;
    for (uint32_t n = 0; n < 100; n++) distinct = distinct && seen.insert(pick_shadow_name(nm, 5, n)).second;
    CHECK(distinct && seen.size() == 100, "the first 100 arrivals have 100 different names");
    std::set<std::u16string> second;
    for (uint32_t n = 100; n < 200; n++) second.insert(pick_shadow_name(nm, 5, n));
    CHECK(second.size() == 100, "the second round again uses every name once");
    bool order_differs = false, same = true;
    for (uint32_t n = 0; n < 100; n++) {
        if (pick_shadow_name(nm, 5, n) != pick_shadow_name(nm, 6, n)) order_differs = true;
        if (pick_shadow_name(nm, 5, n) != pick_shadow_name(nm, 5, n)) same = false;
    }
    CHECK(order_differs && same, "another save shuffles differently; the same save always gives the same name");
    std::set<std::u16string> uniq(nm.begin(), nm.end());
    CHECK(uniq.size() == nm.size(), "the table has no name twice");
    CHECK(pick_shadow_name({}, 1, 0) == u"Shadow", "with no table a plain name is used");
}

static std::vector<std::vector<uint8_t>> bodies(Rig& r) {
    std::vector<std::vector<uint8_t>> out;
    for (uint64_t id : r.box.list_ids()) { std::vector<uint8_t> m; r.box.read_message(id, &m); out.push_back(m); }
    return out;
}

static void test_seeded() {
    Rig a(fresh("seed_a"), 31), b(fresh("seed_b"), 31), c(fresh("seed_c"), 32);
    for (Rig* r : {&a, &b, &c}) r->sl.set_progress_source(progress_mid);
    a.sl.advance(8 * kArrival); b.sl.advance(8 * kArrival); c.sl.advance(8 * kArrival);
    CHECK(bodies(a) == bodies(b) && bodies(a).size() == 8, "the same save and play time give the same challengers");
    CHECK(bodies(a) != bodies(c), "another save gets different ones");
    CHECK(shadow_seed_from_bytes((const uint8_t*)"abc", 3) != shadow_seed_from_bytes((const uint8_t*)"abd", 3), "the seed follows the save's bytes");
    // the seed alone changes the gear, not only the names
    int different = 0;
    for (uint32_t i = 0; i < 50; i++) {
        const Challenger x = make_challenger(progress_mid(), 31, i, u"X"), y = make_challenger(progress_mid(), 32, i, u"X");
        uint8_t rx[0x40], ry[0x40];
        record_of(x.fields, rx); record_of(y.fields, ry);
        if (memcmp(rx, ry, 0x40) != 0) different++;
    }
    CHECK(different > 25, "another seed draws different hearts, upgrades and items");
    // progress changes what arrives, not when
    Rig d(fresh("seed_d"), 31);
    d.sl.set_progress_source(progress_late);
    d.sl.advance(8 * kArrival);
    CHECK(bodies(a) != bodies(d) && d.box.count() == 8, "a different progress draws different challengers");
}

static void test_config() {
    std::vector<std::string> pr;
    ShadowLinksConfig c = parse_shadow_links_config("", &pr);
    CHECK(c.enabled && c.minutes_per_arrival == 15 && c.max_signs == 20 && pr.empty(), "the defaults: on, 15 minutes, 20 signs");
    c = parse_shadow_links_config("[shadow_links]\nenabled = false\nminutes_per_arrival = 30\nmax_signs = 5\n", &pr);
    CHECK(!c.enabled && c.minutes_per_arrival == 30 && c.max_signs == 5 && pr.empty(), "the keys are read");
    c = parse_shadow_links_config("[shadow_links]\nminutes_per_arrival = 0\nmax_signs = 21\nenabled = 3\nbonus = 1\n[play_coins]\nstart = 4\n", &pr);
    CHECK(c.enabled && c.minutes_per_arrival == 15 && c.max_signs == 20 && pr.size() == 4, "bad values keep the defaults and are reported; other tables are left alone");
    c = parse_shadow_links_config(shadow_links_default_settings_section(), &pr);
    CHECK(c.enabled && c.minutes_per_arrival == 15 && c.max_signs == 20 && pr.empty(), "the commented default section reads back as the defaults");
    ShadowLinksConfig off; off.enabled = false;
    Rig r(fresh("off"), 1, off);
    r.sl.advance(40 * kArrival);
    CHECK(r.box.count() == 0 && r.sl.arrivals() == 0, "switched off, nobody arrives");
}

static void test_persist() {
    const std::string dir = fresh("persist");
    uint32_t before;
    std::vector<std::vector<uint8_t>> first;
    {
        Rig r(dir, 77);
        r.sl.set_progress_source(progress_mid);
        r.sl.advance(3 * kArrival + 1234);
        before = r.sl.arrivals();
        first = bodies(r);
        r.sl.flush();
    }
    {
        Rig r(dir, 77);
        r.sl.set_progress_source(progress_mid);
        CHECK(r.sl.arrivals() == 3 && before == 3 && r.sl.remainder_steps() == 1234, "the arrivals and the part-way time survive a restart");
        CHECK(bodies(r) == first, "and the waiting Shadow Links with them");
        r.sl.advance(kArrival - 1234);
        CHECK(r.box.count() == 4 && r.sl.arrivals() == 4, "the next arrival comes when 15 minutes in all have passed");
    }
    {
        Rig r(dir, 78);
        CHECK(r.sl.arrivals() == 0, "another save starts its own count");
    }
    // a damaged file is never read as it is: the store brings back the last good copy it keeps (docs/saves.md)
    {
        SaveStore s; s.open(dir);
        const uint8_t junk[20] = {1, 2, 3};
        const SaveStatus w = s.write(ShadowLinks::file_name(), 0, junk, 20);
        const SaveStatus cm = s.commit();
        CHECK(w == SaveStatus::Ok && cm == SaveStatus::Ok, "the damaged file was written");
    }
    {
        Rig r(dir, 77);
        CHECK(r.sl.arrivals() == 4, "a damaged file brings back the last good copy");
    }
    // with no good copy at all, a damaged file is a new game
    {
        const std::string d2 = fresh("persist_damaged");
        SaveStore s; s.open(d2);
        const uint8_t junk[20] = {1, 2, 3};
        s.create(ShadowLinks::file_name(), 20);
        s.write(ShadowLinks::file_name(), 0, junk, 20);
        s.commit();
        Rig r(d2, 77);
        CHECK(r.sl.arrivals() == 0 && r.box.count() == 0, "a damaged file with no good copy starts over");
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const char* env = getenv("ALBW_WRITE_DIR");
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--write-dir")) env = argv[i + 1];
    if (!env || !*env) { printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n"); return 2; }
    g_root = env;
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"shadow_arrival_timing", test_arrival_timing}, {"shadow_limit", test_limit}, {"shadow_bounty_by_hand", test_bounty_by_hand},
        {"shadow_matching", test_matching}, {"shadow_validator", test_validator}, {"shadow_names", test_names}, {"shadow_seeded", test_seeded},
        {"shadow_config", test_config}, {"shadow_persist", test_persist},
    };
    for (const T& t : tests) {
        bool want = argc < 2 || (argc == 3 && !strcmp(argv[1], "--write-dir"));
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("shadow_links_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
