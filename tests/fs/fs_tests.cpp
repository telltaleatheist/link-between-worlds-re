// Tests of src/platform/fs: the RomFS reader and the per-user folders. Every image is built here from nothing (no game
// bytes anywhere): a made-up RomFS level 3 inside an IVFC wrapper inside an NCCH inside a cartridge image, a CIA or a bare
// .cxi. Hostile images are the valid one with a number changed. Headless; the only files made are in a scratch folder under
// the working folder. `fs_tests local_dump` is the one local check against a real dump named by ALBW_DUMP (read-only; it
// prints counts only) and is not part of the registered tests.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/fs/folders.h"
#include "../../src/platform/fs/romfs.h"

using namespace albw_fs;
typedef std::vector<uint8_t> Bytes;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

#include "image_builder.h"
#include "../native/quiet_faults.h"


// ---------------------------------------------------------------------------------------------- tests

static void check_sample(RomFs& fs, const char* via) {
    char w[160];
    #define C(cond, msg) do { snprintf(w, sizeof w, "%s: %s", via, msg); CHECK(cond, w); } while (0)
    C(fs.is_open(), "opens");
    C(fs.file_count() == 7 && fs.dir_count() == 5, "counts: 7 files, 5 directories (the root included)");
    C(fs.total_size() == 3 + 1000 + 0 + 4 + 2 + 1 + 1, "total size is the sum of the file sizes");
    C(fs.is_dir("/") && fs.is_dir("/World/Byaml/deep") && !fs.is_file("/World") && !fs.exists("/Sound"), "directories; an empty one is not seen (the kit lists files only)");
    C(fs.is_file("/World/Byaml/a.byaml") && fs.is_file("/World/Byaml/empty.bin") && !fs.is_dir("/World/Byaml/a.byaml"), "files");
    C(fs.is_file("World/Byaml/a.byaml") && fs.is_file("//World//Byaml/a.byaml") && fs.is_dir("/World/"), "a leading slash is optional, empty parts are skipped");
    C(!fs.exists("/world/byaml/a.byaml") && !fs.exists("/World/Byaml/A.byaml"), "lookups are case-sensitive");
    C(!fs.exists("/World/../root.bin") && !fs.exists("/World/./Byaml") && !fs.exists("/nothing") && !fs.exists("/World/Byaml/a.byaml/x"), "dots and missing paths are not found");
    C(fs.is_file("/Text/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.txt") && fs.is_file("/Text/Zo\xC3\xAB.txt") && fs.is_file("/Text/\xF0\x9D\x84\x9E.bin"),
      "non-ASCII names, a non-BMP one included, are UTF-8 in the API");
    std::vector<RomfsEntry> list;
    C(fs.list("/World/Byaml", &list) && list.size() == 3 && list[0].name == "a.byaml" && list[0].size == 1000 && !list[0].is_dir &&
          list[1].name == "empty.bin" && list[2].name == "deep" && list[2].is_dir, "a directory lists its files then its folders, in the order met");
    C(!fs.list("/World/Byaml/a.byaml", &list) && !fs.list("/nope", &list), "list of a file or a missing path fails");
    auto f = fs.open_file("/World/Byaml/a.byaml");
    C(f && f->size() == 1000, "open_file gives the size");
    if (f) {
        uint8_t buf[1000];
        C(f->read(buf, 10) == 10 && buf[0] == 3 && buf[1] == 10 && f->tell() == 10, "read advances the position");
        C(f->seek(990) && f->read(buf, 100) == 10 && buf[9] == (uint8_t)(999 * 7 + 3) && f->tell() == 1000, "a read at the end is clamped");
        C(f->read(buf, 5) == 0, "nothing past the end");
        C(!f->seek(1001) && f->tell() == 1000 && f->seek(1000) && f->seek(0), "seek past the end fails and stays; the end itself is allowed");
        C(f->read_at(500, buf, 4) == 4 && buf[0] == (uint8_t)(500 * 7 + 3) && f->tell() == 0, "read_at does not move the position");
        C(f->read(buf, 1000) == 1000 && buf[999] == (uint8_t)(999 * 7 + 3), "the whole file in one read");
    }
    auto e = fs.open_file("/World/Byaml/empty.bin");
    uint8_t one;
    C(e && e->size() == 0 && e->read(&one, 1) == 0 && e->seek(0), "an empty file reads nothing");
    auto d = fs.open_file("/World/Byaml/deep/b.bin");
    uint8_t four[4] = {};
    C(d && d->read(four, 4) == 4 && four[0] == 9 && four[3] == 6, "a nested file");
    C(!fs.open_file("/World") && !fs.open_file("/nope"), "a directory or a missing path does not open as a file");
    int n = 0;
    uint64_t sum = 0;
    fs.for_each_file([&](const std::string& p, uint64_t s) { n++; sum += s; (void)p; });
    C(n == 7 && sum == fs.total_size(), "for_each_file visits every file once");
    #undef C
}

static void test_valid_images_in_every_container() {
    Bytes ncch = sample_ncch();
    RomFs a, b, c;
    CHECK(open_image(a, wrap_ncsd(ncch), "cart.3ds"), "a cartridge image opens");
    check_sample(a, "cartridge");
    CHECK(open_image(b, wrap_cia(ncch), "game.cia"), "a CIA opens");
    check_sample(b, "cia");
    CHECK(open_image(c, ncch, "game.cxi"), "a bare .cxi opens");
    check_sample(c, "cxi");
    // The same bytes in all three.
    uint8_t x[16], y[16];
    auto fa = a.open_file("/World/Byaml/a.byaml"), fb = b.open_file("/World/Byaml/a.byaml");
    CHECK(fa && fb && fa->read_at(100, x, 16) == 16 && fb->read_at(100, y, 16) == 16 && !memcmp(x, y, 16), "the same file bytes whatever the wrapper");
    // A handle outlives close(): the dump stays open for it.
    a.close();
    CHECK(!a.is_open() && !a.exists("/root.bin") && fa->read_at(0, x, 4) == 4, "close() ends lookups; an open handle still reads");
}

static void test_names_and_dump_path_not_ascii() {
    std::string dir = "Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";   // "Zoë-設定"
    ensure_scratch();
    std::string folder = kScratch + "/" + dir;
    SDL_CreateDirectory(folder.c_str());
    std::string path = folder + "/g\xC3\xA4me.3ds";
    CHECK(write_file(path, wrap_ncsd(sample_ncch())), "the image is written in a folder with non-ASCII letters");
    RomFs fs;
    CHECK(fs.open(path) && fs.file_count() == 7, "a dump in a non-ASCII folder opens");
    fs.close();
    SDL_RemovePath(path.c_str());
    SDL_RemovePath(folder.c_str());
}

// Builds the sample, lets `mutate` change level 3 (with the layout in hand) and opens it as a cartridge. The kit's reader leaves out a file whose name
// is not safe and opens the rest (extern/re-setup-kit's own tests cover its tables); `gone` is the one file that must be missing.
static void unsafe_name(const char* what, const std::function<void(Bytes&, const Layout&)>& mutate, const char* gone) {
    Level3 l;
    sample_ncch(&l);
    mutate(l.bytes, l.lay);
    RomFs fs;
    char w[200];
    snprintf(w, sizeof w, "%s: the rest opens", what);
    CHECK(open_image(fs, wrap_ncsd(wrap_ncch(wrap_romfs(l.bytes))), "bad.3ds") && fs.is_open() && fs.exists("/World/Byaml/a.byaml"), w);
    snprintf(w, sizeof w, "%s: that file is left out (%llu files)", what, (unsigned long long)fs.file_count());
    CHECK(!fs.exists(gone) && fs.file_count() == 6, w);
}

static void test_unsafe_names() {
    auto F = [](const Layout& L, const char* p) { return L.filemeta + L.file_entry.at(p); };
    unsafe_name("a name containing a slash", [&](Bytes& b, const Layout& L) { b[F(L, "/root.bin") + 0x20] = '/'; }, "/root.bin");
    unsafe_name("a name with a control character", [&](Bytes& b, const Layout& L) { b[F(L, "/root.bin") + 0x20] = 7; }, "/root.bin");
    unsafe_name("a file whose parent is wrong", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin"), 0x7FFFFF00); }, "/root.bin");
    unsafe_name("a file placed past the data", [&](Bytes& b, const Layout& L) { const size_t o = F(L, "/root.bin"); put64(b, o + 8, 0); put64(b, o + 16, (uint64_t)b.size()); }, "/root.bin");
}

static void test_refusals() {
    char w[200];
    auto expect = [&](const char* what, const Bytes& image, const char* want) {
        RomFs fs;
        bool ok = open_image(fs, image, "bad2.bin");
        snprintf(w, sizeof w, "%s: refused", what);
        CHECK(!ok && !fs.is_open() && fs.file_count() == 0 && !fs.exists("/root.bin"), w);
        snprintf(w, sizeof w, "%s: message mentions \"%s\" (got \"%s\")", what, want, fs.error().c_str());
        CHECK(fs.error().find(want) != std::string::npos, w);
    };
    Bytes ncch = sample_ncch();
    Bytes ncsd = wrap_ncsd(ncch);
    expect("a file too small", Bytes(0x40, 0), "3DS");
    expect("an empty file", Bytes(), "3DS");
    expect("not a 3DS image", Bytes(0x1000, 0x41), "not a 3DS");
    { Bytes b = ncsd; b.resize(0x4000 + ncch.size() / 2); expect("a cut-short cartridge image", b, "cut short"); }
    { Bytes b = ncsd; b[0x4000 + 0x100] = 'X'; expect("no NCCH where the partition starts", b, "NCCH"); }
    { Bytes b = ncsd; b[0x4000 + 0x1000] = 'X'; expect("an encrypted-looking RomFS", b, "ncrypted"); }
    { Bytes b = wrap_cia(ncch); put32(b, 0x10, 2); expect("a CIA title metadata too short", b, "title metadata"); }
}

static void test_failed_open_then_good_open() {
    RomFs fs;
    CHECK(!fs.open(kScratch + "/no_such_file.3ds") && !fs.error().empty() && !fs.is_open(), "a missing dump is refused with a message");
    CHECK(open_image(fs, wrap_ncsd(sample_ncch())) && fs.error().empty(), "the same object opens a good dump after a failure; the old error is cleared");
    CHECK(!open_image(fs, Bytes(0x1000, 1), "not_a_dump.bin") && !fs.exists("/root.bin"), "a failed open on an open object closes it");
    CHECK(open_image(fs, wrap_ncsd(sample_ncch())) && fs.exists("/root.bin"), "and it can open again");
}

static void test_many_entries_and_depth() {
    // A wide folder and a deep chain stay inside the limits and read back.
    DirSpec root;
    for (int i = 0; i < 500; i++) root.files.push_back({"f" + std::to_string(i), Bytes{(uint8_t)i}});
    DirSpec* cur = &root;
    for (int i = 0; i < 40; i++) { cur->dirs.push_back(DirSpec()); cur = &cur->dirs[0]; cur->name = "d" + std::to_string(i); }
    cur->files.push_back({"leaf", Bytes{42}});
    Builder b;
    Level3 l = b.build(root);
    RomFs fs;
    CHECK(open_image(fs, wrap_ncsd(wrap_ncch(wrap_romfs(l.bytes)))), "500 files and 40 nested folders open");
    CHECK(fs.file_count() == 501 && fs.dir_count() == 41, "their counts");
    std::string deep;
    for (int i = 0; i < 40; i++) deep += "/d" + std::to_string(i);
    auto f = fs.open_file(deep + "/leaf");
    uint8_t v = 0;
    CHECK(f && f->read(&v, 1) == 1 && v == 42, "the deepest file reads");
    auto g = fs.open_file("/f499");
    CHECK(g && g->read(&v, 1) == 1 && v == (uint8_t)499, "the last of the wide folder reads");
}

// ---------------------------------------------------------------------------------------------- folders

static bool is_dir_path(const std::string& p) { SDL_PathInfo i; return SDL_GetPathInfo(p.c_str(), &i) && i.type == SDL_PATHTYPE_DIRECTORY; }

static void test_folders() {
    std::string base = kScratch + "/folders-Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";
    for (const char* sub : {"/a/mods/romfs", "/a/mods", "/a/saves", "/a/logs", "/a/screenshots", "/a", "/b/mods/romfs", "/b/mods", "/b/saves", "/b/logs", "/b/screenshots", "/b", ""}) SDL_RemovePath((base + sub).c_str());
    SDL_RemovePath(base.c_str());
    Folders f;
    std::string err;
    CHECK(resolve_folders_with_env(base + "/a", nullptr, &f, &err, true), "the --write-dir folder is used and made");
    CHECK(f.root == base + "/a" && f.overridden && f.settings_file == base + "/a/settings.toml" && f.saves == base + "/a/saves" &&
              f.logs == base + "/a/logs" && f.screenshots == base + "/a/screenshots" && f.mods_romfs == base + "/a/mods/romfs", "settings, saves, logs, screenshots and mods/romfs are under it");
    CHECK(is_dir_path(f.root) && is_dir_path(f.saves) && is_dir_path(f.logs) && is_dir_path(f.screenshots) && is_dir_path(f.mods_romfs), "the folders exist, parents made as needed (mods/romfs too)");
    CHECK(resolve_folders_with_env(base + "/a", (base + "/b").c_str(), &f, &err, true) && f.root == base + "/a" && !is_dir_path(base + "/b"),
          "the argument beats the environment, and the environment's folder is not made");
    CHECK(resolve_folders_with_env("", (base + "/b/").c_str(), &f, &err, true) && f.root == base + "/b" && f.overridden && is_dir_path(f.saves) && f.saves == base + "/b/saves",
          "the environment is used when there is no argument; a trailing slash is dropped");
    std::string base2 = base + "/c";
    CHECK(resolve_folders_with_env(base2, nullptr, &f, &err, false) && !is_dir_path(base2) && f.mods_romfs == base2 + "/mods/romfs", "create=false makes nothing, mods/romfs included");
    // No override at all: our test runs forbid the per-user folder, so this refuses and makes nothing.
    SDL_setenv_unsafe(kNoUserFoldersEnvName, "1", 1);
    CHECK(!resolve_folders_with_env("", nullptr, &f, &err, true) && err.find(kNoUserFoldersEnvName) != std::string::npos, "no override with the guard set: refused, no per-user folder touched");
    CHECK(resolve_folders_with_env("", "", &f, &err, true) == false, "an empty environment value is no override");
    // An override that cannot be made.
    std::string file = base + "/a/afile";
    write_file(file, Bytes{1});
    CHECK(!resolve_folders_with_env(file + "/sub", nullptr, &f, &err, true) && !err.empty(), "a folder that cannot be made is an error with a message");
    SDL_RemovePath(file.c_str());
    // Arguments.
    const char* a1[] = {"prog", "--write-dir", "x/y", "--other"};
    const char* a2[] = {"prog", "--write-dir=p/q"};
    const char* a3[] = {"prog", "--write-dir", "one", "--write-dir=two"};
    const char* a4[] = {"prog", "--write-dir"};
    const char* a6[] = {"prog", "--write-dir", "one", "--write-dir", "two"};
    const char* a5[] = {"prog", "--write-directory=no", "plain"};
    CHECK(write_dir_from_args(4, a1) == "x/y", "--write-dir <folder>");
    CHECK(write_dir_from_args(2, a2) == "p/q", "--write-dir=<folder>");
    CHECK(write_dir_from_args(4, a3) == "two" && write_dir_from_args(5, a6) == "two", "the last one wins, in either form");
    CHECK(write_dir_from_args(2, a4).empty(), "a --write-dir with no folder gives none");
    CHECK(write_dir_from_args(3, a5).empty() && write_dir_from_args(1, a5).empty(), "other arguments are ignored");
    for (const char* sub : {"/a/mods/romfs", "/a/mods", "/a/saves", "/a/logs", "/a/screenshots", "/a", "/b/mods/romfs", "/b/mods", "/b/saves", "/b/logs", "/b/screenshots", "/b"}) SDL_RemovePath((base + sub).c_str());
    SDL_RemovePath(base.c_str());
}

// ---------------------------------------------------------------------------------------------- local check

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path || !*path) { printf("ALBW_DUMP is not set: nothing to check\n"); return 0; }
    RomFs fs;
    if (!fs.open(path)) { printf("the dump did not open: %s\n", fs.error().c_str()); return 1; }
    printf("files: %llu\ndirectories: %llu\ntotal file bytes: %llu\n", (unsigned long long)fs.file_count(), (unsigned long long)fs.dir_count(), (unsigned long long)fs.total_size());
    std::vector<std::pair<std::string, uint64_t>> files;
    fs.for_each_file([&](const std::string& p, uint64_t s) { files.push_back({p, s}); });
    // Counts only: names that would collide if lookups ignored case, the deepest folder, the longest path.
    std::map<std::string, int> folded;
    size_t longest = 0, deepest = 0;
    for (const auto& f : files) {
        std::string lower = f.first;
        for (char& c : lower) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        folded[lower]++;
        longest = std::max(longest, f.first.size());
        deepest = std::max(deepest, (size_t)std::count(f.first.begin(), f.first.end(), '/'));
    }
    int collisions = 0;
    for (const auto& kv : folded) if (kv.second > 1) collisions++;
    printf("file paths that differ only by letter case: %d\nlongest path: %zu bytes\ndeepest file: %zu folders down\n", collisions, longest, deepest - 1);
    int ok = 0, tried = 0;
    for (size_t k : {size_t(0), files.size() / 2, files.size() - 1}) {
        if (files.empty() || files[k].second == 0) continue;
        auto f = fs.open_file(files[k].first);
        uint8_t first = 0, last = 0;
        tried++;
        if (f && f->size() == files[k].second && f->read_at(0, &first, 1) == 1 && f->read_at(f->size() - 1, &last, 1) == 1) ok++;
    }
    printf("sampled files read at both ends: %d of %d\n", ok, tried);
    return ok == tried ? 0 : 1;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"valid_images_in_every_container", test_valid_images_in_every_container},
        {"non_ascii_dump_path", test_names_and_dump_path_not_ascii},
        {"unsafe_names", test_unsafe_names},
        {"refusals", test_refusals},
        {"failed_open_then_good_open", test_failed_open_then_good_open},
        {"many_entries_and_depth", test_many_entries_and_depth},
        {"folders", test_folders},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("fs_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
