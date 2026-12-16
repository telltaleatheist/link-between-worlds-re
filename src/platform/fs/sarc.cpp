#include "sarc.h"

#include <algorithm>
#include <cstring>

namespace albw_fs {

namespace {
uint32_t r16(const uint8_t* p, bool be) { return be ? (uint32_t)((p[0] << 8) | p[1]) : (uint32_t)((p[1] << 8) | p[0]); }
uint32_t r32(const uint8_t* p, bool be) {
    return be ? ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]
              : ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) | ((uint32_t)p[1] << 8) | p[0];
}
bool in_range(uint64_t off, uint64_t len, uint64_t limit) { return off <= limit && len <= limit - off; }

// A name inside an archive: UTF-8-agnostic bytes, no control character, no backslash, and no "." or ".." component (it is a
// relative path with '/' separators; an empty component is refused too).
bool name_ok(const std::string& s) {
    if (s.empty() || s.size() > 1024) return false;
    size_t i = 0;
    while (i <= s.size()) {
        size_t j = s.find('/', i);
        if (j == std::string::npos) j = s.size();
        const std::string c = s.substr(i, j - i);
        if (c.empty() || c == "." || c == "..") return false;
        i = j + 1;
    }
    for (unsigned char ch : s)
        if (ch < 0x20 || ch == 0x7F || ch == '\\') return false;
    return true;
}
}  // namespace

uint32_t sarc_hash(const std::string& name, uint32_t key) {
    uint32_t h = 0;
    for (unsigned char c : name) h = h * key + (uint32_t)(int32_t)(int8_t)c;
    return h;
}

bool sarc_is(const uint8_t* d, size_t n) { return n >= 0x14 && !memcmp(d, "SARC", 4); }

bool Sarc::fail(const std::string& why) {
    error_ = why;
    entries_.clear();
    by_name_.clear();
    unnamed_by_hash_.clear();
    buf_.reset();
    open_ = false;
    mismatches_ = 0;
    return false;
}

const SarcEntry* Sarc::find(const std::string& name) const {
    size_t i = 0;
    while (i < name.size() && name[i] == '/') i++;
    const std::string n = name.substr(i);
    auto it = by_name_.find(n);
    if (it != by_name_.end()) return &entries_[it->second];
    auto u = unnamed_by_hash_.find(sarc_hash(n, key_));
    return u == unnamed_by_hash_.end() ? nullptr : &entries_[u->second];
}

// Layout (albw-native's sarc.c and zeldamods' sarc.py agree): "SARC", u16 header size (0x14), the byte-order mark (bytes FE FF is
// big-endian, FF FE little-endian), u32 file size, u32 data offset, u16 version, u16 pad; "SFAT", u16 header size (0xC), u16
// node count, u32 hash key; the nodes (16 bytes: hash, attributes, data start, data end, the data offsets from the data
// section); "SFNT", u16 header size (8), u16 pad, then NUL-terminated names, each on a 4-byte boundary. A node's attributes
// are 0 for no name, else 0x01000000 | (name offset / 4) (the high byte counts equal hashes up from 1).
bool Sarc::open(std::shared_ptr<const std::vector<uint8_t>> buf) {
    entries_.clear();
    by_name_.clear();
    unnamed_by_hash_.clear();
    open_ = false;
    mismatches_ = 0;
    error_.clear();
    buf_ = buf;
    if (!buf) return fail("no data");
    const uint8_t* b = buf->data();
    const uint64_t n = buf->size();
    if (n < 0x20 || memcmp(b, "SARC", 4)) return fail("not a SARC archive");
    if (b[6] == 0xFE && b[7] == 0xFF) big_ = true;
    else if (b[6] == 0xFF && b[7] == 0xFE) big_ = false;
    else return fail("the byte-order mark is neither FE FF nor FF FE");
    if (r16(b + 4, big_) != 0x14) return fail("the header size is not 0x14");
    const uint64_t file_size = r32(b + 8, big_), data_off = r32(b + 12, big_);
    if (file_size > n) return fail("the file size is more than the data given");
    if (file_size < 0x20) return fail("the file size is under a header");
    if (memcmp(b + 0x14, "SFAT", 4)) return fail("no SFAT section after the header");
    if (r16(b + 0x18, big_) != 0xC) return fail("the SFAT header size is not 0xC");
    const uint32_t count = r16(b + 0x1A, big_);
    key_ = r32(b + 0x1C, big_);
    if (count > 0x3FFF) return fail("more than 0x3FFF files");
    const uint64_t nodes = 0x20, sfnt = nodes + (uint64_t)count * 16;
    if (!in_range(sfnt, 8, file_size)) return fail("the file table runs past the end");
    if (memcmp(b + sfnt, "SFNT", 4)) return fail("no SFNT section after the file table");
    if (r16(b + sfnt + 4, big_) != 8) return fail("the SFNT header size is not 8");
    const uint64_t names = sfnt + 8;
    if (data_off < names || data_off > file_size) return fail("the data offset is outside the name table and the file");
    entries_.reserve(count);
    std::vector<std::pair<uint64_t, uint64_t>> spans;   // (begin, end) of non-empty files, to find overlaps
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t* e = b + nodes + (uint64_t)i * 16;
        const uint32_t hash = r32(e, big_), attr = r32(e + 4, big_), beg = r32(e + 8, big_), end = r32(e + 12, big_);
        if (end < beg) return fail("a file ends before it begins");
        if (!in_range(data_off + beg, (uint64_t)end - beg, file_size)) return fail("a file's data runs past the end of the archive");
        SarcEntry ent;
        ent.hash = hash;
        ent.offset = data_off + beg;
        ent.size = (uint64_t)end - beg;
        if (!(attr >> 24)) {
            if (attr) return fail("a file's attributes name no flag but an offset");
            unnamed_by_hash_.insert({hash, entries_.size()});   // no name kept: found by its hash only
        } else {
            const uint64_t no = names + (uint64_t)(attr & 0xFFFFFF) * 4;
            if (no >= data_off) return fail("a name starts outside the name table");
            const void* z = memchr(b + no, 0, (size_t)(data_off - no));
            if (!z) return fail("a name has no end inside the name table");
            ent.name.assign((const char*)b + no, (const char*)z);
            ent.named = true;
            if (!name_ok(ent.name)) return fail("a name is empty, holds a control character or backslash, or has a . or .. part");
            if (by_name_.count(ent.name)) return fail("two files have the name \"" + ent.name + "\"");
            if (sarc_hash(ent.name, key_) != hash) mismatches_++;
            by_name_[ent.name] = entries_.size();
        }
        if (ent.size) spans.push_back({ent.offset, ent.offset + ent.size});
        entries_.push_back(ent);
    }
    std::sort(spans.begin(), spans.end());
    for (size_t i = 1; i < spans.size(); i++)
        if (spans[i].first < spans[i - 1].second) return fail("two files share bytes");
    open_ = true;
    return true;
}

}  // namespace albw_fs
