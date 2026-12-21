// The layout system's own SARC reader (0x1C bytes; constructor 0x003FDD44), which the layout archives' accessor keeps at
// its +0x04 and the archive resource's create_ makes on its stack to walk the files (docs/startup-world.md, "Start-up
// F2"). It reads the archive in place, little-endian only. The binary has no type names; NintendoWare's layout library
// calls this part ArcExtractor, and these names follow it.
#ifndef ALBW_GAME_LAYOUT_ARC_EXTRACTOR_H
#define ALBW_GAME_LAYOUT_ARC_EXTRACTOR_H

#include <cstdint>

namespace nw {
namespace lyt {

// Where a file's bytes are, past the start of the archive's data (0x003FD944's third argument): start, then size.
struct FileRange {
    uint32_t start = 0;   // +0x00
    uint32_t size = 0;    // +0x04
};

// A file's name as the walk gives it: 256 bytes.
using EntryName = char[0x100];

// A pointer the original makes from the archive's data start plus a file's start: null, or an offset from the
// archive's start. `outside`: the data's start was never set (prepare refused the archive), so the pointer is the
// file's start itself, which no memory of ours holds.
struct DataRef {
    bool null = true;
    bool outside = false;
    uint64_t offset = 0;
};

class ArcExtractor {
public:
    ArcExtractor() = default;   // 0x003FDD44

    // 0x003FD9B4: the archive's tables found in `archive`: false when they are not a little-endian SARC's of version
    // 0x100 (each part is kept as it is found, so a refused archive leaves some set). `size` is ours: the bytes the
    // archive has, past which a read stops (FIX (A)).
    bool prepare(const uint8_t* archive_, uint32_t size);
    // 0x003FDB08: the entry of the file at `path` (its hash searched for, then each entry of that hash compared by
    // name), or -1. A path whose hash is found but whose name is not gives the entry count.
    int32_t findEntry(const char* path) const;
    // 0x003FD944: where entry `entry`'s bytes are and their place into `range` (when given); null for an entry past the
    // table or one that ends before it starts.
    DataRef fileData(int32_t entry, FileRange* range) const;
    // `n` bytes at `extra` past `data`; FIX (A): a read outside the archive stops at `reader`, where the original reads on.
    const uint8_t* read(const DataRef& data, int64_t extra, uint32_t n, uint32_t reader) const;
    // 0x003FDC34: up to `max` names of the files from `*handle` on into `names` (an entry with no name gets its hash in
    // hexadecimal), `*handle` moved past them; how many.
    int32_t readEntries(int32_t* handle, EntryName* names, int32_t max) const;
    // 0x003FDD6C: the entry count and table let go.
    void clearEntries() {
        entryCount = 0;
        entriesOffset = 0;
    }

    // The archive's 3DS address plus `offset`, as the original keeps its pointers.
    uint32_t address3ds(uint32_t offset) const;

    const uint8_t* archive = nullptr;   // +0x00
    bool fatSet = false;                // +0x04: archive + 0x14 (SFAT) when set, else 0
    uint32_t namesOffset = 0;           // +0x08: the names past SFNT's header (0: not set)
    int32_t entryCount = 0;             // +0x0C
    uint32_t entriesOffset = 0;         // +0x10: the entries, 16 bytes each (0: not set)
    bool dataSet = false;               // +0x14: archive + the header's data offset when set, else 0
    uint32_t dataOffset = 0;
    uint8_t endian = 1;                 // +0x18: 1 little, 0 big
    uint32_t archiveSize = 0;           // ours: the bytes the archive has (FIX (A))

    // `n` bytes at `offset` in the archive; FIX (A): a read past the archive's end stops where the original reads on.
    const uint8_t* bytes(uint64_t offset, uint32_t n, uint32_t reader) const;

private:
    // Whether the four bytes at `offset` are `magic`, as 0x0011629C compares them.
    bool magicAt(uint64_t offset, const char* magic, uint32_t reader) const;
    // The name at word `name` of the names' table, after the bound check against the data's start: null when the check
    // refuses it. FIX (A): with no table (the original's null), a name it lets through stops at `reader`.
    const char* nameAt(uint32_t name, uint32_t reader) const;
    // The entry `index` names when it is below the count, else the first, as the original's array read gives.
    const uint8_t* entryOrFirst(uint32_t index, uint32_t reader) const;
};

// What the walk and the lookups copy a name with: the first byte (even a 0), then each next byte while it is not 0 and
// fewer than `room` - 1 are copied, then a 0. The 0x40-byte root (0x003FF1AC), the 0x80-byte font name (0x003FDE18)
// and the 0x100-byte entry name (0x003FDC34) are each this loop. `textEnd` is where the text's memory ends (null: a
// text of ours, which ends at its 0). FIX (A): a read past `textEnd`, or past the 0 of an empty text of ours, stops at
// `reader` where the original reads on. Returns how many bytes were copied before the 0.
uint32_t copyName(char* out, const char* text, uint32_t room, const char* textEnd, uint32_t reader);

}  // namespace lyt
}  // namespace nw

#endif
