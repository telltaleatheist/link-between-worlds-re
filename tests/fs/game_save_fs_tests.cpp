// Tests of the game's save archive on a PC (src/platform/fs/game_save_fs): the result codes the Save thread's states
// test, for every answer the platform gives; the store's commit behind the game's writes; and a save that fails to
// commit leaving the previous one whole. The scratch folder comes from ALBW_WRITE_DIR (the program refuses to run
// without one); each test works in its own folder under it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "../../src/platform/fs/game_save_fs.h"
#include "../native/quiet_faults.h"

namespace fs = std::filesystem;
using namespace albw_fs;
using namespace albw::fs_result;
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
static std::u16string u16(const char* s) {
    std::u16string out;
    for (; *s; ++s)
        out.push_back(char16_t(uint8_t(*s)));
    return out;
}
static Bytes slurp(const std::string& dir, const std::string& name) {
    std::ifstream f(fs::u8path(dir) / fs::u8path(name), std::ios::binary);
    return Bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
static void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = uint8_t(v >> (8 * i));
}
// What the Save thread's states test of a result (src/game/app/save_thread.cpp).
static bool fsIn(uint32_t r, uint32_t low, uint32_t high) {
    return module(r) == kModuleFs && description(r) >= low && description(r) <= high;
}

// Files as the game makes them: the common file with version 4 and its CRC, a slot whose three parts carry theirs.
static Bytes commonFile(uint8_t fill) {
    Bytes b(0x200, fill);
    put32(b.data(), 4);
    put32(b.data() + 0x1FC, save_crc32(b.data(), 0x1FC));
    return b;
}
static Bytes slotFile(uint8_t fill) {
    Bytes b(0x1604, fill);
    put32(b.data() + 0xDFC, save_crc32(b.data(), 0xDFC));
    put32(b.data() + 0x13FC, save_crc32(b.data() + 0xE00, 0x5FC));
    put32(b.data() + 0x15FC, save_crc32(b.data() + 0x1400, 0x1FC));
    return b;
}

// A file written as the new save state writes it: made at its size, opened as a stream with create, written flushed,
// closed.
static uint32_t makeFile(GameSaveFs& g, const char* path, const Bytes& data) {
    const std::u16string p = u16(path);
    uint32_t r = g.createFile(p.c_str(), int64_t(data.size()));
    if (failed(r) && fsIn(r, 0xB4, 0xC7)) {
        g.deleteFile(p.c_str());
        g.createFile(p.c_str(), int64_t(data.size()));
    }
    albw::FsFile f;
    r = g.openStream(&f, path, true);
    if (failed(r))
        return r;
    int32_t done = 0;
    r = g.write(&f, &done, data.data(), uint32_t(data.size()), true);
    g.close(f.handle & ~1u);
    return r;
}
static Bytes readFile(GameSaveFs& g, const char* path, uint32_t* result) {
    const std::u16string p = u16(path);
    albw::FsFile f;
    *result = g.openFile(&f.handle, p.c_str(), 1);
    if (failed(*result))
        return Bytes();
    Bytes b(0x1604, 0);
    int32_t got = 0;
    *result = g.read(&f, &got, b.data(), uint32_t(b.size()));
    g.close(f.handle);
    b.resize(size_t(got));
    return b;
}

// Every answer the platform gives, and the range the states test for it.
static void test_gamefs_codes() {
    const std::string dir = fresh("codes");
    GameSaveFs g(dir);
    const std::u16string common = u16("data:/SaveCommon.bin");
    albw::FsFile f;
    CHECK(g.openFile(&f.handle, common.c_str(), 1) == kNotFound, "before the mount no path names a file");
    CHECK(g.mount("data:") == 0, "the mount opens the store's folder");
    CHECK(fs::is_directory(fs::u8path(dir)), "and makes it");
    CHECK(g.format(4, 1, true) == 0 && fs::is_empty(fs::u8path(dir)), "the format succeeds and touches nothing");

    uint32_t r = g.openFile(&f.handle, common.c_str(), 1);
    CHECK(r == kNotFound && fsIn(r, 0x64, 0xB3), "a missing file read: not found (0x64 to 0xB3, so a new save)");
    CHECK(f.handle == 0, "a failed open leaves the handle");
    r = g.openStream(&f, "data:/SaveCommon.bin", false);
    CHECK(r == kNotFound && f.handle == 0, "a missing file opened to write without create: not found");
    r = g.deleteFile(common.c_str());
    CHECK(r == kNotFound, "a missing file deleted: not found");

    r = g.createFile(common.c_str(), 0x200);
    CHECK(r == 0, "a file made");
    r = g.createFile(common.c_str(), 0x200);
    CHECK(r == kAlreadyExists && fsIn(r, 0xB4, 0xC7), "made again: already exists (0xB4 to 0xC7, so deleted first)");
    CHECK(g.deleteFile(common.c_str()) == 0 && g.createFile(common.c_str(), 0x200) == 0, "deleted, then made again");

    r = g.openStream(&f, "data:/SaveCommon.bin", false);
    CHECK(r == 0 && f.handle != 0 && (f.handle & 1) == 0, "a made file opens before the commit");
    const Bytes c = commonFile(0x11);
    int32_t done = 0;
    CHECK(g.write(&f, &done, c.data(), 0x100, false) == 0 && done == 0x100, "a write");
    CHECK((f.handle & 1) == 1, "not flushed: bit 0 set");
    CHECK(g.flush(&f) == 0 && (f.handle & 1) == 0, "the flush clears it");
    CHECK(g.write(&f, &done, c.data() + 0x100, 0x100, true) == 0 && (f.handle & 1) == 0, "a flushed write leaves it");
    CHECK(g.seek(&f, 0, 2) == 0 && f.position == 0x200, "a seek from the end");
    CHECK(g.seek(&f, -0x100, 1) == 0 && f.position == 0x100, "from the position");
    CHECK(g.seek(&f, -1, 0) == kMediaError, "before the start: refused");
    g.close(f.handle);
    CHECK(g.openFiles() == 0, "the close forgets the handle");
    CHECK(g.write(&f, &done, c.data(), 4, true) == kMediaError, "a write on a closed handle");

    uint32_t got;
    readFile(g, "data:/SaveCommon.bin", &got);
    CHECK(got == kNotFound, "readers see the last commit: nothing yet");
    CHECK(g.commit("data:") == 0, "the commit");
    Bytes back = readFile(g, "data:/SaveCommon.bin", &got);
    CHECK(got == 0 && back == c, "then the file reads back whole");
    CHECK(slurp(dir, "SaveCommon.bin") == c, "under the game's own name in the folder");

    CHECK(g.openFile(&f.handle, u16("data:/sub/SaveCommon.bin").c_str(), 1) == kNotFound, "folders are not used");
    CHECK(g.openFile(&f.handle, u16("other:/SaveCommon.bin").c_str(), 1) == kNotFound, "another mount's name");
    CHECK(g.openFile(&f.handle, u16("data:/.commit-journal").c_str(), 1) == kNotFound, "the store's own files");

    // a full disk while staging
    g.store().set_hook([](const char* step, int) {
        return !strcmp(step, "stage.create_temp") ? SaveStatus::NoSpace : SaveStatus::Ok;
    });
    r = g.createFile(u16("data:/Save_0.bin").c_str(), 0x1604);
    CHECK(r == kNotEnoughSpace && failed(r), "a full disk: not enough space");
    g.store().set_hook(nullptr);

    // a folder that cannot be made
    std::ofstream(fs::u8path(dir) / "plain") << "x";
    GameSaveFs bad((fs::u8path(dir) / "plain" / "data").u8string());
    r = bad.mount("data:");
    CHECK(r == kMediaError && fsIn(r, 0xE6, 0x153), "a folder that cannot be made: a media error (fatal at the mount)");
}

// A save made and loaded the way the states do it, files checked by the game's own rules; a damaged slot set aside.
static void test_gamefs_save() {
    const std::string dir = fresh("save \xC3\xA9\xE2\x82\xAC");
    {
        GameSaveFs g(dir);
        g.mount("data:");
        CHECK(makeFile(g, "data:/SaveCommon.bin", commonFile(1)) == 0, "the common file made and written");
        for (int i = 0; i < 3; ++i) {
            char path[32];
            snprintf(path, sizeof path, "data:/Save_%d.bin", i);
            CHECK(makeFile(g, path, slotFile(uint8_t(0x20 + i))) == 0, "a slot made and written");
        }
        CHECK(g.commit("data:") == 0, "committed");
    }
    GameSaveFs g(dir);
    g.mount("data:");
    uint32_t got;
    CHECK(readFile(g, "data:/SaveCommon.bin", &got) == commonFile(1) && got == 0, "a new run reads the common file");
    CHECK(readFile(g, "data:/Save_2.bin", &got) == slotFile(0x22), "and each slot");
    CHECK(makeFile(g, "data:/Save_1.bin", slotFile(0x31)) == 0, "a slot made again over the old (deleted first)");
    CHECK(g.commit("data:") == 0 && slurp(dir, "Save_1.bin.bak") == slotFile(0x21), "the old one kept as the backup");

    // a slot whose first part fails its CRC: set aside, and its backup read instead
    Bytes broken = slotFile(0x31);
    broken[0x10] ^= 0xFF;
    std::ofstream(fs::u8path(dir) / "Save_1.bin", std::ios::binary).write(reinterpret_cast<char*>(broken.data()),
                                                                        std::streamsize(broken.size()));
    GameSaveFs h(dir);
    h.mount("data:");
    CHECK(readFile(h, "data:/Save_1.bin", &got) == slotFile(0x21) && got == 0, "the backup is read");
    CHECK(slurp(dir, "Save_1.bin.bad1") == broken, "the damaged file is kept aside, never deleted");
    // with no good backup either: not found, so the game makes a new save (as it would on the console)
    Bytes broken2 = slotFile(0x40);
    broken2[0x20] ^= 1;
    for (const char* n : {"Save_0.bin", "Save_0.bin.bak"})
        std::ofstream(fs::u8path(dir) / n, std::ios::binary).write(reinterpret_cast<char*>(broken2.data()),
                                                                  std::streamsize(broken2.size()));
    GameSaveFs k(dir);
    k.mount("data:");
    readFile(k, "data:/Save_0.bin", &got);
    CHECK(got == kNotFound, "no good copy: not found");
    CHECK(slurp(dir, "Save_0.bin.bad1") == broken2, "and the bad bytes are still kept");
}

// A save that fails at every step of its commit, or in a write, leaves the previous save whole.
static void test_gamefs_failed_commit() {
    const char* steps[] = {"stage.copy", "stage.write", "commit.sync_temp", "commit.sync_dir_temps",
                           "commit.journal_create", "commit.journal_write", "commit.journal_sync",
                           "commit.journal_rename"};
    int k = 0;
    for (const char* step : steps) {
        for (SaveStatus how : {SaveStatus::NoSpace, SaveStatus::IoError, SaveStatus::ReadOnly}) {
            char name[32];
            snprintf(name, sizeof name, "commit%d", k++);
            const std::string dir = fresh(name);
            {
                GameSaveFs g(dir);
                g.mount("data:");
                makeFile(g, "data:/SaveCommon.bin", commonFile(1));
                makeFile(g, "data:/Save_0.bin", slotFile(0x20));
                g.commit("data:");
            }
            GameSaveFs g(dir);
            g.mount("data:");
            const std::string want = step;
            g.store().set_hook([want, how](const char* s, int) { return want == s ? how : SaveStatus::Ok; });
            // the write slot state: the slot's parts sought and written, flushed, the common file rewritten
            albw::FsFile f;
            int32_t done = 0;
            const Bytes s = slotFile(0x55), c = commonFile(9);
            bool ok = !failed(g.openStream(&f, "data:/Save_0.bin", false));
            ok = ok && !failed(g.seek(&f, 0xE00, 0)) && !failed(g.write(&f, &done, s.data() + 0xE00, 0x600, false));
            g.flush(&f);
            g.close(f.handle);
            ok = ok && !failed(g.openStream(&f, "data:/SaveCommon.bin", false)) &&
                 !failed(g.write(&f, &done, c.data(), 0x200, true));
            g.close(f.handle);
            const uint32_t r = g.commit("data:");
            CHECK(!ok || (failed(r) && !fsIn(r, 0x64, 0xB3)), "a commit that fails is fatal to the game, not ignored");
            GameSaveFs after(dir);
            after.mount("data:");
            uint32_t got;
            CHECK(readFile(after, "data:/SaveCommon.bin", &got) == commonFile(1), "the common file is the old one");
            CHECK(readFile(after, "data:/Save_0.bin", &got) == slotFile(0x20), "the slot is the old one, whole");
        }
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const char* env = getenv("ALBW_WRITE_DIR");
    if (!env || !*env) {
        printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n");
        return 2;
    }
    g_root = env;
    struct T {
        const char* name;
        void (*fn)();
    };
    static const T tests[] = {
        {"gamefs_codes", test_gamefs_codes},
        {"gamefs_save", test_gamefs_save},
        {"gamefs_failed_commit", test_gamefs_failed_commit},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++)
            want = want || !strcmp(argv[i], t.name);
        if (!want)
            continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("game_save_fs_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
