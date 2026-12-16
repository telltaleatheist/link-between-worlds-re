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

// ---------------------------------------------------------------------------------------------- the image builder

static void put32(Bytes& b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = (uint8_t)(v >> (8 * i)); }
static void put64(Bytes& b, size_t off, uint64_t v) { put32(b, off, (uint32_t)v); put32(b, off + 4, (uint32_t)(v >> 32)); }
static void be16(Bytes& b, size_t off, uint16_t v) { b[off] = (uint8_t)(v >> 8); b[off + 1] = (uint8_t)v; }
static void be32(Bytes& b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = (uint8_t)(v >> (24 - 8 * i)); }
static void be64(Bytes& b, size_t off, uint64_t v) { be32(b, off, (uint32_t)(v >> 32)); be32(b, off + 4, (uint32_t)v); }
static uint32_t get32(const Bytes& b, size_t off) { return b[off] | (b[off + 1] << 8) | (b[off + 2] << 16) | ((uint32_t)b[off + 3] << 24); }
static size_t pad(size_t n, size_t a) { return (n + a - 1) / a * a; }

static Bytes utf16(const std::string& u8) {
    Bytes out;
    for (size_t i = 0; i < u8.size();) {
        uint8_t c = (uint8_t)u8[i];
        uint32_t cp;
        int n;
        if (c < 0x80) { cp = c; n = 1; } else if (c < 0xE0) { cp = c & 0x1F; n = 2; } else if (c < 0xF0) { cp = c & 0x0F; n = 3; } else { cp = c & 0x07; n = 4; }
        for (int k = 1; k < n; k++) cp = (cp << 6) | ((uint8_t)u8[i + k] & 0x3F);
        i += n;
        if (cp >= 0x10000) {
            cp -= 0x10000;
            uint16_t hi = 0xD800 + (cp >> 10), lo = 0xDC00 + (cp & 0x3FF);
            out.push_back(hi & 0xFF); out.push_back(hi >> 8); out.push_back(lo & 0xFF); out.push_back(lo >> 8);
        } else {
            out.push_back(cp & 0xFF); out.push_back(cp >> 8);
        }
    }
    return out;
}

struct FileSpec { std::string name; Bytes data; };
struct DirSpec { std::string name; std::vector<DirSpec> dirs; std::vector<FileSpec> files; };

// Where each entry landed, so a test can change one number.
struct Layout {
    size_t dirhash = 0, dirmeta = 0, filehash = 0, filemeta = 0, data = 0;   // offsets inside level 3
    std::map<std::string, size_t> dir_entry, file_entry;                     // path -> offset inside its meta table
    std::map<std::string, size_t> file_data;                                 // path -> absolute offset in level 3
};

struct Level3 { Bytes bytes; Layout lay; };

struct Builder {
    Bytes dmeta, fmeta, fdata;
    Layout lay;

    static void entry_name(Bytes& m, const std::string& name) {
        Bytes n = utf16(name);
        size_t at = m.size();
        m.resize(at + pad(n.size(), 4), 0);
        memcpy(&m[at], n.data(), n.size());
    }
    // Adds directory `d` at the end of dmeta; returns its offset. Children and files are built recursively.
    uint32_t add_dir(const DirSpec& d, const std::string& path, uint32_t parent, uint32_t sibling) {
        uint32_t off = (uint32_t)dmeta.size();
        Bytes name = utf16(d.name);
        dmeta.resize(off + 0x18, 0);
        put32(dmeta, off, parent); put32(dmeta, off + 4, sibling);
        put32(dmeta, off + 8, 0xFFFFFFFF); put32(dmeta, off + 12, 0xFFFFFFFF); put32(dmeta, off + 16, 0xFFFFFFFF);
        put32(dmeta, off + 20, (uint32_t)name.size());
        entry_name(dmeta, d.name);
        lay.dir_entry[path] = off;
        // files
        uint32_t prev = 0xFFFFFFFF;
        std::vector<uint32_t> foffs;
        for (const FileSpec& f : d.files) {
            uint32_t fo = (uint32_t)fmeta.size();
            Bytes fname = utf16(f.name);
            fmeta.resize(fo + 0x20, 0);
            fdata.resize(pad(fdata.size(), 0x10), 0);
            uint64_t data_off = fdata.size();
            fdata.insert(fdata.end(), f.data.begin(), f.data.end());
            put32(fmeta, fo, off); put32(fmeta, fo + 4, 0xFFFFFFFF);
            put64(fmeta, fo + 8, data_off); put64(fmeta, fo + 16, f.data.size());
            put32(fmeta, fo + 24, 0xFFFFFFFF); put32(fmeta, fo + 28, (uint32_t)fname.size());
            entry_name(fmeta, f.name);
            lay.file_entry[path + "/" + f.name] = fo;
            lay.file_data[path + "/" + f.name] = data_off;   // relative to the data area for now
            if (prev != 0xFFFFFFFF) put32(fmeta, prev + 4, fo);
            else put32(dmeta, off + 12, fo);
            prev = fo;
        }
        // sub-directories, siblings chained in order
        uint32_t last = 0xFFFFFFFF;
        for (const DirSpec& c : d.dirs) {
            uint32_t co = add_dir(c, path + "/" + c.name, off, 0xFFFFFFFF);
            if (last != 0xFFFFFFFF) put32(dmeta, last + 4, co);
            else put32(dmeta, off + 8, co);
            last = co;
        }
        return off;
    }
    Level3 build(const DirSpec& root) {
        add_dir(root, "", 0, 0xFFFFFFFF);
        Level3 l;
        size_t dh = 0x28, dh_sz = 8, dm = dh + dh_sz, fh = pad(dm + dmeta.size(), 4), fh_sz = 8, fm = fh + fh_sz;
        size_t fd = pad(fm + fmeta.size(), 0x10);
        l.bytes.assign(fd + fdata.size(), 0);
        put32(l.bytes, 0, 0x28);
        put32(l.bytes, 4, (uint32_t)dh); put32(l.bytes, 8, (uint32_t)dh_sz);
        put32(l.bytes, 12, (uint32_t)dm); put32(l.bytes, 16, (uint32_t)dmeta.size());
        put32(l.bytes, 20, (uint32_t)fh); put32(l.bytes, 24, (uint32_t)fh_sz);
        put32(l.bytes, 28, (uint32_t)fm); put32(l.bytes, 32, (uint32_t)fmeta.size());
        put32(l.bytes, 36, (uint32_t)fd);
        memcpy(&l.bytes[dm], dmeta.data(), dmeta.size());
        memcpy(&l.bytes[fm], fmeta.data(), fmeta.size());
        if (!fdata.empty()) memcpy(&l.bytes[fd], fdata.data(), fdata.size());
        l.lay = lay;
        l.lay.dirhash = dh; l.lay.dirmeta = dm; l.lay.filehash = fh; l.lay.filemeta = fm; l.lay.data = fd;
        for (auto& kv : l.lay.file_data) kv.second += fd;
        return l;
    }
};

static Bytes wrap_romfs(const Bytes& l3) {   // IVFC header, a small master hash, level 3 at 0x1000
    Bytes r(0x1000 + pad(l3.size(), 0x200), 0);
    memcpy(&r[0], "IVFC", 4);
    put32(r, 4, 0x10000);
    put32(r, 8, 0x20);   // master hash size
    for (int k = 0; k < 3; k++) { put64(r, 0x0C + k * 0x18, 0); put64(r, 0x0C + k * 0x18 + 8, k == 2 ? l3.size() : 0x20); put32(r, 0x0C + k * 0x18 + 16, 12); }
    memcpy(&r[0x1000], l3.data(), l3.size());
    return r;
}
static Bytes wrap_ncch(const Bytes& romfs) {
    size_t ro = 0x1000;
    Bytes n(pad(ro + romfs.size(), 0x200), 0);
    memcpy(&n[0x100], "NCCH", 4);
    put32(n, 0x104, (uint32_t)(n.size() / 0x200));
    put32(n, 0x1B0, (uint32_t)(ro / 0x200)); put32(n, 0x1B4, (uint32_t)(romfs.size() / 0x200));
    memcpy(&n[ro], romfs.data(), romfs.size());
    return n;
}
static Bytes wrap_ncsd(const Bytes& ncch) {
    size_t at = 0x4000;
    Bytes c(at + ncch.size(), 0);
    memcpy(&c[0x100], "NCSD", 4);
    put32(c, 0x120, (uint32_t)(at / 0x200)); put32(c, 0x124, (uint32_t)(ncch.size() / 0x200));
    memcpy(&c[at], ncch.data(), ncch.size());
    return c;
}
static size_t g_cia_tmd = 0x2040;
static Bytes wrap_cia(const Bytes& ncch) {
    size_t tmd_sz = 0x140 + 0xC4 + 64 * 0x24 + 0x30, con = pad(g_cia_tmd + tmd_sz, 0x40);
    Bytes c(con + ncch.size(), 0);
    put32(c, 0, 0x2020);
    put32(c, 8, 0); put32(c, 0xC, 0); put32(c, 0x10, (uint32_t)tmd_sz); put32(c, 0x14, 0); put64(c, 0x18, ncch.size());
    be32(c, g_cia_tmd, 0x10004);
    size_t h = g_cia_tmd + 4 + 0x13C;
    be16(c, h + 0x9E, 1);
    size_t rec = h + 0xC4 + 64 * 0x24;
    be32(c, rec, 0); be16(c, rec + 4, 0); be16(c, rec + 6, 0); be64(c, rec + 8, ncch.size());
    memcpy(&c[con], ncch.data(), ncch.size());
    return c;
}

static const std::string kScratch = "fs_tests_scratch";
static void ensure_scratch() { SDL_CreateDirectory(kScratch.c_str()); }
static bool write_file(const std::string& path, const Bytes& b) {
    SDL_IOStream* f = SDL_IOFromFile(path.c_str(), "wb");
    if (!f) return false;
    bool ok = b.empty() || SDL_WriteIO(f, b.data(), b.size()) == b.size();
    return SDL_CloseIO(f) && ok;
}
static std::string put_image(const std::string& name, const Bytes& b) {
    ensure_scratch();
    std::string path = kScratch + "/" + name;
    write_file(path, b);
    return path;
}

static DirSpec sample_tree() {
    DirSpec root;
    root.files.push_back({"root.bin", Bytes{1, 2, 3}});
    DirSpec world;
    world.name = "World";
    DirSpec byaml;
    byaml.name = "Byaml";
    Bytes a(1000);
    for (size_t i = 0; i < a.size(); i++) a[i] = (uint8_t)(i * 7 + 3);
    byaml.files.push_back({"a.byaml", a});
    byaml.files.push_back({"empty.bin", Bytes()});
    DirSpec deep;
    deep.name = "deep";
    deep.files.push_back({"b.bin", Bytes{9, 8, 7, 6}});
    byaml.dirs.push_back(deep);
    world.dirs.push_back(byaml);
    root.dirs.push_back(world);
    DirSpec sound;   // a folder with nothing in it
    sound.name = "Sound";
    root.dirs.push_back(sound);
    DirSpec text;
    text.name = "Text";
    text.files.push_back({"\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.txt", Bytes{'j', 'p'}});             // 日本語.txt
    text.files.push_back({"Zo\xC3\xAB.txt", Bytes{'z'}});                                             // Zoë.txt
    text.files.push_back({"\xF0\x9D\x84\x9E.bin", Bytes{'g'}});                                       // U+1D11E, outside the BMP
    root.dirs.push_back(text);
    return root;
}

static Bytes sample_ncch(Level3* l3_out = nullptr) {
    Builder b;
    Level3 l = b.build(sample_tree());
    if (l3_out) *l3_out = l;
    return wrap_ncch(wrap_romfs(l.bytes));
}

// Opens `image` after writing it to the scratch folder. Each image still open at the same time needs its own file name (Windows
// will not rewrite a file that is held open).
static bool open_image(RomFs& fs, const Bytes& image, const char* name = "t.bin") { return fs.open(put_image(name, image)); }

// ---------------------------------------------------------------------------------------------- tests

static void check_sample(RomFs& fs, const char* via) {
    char w[160];
    #define C(cond, msg) do { snprintf(w, sizeof w, "%s: %s", via, msg); CHECK(cond, w); } while (0)
    C(fs.is_open(), "opens");
    C(fs.file_count() == 7 && fs.dir_count() == 6, "counts: 7 files, 6 directories (the root included)");
    C(fs.total_size() == 3 + 1000 + 0 + 4 + 2 + 1 + 1, "total size is the sum of the file sizes");
    C(fs.is_dir("/") && fs.is_dir("/World/Byaml/deep") && fs.is_dir("/Sound") && !fs.is_file("/Sound"), "directories, the empty one included");
    C(fs.is_file("/World/Byaml/a.byaml") && fs.is_file("/World/Byaml/empty.bin") && !fs.is_dir("/World/Byaml/a.byaml"), "files");
    C(fs.is_file("World/Byaml/a.byaml") && fs.is_file("//World//Byaml/a.byaml") && fs.is_dir("/World/"), "a leading slash is optional, empty parts are skipped");
    C(!fs.exists("/world/byaml/a.byaml") && !fs.exists("/World/Byaml/A.byaml"), "lookups are case-sensitive");
    C(!fs.exists("/World/../root.bin") && !fs.exists("/World/./Byaml") && !fs.exists("/nothing") && !fs.exists("/World/Byaml/a.byaml/x"), "dots and missing paths are not found");
    C(fs.is_file("/Text/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.txt") && fs.is_file("/Text/Zo\xC3\xAB.txt") && fs.is_file("/Text/\xF0\x9D\x84\x9E.bin"),
      "non-ASCII names, a non-BMP one included, are UTF-8 in the API");
    std::vector<RomfsEntry> list;
    C(fs.list("/World/Byaml", &list) && list.size() == 3 && list[0].name == "a.byaml" && list[0].size == 1000 && !list[0].is_dir &&
          list[1].name == "empty.bin" && list[2].name == "deep" && list[2].is_dir, "a directory lists its files then its folders");
    C(fs.list("/Sound", &list) && list.empty(), "an empty folder lists nothing");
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
    uint8_t head[4];
    C(fs.read_level3(0, head, 4) == 4 && head[0] == 0x28 && fs.read_level3(fs.level3_size() - 2, head, 4) == 2 && fs.read_level3(fs.level3_size(), head, 4) == 0,
      "level 3 is readable as raw bytes for the SDK's own parser");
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

// Builds the sample, lets `mutate` change level 3 (with the layout in hand), wraps it as a cartridge, and expects a refusal
// whose message holds `want`.
static void hostile_l3(const char* what, const std::function<void(Bytes&, const Layout&)>& mutate, const char* want) {
    Level3 l;
    sample_ncch(&l);
    mutate(l.bytes, l.lay);
    RomFs fs;
    bool ok = open_image(fs, wrap_ncsd(wrap_ncch(wrap_romfs(l.bytes))), "bad.3ds");
    char w[200];
    snprintf(w, sizeof w, "%s: refused", what);
    CHECK(!ok && !fs.is_open(), w);
    snprintf(w, sizeof w, "%s: message mentions \"%s\" (got \"%s\")", what, want, fs.error().c_str());
    CHECK(fs.error().find(want) != std::string::npos, w);
    CHECK(!fs.exists("/root.bin") && fs.file_count() == 0, "a refused dump leaves nothing behind");
}

static void test_hostile_tables() {
    auto F = [](const Layout& L, const char* p) { return L.filemeta + L.file_entry.at(p); };
    auto D = [](const Layout& L, const char* p) { return L.dirmeta + L.dir_entry.at(p); };
    hostile_l3("a file chain that loops", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/World/Byaml/empty.bin") + 4, (uint32_t)L.file_entry.at("/World/Byaml/a.byaml")); }, "loops");
    hostile_l3("a file whose sibling is itself", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin"); put32(b, o + 4, (uint32_t)L.file_entry.at("/root.bin")); }, "loops");
    hostile_l3("a directory chain that loops", [&](Bytes& b, const Layout& L) { put32(b, D(L, "/Text") + 4, (uint32_t)L.dir_entry.at("/World")); }, "loops");
    hostile_l3("a directory that is its own child", [&](Bytes& b, const Layout& L) { put32(b, D(L, "/Sound") + 8, (uint32_t)L.dir_entry.at("/Sound")); }, "loops");
    hostile_l3("a file sibling past the table", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin") + 4, 0x7FFFFF00); }, "its table");
    hostile_l3("a directory child past the table", [&](Bytes& b, const Layout& L) { put32(b, D(L, "/Sound") + 8, 0x7FFFFF00); }, "its table");
    hostile_l3("a misaligned entry offset", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin") + 4, (uint32_t)L.file_entry.at("/World/Byaml/a.byaml") + 2); }, "not aligned");
    hostile_l3("a file entry too near the table's end", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin") + 4, (uint32_t)(get32(b, 32) - 4)); }, "its table");
    hostile_l3("a name containing ..", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o] = '.'; b[o + 2] = '.'; b[o + 4] = '.'; put32(b, o - 4, 4); b[o + 6] = 0; }, "name");
    hostile_l3("a name that is exactly ..", [&](Bytes& b, const Layout& L) { size_t o = D(L, "/Sound") + 0x18; Bytes dm(b.begin() + o, b.begin() + o + 10); b[o] = '.'; b[o + 2] = '.'; b[o + 4] = 0; b[o + 6] = 0; put32(b, o - 4, 4); }, "name");
    hostile_l3("a name containing a slash", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o] = '/'; }, "name");
    hostile_l3("a name with a control character", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o] = 7; }, "name");
    hostile_l3("a name with an odd length", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin") + 28, 7); }, "name");
    hostile_l3("a name with half a character", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o] = 0x00; b[o + 1] = 0xD8; }, "name");
    hostile_l3("a name ending in half a character", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o + 14] = 0x00; b[o + 15] = 0xD8; }, "half a character");
    hostile_l3("a name that is a stray low surrogate", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin") + 0x20; b[o] = 0x00; b[o + 1] = 0xDC; }, "name");
    hostile_l3("a name running past its table", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/Text/Zo\xC3\xAB.txt") + 28, 0x100000); }, "name");
    hostile_l3("a file with no name", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin") + 28, 0); }, "name");
    hostile_l3("a directory with no name", [&](Bytes& b, const Layout& L) { put32(b, D(L, "/Sound") + 20, 0); }, "name");
    hostile_l3("a root with a name", [&](Bytes& b, const Layout& L) { put32(b, L.dirmeta + 20, 2); }, "root");
    hostile_l3("a file size that wraps", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin"); put64(b, o + 8, 8); put64(b, o + 16, 0xFFFFFFFFFFFFFFFFull); }, "outside");
    hostile_l3("a file offset that wraps", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin"); put64(b, o + 8, 0xFFFFFFFFFFFFFFF8ull); put64(b, o + 16, 0x10); }, "outside");
    hostile_l3("a file past the data", [&](Bytes& b, const Layout& L) { size_t o = F(L, "/root.bin"); put64(b, o + 8, 0); put64(b, o + 16, (uint64_t)b.size()); }, "outside");
    hostile_l3("a wrong file parent", [&](Bytes& b, const Layout& L) { put32(b, F(L, "/root.bin"), (uint32_t)L.dir_entry.at("/World")); }, "parent");
    hostile_l3("a wrong directory parent", [&](Bytes& b, const Layout& L) { put32(b, D(L, "/Sound"), (uint32_t)L.dir_entry.at("/World")); }, "parent");
    hostile_l3("a root that is not its own parent", [&](Bytes& b, const Layout& L) { put32(b, L.dirmeta, 0x18); }, "parent");
    hostile_l3("two files with one name", [&](Bytes& b, const Layout& L) {
        size_t a = F(L, "/World/Byaml/a.byaml") + 0x20, e = F(L, "/World/Byaml/empty.bin") + 0x20;
        Bytes n(b.begin() + a, b.begin() + a + 14);   // "a.byaml" is 7 units = 14 bytes (padded to 16)
        memcpy(&b[e], n.data(), 14); put32(b, e - 4, 14);
    }, "twice");
    hostile_l3("a file and a folder with one name", [&](Bytes& b, const Layout& L) {
        size_t r = F(L, "/root.bin") + 0x20, s = D(L, "/Sound") + 0x18;   // name the file "Sound\0" unit-wise
        const char* nm = "Sound";
        for (int i = 0; i < 5; i++) { b[s + 2 * i] = nm[i]; }
        (void)r;
        // make the file's name "Sound"-like: the file entry has room for 8 bytes ("root.bin" is 16 bytes)
        for (int i = 0; i < 5; i++) { b[r + 2 * i] = nm[i]; b[r + 2 * i + 1] = 0; }
        put32(b, r - 4, 10);
    }, "twice");
    hostile_l3("a hash table past the end", [&](Bytes& b, const Layout&) { put32(b, 4, 0x7FFFFFF0); }, "past the end");
    hostile_l3("a metadata table past the end", [&](Bytes& b, const Layout&) { put32(b, 16, 0x7FFFFFF0); }, "past the end");
    hostile_l3("a metadata table implausibly large", [&](Bytes& b, const Layout&) { put32(b, 16, 0xFFFFFFF0); put32(b, 12, 0); }, "past the end");
    hostile_l3("file data starting past the end", [&](Bytes& b, const Layout&) { put32(b, 36, 0x7FFFFFF0); }, "past the end");
    hostile_l3("a header of the wrong length", [&](Bytes& b, const Layout&) { put32(b, 0, 0x30); }, "header");
    hostile_l3("no root directory", [&](Bytes& b, const Layout&) { put32(b, 16, 0x10); }, "root");
}

static void test_hostile_wrappers() {
    char w[200];
    auto expect = [&](const char* what, const Bytes& image, const char* want) {
        RomFs fs;
        bool ok = open_image(fs, image, "bad2.bin");
        snprintf(w, sizeof w, "%s: refused", what);
        CHECK(!ok && !fs.is_open(), w);
        snprintf(w, sizeof w, "%s: message mentions \"%s\" (got \"%s\")", what, want, fs.error().c_str());
        CHECK(fs.error().find(want) != std::string::npos, w);
    };
    Bytes ncch = sample_ncch();
    Bytes ncsd = wrap_ncsd(ncch);
    Bytes cia = wrap_cia(ncch);

    expect("a file too small", Bytes(0x40, 0), "too small");
    expect("an empty file", Bytes(), "too small");
    expect("not a 3DS image", Bytes(0x1000, 0x41), "not a 3DS");
    { Bytes b = ncsd; b.resize(0x4000 + ncch.size() / 2); expect("a cut-short cartridge image", b, "cut short"); }
    { Bytes b = ncsd; put32(b, 0x124, 0xFFFFFFFF); expect("a partition size that runs far past the end", b, "cut short"); }
    { Bytes b = ncsd; put32(b, 0x120, 0xFFFFFFFF); expect("a partition offset that runs past the end", b, "cut short"); }
    { Bytes b = ncsd; put32(b, 0x124, 0); expect("no first partition", b, "no first partition"); }
    { Bytes b = ncsd; b[0x4000 + 0x100] = 'X'; expect("no NCCH where the partition starts", b, "NCCH"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x104, 0xFFFFFFFF); expect("an NCCH size that exceeds the partition", b, "does not fit"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1B4, 0); expect("no RomFS", b, "no RomFS"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x104, (0x1000 + 0x400) / 0x200); expect("a RomFS that runs past a smaller NCCH", b, "its NCCH"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1B0, 0xFFFFFFFF); expect("a RomFS offset past the NCCH", b, "past the end"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1B4, 0xFFFFFFFF); expect("a RomFS size past the NCCH", b, "past the end"); }
    { Bytes b = ncsd; b[0x4000 + 0x1000] = 'X'; expect("an encrypted-looking RomFS", b, "encrypted"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1000 + 4, 5); expect("an unknown RomFS version", b, "version"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1000 + 8, 0xFFFFFFFF); expect("a master hash size that overshoots", b, "past the end"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1000 + 0x0C + 2 * 0x18 + 16, 40); expect("a block size out of range", b, "block size"); }
    { Bytes b = ncsd; put32(b, 0x4000 + 0x1000 + 0x0C + 2 * 0x18 + 16, 3); expect("a block size too small", b, "block size"); }
    { Bytes b = ncsd; put64(b, 0x4000 + 0x1000 + 0x0C + 2 * 0x18 + 8, 0xFFFFFFFFFFFFFFF0ull); expect("a level size that wraps", b, "past the end"); }
    { Bytes b = ncsd; put64(b, 0x4000 + 0x1000 + 0x0C + 2 * 0x18 + 8, 0x10); expect("a level too small for its header", b, "too small"); }
    { Bytes b = cia; put32(b, 0x10, 0xFFFFFFF0); expect("a CIA title metadata size that wraps", b, "title metadata"); }
    { Bytes b = cia; put32(b, 0x10, 2); expect("a CIA title metadata too short", b, "title metadata"); }
    { Bytes b = cia; be32(b, g_cia_tmd, 0x12345); expect("an unknown CIA signature type", b, "signature"); }
    { Bytes b = cia; be16(b, g_cia_tmd + 4 + 0x13C + 0x9E, 0); expect("a CIA with no contents", b, "content list"); }
    { Bytes b = cia; be16(b, g_cia_tmd + 4 + 0x13C + 0x9E, 0xFFFF); expect("a CIA content count the metadata cannot hold", b, "content list"); }
    { Bytes b = cia; size_t rec = g_cia_tmd + 4 + 0x13C + 0xC4 + 64 * 0x24; be16(b, rec + 4, 7); expect("a CIA with no content index 0", b, "no main content"); }
    { Bytes b = cia; size_t rec = g_cia_tmd + 4 + 0x13C + 0xC4 + 64 * 0x24; be64(b, rec + 8, 0xFFFFFFFFFFFFFFF0ull); expect("a CIA content size that wraps", b, "wraps"); }
    { Bytes b = cia; size_t rec = g_cia_tmd + 4 + 0x13C + 0xC4 + 64 * 0x24; be64(b, rec + 8, 0x7FFFFFFF); expect("a CIA main content past the end", b, "past the end"); }
    { Bytes b = cia; size_t rec = g_cia_tmd + 4 + 0x13C + 0xC4 + 64 * 0x24; be16(b, rec + 6, 1); size_t con = pad(g_cia_tmd + 0x140 + 0xC4 + 64 * 0x24 + 0x30, 0x40); b[con + 0x100] = 'X'; expect("an encrypted CIA", b, "encrypted"); }
    { Bytes b = cia; put32(b, 0, 0x10); expect("a CIA header size that is too small to be one", b, "not a 3DS"); }
    { Bytes b = cia; put32(b, 8, 0xFFFFFFF0); put32(b, 0xC, 0xFFFFFFF0); expect("CIA section sizes that cannot fit the file", b, "title metadata"); }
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
    // Nesting past the limit is refused.
    DirSpec r2;
    DirSpec* c2 = &r2;
    for (int i = 0; i < 300; i++) { c2->dirs.push_back(DirSpec()); c2 = &c2->dirs[0]; c2->name = "x"; }
    Builder b2;
    Level3 l2 = b2.build(r2);
    RomFs fs2;
    CHECK(!open_image(fs2, wrap_ncsd(wrap_ncch(wrap_romfs(l2.bytes))), "too_deep.3ds") && fs2.error().find("deeply") != std::string::npos, "300 nested folders are refused");
}

// ---------------------------------------------------------------------------------------------- folders

static bool is_dir_path(const std::string& p) { SDL_PathInfo i; return SDL_GetPathInfo(p.c_str(), &i) && i.type == SDL_PATHTYPE_DIRECTORY; }

static void test_folders() {
    std::string base = kScratch + "/folders-Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";
    for (const char* sub : {"/a/saves", "/a/logs", "/a/screenshots", "/a", "/b/saves", "/b/logs", "/b/screenshots", "/b", ""}) SDL_RemovePath((base + sub).c_str());
    SDL_RemovePath(base.c_str());
    Folders f;
    std::string err;
    CHECK(resolve_folders_with_env(base + "/a", nullptr, &f, &err, true), "the --write-dir folder is used and made");
    CHECK(f.root == base + "/a" && f.overridden && f.settings_file == base + "/a/settings.toml" && f.saves == base + "/a/saves" &&
              f.logs == base + "/a/logs" && f.screenshots == base + "/a/screenshots", "settings, saves, logs and screenshots are under it");
    CHECK(is_dir_path(f.root) && is_dir_path(f.saves) && is_dir_path(f.logs) && is_dir_path(f.screenshots), "the folders exist, parents made as needed");
    CHECK(resolve_folders_with_env(base + "/a", (base + "/b").c_str(), &f, &err, true) && f.root == base + "/a" && !is_dir_path(base + "/b"),
          "the argument beats the environment, and the environment's folder is not made");
    CHECK(resolve_folders_with_env("", (base + "/b/").c_str(), &f, &err, true) && f.root == base + "/b" && f.overridden && is_dir_path(f.saves) && f.saves == base + "/b/saves",
          "the environment is used when there is no argument; a trailing slash is dropped");
    std::string base2 = base + "/c";
    CHECK(resolve_folders_with_env(base2, nullptr, &f, &err, false) && !is_dir_path(base2), "create=false makes nothing");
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
    for (const char* sub : {"/a/saves", "/a/logs", "/a/screenshots", "/a", "/b/saves", "/b/logs", "/b/screenshots", "/b"}) SDL_RemovePath((base + sub).c_str());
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
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"valid_images_in_every_container", test_valid_images_in_every_container},
        {"non_ascii_dump_path", test_names_and_dump_path_not_ascii},
        {"hostile_tables", test_hostile_tables},
        {"hostile_wrappers", test_hostile_wrappers},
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
