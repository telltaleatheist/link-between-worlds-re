// The game's reader of BYAML files (docs/assets.md, "The game's own reader"): an iterator over a file's bytes in
// memory, as the game reads World/Byaml/Mapdata.byaml with it (0x004AB7F0). Its names follow what each function does;
// the binary has none.
// FIX (A): every read stays inside the file (docs/fixes.md). What would be read past its end is not there: the answer is
// false, nothing is written to `out`, and a list or a hash whose entries don't all fit has none to count.
#pragma once
#include <cstdint>

namespace albw {

// One node's entry as the reader hands it out (8 bytes on the 3DS): its word and its type byte (0xA0 a string's index,
// 0xC0 an array, 0xC1 a hash, 0xD1 an int, 0xFF null; docs/assets.md, "The game's own reader").
struct ByamlData {
    uint32_t value = 0;   // +0x00
    uint8_t type = 0;     // +0x04
};

class ByamlIter {
public:
    // 0x003C7A70: no file, no node.
    ByamlIter() = default;
    // Over the file's node at `root_`, whose first word is inside the file. With no file, `size_` is the node's own bytes.
    ByamlIter(const uint8_t* data_, const uint8_t* root_, uint32_t size_) : data(data_), root(root_), size(size_) {}
    // 0x003C7A20: over the file of `size_` bytes at `file`, its node the root; nothing when the file is null or its
    // header is not one the reader takes (0x0032465C). A root past the file's end is no node.
    ByamlIter(const uint8_t* file, uint32_t size_);
    explicit ByamlIter(const uint8_t* file) = delete;   // the reader must know where the file ends

    // 0x0032465C: the magic "YB", version 1, and the two string tables and the root in order.
    static bool isValidHeader(const uint8_t* file, uint32_t size);
    // 0x0032473C: a string table (type 0xC2), `at` bytes into the file, whose strings follow its offsets in order, each
    // ended by a zero, sorted.
    static bool isValidStringTable(const uint8_t* file, uint32_t size, uint32_t at);

    // 0x0056128C: an array's or a hash's entries; 0 for any other node.
    int32_t getSize() const;
    // 0x005611C0: entry `index` of an array or a hash.
    bool getByIndex(ByamlData* out, int32_t index) const;
    // 0x00560FDC: the hash's entry under `key`.
    bool getByKey(ByamlData* out, const char* key) const;
    // 0x00560EF8 and 0x005610A8: the iterator over the entry under `key` or at `index` (an array, a hash, or null:
    // the file with no node); false and nothing for any other.
    bool tryGetIterByKey(ByamlIter* out, const char* key) const;
    bool tryGetIterByIndex(ByamlIter* out, int32_t index) const;
    // 0x00560FA0: entry `index` when it is an int.
    bool tryGetIntByIndex(int32_t* out, int32_t index) const;
    // 0x0056122C: entry `index` when it is a string, from the file's string table.
    bool tryGetStringByIndex(const char** out, int32_t index) const;
    // 0x00560E74, 0x00560EB0 and 0x00560F64: the entry under `key` when it is an int (0xD1), a bool (0xD0, any word
    // but 0 is true) or a float (0xD2, its word as the float's bits).
    bool tryGetIntByKey(int32_t* out, const char* key) const;
    bool tryGetBoolByKey(bool* out, const char* key) const;
    bool tryGetFloatByKey(float* out, const char* key) const;
    // 0x00561060: entry `index` when it is a bool.
    bool tryGetBoolByIndex(bool* out, int32_t index) const;
    // 0x00561114: the entry under `key` when it is a string; a null entry (0xFF) answers false as any other type does.
    bool tryGetStringByKey(const char** out, const char* key) const;
    // 0x00561184: entry `index` when it is a float (0xD2), its word as the float's bits.
    bool tryGetFloatByIndex(float* out, int32_t index) const;

    const uint8_t* data = nullptr;   // +0x00: the file
    const uint8_t* root = nullptr;   // +0x04: the node
    uint32_t size = 0;               // ours, not the original's: the file's bytes
};

}  // namespace albw
