#include "romfs.h"

#include <algorithm>
#include <cstring>
#include <mutex>

#include <SDL3/SDL.h>

namespace albw_fs {

// ---------------------------------------------------------------------------------------------------- the open dump

class RomfsSource {
public:
    ~RomfsSource() { if (io) SDL_CloseIO(io); }
    SDL_IOStream* io = nullptr;
    uint64_t size = 0;
    std::mutex lock;   // reads seek then read, so one at a time

    // Exactly n bytes at `off`, or false (past the end, or a read error).
    bool read_exact(uint64_t off, void* buf, size_t n) {
        if (off > size || n > size - off) return false;
        if (!n) return true;
        std::lock_guard<std::mutex> g(lock);
        if (SDL_SeekIO(io, (Sint64)off, SDL_IO_SEEK_SET) < 0) return false;
        return SDL_ReadIO(io, buf, n) == n;
    }
    // Up to n bytes at `off`.
    size_t read_some(uint64_t off, void* buf, size_t n) {
        if (off >= size) return 0;
        if (n > size - off) n = (size_t)(size - off);
        if (!read_exact(off, buf, n)) return 0;
        return n;
    }
};

// ---------------------------------------------------------------------------------------------------- arithmetic

static bool add64(uint64_t a, uint64_t b, uint64_t* r) {
    if (a > UINT64_MAX - b) return false;
    *r = a + b;
    return true;
}
// off and len lie inside [0, limit]
static bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }
static bool align_up(uint64_t x, uint64_t a, uint64_t* r) {   // a is a power of two
    uint64_t t;
    if (!add64(x, a - 1, &t)) return false;
    *r = t & ~(a - 1);
    return true;
}
static uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t le64(const uint8_t* p) { return le32(p) | ((uint64_t)le32(p + 4) << 32); }
static uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }
static uint32_t be32(const uint8_t* p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static uint64_t be64(const uint8_t* p) { return ((uint64_t)be32(p) << 32) | be32(p + 4); }

static const uint64_t kMU = 0x200;                    // a media unit
static const uint32_t kNone = 0xFFFFFFFFu;            // "no entry" in the tables
static const uint64_t kMaxMetaBytes = 256ull << 20;   // a sanity cap on one metadata table held in memory
static const size_t kMaxNameBytes = 1020;             // 510 UTF-16 units; the SDK's names are far shorter
static const size_t kMaxPath = 4096;
static const int kMaxDepth = 256;

static const char* kEncryptedMsg =
    "this dump is encrypted or damaged: its RomFS does not start with the expected header. Use a decrypted dump.";

// ---------------------------------------------------------------------------------------------------- names

// UTF-16LE bytes to UTF-8; false (with why) for a name that is not safe.
static bool name_utf8(const uint8_t* p, size_t bytes, std::string* out, std::string* why) {
    out->clear();
    if (bytes % 2) { *why = "its name has an odd length"; return false; }
    size_t n = bytes / 2;
    for (size_t i = 0; i < n; i++) {
        uint32_t c = p[2 * i] | (p[2 * i + 1] << 8);
        if (c >= 0xD800 && c <= 0xDBFF) {
            if (i + 1 >= n) { *why = "its name ends in half a character"; return false; }
            uint32_t d = p[2 * i + 2] | (p[2 * i + 3] << 8);
            if (d < 0xDC00 || d > 0xDFFF) { *why = "its name is not valid UTF-16"; return false; }
            c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00);
            i++;
        } else if (c >= 0xDC00 && c <= 0xDFFF) {
            *why = "its name is not valid UTF-16";
            return false;
        }
        if (c < 0x20 || c == '/' || c == 0x7F) { *why = "its name holds a control character or a '/'"; return false; }
        if (c < 0x80) out->push_back((char)c);
        else if (c < 0x800) { out->push_back((char)(0xC0 | (c >> 6))); out->push_back((char)(0x80 | (c & 0x3F))); }
        else if (c < 0x10000) {
            out->push_back((char)(0xE0 | (c >> 12))); out->push_back((char)(0x80 | ((c >> 6) & 0x3F))); out->push_back((char)(0x80 | (c & 0x3F)));
        } else {
            out->push_back((char)(0xF0 | (c >> 18))); out->push_back((char)(0x80 | ((c >> 12) & 0x3F)));
            out->push_back((char)(0x80 | ((c >> 6) & 0x3F))); out->push_back((char)(0x80 | (c & 0x3F)));
        }
    }
    if (*out == "." || *out == "..") { *why = "its name is \".\" or \"..\""; return false; }
    return true;
}

// ---------------------------------------------------------------------------------------------------- the parser

namespace {

struct Parser {
    RomfsSource& src;
    std::string err;
    explicit Parser(RomfsSource& s) : src(s) {}
    bool fail(const std::string& m) { err = m; return false; }

    // Where the main NCCH is: its file offset and the bytes it may occupy.
    bool find_ncch(uint64_t* base, uint64_t* limit) {
        uint8_t h[0x200];
        if (src.size < sizeof h || !src.read_exact(0, h, sizeof h)) return fail("the file is too small to be a 3DS game image");
        if (!memcmp(h + 0x100, "NCSD", 4)) {
            uint64_t off = (uint64_t)le32(h + 0x120) * kMU, sz = (uint64_t)le32(h + 0x124) * kMU;
            if (!sz) return fail("the cartridge image has no first partition");
            if (!in_range(off, sz, src.size)) return fail("the cartridge image is cut short: its first partition runs past the end of the file");
            *base = off;
            *limit = off + sz;
            return true;
        }
        if (!memcmp(h + 0x100, "NCCH", 4)) {
            uint64_t sz = (uint64_t)le32(h + 0x104) * kMU;
            if (!sz || sz > src.size) return fail("the .cxi's size field does not fit the file");
            *base = 0;
            *limit = sz;
            return true;
        }
        if (le32(h) >= 0x20 && le32(h) <= 0x10000 && (le32(h) % 4) == 0) return find_cia_main(h, base, limit);
        return fail("this is not a 3DS game image (no NCSD, NCCH or CIA header)");
    }

    bool find_cia_main(const uint8_t* h, uint64_t* base, uint64_t* limit) {
        uint64_t hsz = le32(h), cert = le32(h + 8), tik = le32(h + 0xC), tmd = le32(h + 0x10), content = le64(h + 0x18);
        uint64_t cert_off, tik_off, tmd_off, con_off, t;
        if (!align_up(hsz, 0x40, &cert_off) || !add64(cert_off, cert, &t) || !align_up(t, 0x40, &tik_off) ||
            !add64(tik_off, tik, &t) || !align_up(t, 0x40, &tmd_off) || !add64(tmd_off, tmd, &t) || !align_up(t, 0x40, &con_off))
            return fail("the CIA's header sizes do not add up");
        if (!in_range(tmd_off, tmd, src.size) || tmd < 4 || tmd > (4u << 20)) return fail("the CIA's title metadata is outside the file or the wrong size");
        std::vector<uint8_t> m(tmd);
        if (!src.read_exact(tmd_off, m.data(), m.size())) return fail("the CIA's title metadata cannot be read");
        uint32_t sigtype = be32(m.data());
        size_t sig = sigtype == 0x10003 || sigtype == 0x10000 ? 0x200 + 0x3C : sigtype == 0x10004 || sigtype == 0x10001 ? 0x100 + 0x3C
                   : sigtype == 0x10005 || sigtype == 0x10002 ? 0x3C + 0x40 : 0;
        if (!sig) return fail("the CIA's title metadata has an unknown signature type");
        size_t hd = 4 + sig;
        if (m.size() < hd + 0xA0) return fail("the CIA's title metadata is too short");
        size_t count = be16(m.data() + hd + 0x9E), recs = hd + 0xC4 + 64 * 0x24;
        if (count == 0 || m.size() < recs || (m.size() - recs) / 0x30 < count) return fail("the CIA's content list does not fit its title metadata");
        uint64_t off = con_off;
        bool found = false;
        uint64_t main_off = 0, main_size = 0;
        uint16_t main_type = 0;
        for (size_t k = 0; k < count; k++) {
            const uint8_t* r = m.data() + recs + k * 0x30;
            uint16_t idx = be16(r + 4), type = be16(r + 6);
            uint64_t csz = be64(r + 8);
            if (idx == 0 && !found) { found = true; main_off = off; main_size = csz; main_type = type; }
            if (!add64(off, csz, &t) || !align_up(t, 0x40, &off)) return fail("a CIA content size wraps");
        }
        (void)content;
        if (!found) return fail("the CIA has no main content (index 0)");
        if (!in_range(main_off, main_size, src.size) || main_size < 0x200) return fail("the CIA's main content runs past the end of the file");
        uint8_t magic[4];
        if (!src.read_exact(main_off + 0x100, magic, 4) || memcmp(magic, "NCCH", 4))
            return fail((main_type & 1) ? std::string("the CIA's main content is encrypted. Use a decrypted dump.")
                                         : std::string("the CIA's main content has no NCCH header, so this is not a 3DS game or the file is damaged"));
        *base = main_off;
        *limit = main_off + main_size;
        return true;
    }

    // The RomFS inside the NCCH at base: its file offset and size.
    bool find_romfs(uint64_t base, uint64_t limit, uint64_t* rfs, uint64_t* rsize) {
        uint8_t n[0x200];
        if (!src.read_exact(base, n, sizeof n)) return fail("the game's NCCH header cannot be read");
        if (memcmp(n + 0x100, "NCCH", 4)) return fail("no NCCH header where one should be; this is not a 3DS game image or the file is damaged");
        uint64_t content = (uint64_t)le32(n + 0x104) * kMU;
        if (!content || content > limit - base) return fail("the NCCH's size does not fit its partition");
        uint64_t ro = (uint64_t)le32(n + 0x1B0) * kMU, rs = (uint64_t)le32(n + 0x1B4) * kMU;
        if (!rs) return fail("this game image has no RomFS");
        if (!in_range(ro, rs, content)) return fail("the RomFS runs past the end of its NCCH");
        if (!in_range(base + ro, rs, src.size)) return fail("the image is cut short: the RomFS runs past the end of the file");
        *rfs = base + ro;
        *rsize = rs;
        return true;
    }

    // Level 3's place inside the RomFS (IVFC wrapper).
    bool find_level3(uint64_t rfs, uint64_t rsize, uint64_t* l3_rel, uint64_t* l3_size) {
        uint8_t iv[0x60];
        if (rsize < sizeof iv || !src.read_exact(rfs, iv, sizeof iv)) return fail("the RomFS is too small");
        if (memcmp(iv, "IVFC", 4)) return fail(kEncryptedMsg);
        if (le32(iv + 4) != 0x10000) return fail("the RomFS header has an unknown version");
        uint64_t master = le32(iv + 8);
        uint32_t blk = le32(iv + 0x0C + 2 * 0x18 + 16);
        uint64_t sz = le64(iv + 0x0C + 2 * 0x18 + 8);
        if (blk < 9 || blk > 24) return fail("the RomFS's block size is out of range");
        uint64_t t, rel;
        if (!add64(0x60, master, &t) || !align_up(t, 1ull << blk, &rel)) return fail("the RomFS's master hash size wraps");
        if (!in_range(rel, sz, rsize)) return fail("the RomFS's data level runs past the end of the RomFS");
        if (sz < 0x28) return fail("the RomFS's data level is too small to hold its header");
        *l3_rel = rel;
        *l3_size = sz;
        return true;
    }
};

struct Entry {
    uint32_t parent = 0, sibling = 0, child = 0, file = 0, name_len = 0;
    uint64_t data_off = 0, size = 0;
    std::string name;
};

}  // namespace

// ---------------------------------------------------------------------------------------------------- RomFs

RomFs::RomFs() {}
RomFs::~RomFs() {}

bool RomFs::fail(const std::string& why) {
    error_ = why;
    close();
    return false;
}

void RomFs::close() {
    src_.reset();
    nodes_.clear();
    paths_.clear();
    open_ = false;
    l3_abs_ = l3_size_ = data_off_ = files_ = dirs_ = total_ = 0;
}

bool RomFs::open(const std::string& path) {
    close();
    error_.clear();
    auto src = std::make_shared<RomfsSource>();
    src->io = SDL_IOFromFile(path.c_str(), "rb");   // UTF-8 path, correct on Windows too
    if (!src->io) { error_ = "the dump cannot be opened: " + std::string(SDL_GetError()); return false; }
    Sint64 sz = SDL_GetIOSize(src->io);
    if (sz < 0) { error_ = "the dump's size cannot be read"; return false; }
    src->size = (uint64_t)sz;

    Parser p(*src);
    uint64_t base, limit, rfs, rsize, l3_rel, l3_size;
    if (!p.find_ncch(&base, &limit) || !p.find_romfs(base, limit, &rfs, &rsize) || !p.find_level3(rfs, rsize, &l3_rel, &l3_size)) {
        error_ = p.err;
        return false;
    }
    uint64_t l3_abs = rfs + l3_rel;   // in range: l3_rel + l3_size <= rsize, rfs + rsize <= file size

    uint8_t hd[0x28];
    if (!src->read_exact(l3_abs, hd, sizeof hd)) { error_ = "the RomFS's header cannot be read"; return false; }
    if (le32(hd) != 0x28) { error_ = "the RomFS's directory header has an unexpected length"; return false; }
    uint64_t dh_off = le32(hd + 4), dh_sz = le32(hd + 8), dm_off = le32(hd + 12), dm_sz = le32(hd + 16);
    uint64_t fh_off = le32(hd + 20), fh_sz = le32(hd + 24), fm_off = le32(hd + 28), fm_sz = le32(hd + 32), fd_off = le32(hd + 36);
    if (!in_range(dh_off, dh_sz, l3_size) || !in_range(fh_off, fh_sz, l3_size)) { error_ = "a RomFS hash table runs past the end of the RomFS"; return false; }
    if (!in_range(dm_off, dm_sz, l3_size) || !in_range(fm_off, fm_sz, l3_size)) { error_ = "a RomFS metadata table runs past the end of the RomFS"; return false; }
    if (fd_off > l3_size) { error_ = "the RomFS's file data starts past the end of the RomFS"; return false; }
    if (dm_sz > kMaxMetaBytes || fm_sz > kMaxMetaBytes) { error_ = "a RomFS metadata table is implausibly large"; return false; }
    if (dm_sz < 0x18 + 0) { error_ = "the RomFS has no root directory"; return false; }
    std::vector<uint8_t> dmeta((size_t)dm_sz), fmeta((size_t)fm_sz);
    if (!src->read_exact(l3_abs + dm_off, dmeta.data(), dmeta.size()) || !src->read_exact(l3_abs + fm_off, fmeta.data(), fmeta.size())) {
        error_ = "a RomFS metadata table cannot be read";
        return false;
    }
    const uint64_t data_room = l3_size - fd_off;

    auto read_dir = [&](uint64_t off, Entry* e, std::string* why) -> bool {
        if (off % 4) { *why = "a directory entry is not aligned"; return false; }
        if (!in_range(off, 0x18, dmeta.size())) { *why = "a directory entry is outside its table"; return false; }
        const uint8_t* q = dmeta.data() + off;
        e->parent = le32(q); e->sibling = le32(q + 4); e->child = le32(q + 8); e->file = le32(q + 12); e->name_len = le32(q + 20);
        if (e->name_len > kMaxNameBytes || !in_range(off + 0x18, e->name_len, dmeta.size())) { *why = "a directory name runs past its table"; return false; }
        if (!off) return e->name_len == 0 ? true : (*why = "the root directory has a name", false);
        std::string w;
        if (!e->name_len) { *why = "a directory has no name"; return false; }
        if (!name_utf8(q + 0x18, e->name_len, &e->name, &w)) { *why = "a directory: " + w; return false; }
        return true;
    };
    auto read_file = [&](uint64_t off, Entry* e, std::string* why) -> bool {
        if (off % 4) { *why = "a file entry is not aligned"; return false; }
        if (!in_range(off, 0x20, fmeta.size())) { *why = "a file entry is outside its table"; return false; }
        const uint8_t* q = fmeta.data() + off;
        e->parent = le32(q); e->sibling = le32(q + 4); e->data_off = le64(q + 8); e->size = le64(q + 16); e->name_len = le32(q + 28);
        if (e->name_len == 0 || e->name_len > kMaxNameBytes || !in_range(off + 0x20, e->name_len, fmeta.size())) { *why = "a file name is missing or runs past its table"; return false; }
        std::string w;
        if (!name_utf8(q + 0x20, e->name_len, &e->name, &w)) { *why = "a file: " + w; return false; }
        if (!in_range(e->data_off, e->size, data_room)) { *why = "file \"" + e->name + "\" holds data outside the RomFS"; return false; }
        return true;
    };

    // Walk from the root with an explicit stack; every entry may be reached once.
    std::vector<bool> seen_dir(dmeta.size() / 4 + 1, false), seen_file(fmeta.size() / 4 + 1, false);
    struct Item { uint32_t off; uint32_t node; int depth; std::string path; };
    std::vector<Item> stack;
    Entry root;
    std::string why;
    if (!read_dir(0, &root, &why)) { error_ = why; return false; }
    if (root.parent != 0) { error_ = "the root directory's parent is not itself"; return false; }
    seen_dir[0] = true;
    nodes_.emplace_back();
    nodes_[0].is_dir = true;
    paths_[""] = PathInfo{true, 0, 0};
    dirs_ = 1;
    stack.push_back(Item{0, 0, 0, ""});
    while (!stack.empty()) {
        Item it = stack.back();
        stack.pop_back();
        Entry d;
        if (!read_dir(it.off, &d, &why)) { error_ = why; close(); return false; }
        // the files of this directory
        for (uint32_t f = d.file; f != kNone;) {
            if (f % 4) { fail("a file chain points to an entry that is not aligned"); return false; }
            if (f / 4 >= seen_file.size()) { fail("a file chain points outside its table"); return false; }
            if (seen_file[f / 4]) { fail("a file chain loops or shares an entry"); return false; }
            seen_file[f / 4] = true;
            Entry e;
            if (!read_file(f, &e, &why)) { fail(why); return false; }
            if (e.parent != it.off) { fail("file \"" + e.name + "\" names the wrong parent directory"); return false; }
            std::string full = it.path + "/" + e.name;
            if (full.size() > kMaxPath) { fail("a path is too long"); return false; }
            if (paths_.count(full)) { fail("the name \"" + full + "\" appears twice"); return false; }
            uint64_t nt;
            if (!add64(total_, e.size, &nt)) { fail("the file sizes add up past 64 bits"); return false; }
            total_ = nt;
            uint32_t ni = (uint32_t)nodes_.size();
            nodes_.emplace_back();
            nodes_[ni].data_off = e.data_off;
            nodes_[ni].size = e.size;
            nodes_[ni].name = e.name;
            nodes_[it.node].children.push_back(ni);
            paths_[full] = PathInfo{false, e.size, ni};
            files_++;
            f = e.sibling;
        }
        // the sub-directories
        for (uint32_t c = d.child; c != kNone;) {
            if (c % 4) { fail("a directory chain points to an entry that is not aligned"); return false; }
            if (c / 4 >= seen_dir.size()) { fail("a directory chain points outside its table"); return false; }
            if (seen_dir[c / 4]) { fail("a directory chain loops or shares an entry"); return false; }
            seen_dir[c / 4] = true;
            Entry e;
            if (!read_dir(c, &e, &why)) { fail(why); return false; }
            if (e.parent != it.off) { fail("directory \"" + e.name + "\" names the wrong parent directory"); return false; }
            if (it.depth + 1 > kMaxDepth) { fail("directories are nested too deeply"); return false; }
            std::string full = it.path + "/" + e.name;
            if (full.size() > kMaxPath) { fail("a path is too long"); return false; }
            if (paths_.count(full)) { fail("the name \"" + full + "\" appears twice"); return false; }
            uint32_t ni = (uint32_t)nodes_.size();
            nodes_.emplace_back();
            nodes_[ni].is_dir = true;
            nodes_[ni].name = e.name;
            nodes_[it.node].children.push_back(ni);
            paths_[full] = PathInfo{true, 0, ni};
            dirs_++;
            stack.push_back(Item{c, ni, it.depth + 1, full});
            c = e.sibling;
        }
    }
    src_ = src;
    l3_abs_ = l3_abs;
    l3_size_ = l3_size;
    data_off_ = fd_off;
    open_ = true;
    return true;
}

static std::string normalize(const std::string& path, bool* ok) {
    std::string out;
    size_t i = 0;
    *ok = true;
    while (i < path.size()) {
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        std::string c = path.substr(i, j - i);
        if (c == "." || c == "..") *ok = false;
        if (!c.empty()) out += "/" + c;
        i = j + 1;
    }
    return out;
}

const RomFs::PathInfo* RomFs::find(const std::string& path) const {
    if (!open_) return nullptr;
    bool ok;
    std::string n = normalize(path, &ok);
    if (!ok) return nullptr;
    auto it = paths_.find(n);
    return it == paths_.end() ? nullptr : &it->second;
}

bool RomFs::exists(const std::string& path) const { return find(path) != nullptr; }
bool RomFs::is_dir(const std::string& path) const { const PathInfo* p = find(path); return p && p->is_dir; }
bool RomFs::is_file(const std::string& path) const { const PathInfo* p = find(path); return p && !p->is_dir; }

std::unique_ptr<RomFile> RomFs::open_file(const std::string& path) const {
    const PathInfo* p = find(path);
    if (!p || p->is_dir) return nullptr;
    const Node& n = nodes_[p->node];
    return std::unique_ptr<RomFile>(new RomFile(src_, l3_abs_ + data_off_ + n.data_off, n.size));
}

bool RomFs::list(const std::string& path, std::vector<RomfsEntry>* out) const {
    const PathInfo* p = find(path);
    if (!p || !p->is_dir) return false;
    out->clear();
    for (uint32_t c : nodes_[p->node].children) {
        RomfsEntry e;
        e.name = nodes_[c].name;
        e.is_dir = nodes_[c].is_dir;
        e.size = nodes_[c].size;
        out->push_back(e);
    }
    return true;
}

size_t RomFs::read_level3(uint64_t offset, void* buf, size_t n) const {
    if (!open_ || offset >= l3_size_) return 0;
    if (n > l3_size_ - offset) n = (size_t)(l3_size_ - offset);
    return src_->read_some(l3_abs_ + offset, buf, n);
}

// ---------------------------------------------------------------------------------------------------- RomFile

bool RomFile::seek(uint64_t pos) {
    if (pos > size_) return false;
    pos_ = pos;
    return true;
}

size_t RomFile::read_at(uint64_t offset, void* buf, size_t n) const {
    if (offset >= size_) return 0;
    if (n > size_ - offset) n = (size_t)(size_ - offset);
    return src_->read_some(abs_ + offset, buf, n);
}

size_t RomFile::read(void* buf, size_t n) {
    size_t got = read_at(pos_, buf, n);
    pos_ += got;
    return got;
}

// ---------------------------------------------------------------------------------------------------- the ExeFS

bool read_exefs_file(const std::string& path, const std::string& name, std::vector<uint8_t>* out, bool* compressed, bool* encrypted, uint64_t* program_id,
                     std::string* why) {
    out->clear();
    *compressed = *encrypted = false;
    *program_id = 0;
    RomfsSource src;
    src.io = SDL_IOFromFile(path.c_str(), "rb");
    if (!src.io) { *why = "the dump cannot be opened: " + std::string(SDL_GetError()); return false; }
    Sint64 sz = SDL_GetIOSize(src.io);
    if (sz < 0) { *why = "the dump's size cannot be read"; return false; }
    src.size = (uint64_t)sz;
    Parser p(src);
    uint64_t base, limit;
    if (!p.find_ncch(&base, &limit)) { *why = p.err; return false; }
    uint8_t n[0x200];
    if (!src.read_exact(base, n, sizeof n) || memcmp(n + 0x100, "NCCH", 4)) { *why = "no NCCH header where one should be; this is not a 3DS game image or the file is damaged"; return false; }
    *program_id = le64(n + 0x118);
    if (!(n[0x18F] & 4)) { *encrypted = true; *why = "this dump is encrypted"; return false; }   // flags[7] bit 2: NoCrypto
    uint64_t content = (uint64_t)le32(n + 0x104) * kMU;
    uint64_t eo = (uint64_t)le32(n + 0x1A0) * kMU, es = (uint64_t)le32(n + 0x1A4) * kMU;
    if (!content || content > limit - base) { *why = "the NCCH's size does not fit its partition"; return false; }
    if (!es) { *why = "this game image has no ExeFS"; return false; }
    if (!in_range(eo, es, content) || es < 0x200) { *why = "the ExeFS runs past the end of its NCCH"; return false; }
    if (!in_range(base + eo, es, src.size)) { *why = "the image is cut short: the ExeFS runs past the end of the file"; return false; }
    uint8_t hd[0x200];
    if (!src.read_exact(base + eo, hd, sizeof hd)) { *why = "the ExeFS header cannot be read"; return false; }
    for (int i = 0; i < 10; i++) {
        const uint8_t* e = hd + 16 * i;
        if (!e[0] || strncmp((const char*)e, name.c_str(), 8) != 0 || name.size() > 8) continue;
        uint64_t off = le32(e + 8), len = le32(e + 12);
        if (!in_range(0x200 + off, len, es) || len > kMaxMetaBytes) { *why = "the ExeFS file " + name + " runs past the end of the ExeFS, or the image is cut short"; return false; }
        out->resize((size_t)len);
        if (len && !src.read_exact(base + eo + 0x200 + off, out->data(), (size_t)len)) { out->clear(); *why = "the ExeFS file " + name + " cannot be read"; return false; }
        uint8_t ex[0x10];
        if (le32(n + 0x180) >= 0x10 && src.read_exact(base + 0x200, ex, sizeof ex)) *compressed = (ex[0xD] & 1) != 0;   // the exheader's flag byte, bit 0: code compressed
        return true;
    }
    *why = "the ExeFS has no file called " + name;
    return false;
}

}  // namespace albw_fs
