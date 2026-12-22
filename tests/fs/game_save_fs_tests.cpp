// Tests of the game's save archive on a PC (src/platform/fs/game_save_fs): the result codes the Save thread's states
// test, for every answer the platform gives; the store's commit behind the game's writes; a save that fails to commit
// leaving the previous one whole; and the Save thread's own states (src/game/app/save_thread.cpp) making a new save over
// good files, every one of which is kept. The scratch folder comes from ALBW_WRITE_DIR (the program refuses to run
// without one); each test works in its own folder under it.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../../src/platform/fs/game_save_fs.h"
#include "../native/quiet_faults.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/save_data.h"
#include "game/sead/heap.h"
#include "game/sead/random.h"
#include "game/sead/thread.h"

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

// ------------------------------------------------------------------ the Save thread's states over the platform's archive

// The two singletons the game's threads report to, as far as these runs need them: no thread is started, so none is ever
// parked, and who is busy is not looked at. (Their own file, main_singletons.cpp, brings in the whole task system.)
albw::Singleton00712588* albw::Singleton00712588::sInstance;
void albw::Singleton00712588::addBusy(GameThread*) {}
void albw::Singleton00712588::removeBusy(GameThread*) {}
albw::Singleton007125B0* albw::Singleton007125B0::sInstance;
void albw::Singleton007125B0::unpark(GameThread*) {}

struct CommitFailed {};   // thrown where the game would stop for good (its fatal error ends the program)

// The archive as the game sees it: every call passed on to GameSaveFs, its answer noted.
class Seen final : public albw::SaveFileSystem {
public:
    explicit Seen(const std::string& dir) : g(dir) {}
    GameSaveFs g;
    std::vector<std::string> calls;   // "<call> <result>"
    uint32_t say(const char* call, uint32_t r) {
        char line[64];
        snprintf(line, sizeof line, "%s %x", call, unsigned(r));
        calls.push_back(line);
        return r;
    }
    uint32_t mount(const char* n) override { return say("mount", g.mount(n)); }
    uint32_t format(uint32_t a, uint32_t b, bool c) override { return say("format", g.format(a, b, c)); }
    uint32_t commit(const char* n) override {
        const uint32_t r = say("commit", g.commit(n));
        if (failed(r) && !fsIn(r, 0x64, 0xB3))
            throw CommitFailed();
        return r;
    }
    uint32_t openStream(albw::FsFile* f, const char* p, bool c) override { return say("stream", g.openStream(f, p, c)); }
    uint32_t openFile(uint32_t* h, const char16_t* p, uint32_t m) override { return say("open", g.openFile(h, p, m)); }
    uint32_t createFile(const char16_t* p, int64_t n) override { return say("create", g.createFile(p, n)); }
    uint32_t deleteFile(const char16_t* p) override { return say("delete", g.deleteFile(p)); }
    uint32_t read(albw::FsFile* f, int32_t* d, void* to, uint32_t n) override { return say("read", g.read(f, d, to, n)); }
    uint32_t write(albw::FsFile* f, int32_t* d, const void* from, uint32_t n, bool fl) override {
        return say("write", g.write(f, d, from, n, fl));
    }
    uint32_t seek(albw::FsFile* f, int64_t o, uint32_t w) override { return say("seek", g.seek(f, o, w)); }
    uint32_t flush(albw::FsFile* f) override { return say("flush", g.flush(f)); }
    void close(uint32_t h) override { g.close(h); say("close", 0); }
    void checkReady() override { g.checkReady(); }
};

// The heap, the generator and the save data as the start-up makes them (sead::Framework::initialize), and the thread, once
// for the program: each run sets their words back.
static albw::SaveThread& threadOnce() {
    static albw::SaveThread* thread = nullptr;
    if (!thread) {
        sead::HeapMgr::initialize(0x40000);
        sead::Heap* root = sead::HeapMgr::sRootHeaps.items[0];
        sead::ThreadMgr::createInstance(root);
        sead::ThreadMgr::instance()->initMainThread(root);
        sead::GlobalRandom::createInstance(root);
        albw::SaveData::createInstance(root);
        thread = new albw::SaveThread(root, 0);
        alignas(albw::Singleton00712588) static unsigned char busy[sizeof(albw::Singleton00712588)];
        albw::Singleton00712588::sInstance = reinterpret_cast<albw::Singleton00712588*>(busy);   // only passed around
    }
    return *thread;
}

// One run of the game: the save data and the Save thread over a folder. The thread is never started: its work is
// called here until it would wait, as its loop does.
struct Run {
    Seen fs;
    albw::SaveThread& thread;
    bool stopped = false;   // the game's fatal error at a commit

    explicit Run(const std::string& dir) : fs(dir), thread(threadOnce()) {
        thread.state = 0;
        albw::SaveData& d = data();
        for (uint8_t& b : d.m9B8)
            b = 0;
        d.currentIndex = 0;
        d.m9C0 = 0;
        memset(static_cast<void*>(&d.files), 0, sizeof d.files);
        albw::setSaveFileSystem(&fs);
    }
    ~Run() { albw::setSaveFileSystem(nullptr); }
    static albw::SaveData& data() { return *albw::SaveData::sInstance; }
    bool madeNew() const { return data().m9B8[2] != 0; }

    void work() {
        thread.waitAfterWork = 0;
        try {
            for (int i = 0; i < 20 && !thread.waitAfterWork; ++i)
                thread.work();
        } catch (const CommitFailed&) {
            stopped = true;
        }
    }
    void start() {   // the first scene's request: mounted, then loaded, then a new save when the load fails
        thread.askMount();
        work();
    }
    // The player saves in slot `i`: `mark` put in its player data, its parts sealed as the game does, all three written.
    void save(uint32_t i, uint8_t mark) {
        albw::SaveData& d = data();
        d.currentIndex = i;
        d.current = &d.files.slots[i];
        uint8_t* b = d.current->bytes();
        b[0x300] = mark;
        put32(b + 0xDFC, save_crc32(b, 0xDFC));
        d.files.m440C[i] |= 7;
        thread.askWriteSlot();
        work();
    }
};

static const char* const kFiles[] = {"SaveCommon.bin", "Save_0.bin", "Save_1.bin", "Save_2.bin"};
typedef std::map<std::string, Bytes> Files;

static void put(const std::string& dir, const std::string& name, const Bytes& b) {
    std::ofstream(fs::u8path(dir) / fs::u8path(name), std::ios::binary)
        .write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}
static Files folder(const std::string& dir) {
    Files out;
    for (auto& e : fs::directory_iterator(fs::u8path(dir)))
        out[e.path().filename().u8string()] = slurp(dir, e.path().filename().u8string());
    return out;
}
// The four files good, `versions` commits of them: the live ones are the last, the backups the one before.
static Bytes goodFile(int file, int version) {
    return file == 0 ? commonFile(uint8_t(0x10 + version)) : slotFile(uint8_t(0x20 * version + file));
}
static void goodSave(const std::string& dir, int versions) {
    GameSaveFs g(dir);
    g.mount("data:");
    for (int v = 1; v <= versions; ++v) {
        for (int i = 0; i < 4; ++i) {
            const std::string path = std::string("data:/") + kFiles[i];
            const Bytes b = goodFile(i, v);
            if (v == 1)
                g.createFile(u16(path.c_str()).c_str(), int64_t(b.size()));
            albw::FsFile f;
            int32_t done = 0;
            g.openStream(&f, path.c_str(), false);
            g.write(&f, &done, b.data(), uint32_t(b.size()), true);
            g.close(f.handle);
        }
        CHECK(g.commit("data:") == 0, "a good save made");
    }
}
static Bytes damaged(Bytes b, uint8_t bit) {
    b[0x10] ^= bit;
    return b;
}
// The file's name whose bytes these are, or empty.
static std::string whereIs(const Files& in, const Bytes& b) {
    for (auto& f : in)
        if (f.second == b)
            return f.first;
    return std::string();
}
static int keptCount(const Files& in, const std::string& name) {
    int n = 0;
    for (auto& f : in)
        n += f.first.rfind(name + ".old", 0) == 0;
    return n;
}
static void allKept(const std::string& dir, const std::vector<Bytes>& good, const std::string& when) {
    const Files now = folder(dir);
    for (size_t i = 0; i < good.size(); ++i)
        CHECK(!whereIs(now, good[i]).empty(), ("good file " + std::to_string(i) + " is still there: " + when).c_str());
}
static void nothingStray(const std::string& dir, const std::string& when) {
    for (auto& f : folder(dir))
        CHECK(f.first[0] != '.', ("nothing unfinished is left: " + when + ": " + f.first).c_str());
}
// Two saves in every slot, more than the one backup holds, in each of `runs` runs of the game.
static void playOn(const std::string& dir, const std::string& when, int runs = 2) {
    for (int k = 0; k < runs; ++k) {
        Run r(dir);
        r.start();
        CHECK(!r.stopped && r.thread.state == 0 && !r.madeNew(), ("the new save loads: " + when).c_str());
        for (uint32_t i = 0; i < 6; ++i)
            r.save(i % 3, uint8_t(1 + i + 6 * k));
        CHECK(!r.stopped, ("and is saved to: " + when).c_str());
    }
}

// The game's own new-save state over good files, for one file damaged with no good backup.
static void test_gamefs_wipe_damaged() {
    for (int versions = 1; versions <= 2; ++versions) {
        for (int bad = 0; bad < 4; ++bad) {
            const std::string when = std::string(kFiles[bad]) + " damaged, " + std::to_string(versions) + " saves";
            const std::string dir = fresh("wipe_damaged");
            goodSave(dir, versions);
            const Bytes broken = damaged(goodFile(bad, versions), 1);
            put(dir, kFiles[bad], broken);
            if (versions == 2)
                put(dir, std::string(kFiles[bad]) + ".bak", damaged(goodFile(bad, 1), 2));
            std::vector<Bytes> good;
            for (int i = 0; i < 4; ++i)
                for (int v = 1; v <= versions; ++v)
                    if (i != bad)
                        good.push_back(goodFile(i, v));
            {
                Run r(dir);
                r.start();
                CHECK(!r.stopped && r.madeNew() && r.thread.state == 0, ("the game makes a new save: " + when).c_str());
                for (int i = 0; i < 4; ++i) {
                    const uint8_t* mine = i ? Run::data().files.slots[i - 1].bytes() : Run::data().files.common;
                    const Bytes b = slurp(dir, kFiles[i]);
                    CHECK(b.size() == (i ? 0x1604u : 0x200u) && !memcmp(b.data(), mine, b.size()),
                          ("its files are the game's new ones: " + when).c_str());
                }
                // what the game saw of the new save, in order (a set-aside file is not there to delete)
                std::vector<std::string> want;
                for (int i = 0; i < 4; ++i) {
                    if (i != bad)
                        want.insert(want.end(), {"create c82044be", "delete 0", "create 0"});
                    else
                        want.push_back("create 0");
                    want.insert(want.end(), {"stream 0", "write 0", "close 0"});
                }
                want.push_back("commit 0");
                const std::vector<std::string>& c = r.fs.calls;
                CHECK(c.size() >= want.size() && std::equal(want.begin(), want.end(), c.end() - long(want.size())),
                      ("the game sees the same calls and answers: " + when).c_str());
            }
            allKept(dir, good, when + ", after the new save");
            const Files kept = folder(dir);
            for (int i = 0; i < 4; ++i)
                if (i != bad)
                    CHECK(slurp(dir, std::string(kFiles[i]) + ".old" + std::to_string(versions)) == goodFile(i, versions),
                          ("kept under a name of its own: " + when).c_str());
            playOn(dir, when);
            allKept(dir, good, when + ", after more saves");
            const Files after = folder(dir);
            for (auto& f : kept)
                if (f.first.find(".old") != std::string::npos)
                    CHECK(after.count(f.first) && after.at(f.first) == f.second, ("never written again: " + when).c_str());
            CHECK(!whereIs(after, broken).empty(), ("the damaged bytes too: " + when).c_str());
            for (const char* n : kFiles)
                CHECK(keptCount(after, n) <= versions, ("ordinary saves keep no more: " + when).c_str());
            nothingStray(dir, when);
        }
    }
    // a second file damaged with a good backup, which the load never reaches: the backup is kept too
    const std::string dir = fresh("wipe_damaged_two");
    goodSave(dir, 2);
    put(dir, "SaveCommon.bin", damaged(goodFile(0, 2), 1));
    put(dir, "SaveCommon.bin.bak", damaged(goodFile(0, 1), 2));
    put(dir, "Save_2.bin", damaged(goodFile(3, 2), 1));
    {
        Run r(dir);
        r.start();
        CHECK(r.madeNew(), "two damaged: a new save");
    }
    playOn(dir, "two damaged");
    allKept(dir, {goodFile(3, 1), damaged(goodFile(3, 2), 1), goodFile(1, 2), goodFile(2, 2)}, "two damaged");
}

// One file missing: the others are kept, and so is the missing one's backup, which the game is not offered.
static void test_gamefs_wipe_missing() {
    for (int versions = 1; versions <= 2; ++versions) {
        for (int gone = 0; gone < 4; ++gone) {
            const std::string when = std::string(kFiles[gone]) + " missing, " + std::to_string(versions) + " saves";
            const std::string dir = fresh("wipe_missing");
            goodSave(dir, versions);
            fs::remove(fs::u8path(dir) / kFiles[gone]);
            std::vector<Bytes> good;
            for (int i = 0; i < 4; ++i)
                for (int v = 1; v <= versions; ++v)
                    if (i != gone || v < versions)
                        good.push_back(goodFile(i, v));
            {
                Run r(dir);
                r.start();
                CHECK(!r.stopped && r.madeNew(), ("the game makes a new save: " + when).c_str());
            }
            allKept(dir, good, when + ", after the new save");
            playOn(dir, when);
            allKept(dir, good, when + ", after more saves");
            nothingStray(dir, when);
        }
    }
}

// "Delete all save data" as the first scene asks for it (status 2: the thread's format request); then the new-save state
// over files that are all good, again and again.
static void test_gamefs_delete_all() {
    const std::string dir = fresh("delete_all");
    goodSave(dir, 2);
    const Files before = folder(dir);
    std::vector<Bytes> good;
    for (int i = 0; i < 4; ++i)
        for (int v = 1; v <= 2; ++v)
            good.push_back(goodFile(i, v));
    {
        Run r(dir);
        r.start();
        CHECK(!r.madeNew(), "a good save loads");
        r.thread.askFormat();
        r.work();
        CHECK(!r.stopped && r.thread.state == 0, "the format request runs to its end");
        CHECK(folder(dir) == before, "our format wipes nothing: every file is as it was");
        r.thread.state = 4;
        r.work();
        CHECK(!r.stopped && r.madeNew(), "a new save over good files");
    }
    allKept(dir, good, "a new save over good files");
    playOn(dir, "a new save over good files");
    allKept(dir, good, "a new save over good files, after more saves");
    // played, then made new again: that progress is kept as well
    const Bytes played = slurp(dir, "Save_1.bin");
    Run r(dir);
    r.start();
    r.thread.state = 4;
    r.work();
    allKept(dir, good, "made new twice");
    allKept(dir, {played}, "made new twice, the progress between");
    // over and over with nothing played: the blank files, alike but for the random id in each, do not pile up
    r.thread.state = 4;
    r.work();
    const Files settled = folder(dir);
    for (int k = 0; k < 5; ++k) {
        r.thread.state = 4;
        r.work();
    }
    const Files later = folder(dir);
    CHECK(!r.stopped && later.size() == settled.size(), "blank files do not pile up");
    allKept(dir, good, "made new many times");
    allKept(dir, {played}, "made new many times, the progress between");
    nothingStray(dir, "made new many times");
}

// The new save stopped at each step, by a crash or by a failure of the system: no good file is lost, then or later.
static void test_gamefs_wipe_crash() {
    std::vector<Bytes> good;
    for (int i : {0, 1, 3})
        for (int v = 1; v <= 2; ++v)
            good.push_back(goodFile(i, v));
    auto prepare = [](const std::string& dir) {
        goodSave(dir, 2);
        put(dir, "Save_1.bin", damaged(goodFile(2, 2), 1));
        put(dir, "Save_1.bin.bak", damaged(goodFile(2, 1), 2));
    };
    std::vector<std::string> steps;
    {
        const std::string dir = fresh("wipe_crash_steps");
        prepare(dir);
        Run r(dir);
        r.fs.g.store().set_hook([&](const char* s, int) { steps.push_back(s); return SaveStatus::Ok; });
        r.start();
        CHECK(r.madeNew(), "the recorded run");
    }
    const std::set<std::string> kinds(steps.begin(), steps.end());
    for (const char* k : {"read.set_aside", "stage.create_temp", "commit.keep", "commit.keep_rename", "commit.journal_rename",
                          "commit.backup", "commit.replace", "commit.remove_journal"})
        CHECK(kinds.count(k) == 1, k);
    for (SaveStatus how : {SaveStatus::Crashed, SaveStatus::NoSpace}) {   // the store treats every failure alike
        for (size_t at = 0; at < steps.size(); ++at) {
            const std::string when = std::string(save_status_text(how)) + " at step " + std::to_string(at) + ", " + steps[at];
            const std::string dir = fresh("wipe_crash");
            prepare(dir);
            {
                Run r(dir);
                size_t n = 0;
                r.fs.g.store().set_hook([&](const char*, int) { return n++ == at ? how : SaveStatus::Ok; });
                r.start();
                if (how == SaveStatus::Crashed || steps[at].rfind("commit.", 0) == 0)
                    CHECK(r.stopped, ("the game is told its commit failed: " + when).c_str());
                if (steps[at].rfind("commit.keep", 0) == 0)
                    for (int i : {0, 1, 3})
                        CHECK(slurp(dir, kFiles[i]) == goodFile(i, 2), ("no copy, no new save: " + when).c_str());
            }
            allKept(dir, good, when);
            {
                Run r(dir);   // the next run finishes or drops what was left, and makes its new save if it still has to
                r.start();
                CHECK(!r.stopped, ("the next run starts: " + when).c_str());
            }
            nothingStray(dir, when);
            playOn(dir, when, 1);
            allKept(dir, good, when + ", after more saves");
            const Files now = folder(dir);
            for (int i : {0, 1, 3})
                CHECK(keptCount(now, kFiles[i]) <= 3, ("the copies are not made twice: " + when).c_str());
        }
    }
#ifndef _WIN32
    if (geteuid() == 0) {
        printf("skipped: running as root\n");
        return;
    }
    const std::string dir = fresh("wipe_readonly");
    prepare(dir);
    const Files before = folder(dir);
    chmod(dir.c_str(), 0555);
    {
        Run r(dir);
        r.start();
        CHECK(r.stopped, "a folder that refuses writes: the game is told");
    }
    chmod(dir.c_str(), 0755);
    CHECK(folder(dir) == before, "and every file is as it was");
#endif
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
        {"gamefs_wipe_damaged", test_gamefs_wipe_damaged},
        {"gamefs_wipe_missing", test_gamefs_wipe_missing},
        {"gamefs_delete_all", test_gamefs_delete_all},
        {"gamefs_wipe_crash", test_gamefs_wipe_crash},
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
