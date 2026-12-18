// Tests of Play Coins (src/platform/system/play_coins). Nothing of the game is read: the records are made here from the layout in
// docs/play-coins.md. The scratch folder comes from ALBW_WRITE_DIR (or --write-dir); without one the program refuses to run, so
// no test can touch a real folder.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../../src/platform/clock/game_clock.h"
#include "../../src/platform/fs/save_store.h"
#include "../../src/platform/system/game_coins.h"
#include "../../src/platform/system/play_coins.h"
#include "../native/quiet_faults.h"

namespace fs = std::filesystem;
using namespace albw_system;
using albw_fs::SaveStatus;
using albw_fs::SaveStore;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static std::string g_root;
static std::string fresh(const char* name) {
    fs::path p = fs::u8path(g_root) / fs::u8path(name);
    std::error_code ec;
    fs::remove_all(p, ec);
    return p.u8string();
}
static const uint64_t kCoin = 10800;   // 3 minutes of 1/60 s steps

struct Rig {
    SaveStore store;
    PlayCoins pc;
    explicit Rig(const std::string& dir, const PlayCoinsConfig& c = PlayCoinsConfig()) : pc(c) {
        store.open(dir);
        pc.load(&store);
    }
};

static std::vector<uint8_t> record(uint16_t coins, uint32_t magic = kRecordMagic, size_t n = kRecordSize) {
    std::vector<uint8_t> b(n, 0);
    for (int i = 0; i < 4 && i < (int)n; i++) b[i] = (uint8_t)(magic >> (8 * i));
    if (n >= 6) { b[4] = (uint8_t)coins; b[5] = (uint8_t)(coins >> 8); }
    return b;
}

static void test_play_earn() {
    std::string dir = fresh("earn");
    Rig r(dir);
    CHECK(r.pc.coins() == 10, "a new player has 10");
    r.pc.advance_to(1000);                      // the first call only sets the baseline
    CHECK(r.pc.coins() == 10, "the baseline earns nothing");
    r.pc.advance_to(1000 + kCoin - 1);
    CHECK(r.pc.coins() == 10 && r.pc.remainder_steps() == kCoin - 1, "one step short of 3 minutes earns nothing");
    r.pc.advance_to(1000 + kCoin);
    CHECK(r.pc.coins() == 11 && r.pc.remainder_steps() == 0, "3 minutes of game time is 1 coin");
    r.pc.advance_to(1000 + 2 * kCoin + 5);
    CHECK(r.pc.coins() == 12 && r.pc.remainder_steps() == 5, "the part-way remainder carries over");
    // time that does not move forward adds nothing
    r.pc.advance_to(1000 + kCoin);
    r.pc.advance_to(1000 + 2 * kCoin + 5);
    CHECK(r.pc.coins() == 12 && r.pc.remainder_steps() == 5, "a clock that goes back, or stands still, adds nothing");
    r.pc.advance_to(1000 + 2 * kCoin + 10);
    CHECK(r.pc.remainder_steps() == 10, "and counting goes on from the last high point");

    // a long run in uneven frames matches the closed form exactly at every check, with no drift
    std::string dir2 = fresh("earn_long");
    PlayCoinsConfig big; big.start = 0;
    Rig q(dir2, big);
    uint64_t total = 0, seed = 12345;
    q.pc.advance_to(0);
    bool exact = true;
    int checked = 0;
    while (total < 17ull * 3600 * 60) {          // 17 hours of steps
        seed = seed * 6364136223846793005ull + 1442695040888963407ull;
        uint64_t frame = 1 + (seed >> 33) % 7;   // 1 to 7 steps a frame
        total += frame;
        q.pc.advance_to(total);
        if (total % 997 < 7) {
            checked++;
            uint64_t want = total / kCoin; if (want > 300) want = 300;
            uint64_t rem = want >= 300 ? 0 : total % kCoin;
            if ((uint64_t)q.pc.coins() != want || q.pc.remainder_steps() != rem) exact = false;
        }
    }
    CHECK(checked > 1000 && exact, "17 hours in uneven frames match steps / 10800 exactly, with the cap");
    CHECK(q.pc.coins() == 300, "the cap holds after a long run");

    // with the real game clock: a stall of 10 s adds only the clock's cap (250 ms, 15 steps)
    std::string dir3 = fresh("earn_clock");
    Rig c(dir3);
    albw_clock::GameClock clock;
    uint64_t now = 1000000000ull;
    clock.begin_frame(now);
    c.pc.advance_to(clock.steps_run());
    for (int i = 0; i < 60; i++) {               // one second of 60 Hz frames
        now += 16666667;
        clock.begin_frame(now);
        while (clock.next_step()) {}
    }
    c.pc.advance_to(clock.steps_run());
    uint64_t before = c.pc.remainder_steps();
    now += 10ull * 1000000000;                    // a 10 s stall (a sleeping laptop)
    clock.begin_frame(now);
    while (clock.next_step()) {}
    c.pc.advance_to(clock.steps_run());
    uint64_t gained = c.pc.remainder_steps() - before;
    CHECK(before >= 59 && before <= 61, "a second of frames is about 60 steps");
    CHECK(gained <= 15, "a 10 second stall earns at most the clock's 250 ms");
    // a paused game: the clock does not run, nothing is earned
    uint64_t at = c.pc.remainder_steps();
    c.pc.advance_to(clock.steps_run());
    c.pc.advance_to(clock.steps_run());
    CHECK(c.pc.remainder_steps() == at, "a game that is not running earns nothing");

    PlayCoinsConfig fast; fast.minutes_per_coin = 1; fast.start = 0;
    Rig f(fresh("earn_fast"), fast);
    f.pc.advance(3600);
    CHECK(f.pc.coins() == 1 && f.pc.steps_per_coin() == 3600, "minutes_per_coin counts minutes of 60 steps a second");
}

static void test_play_cap() {
    PlayCoinsConfig c; c.start = 299;
    Rig r(fresh("cap"), c);
    r.pc.advance(kCoin - 1);
    r.pc.advance(1);
    CHECK(r.pc.coins() == 300, "299 and one more coin is 300");
    r.pc.advance(5 * kCoin);
    CHECK(r.pc.coins() == 300 && r.pc.remainder_steps() == 0, "at the cap nothing more is earned and nothing is banked");
    r.pc.advance(kCoin - 1);
    auto b = r.pc.read_file();
    (void)b;
    r.pc.write_file(record(299).data(), kRecordSize);
    r.pc.advance(1);
    CHECK(r.pc.coins() == 299, "after spending, earning starts fresh: no coin from the time spent at the cap");

    // time that passes while at the cap is not banked: a saved part-way remainder is dropped there
    {
        std::string d = fresh("cap_nobank");
        { Rig a(d); a.pc.advance(kCoin - 100); a.pc.flush(); }
        PlayCoinsConfig ten; ten.cap = 10;
        Rig b(d, ten);
        CHECK(b.pc.coins() == 10 && b.pc.remainder_steps() == kCoin - 100, "the saved remainder is loaded");
        b.pc.advance(50);
        CHECK(b.pc.remainder_steps() == 0, "at the cap the remainder is dropped");
        b.pc.read_file();
        b.pc.write_file(record(9).data(), kRecordSize);
        b.pc.advance(60);
        CHECK(b.pc.coins() == 9, "so the time at the cap earns no coin once there is room");
    }
    PlayCoinsConfig low; low.cap = 20; low.start = 19;
    Rig l(fresh("cap_low"), low);
    l.pc.advance(3 * kCoin);
    CHECK(l.pc.coins() == 20, "a lower configured cap stops earning there");

    PlayCoinsConfig huge; huge.cap = 5000; huge.start = 4000; huge.minutes_per_coin = 0;
    PlayCoins h(huge);
    CHECK(h.coins() == 300 && h.steps_per_coin() == 3600, "a cap above the game's 300 is held at 300, and 0 minutes at 1");
    auto bytes = h.read_file();
    CHECK(bytes[4] == 0x2C && bytes[5] == 0x01, "the file never shows more than 300 (0x012C)");

    // a saved count above a lowered cap is kept, not cut
    PlayCoinsConfig k; k.start = 250;
    std::string d2 = fresh("cap_kept");
    { Rig b(d2, k); b.pc.flush(); }
    PlayCoinsConfig lo; lo.cap = 100;
    Rig again(d2, lo);
    CHECK(again.pc.coins() == 250, "coins above a lowered cap are kept");
    again.pc.advance(10 * kCoin);
    CHECK(again.pc.coins() == 250, "and nothing more is earned");
    CHECK(again.pc.read_file()[4] == 250, "and the game sees them");
}

static void test_play_first_run() {
    std::string dir = fresh("first");
    {
        Rig r(dir);
        CHECK(r.pc.coins() == 10 && r.pc.dirty(), "no file: a new player with 10, to be saved");
        CHECK(r.pc.flush() == SaveStatus::Ok && !r.pc.dirty(), "the first flush writes the file");
        CHECK(fs::exists(fs::u8path(dir) / "PlayCoins.bin"), "the saved file is there");
    }
    {
        PlayCoinsConfig c; c.start = 25;
        Rig r(fresh("first_cfg"), c);
        CHECK(r.pc.coins() == 25, "the starting coins come from the config");
        PlayCoinsConfig z; z.start = 0;
        Rig q(fresh("first_zero"), z);
        CHECK(q.pc.coins() == 0, "a start of 0 is allowed");
    }
    // a damaged saved file is set aside and the player starts again at the start
    std::string d2 = fresh("first_bad");
    { Rig r(d2); r.pc.advance(7 * kCoin); r.pc.flush(); }
    {
        std::ofstream f(fs::u8path(d2) / "PlayCoins.bin", std::ios::binary | std::ios::trunc);
        f << "this is not a coin file....";
    }
    {
        SaveStore st2; st2.open(d2);
        PlayCoins pc2;
        CHECK(pc2.load(&st2) == SaveStatus::Ok && pc2.dirty() && pc2.coins() != 99, "a damaged file loads as a new player, to be saved again");
    }
    {
        // a wrong magic with a matching CRC is still not ours
        uint8_t b[16];
        memcpy(b, "PCN2", 4); b[4] = 77; b[5] = 0; b[6] = 0; b[7] = 0; memset(b + 8, 0, 4);
        uint32_t crc = albw_fs::save_crc32(b, 12);
        for (int i = 0; i < 4; i++) b[12 + i] = (uint8_t)(crc >> (8 * i));
        CHECK(!PlayCoins::saved_file_ok("PlayCoins.bin", b, 16), "a wrong magic with the right CRC is refused");
        memcpy(b, "PCN1", 4);
        crc = albw_fs::save_crc32(b, 12);
        for (int i = 0; i < 4; i++) b[12 + i] = (uint8_t)(crc >> (8 * i));
        CHECK(PlayCoins::saved_file_ok("PlayCoins.bin", b, 16), "the right magic and CRC pass");
        b[4] = 0x2D; b[5] = 0x01;
        crc = albw_fs::save_crc32(b, 12);
        for (int i = 0; i < 4; i++) b[12 + i] = (uint8_t)(crc >> (8 * i));
        CHECK(!PlayCoins::saved_file_ok("PlayCoins.bin", b, 16), "a count above 300 is refused");
    }
    {
        Rig r(d2);
        bool aside = false;
        for (auto& e : fs::directory_iterator(fs::u8path(d2))) if (e.path().filename().u8string().find(".bad") != std::string::npos) aside = true;
        CHECK(aside, "a damaged file is set aside, not overwritten");
        CHECK(r.pc.coins() == 10 || r.pc.coins() == 17, "the player has the backup's coins or the start");
    }
    // a bad CRC alone is damage
    std::string d3 = fresh("first_crc");
    { Rig r(d3); r.pc.advance(2 * kCoin); }
    {
        std::fstream f(fs::u8path(d3) / "PlayCoins.bin", std::ios::binary | std::ios::in | std::ios::out);
        f.seekp(4); f.put((char)99);
    }
    {
        Rig r(d3);
        CHECK(r.pc.coins() != 99, "a changed count with the old CRC is not trusted");
    }
}

static void test_play_spend() {
    std::string dir = fresh("spend");
    Rig r(dir);
    auto b = r.pc.read_file();
    CHECK(b[4] == 10, "the game reads 10");
    CHECK(r.pc.write_file(record(7).data(), kRecordSize) == WriteResult::Ok && r.pc.coins() == 7, "writing back 7 spends 3");
    CHECK(r.pc.write_file(record(7).data(), kRecordSize) == WriteResult::Unchanged, "the same count again changes nothing");
    {
        int touched = 0;
        r.store.set_hook([&](const char*, int) { touched++; return SaveStatus::Ok; });
        r.pc.write_file(record(7).data(), kRecordSize);
        r.pc.write_file(record(9).data(), kRecordSize);
        r.pc.write_file(record(7, 0).data(), kRecordSize);
        CHECK(touched == 0, "a write that changes nothing, or is refused, does not touch the store");
        r.store.set_hook(nullptr);
    }
    CHECK(r.pc.write_file(record(8).data(), kRecordSize) == WriteResult::Raised && r.pc.coins() == 7, "a write that raises the count is refused");
    CHECK(r.pc.write_file(record(300).data(), kRecordSize) == WriteResult::Raised && r.pc.coins() == 7, "so is a jump to the maximum");
    CHECK(r.pc.write_file(record(5, 0x1234).data(), kRecordSize) == WriteResult::BadRecord, "a record without the magic is refused");
    CHECK(r.pc.write_file(record(5, kRecordMagic, 19).data(), 19) == WriteResult::BadRecord, "a short record is refused");
    CHECK(r.pc.write_file(record(5, kRecordMagic, 21).data(), 21) == WriteResult::BadRecord, "a long record is refused");
    CHECK(r.pc.write_file(nullptr, kRecordSize) == WriteResult::BadRecord && r.pc.coins() == 7, "and nothing changed");
    CHECK(!r.pc.dirty(), "the spending was saved");
    // a coin earned between the read and the write-back is kept
    auto b2 = r.pc.read_file();
    CHECK(b2[4] == 7, "the game reads 7");
    r.pc.advance(kCoin);
    CHECK(r.pc.coins() == 8, "a coin is earned meanwhile");
    CHECK(r.pc.write_file(record(4).data(), kRecordSize) == WriteResult::Ok && r.pc.coins() == 5, "spending 3 of what was read leaves 5 (the new coin stays)");
    // all the way down
    r.pc.read_file();
    CHECK(r.pc.write_file(record(0).data(), kRecordSize) == WriteResult::Ok && r.pc.coins() == 0, "spending to 0 works");
    // a write with no read first is measured from the current count
    std::string d2 = fresh("spend_noread");
    Rig q(d2);
    CHECK(q.pc.write_file(record(4).data(), kRecordSize) == WriteResult::Ok && q.pc.coins() == 4, "a write before any read counts from the current coins");
    // the other fields of a write-back are not taken
    std::string d3 = fresh("spend_fields");
    Rig p(d3);
    p.pc.read_file();
    auto rec = record(9);
    rec[6] = 10; rec[8] = 0xFF; rec[12] = 0xFF; rec[16] = 0xFF;
    CHECK(p.pc.write_file(rec.data(), kRecordSize) == WriteResult::Ok && p.pc.coins() == 9, "only the count is taken from a write-back");
    CHECK(p.pc.read_file()[8] == 0, "the step total served is still ours");
}

// The game's four library calls (GameCoins): what GameCoin's work (0x0034B1DC) gets back.
static void test_play_library() {
    std::string dir = fresh("library");
    Rig r(dir);
    GameCoins lib(&r.pc);
    lib.open();
    uint16_t count = 0xA5A5;
    CHECK(lib.read(&count) == GameCoins::kResultOk && count == 10, "a read gives the count, 10 to start, and 0");
    count = 0xA5A5;
    CHECK(lib.spend(&count, 1) == GameCoins::kResultOk && count == 9 && r.pc.coins() == 9, "spending 1 leaves 9");
    CHECK(!r.pc.dirty(), "and the spending is saved");
    count = 0xA5A5;
    CHECK(lib.spend(&count, 10) == GameCoins::kResultNotEnough && count == 0xA5A5 && r.pc.coins() == 9,
          "spending more than there is gives 0xC8A11465, no count, and nothing spent");
    CHECK(lib.spend(&count, 9) == GameCoins::kResultOk && count == 0 && r.pc.coins() == 0, "spending all of it leaves 0");
    CHECK(lib.spend(&count, 0) == GameCoins::kResultOk && count == 0, "spending none of none is allowed");
    CHECK(lib.spend(&count, 1) == GameCoins::kResultNotEnough, "and one of none is not");
    r.pc.advance(kCoin);
    CHECK(lib.read(&count) == GameCoins::kResultOk && count == 1, "a coin earned shows at the next read");
    lib.close();
    Rig again(dir);
    CHECK(again.pc.coins() == 1, "what was spent and earned is there after a restart");
}

static void test_play_persist() {
    std::string dir = fresh("persist");
    {
        Rig r(dir);
        r.pc.advance_to(0);
        r.pc.advance_to(3 * kCoin + 100);
        r.pc.read_file();
        r.pc.write_file(record(8).data(), kRecordSize);       // 13 were read
    }
    {
        Rig r(dir);
        CHECK(r.pc.coins() == 8, "a restart has the spent count");
        CHECK(r.pc.remainder_steps() == 100, "and the part-way time as last saved");
    }
    // the remainder saved with a coin survives
    std::string d2 = fresh("persist_rem");
    {
        Rig r(d2);
        r.pc.advance(2 * kCoin + 123);
        r.pc.flush();
        r.pc.advance(0);
    }
    {
        Rig r(d2);
        CHECK(r.pc.coins() == 12 && r.pc.remainder_steps() == 123, "coins and remainder come back exactly after a flush");
    }
    // a coin earned is saved without anyone flushing
    {
        std::string d = fresh("persist_earn");
        { Rig r(d); r.pc.flush(); r.pc.advance(kCoin + 9); }
        Rig r(d);
        CHECK(r.pc.coins() == 11 && r.pc.remainder_steps() == 9, "an earned coin is in the file already");
    }
    // a crash at every step of a spend: the old or the new count, never anything else
    std::vector<std::string> steps;
    {
        std::string d = fresh("crash_probe");
        Rig r(d);
        r.pc.flush();
        r.store.set_hook([&](const char* s, int) { steps.push_back(s); return SaveStatus::Ok; });
        r.pc.read_file();
        r.pc.write_file(record(6).data(), kRecordSize);
    }
    CHECK(steps.size() > 8, "a spend goes through the store's steps");
    for (size_t k = 0; k < steps.size(); k++) {
        std::string d = fresh(("crash_" + std::to_string(k)).c_str());
        {
            Rig r(d);
            r.pc.flush();
            size_t n = 0;
            r.store.set_hook([&](const char*, int) { return n++ == k ? SaveStatus::Crashed : SaveStatus::Ok; });
            r.pc.read_file();
            r.pc.write_file(record(6).data(), kRecordSize);
        }
        Rig after(d);
        int c = after.pc.coins();
        CHECK(c == 10 || c == 6, ("a crash at step " + steps[k] + " leaves the old or the new count").c_str());
        CHECK(after.pc.coins() == c && !after.pc.dirty(), "and the file is sound");
    }
    // a full disk: the spending is kept in memory, reported, and saved by the next flush
    {
        std::string d = fresh("full");
        Rig r(d);
        r.pc.flush();
        bool fail = true;
        r.store.set_hook([&](const char* s, int) { return fail && !strcmp(s, "commit.sync_temp") ? SaveStatus::NoSpace : SaveStatus::Ok; });
        r.pc.read_file();
        CHECK(r.pc.write_file(record(6).data(), kRecordSize) == WriteResult::NotSaved, "a full disk is reported");
        CHECK(r.pc.coins() == 6 && r.pc.dirty() && r.pc.last_save_status() == SaveStatus::NoSpace, "spending stays in memory, to be saved later");
        { Rig other(d); CHECK(other.pc.coins() == 10, "and the file on disk still has the old count"); }
        fail = false;
        CHECK(r.pc.flush() == SaveStatus::Ok && !r.pc.dirty(), "the next flush saves it");
        { Rig other(d); CHECK(other.pc.coins() == 6, "and it is there after a restart"); }
    }
    // earning through a crash: the coin earned is saved by the commit, or the old state stands
    {
        std::string d = fresh("earn_crash");
        { Rig r(d); r.pc.flush(); }
        {
            Rig r(d);
            r.store.set_hook([&](const char* s, int) { return !strcmp(s, "commit.journal_rename") ? SaveStatus::Crashed : SaveStatus::Ok; });
            r.pc.advance(kCoin + 7);
        }
        Rig after(d);
        CHECK((after.pc.coins() == 10 && after.pc.remainder_steps() == 0) || (after.pc.coins() == 11 && after.pc.remainder_steps() == 7), "a crash while saving an earned coin leaves the old or the new state");
    }
}

static void test_play_layout() {
    PlayCoins p;
    p.set_pedometer_total(0x01020304);
    auto b = p.read_file();
    CHECK(b.size() == 0x14, "the record is 20 bytes (003CE6EC creates it at 0x14)");
    CHECK(b[0] == 0x00 && b[1] == 0x4F && b[2] == 0 && b[3] == 0, "the first word is 0x4F00 (003CE4F8)");
    CHECK(b[4] == 10 && b[5] == 0, "the coin count is a u16 at +4 (003CE164)");
    CHECK(b[6] == 0 && b[7] == 0, "coins earned today, a u16 at +6, is 0");
    CHECK(b[8] == 4 && b[9] == 3 && b[10] == 2 && b[11] == 1, "the step total is a u32 at +8 (003CE154)");
    CHECK(b[12] == 0 && b[13] == 0 && b[14] == 0 && b[15] == 0, "the day's steps at +0xC is 0");
    CHECK(b[0x10] == (2000 & 0xFF) && b[0x11] == (2000 >> 8) && b[0x12] == 1 && b[0x13] == 1, "a date at +0x10: year u16, month, day");
    PlayCoinsConfig c; c.start = 300;
    PlayCoins q(c);
    auto b2 = q.read_file();
    CHECK(b2[4] == 0x2C && b2[5] == 0x01, "300 is 0x012C, little-endian");
    CHECK(PlayCoins::saved_file_ok("PlayCoins.bin", b.data(), b.size()) == false, "a game record is not a saved file");
    CHECK(PlayCoins::saved_file_ok("Other.bin", b.data(), b.size()), "other names are not ours to judge");
}

static void test_play_config() {
    std::vector<std::string> pr;
    PlayCoinsConfig d = parse_play_coins_config("", &pr);
    CHECK(d.start == 10 && d.minutes_per_coin == 3 && d.cap == 300 && pr.empty(), "defaults are #802's: 10, 3 minutes, 300");
    PlayCoinsConfig c = parse_play_coins_config("[play_coins]\nstart = 40\nminutes_per_coin = 2\ncap = 150\n", &pr);
    CHECK(c.start == 40 && c.minutes_per_coin == 2 && c.cap == 150 && pr.empty(), "all three keys are read");
    c = parse_play_coins_config("[play_coins]\ncap = 301\n", &pr);
    CHECK(c.cap == 300 && pr.size() == 1, "a cap above the game's 300 is refused and reported");
    c = parse_play_coins_config("[play_coins]\ncap = 0\nminutes_per_coin = 0\nstart = -1\n", &pr);
    CHECK(c.cap == 300 && c.minutes_per_coin == 3 && c.start == 10 && pr.size() == 3, "zero and negative values keep the defaults");
    c = parse_play_coins_config("[play_coins]\nstart = \"many\"\n", &pr);
    CHECK(c.start == 10 && pr.size() == 1, "a value of the wrong kind keeps the default");
    c = parse_play_coins_config("[play_coins]\nstart = 200\ncap = 100\n", &pr);
    CHECK(c.start == 100 && c.cap == 100 && pr.size() == 1, "a start above the cap is held at the cap and reported");
    c = parse_play_coins_config("[play_coins]\nbonus = 5\n[clock]\nstall_cap_ms = 100\n", &pr);
    CHECK(c.start == 10 && pr.size() == 1 && pr[0].find("play_coins.bonus") == 0, "an unknown key is ignored and reported; other tables are left alone");
    std::string sec = default_settings_section();
    c = parse_play_coins_config(sec, &pr);
    CHECK(c.start == 10 && c.minutes_per_coin == 3 && c.cap == 300 && pr.empty(), "the commented default section reads back as the defaults");
    CHECK(sec.find("[play_coins]") != std::string::npos && sec.find('#') == 0, "and it starts with a comment");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const char* env = getenv("ALBW_WRITE_DIR");
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--write-dir")) env = argv[i + 1];
    if (!env || !*env) { printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n"); return 2; }
    g_root = env;
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"play_earn", test_play_earn}, {"play_cap", test_play_cap}, {"play_first_run", test_play_first_run},
        {"play_spend", test_play_spend}, {"play_persist", test_play_persist}, {"play_layout", test_play_layout},
        {"play_config", test_play_config}, {"play_library", test_play_library},
    };
    for (const T& t : tests) {
        bool want = argc < 2 || (argc == 3 && !strcmp(argv[1], "--write-dir"));
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("play_coins_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
