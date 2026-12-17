// Tests of src/platform/fs/game_files (the mod overlay over the dump) and the [mods] settings table. The dump is the fs
// tests' made-up image (no game bytes); the mod folders are built under a scratch folder here. Links are made when the
// system allows it (a symbolic link on macOS and Linux, a junction on Windows); a check that needs one the system refused
// prints SKIP and is not counted.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

#include "../../src/platform/fs/folders.h"
#include "../../src/platform/fs/game_files.h"
#include "../../src/platform/fs/mods_config.h"
#include "../../src/platform/fs/romfs.h"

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

// ------------------------------------------------------------------------------------------------------ the scratch tree

static std::string g_base;                    // the scratch folder for the running test
static std::vector<std::string> g_made;       // everything made, removed in reverse (links are removed as links)

static void cleanup() {
    for (size_t i = g_made.size(); i-- > 0;) SDL_RemovePath(g_made[i].c_str());
    g_made.clear();
}
static std::string P(const std::string& rel) { return g_base + "/" + rel; }
static void D(const std::string& rel) {   // one folder; its parent exists
    SDL_CreateDirectory(P(rel).c_str());
    g_made.push_back(P(rel));
}
static void F(const std::string& rel, const std::string& content) {
    Bytes b(content.begin(), content.end());
    SDL_RemovePath(P(rel).c_str());
    write_file(P(rel), b);
    g_made.push_back(P(rel));
}
static std::string slurp(GameFile* f) {
    std::string s;
    char buf[256];
    size_t n;
    while ((n = f->read(buf, sizeof buf)) > 0) s.append(buf, n);
    return s;
}
static std::string content_of(GameFiles& gf, const std::string& path, bool* from_mod = nullptr) {
    std::unique_ptr<GameFile> f = gf.open(path);
    if (!f) return "<none>";
    if (from_mod) *from_mod = f->from_mod();
    return slurp(f.get());
}
static std::string abs_of(const std::string& rel) {
    std::string r;
    if (!albw_fs::real_path(P(rel), &r)) return "";
#ifdef _WIN32
    if (r.compare(0, 4, "\\\\?\\") == 0) r = r.substr(4);
#endif
    return r;
}

// A link at `rel` to the absolute `target`. False when the system refuses (no privilege).
static bool make_link(const std::string& rel, const std::string& target, bool dir) {
    SDL_RemovePath(P(rel).c_str());
#ifdef _WIN32
    std::string l = P(rel), t = target;
    for (char& c : l) if (c == '/') c = '\\';
    for (char& c : t) if (c == '/') c = '\\';
    bool ok;
    if (dir) {
        std::string cmd = "cmd /c mklink /J \"" + l + "\" \"" + t + "\" >nul 2>nul";
        ok = system(cmd.c_str()) == 0;
    } else {
        ok = CreateSymbolicLinkA(l.c_str(), t.c_str(), 0x2) != 0;
    }
#else
    (void)dir;
    bool ok = symlink(target.c_str(), P(rel).c_str()) == 0;
#endif
    if (ok) g_made.push_back(P(rel));
    return ok;
}

static void start(const char* name) {
    g_base = std::string("mods_tests_scratch/") + name;
    SDL_CreateDirectory("mods_tests_scratch");
    SDL_CreateDirectory(g_base.c_str());
    kScratch = "mods_tests_scratch/dump_" + std::string(name);
    ensure_scratch();
}
static void finish() {
    cleanup();
    SDL_RemovePath(g_base.c_str());
    for (const char* n : {"t.bin"}) SDL_RemovePath((kScratch + "/" + n).c_str());
    SDL_RemovePath(kScratch.c_str());
}

// The dump every test overlays: the fs tests' sample, written as a cartridge image.
struct World {
    RomFs dump;
    GameFiles gf;
    World() : gf(nullptr) {}
    bool open() {
        bool ok = open_image(dump, wrap_ncsd(sample_ncch()), "t.bin");
        gf = GameFiles(ok ? &dump : nullptr);
        return ok;
    }
};

static std::string A_BYAML_FIRST3() {   // the sample's a.byaml starts 3, 10, 17
    return std::string("\x03\x0A\x11", 3);
}

// ------------------------------------------------------------------------------------------------------ tests

static void test_override_and_fallback() {
    start("override");
    World w;
    CHECK(w.open(), "the sample dump opens");
    D("m"); D("m/World"); D("m/World/Byaml");
    F("m/World/Byaml/a.byaml", "MODDED");
    F("m/World/Byaml/empty.bin", "");
    std::string why;
    CHECK(w.gf.add_mod_folder(P("m"), &why), "a mod folder is added");
    bool fm = false;
    CHECK(content_of(w.gf, "/World/Byaml/a.byaml", &fm) == "MODDED" && fm, "a mod file replaces the dump's file of that path");
    CHECK(content_of(w.gf, "World/Byaml/a.byaml") == "MODDED", "the leading slash is optional");
    CHECK(content_of(w.gf, "//World///Byaml/a.byaml") == "MODDED", "empty components are skipped");
    {
        std::unique_ptr<GameFile> f = w.gf.open("/World/Byaml/a.byaml");
        char b[8] = {0};
        CHECK(f && f->size() == 6 && f->tell() == 0, "a mod file's size is the mod's");
        CHECK(f->read(b, 4) == 4 && !memcmp(b, "MODD", 4) && f->tell() == 4, "read advances");
        CHECK(f->read_at(2, b, 3) == 3 && !memcmp(b, "DDE", 3) && f->tell() == 4, "read_at does not move the position");
        CHECK(f->seek(6) && f->read(b, 4) == 0, "reading at the end gives nothing");
        CHECK(!f->seek(7) && f->tell() == 6, "seeking past the end is refused and stays put");
        CHECK(f->read_at(100, b, 4) == 0 && f->read_at(5, b, 9) == 1, "reads are clamped to the file");
        CHECK(f->seek(0) && f->read(b, 2) == 2 && !memcmp(b, "MO", 2), "seeking back to the start rereads");
    }
    {
        std::unique_ptr<GameFile> f = w.gf.open("/World/Byaml/empty.bin");
        char b[2];
        CHECK(f && f->from_mod() && f->size() == 0 && f->read(b, 2) == 0, "an empty mod file is a valid override (the dump's is empty too, so only the source differs)");
    }
    // the dump's file where there is no mod file
    bool fm2 = true;
    std::unique_ptr<GameFile> d = w.gf.open("/World/Byaml/deep/b.bin");
    CHECK(d && !d->from_mod() && d->size() == 4, "a file the mods do not have comes from the dump");
    fm2 = d && d->from_mod();
    CHECK(!fm2, "and is not reported as a mod file");
    CHECK(w.gf.open("/World/Byaml/nothing.bin") == nullptr && w.gf.open("/Nowhere/x") == nullptr, "a path in neither source is not found");
    CHECK(w.gf.is_file("/World/Byaml/a.byaml") && w.gf.is_file("/root.bin") && !w.gf.is_file("/World") && w.gf.is_dir("/World") && w.gf.is_dir("/") && !w.gf.exists("/Sound") && !w.gf.exists("/Sound/x"), "exists, is_file and is_dir see both sources");
    // a mod folder that does not exist is refused, and nothing is added
    size_t n = w.gf.mod_folder_count();
    std::string why2;
    CHECK(!w.gf.add_mod_folder(P("nonexistent"), &why2) && !why2.empty() && w.gf.mod_folder_count() == n, "a missing mod folder is refused with a reason");
    CHECK(!w.gf.add_mod_folder(P("m/World/Byaml/a.byaml"), &why2) && w.gf.mod_folder_count() == n, "a file is not a mod folder");
    // a mod file where the dump has a folder, and a mod folder where the dump has a file, never replace a file with a folder
    F("m/root.bin", "R");
    D("m/Sound"); D("m/Sound/new.bin");
    CHECK(content_of(w.gf, "/root.bin") == "R", "a mod file at a top-level path wins");
    D("m/World/Byaml/deep"); D("m/World/Byaml/deep/b.bin");   // a folder named like the dump's file's folder: fine, no file
    CHECK(content_of(w.gf, "/World/Byaml/deep/b.bin") == std::string("\x09\x08\x07\x06", 4), "a mod folder with no file in it leaves the dump's file");
    D("m/Text"); D("m/Text/Zo\xC3\xAB.txt");   // a folder where the dump has a file
    bool fm3 = true;
    CHECK(content_of(w.gf, "/Text/Zo\xC3\xAB.txt", &fm3) == "z" && !fm3, "a mod folder where the dump has a file does not replace it");
    CHECK(w.gf.messages().empty(), "and nothing was logged on the way: a folder is not a bad file, it is just not a file");
    finish();
}

static void test_mods_only_and_no_mods() {
    start("modsonly");
    GameFiles none(nullptr);
    CHECK(none.open("/x") == nullptr && !none.exists("/") && !none.is_dir("/"), "no dump and no mods: nothing is found");
    std::vector<RomfsEntry> e;
    CHECK(!none.list("/", &e) && e.empty(), "and nothing is listed");
    D("m"); D("m/A"); F("m/A/f.txt", "hello");
    std::string why;
    CHECK(none.add_mod_folder(P("m"), &why), "a mod folder alone");
    CHECK(content_of(none, "/A/f.txt") == "hello" && none.is_dir("/A") && none.is_dir("/"), "a mods-only program serves its files");
    CHECK(none.list("/A", &e) && e.size() == 1 && e[0].name == "f.txt" && !e[0].is_dir && e[0].size == 5, "and lists them");
    World w;
    CHECK(w.open() && w.gf.open("/root.bin") != nullptr && w.gf.mod_folder_count() == 0, "a dump with no mod folder serves the dump alone");
    finish();
}

static void test_exact_names() {
    start("exact");
    World w;
    w.open();
    D("m"); D("m/World"); D("m/World/Byaml"); F("m/World/Byaml/A.byaml", "UPPER");
    std::string why;
    w.gf.add_mod_folder(P("m"), &why);
    bool fm = true;
    std::string c = content_of(w.gf, "/World/Byaml/a.byaml", &fm);
    CHECK(c.size() == 1000 && !fm, "a mod whose name differs only by letter case does not override (the dump's copy is used)");
    CHECK(content_of(w.gf, "/World/Byaml/A.byaml") == "UPPER", "the spelling the mod has is its own file");
    CHECK(w.gf.open("/world/byaml/A.byaml") == nullptr && w.gf.open("/World/byaml/A.byaml") == nullptr, "a folder spelled with another case does not reach it");
    CHECK(w.gf.open("/WORLD/BYAML/A.BYAML") == nullptr, "no other spelling is found");
    CHECK(!w.gf.is_dir("/WORLD"), "a folder is matched exactly too");
    finish();
}

static void test_refuse_climbing() {
    start("climb");
    World w;
    w.open();
    D("m"); D("m/World"); F("secret.bin", "SECRET"); F("m/World/ok.txt", "ok");
    std::string why;
    w.gf.add_mod_folder(P("m"), &why);
    CHECK(w.gf.open("/../secret.bin") == nullptr, "a path with .. is refused");
    CHECK(w.gf.open("/World/../../secret.bin") == nullptr && w.gf.open("World/../World/ok.txt") == nullptr, "a .. inside a path is refused even when it stays inside");
    CHECK(w.gf.open("/./World/ok.txt") == nullptr && !w.gf.exists("/World/.") && !w.gf.is_dir(".."), "a . component is refused");
    CHECK(w.gf.open("/..\\secret.bin") == nullptr && w.gf.open("/World\\..\\..\\secret.bin") == nullptr, "a backslash in a name is never a mod path");
    CHECK(w.gf.open("/C:/x") == nullptr && w.gf.open("/World/ok.txt:stream") == nullptr, "a colon in a name is never a mod path");
    F("m/back\\slash.txt", "B"); F("m/co:lon.txt", "C");   // names some systems cannot make, and that mean something on others
    CHECK(w.gf.open("/back\\slash.txt") == nullptr && !w.gf.is_file("/back\\slash.txt"), "a mod file whose name holds a backslash is never served");
    CHECK(w.gf.open("/co:lon.txt") == nullptr && !w.gf.is_file("/co:lon.txt"), "nor one whose name holds a colon");
    std::vector<RomfsEntry> e;
    CHECK(w.gf.list("/", &e) && std::count_if(e.begin(), e.end(), [](const RomfsEntry& x) { return x.name.find_first_of("\\:") != std::string::npos; }) == 0, "and neither is listed");
    CHECK(!w.gf.list("/..", &e) && e.empty(), "listing a .. path is refused");
    CHECK(content_of(w.gf, "/World/ok.txt") == "ok", "the plain path still works");
    CHECK(w.gf.messages().empty(), "refusing a climbing path logs nothing (it is not a mod file)");
    finish();
}

static void test_refuse_links() {
    start("links");
    World w;
    w.open();
    D("m"); D("m/World"); D("m/World/Byaml"); D("m2"); D("outside");
    F("secret.bin", "SECRET"); F("outside/Zo\xC3\xAB.txt", "OUT"); F("m2/f.bin", "SIBLING"); F("m/inner.bin", "INNER");
    std::string why;
    w.gf.add_mod_folder(P("m"), &why);
    bool any = false;
    // a file link out of the root: the dump's copy is used and the refusal is logged once
    if (make_link("m/World/Byaml/a.byaml", abs_of("secret.bin"), false)) {
        any = true;
        bool fm = true;
        std::string c = content_of(w.gf, "/World/Byaml/a.byaml", &fm);
        CHECK(c.size() == 1000 && !fm, "a link out of the mods root is not followed: the dump's copy is used");
        CHECK(w.gf.messages().size() == 1 && w.gf.messages()[0].find("outside") != std::string::npos, "the refusal is logged");
        content_of(w.gf, "/World/Byaml/a.byaml");
        w.gf.is_file("/World/Byaml/a.byaml");
        CHECK(w.gf.messages().size() == 1, "and logged once, however often it is asked");
    } else {
        printf("SKIP file link (the system refused to make one)\n");
    }
    // a folder link out of the root
    if (make_link("m/Text", abs_of("outside"), true)) {
        any = true;
        bool fm = true;
        CHECK(content_of(w.gf, "/Text/Zo\xC3\xAB.txt", &fm) == "z" && !fm, "a folder link out of the root is not followed");
        std::vector<RomfsEntry> e;
        CHECK(w.gf.list("/Text", &e), "the dump's folder is still listed");
        bool leaked = false;
        for (const RomfsEntry& x : e) leaked = leaked || (x.name == "Zo\xC3\xAB.txt" && x.size != 1);
        CHECK(!leaked, "and the linked folder's own files are not shown in its place");
    } else {
        printf("SKIP folder link\n");
    }
    // a link to a sibling folder whose name starts with the root's name must not pass a prefix test
    if (make_link("m/sib", abs_of("m2"), true)) {
        any = true;
        CHECK(w.gf.open("/sib/f.bin") == nullptr, "a link to a folder whose name merely starts with the root's name is outside");
    } else {
        printf("SKIP sibling link\n");
    }
    // a link that stays inside the root is fine
    if (make_link("m/alias", abs_of("m/World"), true)) {
        any = true;
        bool fm = false;
        std::string c = content_of(w.gf, "/alias/../x");
        CHECK(c == "<none>", ".. is refused even through a link");
        CHECK(w.gf.is_dir("/alias") && !w.gf.is_dir("/alias/zzz"), "a link that stays inside the root is a folder");
        (void)fm;
    } else {
        printf("SKIP inside link\n");
    }
    if (make_link("m/inner_link.bin", abs_of("m/inner.bin"), false)) {
        any = true;
        CHECK(content_of(w.gf, "/inner_link.bin") == "INNER", "a file link that stays inside the root is read");
    } else {
        printf("SKIP inside file link\n");
    }
    // a link back to the root itself is not inside it
    if (make_link("m/self", abs_of("m"), true)) {
        any = true;
        CHECK(!w.gf.is_dir("/self"), "a link to the mods root itself is not a folder (it is not inside the root)");
    } else {
        printf("SKIP self link\n");
    }
    // a link to nowhere is simply not there
    if (make_link("m/dangling.bin", abs_of("m") + "/no-such-file", false)) {
        any = true;
        CHECK(w.gf.open("/dangling.bin") == nullptr && !w.gf.exists("/dangling.bin"), "a link to nothing is not found");
    }
    if (!any) printf("SKIP no link could be made at all\n");
    finish();
}

static void test_unreadable_logged_once() {
    start("unreadable");
    World w;
    w.open();
    D("m"); D("m/World"); D("m/World/Byaml");
    F("m/World/Byaml/a.byaml", "X");
    std::string why;
    w.gf.add_mod_folder(P("m"), &why);
#ifndef _WIN32
    chmod(P("m/World/Byaml/a.byaml").c_str(), 0);
    if (access(P("m/World/Byaml/a.byaml").c_str(), R_OK) == 0) {
        printf("SKIP unreadable file (this account can read it anyway)\n");
    } else {
        bool fm = true;
        std::string c = content_of(w.gf, "/World/Byaml/a.byaml", &fm);
        CHECK(c.size() == 1000 && !fm, "an unreadable mod file falls back to the dump's copy");
        CHECK(w.gf.messages().size() == 1 && w.gf.messages()[0].find("cannot be read") != std::string::npos, "and is logged");
        content_of(w.gf, "/World/Byaml/a.byaml");
        CHECK(w.gf.messages().size() == 1, "once");
        std::vector<std::string> seen;
        w.gf.set_log([&](const std::string& m) { seen.push_back(m); });
        content_of(w.gf, "/World/Byaml/a.byaml");
        CHECK(seen.empty(), "a message already logged is not sent to the log again");
        chmod(P("m/World/Byaml/a.byaml").c_str(), 0600);
    }
#else
    printf("SKIP unreadable file (not made on Windows)\n");
#endif
    // the log function sees a new message once
    std::vector<std::string> seen2;
    GameFiles gf2(nullptr);
    gf2.set_log([&](const std::string& m) { seen2.push_back(m); });
    gf2.log_once("x");
    gf2.log_once("x");
    gf2.log_once("y");
    CHECK(seen2.size() == 2 && gf2.messages().size() == 2, "the same message is logged once, a different one is logged too");
    finish();
}

static std::vector<std::string> names_of(const std::vector<RomfsEntry>& e) {
    std::vector<std::string> n;
    for (const RomfsEntry& x : e) n.push_back(x.name);
    return n;
}

static void test_merged_listing() {
    start("listing");
    World w;
    w.open();
    D("m1"); D("m1/World"); D("m1/World/Byaml"); D("m1/World/Byaml/extra");
    F("m1/World/Byaml/zeta.bin", "zz"); F("m1/World/Byaml/alpha.bin", "a"); F("m1/World/Byaml/empty.bin", "12345");
    D("m2"); D("m2/World"); D("m2/World/Byaml"); F("m2/World/Byaml/alpha.bin", "second"); F("m2/World/Byaml/mid.bin", "m");
    D("m2/OnlyMod"); F("m2/OnlyMod/x.bin", "x");
    std::string why;
    w.gf.add_mod_folder(P("m1"), &why);
    w.gf.add_mod_folder(P("m2"), &why);
    std::vector<RomfsEntry> e;
    CHECK(w.gf.list("/World/Byaml", &e), "a folder both sources hold is listed");
    std::vector<std::string> n = names_of(e);
    std::set<std::string> s(n.begin(), n.end());
    CHECK(n.size() == 7 && s.size() == 7, "no name twice: the dump's 3 and the mods' 4 new ones");
    CHECK(s.count("a.byaml") && s.count("empty.bin") && s.count("deep") && s.count("alpha.bin") && s.count("zeta.bin") && s.count("mid.bin") && s.count("extra"), "every name from every source is there");
    CHECK(n[n.size() - 4] == "alpha.bin" && n[n.size() - 3] == "extra" && n[n.size() - 2] == "mid.bin" && n[n.size() - 1] == "zeta.bin", "names only the mods have follow the dump's, sorted");
    for (const RomfsEntry& x : e) {
        if (x.name == "empty.bin") CHECK(!x.is_dir && x.size == 5, "a name in both takes the mod's size");
        if (x.name == "alpha.bin") CHECK(!x.is_dir && x.size == 1, "the first mod folder wins for a name in two mod folders");
        if (x.name == "a.byaml") CHECK(!x.is_dir && x.size == 1000, "a dump file no mod touches keeps its size");
        if (x.name == "deep" || x.name == "extra") CHECK(x.is_dir, "folders are folders");
    }
    CHECK(w.gf.list("/OnlyMod", &e) && e.size() == 1 && e[0].name == "x.bin", "a folder only a mod has is listed");
    CHECK(w.gf.list("/", &e), "the root is listed");
    n = names_of(e);
    s = std::set<std::string>(n.begin(), n.end());
    CHECK(s.count("World") && s.count("OnlyMod") && s.count("root.bin") && s.count("Text") && n.size() == s.size() && n.back() == "OnlyMod", "the root merges both, the new folder last");
    CHECK(!w.gf.list("/Sound", &e), "an empty dump folder is not seen (the kit lists files only)");
    CHECK(!w.gf.list("/Nothing", &e) && e.empty(), "a folder in neither source is not listed");
    CHECK(!w.gf.list("/root.bin", &e), "a file is not a folder");
    finish();
}

static void test_settings_key_and_order() {
    start("order");
    std::vector<std::string> p;
    albw_fs::ModsConfig c = albw_fs::parse_mods_config("", &p);
    CHECK(c.enabled && c.folders.empty() && p.empty(), "defaults: mods on, no extra folders");
    c = albw_fs::parse_mods_config("[mods]\nenabled = false\nfolders = [\"b\", \"C:/c\"]\n", &p);
    CHECK(!c.enabled && c.folders.size() == 2 && c.folders[0] == "b" && c.folders[1] == "C:/c" && p.empty(), "both keys are read, the order kept");
    c = albw_fs::parse_mods_config("[mods]\nenabled = 3\nfolders = \"x\"\nmystery = 1\n", &p);
    CHECK(c.enabled && c.folders.empty() && p.size() == 3, "bad values keep the defaults and each problem is reported (two bad values and an unknown key)");
    c = albw_fs::parse_mods_config("[mods]\nfolders = [\"\", \"ok\"]\n", &p);
    CHECK(c.folders.size() == 1 && c.folders[0] == "ok" && p.size() == 1, "an empty folder name is skipped and reported");
    c = albw_fs::parse_mods_config("[audio]\nvolume = 5\n", &p);
    CHECK(c.enabled && c.folders.empty() && p.empty(), "another module's table is not this one's business");
    CHECK(albw_fs::default_settings_section().find("[mods]") != std::string::npos, "the default file has a commented [mods] section");

    // the folders, in order: the per-user mods/romfs first, then the key's, a relative one from the write folder
    Folders f;
    f.root = P("wd");
    D("wd"); D("wd/mods"); D("wd/mods/romfs"); D("wd/b"); D("wd/c"); D("abs");
    F("wd/mods/romfs/one.txt", "own"); F("wd/b/one.txt", "b"); F("wd/c/one.txt", "c"); F("abs/one.txt", "abs");
    F("wd/b/two.txt", "b2"); F("wd/c/two.txt", "c2"); F("wd/c/three.txt", "c3"); F("abs/four.txt", "abs4");
    GameFiles gf(nullptr);
    albw_fs::ModsConfig cfg;
    cfg.folders = {"b", "missing", abs_of("abs"), "c"};
    add_configured_mods(&gf, f, cfg);
    CHECK(gf.mod_folder_count() == 4, "the per-user folder, b, the absolute folder and c (the missing one is skipped)");
    CHECK(gf.messages().size() == 1 && gf.messages()[0].find("missing") != std::string::npos, "a missing folder is logged once and skipped");
    CHECK(content_of(gf, "/one.txt") == "own", "the per-user mods/romfs folder wins");
    CHECK(content_of(gf, "/two.txt") == "b2" && content_of(gf, "/three.txt") == "c3" && content_of(gf, "/four.txt") == "abs4", "then the key's folders in order");
    GameFiles gf2(nullptr);
    albw_fs::ModsConfig off;
    off.enabled = false;
    off.folders = {"b"};
    add_configured_mods(&gf2, f, off);
    CHECK(gf2.mod_folder_count() == 0 && gf2.open("/one.txt") == nullptr, "enabled = false looks in no mod folder");
    // no per-user mods folder: nothing is made
    Folders g;
    g.root = P("wd2");
    D("wd2");
    GameFiles gf3(nullptr);
    add_configured_mods(&gf3, g, albw_fs::ModsConfig());
    SDL_PathInfo info;
    CHECK(gf3.mod_folder_count() == 0 && gf3.messages().empty() && !SDL_GetPathInfo(P("wd2/mods").c_str(), &info), "an absent mods folder is normal and is not created");
    finish();
}

static void test_non_ascii() {
    start("nonascii");
    World w;
    w.open();
    std::string dir = "m-Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";   // m-Zoë-設定
    D(dir); D(dir + "/Text");
    F(dir + "/Text/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.txt", "NIHONGO");
    F(dir + "/Text/new-\xF0\x9D\x84\x9E.bin", "G");
    F(dir + "/Text/Zo\xC3\xAB.txt", "ZOE");
    std::string why;
    CHECK(w.gf.add_mod_folder(P(dir), &why), "a mod folder with non-ASCII letters in its path");
    CHECK(content_of(w.gf, "/Text/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.txt") == "NIHONGO", "a non-ASCII mod file name overrides the dump's");
    CHECK(content_of(w.gf, "/Text/new-\xF0\x9D\x84\x9E.bin") == "G", "a name outside the BMP is found");
    CHECK(content_of(w.gf, "/Text/Zo\xC3\xAB.txt") == "ZOE", "an accented name overrides");
    CHECK(content_of(w.gf, "/Text/\xF0\x9D\x84\x9E.bin") == "g", "a dump file with a non-ASCII name the mods lack comes from the dump");
    std::vector<RomfsEntry> e;
    CHECK(w.gf.list("/Text", &e), "the folder lists");
    std::vector<std::string> n = names_of(e);
    CHECK(n.size() == 4 && std::count(n.begin(), n.end(), std::string("new-\xF0\x9D\x84\x9E.bin")) == 1, "three of the dump's and the one new name");
    finish();
}

static void test_read_only() {
    start("readonly");
    World w;
    w.open();
    D("m"); D("m/World"); F("m/World/f.bin", "abc"); D("m/Empty");
    std::string before_file;
    {
        std::vector<RomfsEntry> e;
        GameFiles probe(nullptr);
        std::string why;
        probe.add_mod_folder(P("m"), &why);
        probe.list("/World", &e);
    }
    std::string why;
    w.gf.add_mod_folder(P("m"), &why);
    // ask for everything, present or not, then compare the folder's contents
    auto snapshot = [&]() {
        std::string out;
        std::function<void(const std::string&, const std::string&)> walk = [&](const std::string& rel, const std::string& tag) {
            std::vector<std::string> names;
            SDL_EnumerateDirectory(P(rel).c_str(), [](void* ud, const char*, const char* name) {
                ((std::vector<std::string>*)ud)->push_back(name);
                return SDL_ENUM_CONTINUE;
            }, &names);
            std::sort(names.begin(), names.end());
            for (const std::string& n : names) {
                SDL_PathInfo i;
                SDL_GetPathInfo(P(rel + "/" + n).c_str(), &i);
                out += tag + n + ":" + std::to_string((long long)i.size) + ":" + std::to_string((long long)i.modify_time) + ";";
                if (i.type == SDL_PATHTYPE_DIRECTORY) walk(rel + "/" + n, tag + n + "/");
            }
        };
        walk("m", "");
        return out;
    };
    std::string a = snapshot();
    char buf[16];
    for (const char* path : {"/World/f.bin", "/World/g.bin", "/World/Byaml/a.byaml", "/Nowhere/y", "/", "/World"}) {
        std::unique_ptr<GameFile> f = w.gf.open(path);
        if (f) { f->read(buf, 16); f->read_at(0, buf, 1); f->seek(0); }
        w.gf.exists(path);
    }
    std::vector<RomfsEntry> e;
    w.gf.list("/World", &e);
    w.gf.list("/Empty", &e);
    w.gf.list("/Missing", &e);
    CHECK(a == snapshot(), "after opens, reads, existence checks and listings the mod folder holds exactly what it held (no file, folder, size or time changed)");
    SDL_PathInfo i;
    CHECK(!SDL_GetPathInfo(P("m/World/g.bin").c_str(), &i) && !SDL_GetPathInfo(P("m/Nowhere").c_str(), &i), "a path nobody has is not made in the mod folder");
    // opened for reading only: a write through the handle is not possible, so the object offers none; the dump file stays
    std::unique_ptr<RomFile> r = w.dump.open_file("/World/Byaml/a.byaml");
    CHECK(r && r->size() == 1000, "and the dump is as it was");
    finish();
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    SDL_Init(0);
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"override_and_fallback", test_override_and_fallback},
        {"mods_only_and_no_mods", test_mods_only_and_no_mods},
        {"exact_names", test_exact_names},
        {"refuse_climbing", test_refuse_climbing},
        {"refuse_links", test_refuse_links},
        {"unreadable_logged_once", test_unreadable_logged_once},
        {"merged_listing", test_merged_listing},
        {"settings_key_and_order", test_settings_key_and_order},
        {"non_ascii", test_non_ascii},
        {"read_only", test_read_only},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    SDL_RemovePath("mods_tests_scratch");
    printf("mods_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
