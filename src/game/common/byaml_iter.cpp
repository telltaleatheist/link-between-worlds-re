// The game's BYAML reader (byaml_iter.h; docs/assets.md, "The game's own reader"), decompiled by hand. A file is read
// where its offsets point, as the original's is, as long as that is inside the file.
#include "game/common/byaml_iter.h"

#include <cstring>

namespace albw {

namespace {

// A file's bytes, read by how far into the file they are. Offsets wrap at 32 bits as the 3DS's addresses do, so one of
// 2^31 or more can lead back into the file. FIX (A): what is not whole inside the file is not read (docs/fixes.md).
struct Bytes {
    const uint8_t* start;
    uint32_t size;

    bool has(uint32_t at, uint32_t n) const { return at <= size && size - at >= n; }

    // For what is known to be inside.
    uint8_t byteAt(uint32_t at) const { return start[at]; }
    uint32_t wordAt(uint32_t at) const {
        uint32_t w;
        std::memcpy(&w, start + at, 4);
        return w;
    }

    bool byte(uint32_t at, uint8_t* out) const {
        if (!has(at, 1))
            return false;
        *out = byteAt(at);
        return true;
    }
    bool word(uint32_t at, uint32_t* out) const {
        if (!has(at, 4))
            return false;
        *out = wordAt(at);
        return true;
    }
    // The text at `at`; null when no zero ends it before the file does.
    const char* text(uint32_t at) const {
        if (!has(at, 1) || !std::memchr(start + at, 0, size - at))
            return nullptr;
        return reinterpret_cast<const char*>(start + at);
    }
};

// The file under an iterator, and where its node is in it.
Bytes bytesOf(const ByamlIter& it) { return {it.data ? it.data : it.root, it.size}; }
uint32_t nodeOf(const ByamlIter& it) { return it.data ? uint32_t(it.root - it.data) : 0; }

// The C library's strcmp (0x0010FBAC): only its sign is used, the bytes compared unsigned. False when either text runs
// to its file's end before they differ.
bool compare(const Bytes& a, uint32_t x, const Bytes& b, uint32_t y, int32_t* sign) {
    for (;; ++x, ++y) {
        uint8_t p, q;
        if (!a.byte(x, &p) || !b.byte(y, &q))
            return false;
        if (p == 0 || p != q) {
            *sign = int32_t(p) - int32_t(q);
            return true;
        }
    }
}

// An array's, a hash's or a table's count, the word's top 24 bits.
int32_t countOf(uint32_t word) { return int32_t(word >> 8); }

// How far an array's words are past its header: after its types, padded to a word.
uint32_t typesSize(int32_t count) { return (uint32_t(count) + 3) & ~3u; }

// 0x00560D98: an array's entry `index`: its type in the byte list after the header, its word after that list.
bool arrayEntry(const Bytes& file, uint32_t array, ByamlData* out, int32_t index) {
    const int32_t count = countOf(file.wordAt(array));
    if (index < 0 || index >= count)
        return false;
    uint8_t type;
    uint32_t value;
    if (!file.byte(array + 4 + uint32_t(index), &type) ||
        !file.word(array + 4 + typesSize(count) + uint32_t(index) * 4, &value))
        return false;
    out->type = type;
    out->value = value;
    return true;
}

// A hash's entry at `at` (8 bytes: the key's index in the low 24 bits and the type in the top byte, then the word),
// its first word read already.
bool takeEntry(const Bytes& file, uint32_t at, uint32_t first, ByamlData* out) {
    uint32_t value;
    if (!file.word(at + 4, &value))
        return false;
    out->type = uint8_t(first >> 24);
    out->value = value;
    return true;
}

// 0x00560D54: a hash's entry `index`. An index past the count is read where it points, as the original's is.
bool hashEntry(const Bytes& file, uint32_t hash, ByamlData* out, int32_t index) {
    if (countOf(file.wordAt(hash)) <= 0)
        return false;
    const uint32_t at = hash + 4 + uint32_t(index) * 8;
    uint32_t first;
    return file.word(at, &first) && takeEntry(file, at, first, out);
}

// 0x00560CC8: a hash's entry whose key is the key table's `key`, by a binary search of the entries.
bool hashFind(const Bytes& file, uint32_t hash, ByamlData* out, int32_t key) {
    int32_t hi = countOf(file.wordAt(hash));
    if (hi <= 0)
        return false;
    int32_t lo = 0;
    do {
        const int32_t mid = (lo + hi) / 2;
        const uint32_t at = hash + 4 + uint32_t(mid) * 8;
        uint32_t first;
        if (!file.word(at, &first))
            return false;
        const int32_t d = int32_t(uint32_t(key) - (first & 0x00FFFFFFu));
        if (d == 0)
            return takeEntry(file, at, first, out);
        if (d > 0)
            lo = mid + 1;
        else
            hi = mid;
    } while (hi > lo);
    return false;
}

// 0x00560DF0: the index of `key` in the string table at `table`, by a binary search; -1 when it is not there.
int32_t keyIndex(const Bytes& file, uint32_t table, const char* key) {
    uint32_t head;
    if (!file.word(table, &head))
        return -1;
    int32_t hi = countOf(head);
    int32_t lo = 0;
    if (hi <= 0)
        return -1;
    const Bytes wanted{reinterpret_cast<const uint8_t*>(key), uint32_t(std::strlen(key) + 1)};
    do {
        const int32_t mid = (lo + hi) / 2;
        uint32_t offset;
        int32_t c;
        if (!file.word(table + 4 + uint32_t(mid) * 4, &offset) || !compare(wanted, 0, file, table + offset, &c))
            return -1;
        if (c == 0)
            return mid;
        if (c > 0)
            lo = mid + 1;
        else
            hi = mid;
    } while (hi > lo);
    return -1;
}

// 0x00560E5C: string `index` of the file's string table, the one the header's +0x08 names; null when it is not inside.
const char* stringAt(const Bytes& file, uint32_t index) {
    uint32_t table, offset;
    if (!file.word(8, &table) || !file.word(table + 4 + index * 4, &offset))
        return nullptr;
    return file.text(table + offset);
}

// The iterator the two tryGetIter functions give for an entry: over an array or a hash, the file with no node for
// null; nothing for any other type, or for a node past the file's end.
bool iterFor(const ByamlIter& in, const ByamlData& d, ByamlIter* out) {
    const Bytes file = bytesOf(in);
    if ((d.type == 0xC0 || d.type == 0xC1) && file.has(d.value, 4))
        *out = ByamlIter(in.data, file.start + d.value, in.size);
    else if (d.type == 0xFF)
        *out = ByamlIter(in.data, nullptr, in.size);
    else
        *out = ByamlIter();
    return out->data != nullptr;
}

// 0x0032473C, with the last offset (the end of the last string) in `end`. The original reads each check in pairs; the
// order of the checks is its own.
bool validTable(const Bytes& file, uint32_t table, uint32_t* end) {
    uint32_t head;
    if (!file.word(table, &head) || (head & 0xFF) != 0xC2)
        return false;
    const int32_t n = countOf(head);
    if (n <= 0)
        return false;
    for (int32_t i = 1; i <= n; ++i) {   // each string ended by a zero (the byte before the next one's start)
        uint32_t offset;
        uint8_t last;
        if (!file.word(table + 4 + uint32_t(i) * 4, &offset) || !file.byte(table - 1 + offset, &last) || last != 0)
            return false;
    }
    auto off = [&](int32_t i) { return file.wordAt(table + 4 + uint32_t(i) * 4); };   // all inside: read just now
    for (int32_t i = 0; i < n; ++i)   // the offsets rising
        if (off(i) >= off(i + 1))
            return false;
    if (off(0) != 8u + uint32_t(n) * 4)
        return false;
    for (int32_t i = 0; i + 1 < n; ++i) {   // the strings in order
        int32_t c;
        if (!compare(file, table + off(i), file, table + off(i + 1), &c) || c > 0)
            return false;
    }
    *end = off(n);
    return true;
}

}  // namespace

// 0x003C7A20
ByamlIter::ByamlIter(const uint8_t* file, uint32_t size_) : data(file), root(nullptr), size(size_) {
    if (!file)
        return;
    if (!isValidHeader(file, size_)) {
        data = nullptr;
        root = nullptr;
        return;
    }
    const Bytes bytes{file, size_};
    const uint32_t at = bytes.wordAt(0xC);
    if (at != 0 && bytes.has(at, 4))
        root = file + at;
}

// 0x0032465C. The ends compared are each table's last offset (the end of its last string), unsigned.
bool ByamlIter::isValidHeader(const uint8_t* file, uint32_t size) {
    const Bytes bytes{file, size};
    if (!bytes.has(0, 0x10))   // the whole header
        return false;
    if (bytes.wordAt(0) != 0x00014259)   // two halves on the original: the magic 0x4259, the version 1
        return false;
    const uint32_t keys = bytes.wordAt(4);
    uint32_t keysEnd = keys;
    if (keys != 0 && !validTable(bytes, keys, &keysEnd))
        return false;
    const uint32_t strings = bytes.wordAt(8);
    uint32_t stringsEnd = strings;
    if (strings != 0 && !validTable(bytes, strings, &stringsEnd))
        return false;
    const uint32_t rootAt = bytes.wordAt(0xC);
    if (rootAt == 0)
        return keys == 0 && strings == 0;
    if (keys != 0) {
        if (strings != 0 && keysEnd > strings)
            return false;
        if (keysEnd > rootAt)
            return false;
    }
    return strings == 0 || stringsEnd <= rootAt;
}

// 0x0032473C
bool ByamlIter::isValidStringTable(const uint8_t* file, uint32_t size, uint32_t at) {
    uint32_t end;
    return validTable({file, size}, at, &end);
}

// 0x0056128C. FIX (A): a count of more entries than the file holds is 0, so no one makes room for them.
int32_t ByamlIter::getSize() const {
    if (!root || (root[0] != 0xC0 && root[0] != 0xC1))
        return 0;
    const Bytes file = bytesOf(*this);
    const uint32_t node = nodeOf(*this);
    const int32_t count = countOf(file.wordAt(node));
    const uint32_t entries = root[0] == 0xC0 ? typesSize(count) + uint32_t(count) * 4 : uint32_t(count) * 8;
    return file.has(node + 4, entries) ? count : 0;
}

// 0x005611C0
bool ByamlIter::getByIndex(ByamlData* out, int32_t index) const {
    if (!root)
        return false;
    if (root[0] == 0xC0)
        return arrayEntry(bytesOf(*this), nodeOf(*this), out, index);
    if (root[0] == 0xC1)
        return hashEntry(bytesOf(*this), nodeOf(*this), out, index);
    return false;
}

// 0x00560FDC. The key table is the one the header's +0x04 names, read even when that offset is 0 (the header itself).
bool ByamlIter::getByKey(ByamlData* out, const char* key) const {
    if (!root || root[0] != 0xC1)
        return false;
    const Bytes file = bytesOf(*this);
    uint32_t table;
    if (!file.word(4, &table))
        return false;
    const int32_t index = keyIndex(file, table, key);
    if (index < 0)
        return false;
    return hashFind(file, nodeOf(*this), out, index);
}

// 0x00560EF8
bool ByamlIter::tryGetIterByKey(ByamlIter* out, const char* key) const {
    ByamlData d;
    if (!getByKey(&d, key)) {
        *out = ByamlIter();
        return false;
    }
    return iterFor(*this, d, out);
}

// 0x005610A8
bool ByamlIter::tryGetIterByIndex(ByamlIter* out, int32_t index) const {
    ByamlData d;
    if (!getByIndex(&d, index)) {
        *out = ByamlIter();
        return false;
    }
    return iterFor(*this, d, out);
}

// 0x00560FA0
bool ByamlIter::tryGetIntByIndex(int32_t* out, int32_t index) const {
    ByamlData d;
    if (!getByIndex(&d, index) || d.type != 0xD1)
        return false;
    *out = int32_t(d.value);
    return true;
}

// 0x0056122C
bool ByamlIter::tryGetStringByIndex(const char** out, int32_t index) const {
    ByamlData d;
    if (!getByIndex(&d, index) || d.type != 0xA0)
        return false;
    const char* const text = stringAt(bytesOf(*this), d.value);
    if (!text)
        return false;
    *out = text;
    return true;
}

// 0x00560E74
bool ByamlIter::tryGetIntByKey(int32_t* out, const char* key) const {
    ByamlData d;
    if (!getByKey(&d, key) || d.type != 0xD1)
        return false;
    *out = int32_t(d.value);
    return true;
}

// 0x00560EB0
bool ByamlIter::tryGetBoolByKey(bool* out, const char* key) const {
    ByamlData d;
    if (!getByKey(&d, key) || d.type != 0xD0)
        return false;
    *out = d.value != 0;
    return true;
}

// 0x00560F64
bool ByamlIter::tryGetFloatByKey(float* out, const char* key) const {
    ByamlData d;
    if (!getByKey(&d, key) || d.type != 0xD2)
        return false;
    std::memcpy(out, &d.value, 4);
    return true;
}

// 0x00561060
bool ByamlIter::tryGetBoolByIndex(bool* out, int32_t index) const {
    ByamlData d;
    if (!getByIndex(&d, index) || d.type != 0xD0)
        return false;
    *out = d.value != 0;
    return true;
}

// 0x00561114
bool ByamlIter::tryGetStringByKey(const char** out, const char* key) const {
    ByamlData d;
    if (!getByKey(&d, key) || d.type != 0xA0)
        return false;
    const char* const text = stringAt(bytesOf(*this), d.value);
    if (!text)
        return false;
    *out = text;
    return true;
}

// 0x00561184
bool ByamlIter::tryGetFloatByIndex(float* out, int32_t index) const {
    ByamlData d;
    if (!getByIndex(&d, index) || d.type != 0xD2)
        return false;
    std::memcpy(out, &d.value, 4);
    return true;
}

}  // namespace albw
