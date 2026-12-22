// Tests of the save store (src/platform/fs/save_store). Every file here is made by the tests; nothing of the game is read. The
// scratch folder comes from ALBW_WRITE_DIR (or --write-dir): without one the program refuses to run, so no test can write to a
// real folder. Each test works in its own folder under it. Failure at each step is made by the store's hook (a crash stops the
// store where it stands, as a killed process would); on POSIX one test also kills a real writer process at random moments.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include "../../src/platform/fs/save_store.h"
#include "../native/quiet_faults.h"

namespace fs = std::filesystem;
using namespace albw_fs;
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

static std::string g_root;

static std::string fresh(const char* name) {
    fs::path p = fs::u8path(g_root) / fs::u8path(name);
    std::error_code ec;
    fs::remove_all(p, ec);
    return p.u8string();
}
static Bytes filled(uint8_t v, size_t n = 64) { return Bytes(n, v); }
static Bytes slurp(const std::string& dir, const std::string& name) {
    std::ifstream f(fs::u8path(dir) / fs::u8path(name), std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
static bool has(const std::string& dir, const std::string& name) { std::error_code ec; return fs::exists(fs::u8path(dir) / fs::u8path(name), ec); }
static std::set<std::string> names(const std::string& dir) {
    std::set<std::string> s;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(fs::u8path(dir), ec)) s.insert(e.path().filename().u8string());
    return s;
}
static void put(const std::string& dir, const std::string& name, const Bytes& b) {
    std::ofstream f(fs::u8path(dir) / fs::u8path(name), std::ios::binary | std::ios::trunc);
    f.write((const char*)b.data(), (std::streamsize)b.size());
}
// every file of a version holds its number in every byte
static int version_of(const Bytes& b) {
    if (b.size() != 64) return -1;
    for (uint8_t c : b) if (c != b[0]) return -1;
    return b[0];
}
// the commit of version v: A and B rewritten whole, C made
static SaveStatus stage_version(SaveStore& s, int v, bool make_c) {
    SaveStatus st = s.write("A.bin", 0, filled((uint8_t)v).data(), 64);
    if (st != SaveStatus::Ok) return st;
    st = s.write("B.bin", 0, filled((uint8_t)v).data(), 64);
    if (st != SaveStatus::Ok) return st;
    if (make_c) {
        st = s.create("C.bin", 64);
        if (st != SaveStatus::Ok) return st;
        st = s.write("C.bin", 0, filled((uint8_t)v).data(), 64);
    }
    return st;
}
static void setup_v1(const std::string& dir) {
    SaveStore s;
    CHECK(s.open(dir) == SaveStatus::Ok, "open");
    CHECK(s.create("A.bin", 64) == SaveStatus::Ok && s.create("B.bin", 64) == SaveStatus::Ok, "create A and B");
    CHECK(stage_version(s, 1, false) == SaveStatus::Ok, "stage v1");
    CHECK(s.commit() == SaveStatus::Ok, "commit v1");
}

// ------------------------------------------------------------------------------------------------------------------ tests
static void test_store_basic() {
    std::string dir = fresh("basic/\xC3\xA9t\xC3\xA9 \xE5\xAD\x98\xE6\xA1\xA3 \xF0\x9F\x8E\xAE/saves");     // non-ASCII, nested, with spaces
    SaveStore s;
    SaveReadResult r;
    CHECK(s.read("A.bin", &r) == SaveStatus::NotOpen, "reading before open");
    CHECK(s.open(dir) == SaveStatus::Ok && s.is_open(), "open makes the nested non-ASCII folder");
    CHECK(has(dir, "."), "the folder is there");
    CHECK(s.read("A.bin", &r) == SaveStatus::NotFound && r.data.empty(), "a missing save is a fresh game");
    CHECK(s.create("A.bin", 0x1604) == SaveStatus::Ok, "create");
    CHECK(s.create("A.bin", 5) == SaveStatus::Exists, "create twice");
    CHECK(s.read("A.bin", &r) == SaveStatus::NotFound, "staged files are not read before the commit");
    CHECK(!s.exists("A.bin") && s.dirty(), "not committed yet");
    CHECK(s.commit() == SaveStatus::Ok && !s.dirty(), "commit");
    CHECK(s.read("A.bin", &r) == SaveStatus::Ok && r.data.size() == 0x1604 && r.data[0] == 0 && r.data[0x1603] == 0 && !r.from_backup, "the new file reads back, zero-filled");
    CHECK(s.create("A.bin", 5) == SaveStatus::Exists, "create of a committed file");
    // a part of a fixed-size file
    Bytes piece(0x600);
    for (size_t i = 0; i < piece.size(); i++) piece[i] = (uint8_t)(i * 7 + 1);
    CHECK(s.write("A.bin", 0xE00, piece.data(), piece.size()) == SaveStatus::Ok, "write a piece");
    CHECK(s.read("A.bin", &r) == SaveStatus::Ok && r.data[0xE00] == 0, "reads see the last committed state until the commit");
    CHECK(s.commit() == SaveStatus::Ok, "commit the piece");
    CHECK(s.read("A.bin", &r) == SaveStatus::Ok && r.data.size() == 0x1604 && !memcmp(r.data.data() + 0xE00, piece.data(), piece.size()) && r.data[0xDFF] == 0 && r.data[0x1400] == 0, "only that piece changed");
    CHECK(has(dir, "A.bin.bak") && slurp(dir, "A.bin.bak").size() == 0x1604 && slurp(dir, "A.bin.bak")[0xE00] == 0, "the previous version is the backup");
    // one backup only: the third version replaces the second's backup
    Bytes piece2(16, 0xAB);
    CHECK(s.write("A.bin", 0, piece2.data(), 16) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "a third version");
    Bytes bak = slurp(dir, "A.bin.bak");
    CHECK(bak.size() == 0x1604 && bak[0] == 0 && !memcmp(bak.data() + 0xE00, piece.data(), piece.size()), "the backup is the second version");
    // growing
    CHECK(s.write("A.bin", 0x1700, piece2.data(), 16) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "a write past the end grows the file");
    CHECK(s.read("A.bin", &r) == SaveStatus::Ok && r.data.size() == 0x1710 && r.data[0x1700] == 0xAB && r.data[0x1604] == 0, "the gap reads zero");
    // rollback
    CHECK(s.write("A.bin", 0, piece2.data(), 16) == SaveStatus::Ok, "stage");
    s.rollback();
    CHECK(!s.dirty() && s.commit() == SaveStatus::Ok, "rollback drops it");
    // remove
    CHECK(s.remove("A.bin") == SaveStatus::Ok && s.exists("A.bin"), "remove is staged");
    Bytes last = slurp(dir, "A.bin");
    CHECK(s.commit() == SaveStatus::Ok && !s.exists("A.bin") && has(dir, "A.bin.bak") && slurp(dir, "A.bin.bak") == last, "removed on commit; the removed version is the backup");
    CHECK(s.read("A.bin", &r) == SaveStatus::NotFound, "gone is a fresh game");
    CHECK(s.remove("A.bin") == SaveStatus::NotFound && s.write("A.bin", 0, "x", 1) == SaveStatus::NotFound, "nothing to remove or write");
    // a file made, removed and made again in one session
    CHECK(s.create("D.bin", 8) == SaveStatus::Ok && s.remove("D.bin") == SaveStatus::Ok && !s.dirty(), "made and removed in one session leaves nothing");
    CHECK(s.commit() == SaveStatus::Ok, "empty commit");
    // nothing is left over
    for (const std::string& n : names(dir)) CHECK(n == "A.bin.bak" || n == "A.bin.old1" || n == "A.bin.old2", "no temporary file or journal is left");
    // names
    for (const char* bad : {"", ".hidden", "a/b", "a\\b", "..", "x:y", "a*b", "tab\there", "A.bin.bak", "A.bin.bad2", "trail ", "nul\x01"})
        CHECK(s.create(bad, 1) == SaveStatus::BadName && s.write(bad, 0, "x", 1) == SaveStatus::BadName && s.remove(bad) == SaveStatus::BadName && s.read(bad, &r) == SaveStatus::BadName, "a bad name is refused");
    CHECK(s.create(std::string(101, 'a'), 1) == SaveStatus::BadName, "a name over 100 bytes");
    CHECK(s.create("S\xC3\xA3o_\xE5\xAD\x98.bin", 4) == SaveStatus::Ok && s.commit() == SaveStatus::Ok && s.read("S\xC3\xA3o_\xE5\xAD\x98.bin", &r) == SaveStatus::Ok && r.data.size() == 4, "a non-ASCII file name");
    CHECK(has(dir, "S\xC3\xA3o_\xE5\xAD\x98.bin"), "it is on disk under that name");
    // a second store sees what was committed
    SaveStore t;
    CHECK(t.open(dir) == SaveStatus::Ok && t.read("S\xC3\xA3o_\xE5\xAD\x98.bin", &r) == SaveStatus::Ok, "a new store reads it");
}

static void test_store_crash() {
    // 1. the steps of a commit, as they happen
    std::vector<std::pair<std::string, int>> steps;
    {
        std::string dir = fresh("crash/record");
        setup_v1(dir);
        SaveStore s;
        s.open(dir);
        s.set_hook([&](const char* step, int i) { steps.push_back({step, i}); return SaveStatus::Ok; });
        CHECK(stage_version(s, 2, true) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "the recorded run");
    }
    CHECK(steps.size() > 20, "a commit of three files has many steps");
    std::set<std::string> kinds;
    for (auto& p : steps) kinds.insert(p.first);
    for (const char* k : {"stage.create_temp", "stage.copy", "stage.write", "commit.sync_temp", "commit.sync_dir_temps", "commit.journal_create", "commit.journal_write",
                          "commit.journal_sync", "commit.journal_rename", "commit.sync_dir_journal", "commit.backup", "commit.backup_rename", "commit.replace",
                          "commit.sync_dir_final", "commit.remove_journal", "commit.sync_dir_end"})
        CHECK(kinds.count(k) == 1, k);
    // 2. a crash at each of them: a new store (the next run) finds the old state or the new one, the same for every file
    int old_n = 0, new_n = 0;
    for (size_t k = 0; k < steps.size(); k++) {
        std::string dir = fresh("crash/at");
        setup_v1(dir);
        {
            SaveStore s;
            s.open(dir);
            size_t n = 0;
            s.set_hook([&](const char*, int) { return n++ == k ? SaveStatus::Crashed : SaveStatus::Ok; });
            SaveStatus st = stage_version(s, 2, true);
            if (st == SaveStatus::Ok) st = s.commit();
            CHECK(st == SaveStatus::Crashed && s.crashed(), "the crash is reported");
            CHECK(s.commit() == SaveStatus::Crashed && s.create("Z.bin", 1) == SaveStatus::Crashed, "a stopped store does nothing more");
        }
        SaveStore t;
        SaveReadResult a, b, c;
        std::string where = steps[k].first + "#" + std::to_string(steps[k].second);
        CHECK(t.open(dir) == SaveStatus::Ok, ("reopen after a crash at " + where).c_str());
        CHECK(t.read("A.bin", &a) == SaveStatus::Ok && t.read("B.bin", &b) == SaveStatus::Ok, ("both files read after a crash at " + where).c_str());
        int va = version_of(a.data), vb = version_of(b.data);
        CHECK((va == 1 || va == 2) && va == vb, ("old or new, the same for both, after a crash at " + where).c_str());
        SaveStatus cs = t.read("C.bin", &c);
        CHECK((va == 2 && cs == SaveStatus::Ok && version_of(c.data) == 2) || (va == 1 && cs == SaveStatus::NotFound) || (va == 2 && cs == SaveStatus::NotFound && false), ("the new file goes with the new state, after a crash at " + where).c_str());
        if (va == 2) new_n++; else old_n++;
        for (const std::string& n : names(dir)) CHECK(n == "A.bin" || n == "B.bin" || n == "C.bin" || n == "A.bin.bak" || n == "B.bin.bak", ("nothing stray is left after a crash at " + where + ": " + n).c_str());
        // the next commit works
        CHECK(stage_version(t, 3, false) == SaveStatus::Ok && t.commit() == SaveStatus::Ok && t.read("A.bin", &a) == SaveStatus::Ok && version_of(a.data) == 3, "the next commit works");
    }
    CHECK(old_n > 5 && new_n > 3, "crashes before and after the decision both happened");
    // 3. a failure that is not a crash (the disk is full, the folder refuses): reported, nothing lost, the store goes on
    for (SaveStatus fail : {SaveStatus::NoSpace, SaveStatus::ReadOnly, SaveStatus::IoError}) {
        for (size_t k = 0; k < steps.size(); k++) {
            std::string dir = fresh("crash/fail");
            setup_v1(dir);
            SaveStore s;
            s.open(dir);
            size_t n = 0;
            s.set_hook([&](const char*, int) { return n++ == k ? fail : SaveStatus::Ok; });
            SaveStatus st = stage_version(s, 2, true);
            if (st == SaveStatus::Ok) st = s.commit();
            std::string where = std::string(save_status_text(fail)) + " at " + steps[k].first + "#" + std::to_string(steps[k].second);
            // the step may be one that a failed run did not reach; when it was reached the failure is reported as it was given
            CHECK(st == fail || st == SaveStatus::Ok, ("reported: " + where).c_str());
            CHECK(!s.crashed(), "not a crash");
            size_t decided = 0;
            for (size_t q = 0; q < steps.size(); q++) if (steps[q].first == "commit.sync_dir_journal") decided = q;
            const bool before_decision = k <= decided;
            if (before_decision && st == fail) CHECK(!s.dirty() || steps[k].first.rfind("stage.", 0) == 0, ("a failed commit before the decision is rolled back: " + where).c_str());
            SaveReadResult a, b;
            CHECK(s.read("A.bin", &a) == SaveStatus::Ok && s.read("B.bin", &b) == SaveStatus::Ok, ("reads after: " + where).c_str());
            int va = version_of(a.data), vb = version_of(b.data);
            CHECK((va == 1 || va == 2) && va == vb, ("old or new, never torn: " + where).c_str());
            if (before_decision && st == fail) CHECK(va == 1, ("a failure before the decision leaves the old save: " + where).c_str());
            // after a clean failure the store is usable: roll back what is staged and commit again
            s.rollback();
            s.set_hook(nullptr);
            CHECK(stage_version(s, 3, false) == SaveStatus::Ok && s.commit() == SaveStatus::Ok && s.read("A.bin", &a) == SaveStatus::Ok && version_of(a.data) == 3, ("a later commit works: " + where).c_str());
            for (const std::string& nm : names(dir)) CHECK(nm == "A.bin" || nm == "B.bin" || nm == "C.bin" || nm == "A.bin.bak" || nm == "B.bin.bak", ("nothing stray: " + where + ": " + nm).c_str());
        }
    }
}

static void test_store_exclusive() {
    // temporary files are made exclusively: files already sitting at the names the store would pick are never opened or changed
    std::string dir = fresh("exclusive/a");
    SaveStore s;
    CHECK(s.open(dir) == SaveStatus::Ok, "open");
#ifdef _WIN32
    unsigned long pid = (unsigned long)GetCurrentProcessId();
#else
    unsigned long pid = (unsigned long)getpid();
#endif
    std::set<std::string> sentinels;
    const int first = (int)SaveStore::temp_serial();
    for (int k = first; k < first + 40; k++) {
        for (const char* base : {".A.bin.tmp", ".commit.tmp"}) {
            std::string n = std::string(base) + std::to_string(pid) + "_" + std::to_string(k);
            put(dir, n, filled(0x5A, 8));
            sentinels.insert(n);
        }
    }
    CHECK(s.create("A.bin", 64) == SaveStatus::Ok && s.write("A.bin", 0, filled(3).data(), 64) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "a commit among files at the temporary names");
    SaveReadResult r;
    CHECK(s.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 3, "the commit is right");
    int intact = 0;
    for (const std::string& n : sentinels) intact += has(dir, n) && slurp(dir, n) == filled(0x5A, 8);
    CHECK(intact == (int)sentinels.size(), "every file that was in the way is untouched");
}

static void test_store_recovery() {
    // stray temporary files are removed at open; the committed files are not touched
    std::string dir = fresh("recovery/stray");
    setup_v1(dir);
    put(dir, ".A.bin.tmp1_1", filled(9));
    put(dir, ".A.bin.baktmp2_2", filled(9));
    put(dir, ".commit.tmp3_3", filled(9));
    {
        SaveStore s;
        CHECK(s.open(dir) == SaveStatus::Ok, "open");
        CHECK(!s.log().empty(), "the removal is logged");
    }
    for (const std::string& n : names(dir)) CHECK(n == "A.bin" || n == "B.bin", n.c_str());
    // a damaged journal is set aside and nothing is done
    dir = fresh("recovery/damaged");
    setup_v1(dir);
    put(dir, ".commit-journal", Bytes{'A', 'L', 'B', 'W', 'S', 'A', 'V', 'E', '1', '\n', 'p', 'u', 't', '\t'});
    {
        SaveStore s;
        SaveReadResult r;
        CHECK(s.open(dir) == SaveStatus::Ok, "open with a torn journal");
        CHECK(has(dir, ".commit-journal.bad") && !has(dir, ".commit-journal"), "the journal was set aside");
        CHECK(s.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 1, "the save is as it was");
    }
    // a whole-looking journal whose own CRC is wrong is not applied
    dir = fresh("recovery/badcrc");
    setup_v1(dir);
    {
        SaveStore s;
        s.open(dir);
        s.set_hook([&](const char* st, int) { return !strcmp(st, "commit.replace") ? SaveStatus::Crashed : SaveStatus::Ok; });
        stage_version(s, 2, false);
        CHECK(s.commit() == SaveStatus::Crashed, "stop after the journal");
    }
    {
        Bytes j = slurp(dir, ".commit-journal");
        CHECK(j.size() > 20, "the journal is there");
        j[j.size() - 3] = j[j.size() - 3] == '0' ? '1' : '0';      // a digit of the CRC
        put(dir, ".commit-journal", j);
        SaveStore s;
        SaveReadResult r;
        CHECK(s.open(dir) == SaveStatus::Ok && has(dir, ".commit-journal.bad") && s.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 1, "a journal with a wrong CRC is set aside and not applied");
    }
    // a journal whose temporary file does not match it is not applied
    dir = fresh("recovery/mismatch");
    setup_v1(dir);
    {
        SaveStore s;
        s.open(dir);
        s.set_hook([&](const char* st, int) { return !strcmp(st, "commit.replace") ? SaveStatus::Crashed : SaveStatus::Ok; });
        stage_version(s, 2, false);
        CHECK(s.commit() == SaveStatus::Crashed, "stop after the journal");
    }
    CHECK(has(dir, ".commit-journal"), "the journal is on disk");
    std::string temp;
    for (const std::string& n : names(dir)) if (n.size() > 5 && n.rfind(".A.bin.tmp", 0) == 0) temp = n;
    CHECK(!temp.empty(), "a temporary file for A");
    put(dir, temp, filled(7));
    {
        SaveStore s;
        SaveReadResult r;
        CHECK(s.open(dir) == SaveStatus::Ok, "open");
        CHECK(has(dir, ".commit-journal.bad"), "a journal that does not match its files is set aside");
        CHECK(s.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 1, "the old save stands");
    }
    // a commit decided but not finished (a failure after the journal) is finished by the next read of the same store
    dir = fresh("recovery/pending");
    setup_v1(dir);
    {
        SaveStore s;
        s.open(dir);
        bool failed = false;
        s.set_hook([&](const char* st, int) { if (!strcmp(st, "commit.replace") && !failed) { failed = true; return SaveStatus::NoSpace; } return SaveStatus::Ok; });
        stage_version(s, 2, false);
        CHECK(s.commit() == SaveStatus::NoSpace, "the failure after the decision is reported");
        SaveReadResult a, b;
        CHECK(s.read("A.bin", &a) == SaveStatus::Ok && s.read("B.bin", &b) == SaveStatus::Ok && version_of(a.data) == 2 && version_of(b.data) == 2, "the next read finishes the commit");
        CHECK(!has(dir, ".commit-journal"), "and the journal is gone");
    }
    // two stores in turn: what the first committed is what the second reads, with its backup
    dir = fresh("recovery/turns");
    setup_v1(dir);
    {
        SaveStore s;
        s.open(dir);
        stage_version(s, 2, false);
        CHECK(s.commit() == SaveStatus::Ok, "v2");
    }
    SaveStore t;
    SaveReadResult r;
    CHECK(t.open(dir) == SaveStatus::Ok && t.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 2 && version_of(slurp(dir, "A.bin.bak")) == 1, "the second store: v2 with v1 as the backup");
}

static void test_store_corrupt() {
    // the game's own check: SaveCommon.bin is 0x200 bytes with a CRC at +0x1FC and a 4 at +0; Save_N.bin is 0x1604 bytes with a CRC at +0xDFC
    auto common = [](uint8_t tag) {
        Bytes b(0x200, 0);
        b[0] = 4;
        b[5] = tag;
        uint32_t c = save_crc32(b.data(), 0x1FC);
        memcpy(&b[0x1FC], &c, 4);       // little-endian hosts only: fine for the machines we test on
        return b;
    };
    auto slot = [](uint8_t tag) {
        Bytes b(0x1604, 0);
        b[10] = tag;
        uint32_t c = save_crc32(b.data(), 0xDFC);
        memcpy(&b[0xDFC], &c, 4);
        return b;
    };
    CHECK(save_crc32((const uint8_t*)"123456789", 9) == 0xCBF43926u && save_crc32(nullptr, 0) == 0, "the CRC-32 check value");
    CHECK(game_save_file_ok("SaveCommon.bin", common(1).data(), 0x200) && game_save_file_ok("Save_2.bin", slot(1).data(), 0x1604), "good files");
    Bytes bad = common(1); bad[7] ^= 1;
    CHECK(!game_save_file_ok("SaveCommon.bin", bad.data(), 0x200), "a changed byte");
    bad = common(1); bad[0] = 5; { uint32_t c = save_crc32(bad.data(), 0x1FC); memcpy(&bad[0x1FC], &c, 4); }
    CHECK(!game_save_file_ok("SaveCommon.bin", bad.data(), 0x200), "a good CRC with a version that is not 4");
    CHECK(!game_save_file_ok("SaveCommon.bin", common(1).data(), 0x1FF) && !game_save_file_ok("Save_0.bin", slot(1).data(), 0x1603), "the wrong size");
    bad = slot(1); bad[0x1000] ^= 0x80;        // outside the checked part: the game repairs it
    CHECK(game_save_file_ok("Save_0.bin", bad.data(), 0x1604), "damage past the first part is the game's to repair");
    bad = slot(1); bad[0x100] ^= 0x80;
    CHECK(!game_save_file_ok("Save_1.bin", bad.data(), 0x1604) && !game_save_file_ok("Save_2.bin", bad.data(), 0x1604) && !game_save_file_ok("Save_0.bin", bad.data(), 0x1604), "damage in the first part, in each slot");
    CHECK(game_save_file_ok("Other.bin", bad.data(), 3) && !game_save_file_ok("Save_3.bin", bad.data(), 0x1604) == false, "other names are accepted");

    std::string dir = fresh("corrupt/a");
    SaveStore s;
    s.set_validator(game_save_file_ok);
    CHECK(s.open(dir) == SaveStatus::Ok, "open");
    Bytes v1 = slot(1), v2 = slot(2);
    CHECK(s.create("Save_0.bin", 0x1604) == SaveStatus::Ok && s.write("Save_0.bin", 0, v1.data(), v1.size()) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "v1");
    CHECK(s.write("Save_0.bin", 0, v2.data(), v2.size()) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "v2 (v1 is the backup)");
    SaveReadResult r;
    CHECK(s.read("Save_0.bin", &r) == SaveStatus::Ok && r.data == v2 && !r.from_backup, "a good file reads");
    // damage it on disk, as a bad write or a failing drive would
    Bytes broken = v2; broken[0x40] ^= 0xFF;
    put(dir, "Save_0.bin", broken);
    CHECK(s.read("Save_0.bin", &r) == SaveStatus::Ok && r.from_backup && r.data == v1 && r.set_aside == "Save_0.bin.bad1", "the damaged file is set aside and the backup is offered");
    CHECK(has(dir, "Save_0.bin.bad1") && slurp(dir, "Save_0.bin.bad1") == broken, "the damaged bytes are kept as they were");
    CHECK(slurp(dir, "Save_0.bin") == v1 && slurp(dir, "Save_0.bin.bak") == v1, "the backup was put back in place; the backup file stays");
    CHECK(!s.log().empty(), "it is logged");
    // damaged again, with only the backup left good: it keeps the next number
    Bytes broken2 = v1; broken2[0x41] ^= 0xFF;
    put(dir, "Save_0.bin", broken2);
    CHECK(s.read("Save_0.bin", &r) == SaveStatus::Ok && r.from_backup && r.set_aside == "Save_0.bin.bad2" && slurp(dir, "Save_0.bin.bad1") == broken && slurp(dir, "Save_0.bin.bad2") == broken2, "a second one is kept beside the first");
    // no good backup: the bad file is set aside and the answer is Corrupt (the caller starts fresh; the file is not lost)
    put(dir, "Save_0.bin", broken);
    put(dir, "Save_0.bin.bak", broken2);
    CHECK(s.read("Save_0.bin", &r) == SaveStatus::Corrupt && r.data.empty() && r.set_aside == "Save_0.bin.bad3" && !has(dir, "Save_0.bin") && slurp(dir, "Save_0.bin.bad3") == broken, "no good backup: set aside, reported");
    CHECK(s.read("Save_0.bin", &r) == SaveStatus::NotFound, "afterwards it is a fresh game");
    CHECK(s.create("Save_0.bin", 0x1604) == SaveStatus::Ok && s.write("Save_0.bin", 0, v2.data(), v2.size()) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "a new save is made");
    CHECK(slurp(dir, "Save_0.bin.bad3") == broken && slurp(dir, "Save_0.bin.bad1") == broken, "the set-aside files are still there");
    // without a validator nothing is judged
    SaveStore u;
    CHECK(u.open(dir) == SaveStatus::Ok, "open without a check");
    put(dir, "Save_0.bin", broken);
    CHECK(u.read("Save_0.bin", &r) == SaveStatus::Ok && r.data == broken, "no validator: the bytes come back as they are");
}

static void test_store_keep() {
    // a commit that deletes a file or makes it anew keeps the old one and its backup under numbered names; other commits do not
    std::string dir = fresh("keep/a");
    setup_v1(dir);
    SaveStore s;
    SaveReadResult r;
    CHECK(s.open(dir) == SaveStatus::Ok, "open");
    auto again = [&](int v) {
        SaveStatus st = s.remove("A.bin");
        if (st == SaveStatus::Ok) st = s.create("A.bin", 64);
        if (st == SaveStatus::Ok) st = s.write("A.bin", 0, filled((uint8_t)v).data(), 64);
        return st == SaveStatus::Ok ? s.commit() : st;
    };
    CHECK(stage_version(s, 2, true) == SaveStatus::Ok && s.commit() == SaveStatus::Ok, "v2 written into the files, C made");
    CHECK(names(dir) == std::set<std::string>({"A.bin", "B.bin", "C.bin", "A.bin.bak", "B.bin.bak"}), "writes into a file and a first create keep nothing more");
    put(dir, "A.bin.old2", filled(77));      // a name already in use
    const size_t lines = s.log().size();
    CHECK(again(3) == SaveStatus::Ok && s.read("A.bin", &r) == SaveStatus::Ok && version_of(r.data) == 3, "A deleted and made again");
    CHECK(version_of(slurp(dir, "A.bin.old1")) == 1 && version_of(slurp(dir, "A.bin.old3")) == 2, "its backup and the file itself are kept, the older first");
    CHECK(version_of(slurp(dir, "A.bin.old2")) == 77, "a file at one of the names is not written over");
    CHECK(version_of(slurp(dir, "A.bin.bak")) == 2, "the backup is the previous version, as after any commit");
    CHECK(s.log().size() == lines + 2 && s.log().back().find("A.bin -> A.bin.old3") != std::string::npos, "each is logged");
    CHECK(!has(dir, "B.bin.old1") && !has(dir, "C.bin.old1"), "the files the commit leaves alone are not copied");
    CHECK(again(4) == SaveStatus::Ok && version_of(slurp(dir, "A.bin.old4")) == 3 && !has(dir, "A.bin.old5"), "again: only what is not kept yet");
    CHECK(again(2) == SaveStatus::Ok && version_of(slurp(dir, "A.bin.old5")) == 4 && again(1) == SaveStatus::Ok && !has(dir, "A.bin.old6"), "a version kept before is not copied twice");
    // deleted and not made again; then made by a later commit
    CHECK(s.remove("B.bin") == SaveStatus::Ok && s.commit() == SaveStatus::Ok && version_of(slurp(dir, "B.bin.old1")) == 1 && version_of(slurp(dir, "B.bin.old2")) == 2, "a file deleted is kept too");
    CHECK(s.remove("C.bin") == SaveStatus::Ok && s.commit() == SaveStatus::Ok && version_of(slurp(dir, "C.bin.old1")) == 2, "and one with no backup");
    std::error_code ec;
    fs::remove(fs::u8path(dir) / "A.bin", ec);
    put(dir, "A.bin.bak", filled(9));
    CHECK(s.create("A.bin", 64) == SaveStatus::Ok && s.commit() == SaveStatus::Ok && version_of(slurp(dir, "A.bin.old6")) == 9, "a missing file made: its backup is kept");
    // the kept files are the store's own
    CHECK(s.create("A.bin.old9", 1) == SaveStatus::BadName && s.read("A.bin.old1", &r) == SaveStatus::BadName && s.write("A.bin.old1", 0, "x", 1) == SaveStatus::BadName &&
              s.remove("A.bin.old1") == SaveStatus::BadName && !s.exists("A.bin.old1"), "no caller reaches a kept file");
    CHECK(s.create("A.older", 1) == SaveStatus::Ok && s.create("A.old", 1) == SaveStatus::Ok, "names only like them are plain");
    s.rollback();
    // no copy, no commit
    for (const char* at : {"commit.keep", "commit.keep_rename"}) {
        const std::set<std::string> before = names(dir);
        s.set_hook([&](const char* step, int) { return !strcmp(step, at) ? SaveStatus::NoSpace : SaveStatus::Ok; });
        put(dir, "A.bin", filled(50));
        CHECK(again(51) == SaveStatus::NoSpace && !s.dirty(), "a copy that can't be made: the commit fails with its status");
        CHECK(version_of(slurp(dir, "A.bin")) == 50 && names(dir) == before, "and the file stays, with nothing else left");
        s.set_hook(nullptr);
    }
    // which saves count as the same
    Bytes a(0x1604, 3), b;
    auto seal = [](Bytes& x) { uint32_t c = save_crc32(x.data(), 0xDFC); memcpy(&x[0xDFC], &c, 4); };
    seal(a);
    b = a; b[0x260] ^= 1; b[0x261] ^= 1; b[0x1600] ^= 1; b[0x1603] ^= 1; seal(b);
    CHECK(game_save_files_same("Save_0.bin", a, a) && game_save_files_same("Save_0.bin", a, b), "two slots alike but for the random id");
    for (size_t at : {(size_t)0, (size_t)0x25F, (size_t)0x262, (size_t)0xDFB, (size_t)0xE00, (size_t)0x15FF}) {
        b = a; b[at] ^= 1; seal(b);
        CHECK(!game_save_files_same("Save_0.bin", a, b), "any other byte makes them two saves");
    }
    b = a; b[0x260] ^= 1;
    CHECK(!game_save_files_same("Save_0.bin", a, b) && !game_save_files_same("Save_0.bin", b, a), "a damaged slot is like no other");
    CHECK(!game_save_files_same("SaveCommon.bin", Bytes(0x200, 1), Bytes(0x200, 2)) && !game_save_files_same("Save_0.bin", a, Bytes()), "other files by their bytes");
}

static void test_store_readonly() {
#ifndef _WIN32
    if (geteuid() == 0) { printf("skipped: running as root\n"); return; }
    std::string dir = fresh("readonly/a");
    setup_v1(dir);
    SaveStore s;
    CHECK(s.open(dir) == SaveStatus::Ok, "open");
    chmod(dir.c_str(), 0555);
    SaveStatus st = stage_version(s, 2, true);
    if (st == SaveStatus::Ok) st = s.commit();
    CHECK(st == SaveStatus::ReadOnly, "a folder that refuses writes is reported as read-only");
    s.rollback();
    SaveReadResult a, b;
    CHECK(s.read("A.bin", &a) == SaveStatus::Ok && s.read("B.bin", &b) == SaveStatus::Ok && version_of(a.data) == 1 && version_of(b.data) == 1, "the saves are as they were");
    chmod(dir.c_str(), 0755);
    CHECK(stage_version(s, 2, false) == SaveStatus::Ok && s.commit() == SaveStatus::Ok && s.read("A.bin", &a) == SaveStatus::Ok && version_of(a.data) == 2, "and it works again when the folder allows");
    // a folder that cannot be made
    SaveStore t;
    chmod(dir.c_str(), 0555);
    CHECK(t.open(dir + "/new/deeper") == SaveStatus::ReadOnly && !t.is_open(), "open in a read-only parent");
    chmod(dir.c_str(), 0755);
    // a file in the way of the folder
    put(dir, "plain", filled(1));
    SaveStore u;
    CHECK(u.open(dir + "/plain/sub") != SaveStatus::Ok, "a file where a folder should be");
#else
    printf("skipped here: the read-only folder case uses chmod; the hook cases cover the report on Windows\n");
#endif
}

#ifndef _WIN32
// A writer process commits versions 2, 3, ... until it is killed; the parent kills it at random moments and checks what is left.
static void test_store_kill() {
    int seen_versions = 0, runs = 0;
    std::set<int> versions;
    srand(12345);
    std::string dir = fresh("kill/a");
    setup_v1(dir);
    for (int round = 0; round < 60; round++) {
        pid_t pid = fork();
        if (pid == 0) {
            SaveStore s;
            if (s.open(dir) != SaveStatus::Ok) _exit(2);
            SaveReadResult a;
            if (s.read("A.bin", &a) != SaveStatus::Ok) _exit(3);
            int v = version_of(a.data);
            for (;;) {
                v = v % 250 + 1;
                if (stage_version(s, v, false) != SaveStatus::Ok || s.commit() != SaveStatus::Ok) _exit(4);
            }
        }
        usleep((useconds_t)(1000 + rand() % 25000));
        kill(pid, SIGKILL);
        int status = 0;
        waitpid(pid, &status, 0);
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGKILL, "the writer was killed, not failed");
        SaveStore t;
        SaveReadResult a, b;
        CHECK(t.open(dir) == SaveStatus::Ok, "open after a kill");
        CHECK(t.read("A.bin", &a) == SaveStatus::Ok && t.read("B.bin", &b) == SaveStatus::Ok, "both read after a kill");
        int va = version_of(a.data), vb = version_of(b.data);
        CHECK(va > 0 && va == vb, "A and B are one whole version after a kill");
        versions.insert(va);
        for (const std::string& n : names(dir)) CHECK(n == "A.bin" || n == "B.bin" || n == "A.bin.bak" || n == "B.bin.bak", ("nothing stray after a kill: " + n).c_str());
        runs++;
        seen_versions = (int)versions.size();
    }
    CHECK(runs == 60 && seen_versions > 5, "the writer got through several commits between kills");
}
#endif

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const char* env = getenv("ALBW_WRITE_DIR");
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--write-dir")) env = argv[i + 1];
    if (!env || !*env) { printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n"); return 2; }
    g_root = env;
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"store_basic", test_store_basic},
        {"store_crash", test_store_crash},
        {"store_exclusive", test_store_exclusive},
        {"store_recovery", test_store_recovery},
        {"store_corrupt", test_store_corrupt},
        {"store_keep", test_store_keep},
        {"store_readonly", test_store_readonly},
#ifndef _WIN32
        {"store_kill", test_store_kill},
#endif
    };
    for (const T& t : tests) {
        bool want = argc < 2 || (argc == 3 && !strcmp(argv[1], "--write-dir"));
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("save_store_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
