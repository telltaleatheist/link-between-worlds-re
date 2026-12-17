// The test image builder shared by the fs tests: a made-up RomFS level 3 inside an IVFC wrapper inside an NCCH inside a
// cartridge image, a CIA or a bare .cxi, built from nothing (no game bytes). Header only, for tests.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/fs/romfs.h"
#include "rekit/hash.h"

using namespace albw_fs;
typedef std::vector<uint8_t> Bytes;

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

// The 32 raw bytes of a SHA-256 (the kit's reader trusts an NCCH section only when it matches the hash its header carries).
static void put_sha256(Bytes& b, size_t at, const uint8_t* data, size_t n) {
    const std::string h = rekit::sha256_hex(data, n);
    for (int i = 0; i < 32; i++) b[at + i] = (uint8_t)std::stoi(h.substr(2 * i, 2), nullptr, 16);
}

static Bytes wrap_romfs(const Bytes& l3) {   // IVFC header, a small master hash, level 3 at 0x1000, the two upper levels after it
    const size_t l1 = pad(0x1000 + l3.size(), 0x1000), l2 = pad(l1 + 0x20, 0x1000);
    Bytes r((std::max)(0x1000 + pad(l3.size(), 0x200), pad(l2 + 0x20, 0x200)), 0);
    memcpy(&r[0], "IVFC", 4);
    put32(r, 4, 0x10000);
    put32(r, 8, 0x20);   // master hash size
    for (int k = 0; k < 3; k++) { put64(r, 0x0C + k * 0x18, 0); put64(r, 0x0C + k * 0x18 + 8, k == 2 ? l3.size() : 0x20); put32(r, 0x0C + k * 0x18 + 16, 12); }
    memcpy(&r[0x1000], l3.data(), l3.size());
    return r;
}
// An NCCH around a RomFS, with the header's hash of the RomFS's first block (what the kit's reader checks).
static Bytes wrap_ncch(const Bytes& romfs) {
    size_t ro = 0x1000;
    Bytes n(pad(ro + romfs.size(), 0x200), 0);
    memcpy(&n[0x100], "NCCH", 4);
    put32(n, 0x104, (uint32_t)(n.size() / 0x200));
    n[0x18F] = 4;   // NoCrypto
    put32(n, 0x1B0, (uint32_t)(ro / 0x200)); put32(n, 0x1B4, (uint32_t)(romfs.size() / 0x200));
    put32(n, 0x1B8, 1);   // the hashed part: the first 0x200 bytes
    memcpy(&n[ro], romfs.data(), romfs.size());
    put_sha256(n, 0x1E0, &n[ro], 0x200);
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

static std::string kScratch = "fs_tests_scratch";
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
