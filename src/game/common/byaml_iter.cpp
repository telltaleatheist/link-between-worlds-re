// The game's BYAML reader (byaml_iter.h; docs/assets.md, "The game's own reader"), decompiled by hand. A file is read
// where its offsets point, as the original's is: the file is the player's own, read from their dump.
#include "game/common/byaml_iter.h"

#include <cstring>

namespace albw {

namespace {

uint32_t word(const uint8_t* p) {
    uint32_t w;
    std::memcpy(&w, p, 4);
    return w;
}

uint16_t half(const uint8_t* p) {
    uint16_t h;
    std::memcpy(&h, p, 2);
    return h;
}

// The C library's strcmp (0x0010FBAC): only its sign is used, the bytes compared unsigned.
int32_t compare(const char* a, const char* b) {
    const unsigned char* x = reinterpret_cast<const unsigned char*>(a);
    const unsigned char* y = reinterpret_cast<const unsigned char*>(b);
    while (*x && *x == *y) {
        ++x;
        ++y;
    }
    return int32_t(*x) - int32_t(*y);
}

// `p` moved on by `offset` as the 3DS's 32-bit address arithmetic moves it: an offset of 2^31 or more lands before p.
const uint8_t* add(const uint8_t* p, uint32_t offset) { return p + int32_t(offset); }

// An array's or a hash's count, the word's top 24 bits.
int32_t count(const uint8_t* node) { return int32_t(word(node) >> 8); }

// 0x00560D98: an array's entry `index`: its type in the byte list after the header, its word after that list (padded
// to a word).
bool arrayEntry(const uint8_t* array, ByamlData* out, int32_t index) {
    if (index < 0 || index >= count(array))
        return false;
    out->type = array[4 + index];
    const uint32_t types = (uint32_t(count(array)) + 3) & ~3u;
    out->value = word(array + 4 + types + uint32_t(index) * 4);
    return true;
}

// 0x00560D54: a hash's entry `index` (8 bytes each: the key's index in the low 24 bits and the type in the top byte,
// then the word). An index past the count is read where it points, as the original's is.
bool hashEntry(const uint8_t* hash, ByamlData* out, int32_t index) {
    if (!hash || count(hash) <= 0)
        return false;
    const uint8_t* e = add(hash + 4, uint32_t(index) * 8);
    out->type = uint8_t(word(e) >> 24);
    out->value = word(e + 4);
    return true;
}

// 0x00560CC8: a hash's entry whose key is the key table's `key`, by a binary search of the entries.
bool hashFind(const uint8_t* hash, ByamlData* out, int32_t key) {
    if (!hash)
        return false;
    int32_t hi = count(hash);
    if (hi <= 0)
        return false;
    int32_t lo = 0;
    do {
        const int32_t mid = (lo + hi) / 2;
        const uint8_t* e = hash + 4 + uint32_t(mid) * 8;
        const int32_t d = int32_t(uint32_t(key) - (word(e) & 0x00FFFFFFu));
        if (d == 0) {
            out->type = uint8_t(word(e) >> 24);
            out->value = word(e + 4);
            return true;
        }
        if (d > 0)
            lo = mid + 1;
        else
            hi = mid;
    } while (hi > lo);
    return false;
}

// 0x00560DF0: the index of `key` in a string table, by a binary search; -1 when it is not there.
int32_t keyIndex(const uint8_t* table, const char* key) {
    int32_t hi = count(table);
    int32_t lo = 0;
    if (hi <= 0)
        return -1;
    do {
        const int32_t mid = (lo + hi) / 2;
        const int32_t c = compare(key, reinterpret_cast<const char*>(add(table, word(table + 4 + uint32_t(mid) * 4))));
        if (c == 0)
            return mid;
        if (c > 0)
            lo = mid + 1;
        else
            hi = mid;
    } while (hi > lo);
    return -1;
}

// 0x00560E5C: string `index` of a string table.
const char* stringAt(const uint8_t* table, uint32_t index) {
    return reinterpret_cast<const char*>(add(table, word(add(table + 4, index * 4))));
}

// The iterator the two tryGetIter functions give for an entry: over an array or a hash, the file with no node for
// null; nothing for any other type.
bool iterFor(const ByamlIter& in, const ByamlData& d, ByamlIter* out) {
    if (d.type == 0xC0 || d.type == 0xC1)
        *out = ByamlIter(in.data, add(in.data, d.value));
    else if (d.type == 0xFF)
        *out = ByamlIter(in.data, nullptr);
    else
        *out = ByamlIter();
    return out->data != nullptr;
}

}  // namespace

// 0x003C7A20
ByamlIter::ByamlIter(const uint8_t* file) : data(file), root(nullptr) {
    if (!file)
        return;
    if (!isValidHeader(file)) {
        data = nullptr;
        root = nullptr;
        return;
    }
    const uint32_t at = word(file + 0xC);
    if (at != 0)
        root = add(file, at);
}

// 0x0032465C. The ends compared are each table's last offset (the end of its last string), unsigned.
bool ByamlIter::isValidHeader(const uint8_t* file) {
    if (half(file) != 0x4259 || half(file + 2) != 1)
        return false;
    const uint32_t keys = word(file + 4);
    uint32_t keysEnd = keys;
    if (keys != 0) {
        const uint8_t* t = add(file, keys);
        if (!isValidStringTable(t))
            return false;
        keysEnd = word(t + 4 + uint32_t(count(t)) * 4);
    }
    const uint32_t strings = word(file + 8);
    uint32_t stringsEnd = strings;
    if (strings != 0) {
        const uint8_t* t = add(file, strings);
        if (!isValidStringTable(t))
            return false;
        stringsEnd = word(t + 4 + uint32_t(count(t)) * 4);
    }
    const uint32_t rootAt = word(file + 0xC);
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

// 0x0032473C. The original reads each check in pairs; the order of the checks is its own.
bool ByamlIter::isValidStringTable(const uint8_t* table) {
    if ((word(table) & 0xFF) != 0xC2)
        return false;
    const int32_t n = count(table);
    if (n <= 0)
        return false;
    const uint8_t* offsets = table + 4;
    auto off = [&](int32_t i) { return word(offsets + uint32_t(i) * 4); };
    for (int32_t i = 1; i <= n; ++i)   // each string ended by a zero (the byte before the next one's start)
        if (*add(table - 1, off(i)) != 0)
            return false;
    for (int32_t i = 0; i < n; ++i)   // the offsets rising
        if (off(i) >= off(i + 1))
            return false;
    if (off(0) != 8u + uint32_t(n) * 4)
        return false;
    for (int32_t i = 0; i + 1 < n; ++i)   // the strings in order
        if (compare(reinterpret_cast<const char*>(add(table, off(i))), reinterpret_cast<const char*>(add(table, off(i + 1)))) > 0)
            return false;
    return true;
}

// 0x0056128C
int32_t ByamlIter::getSize() const {
    if (!root || (root[0] != 0xC0 && root[0] != 0xC1))
        return 0;
    return count(root);
}

// 0x005611C0
bool ByamlIter::getByIndex(ByamlData* out, int32_t index) const {
    if (!root)
        return false;
    if (root[0] == 0xC0)
        return arrayEntry(root, out, index);
    if (root[0] == 0xC1)
        return hashEntry(root, out, index);
    return false;
}

// 0x00560FDC. The key table is the one the header's +0x04 names, read even when that offset is 0 (the header itself).
bool ByamlIter::getByKey(ByamlData* out, const char* key) const {
    if (!root || root[0] != 0xC1)
        return false;
    const int32_t index = keyIndex(add(data, word(data + 4)), key);
    if (index < 0)
        return false;
    return hashFind(root, out, index);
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
    *out = stringAt(add(data, word(data + 8)), d.value);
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
    *out = stringAt(add(data, word(data + 8)), d.value);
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
