// A .bch file's header and relocation, decompiled by hand into native objects (docs/bch.md).
#include "game/graphics/bch_file.h"

#include "game/common/not_ported.h"

namespace albw {
namespace display {

namespace {

uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }

constexpr uint32_t kBchMagic = 0x00484342;   // "BCH\0"

// The section each type's word is relative to (the table at 0x003FCEFC): 0 to 3 their own, 4 to 8 the data, 9 to 13
// the data's extension, 14 and up the contents.
uint8_t baseOf(uint8_t type) {
    static const uint8_t kBase[14] = {0, 1, 2, 2, 3, 3, 3, 3, 3, 4, 4, 4, 4, 4};
    return type < 14 ? kBase[type] : 0;
}

}  // namespace

// 0x003FCE5C. For each word of the table: its top three bits name the section the word to rewrite is in, the next
// four its type, the rest its offset (in words, except for type 1's: in bytes). The word read there is an offset into
// the type's section; it becomes that place, in the type's form (bch_file.h). The commands' words are read where the
// commands were read, when they moved. While the header's bit 2 is clear, the places of types 5 to 8 and 10 to 13 are
// listed in block A, each at the next word, and the header's +0x42 says how many there must be. The original also
// works out VRAM's physical address (0x00600660, 0x001139F8) for those forms, which only the GPU reads.
BchRelocateResult relocateBch(std::vector<BchRelocation>& relocations, std::vector<BchRef>& appended,
                              const BchPlace* s, const uint8_t* file, uint32_t fileSize, uint32_t count,
                              BchCursors& cursors) {
    const bool keepList = (file[0x40] & 4) == 0;
    BchRelocateResult result;
    result.listStart = cursors.a;
    uint32_t listed = 0;
    const uint8_t* table = s[kBchRelocations].host;
    for (uint32_t i = 0; i < count; ++i) {
        // FIX (A): a table or a word to rewrite outside the file, or in a part that is not the file's (the loader's
        // blocks, a part moved to VRAM), is read or written where the PC has nothing of the original's (docs/fixes.md).
        if (!table || uint64_t(table - file) + 4 * uint64_t(i) + 4 > fileSize)
            originalFaults(0x003FCEB0, "a relocation table past the end of the file");
        const uint32_t word = le32(table + 4 * i);
        const uint8_t section = uint8_t(word >> 29);
        const uint8_t type = uint8_t((word >> 25) & 0xF);
        uint32_t offset = word & 0x1FFFFFF;
        if (type != 1)
            offset <<= 2;
        const BchPlace& where = (section == kBchCommands && s[kBchCommandsRead].isSet()) ? s[kBchCommandsRead]
                                                                                        : s[section];
        const uint8_t* at = where.host;
        if (!at || at < file || uint64_t(at - file) + offset + 4 > fileSize)
            originalFaults(0x003FCEF0, "a relocated word outside the file as read");
        const uint32_t old = le32(at + offset);
        if (type == 15) {
            result.error |= 0x80000080;
            continue;
        }
        BchRelocation r;
        r.at = {section, offset};
        r.type = type;
        if (type != 14)
            r.to = {baseOf(type), old};
        relocations.push_back(r);
        const bool listedType = (type >= 5 && type <= 8) || (type >= 10 && type <= 13);
        if (listedType && keepList) {
            if (!cursors.a.isSet())
                originalFaults(0x003FD060, "no block A: the relocation's list is written through null");
            const uint32_t aligned = ((cursors.a.address3ds + cursors.aUsed + 3) & ~3u) - cursors.a.address3ds;
            if (uint64_t(aligned) + 4 > cursors.aSize)
                originalFaults(0x003FD060, "the relocation's list past the end of block A");
            cursors.aUsed = aligned + 4;
            appended.push_back(r.to);
            ++listed;
        }
    }
    if (keepList && fileSize < 0x44)
        originalFaults(0x003FD094, "a .bch file that ends before its count: read past its end");
    if (keepList && le16(file + 0x42) != listed)
        result.error |= 0x80000080;
    return result;
}

// 0x003FCCF8, up to its call of 0x003FC8DC.
int32_t prepareBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* s, BchCursors& cursors) {
    uint32_t error = 0;
    if ((s[kBchCommands].address3ds & 0xF) || (s[kBchData].address3ds & 0x7F) ||
        (s[kBchDataExt].address3ds & 0x7F) || (s[kBchBlockA].address3ds & 3) || (s[kBchBlockB].address3ds & 0xF))
        error = 0x80000020;
    if (le32(file) != kBchMagic)
        error |= 0x80000040;
    if (file[4] > 0x21)
        error |= 0x80000002;
    if (file[5] < 0x21)
        error |= 0x80000004;
    // FIX (A): the flags byte of a file that ends before it is read past the file; with a check failed already it
    // only adds a bit to an error the loader ignores, and is left out (docs/fixes.md).
    if (fileSize > 0x40) {
        if (file[0x40] & 2)
            error |= 0x80000008;
    } else if (int32_t(error) >= 0) {
        originalFaults(0x003FCD78, "a .bch file that ends before its flags: read past its end");
    }
    if (int32_t(error) < 0)
        return int32_t(error);
    cursors = BchCursors();
    cursors.a = s[kBchBlockA];
    cursors.aSize = le32(file + 0x38);
    cursors.b = s[kBchBlockBHeap].isSet() ? s[kBchBlockBHeap] : s[kBchBlockB];
    cursors.bSize = le32(file + 0x3C);
    std::vector<BchRelocation> relocations;
    std::vector<BchRef> appended;
    const BchRelocateResult r = relocateBch(relocations, appended, s, file, fileSize, le32(file + 0x34) >> 2, cursors);
    if (h3d) {
        h3d->relocations = std::move(relocations);
        h3d->appended = std::move(appended);
    }
    if (int32_t(r.error) < 0)
        return int32_t(r.error | error);
    if (!h3d)
        originalFaults(0x003FCE14, "no prepared file: its places are written through null");
    for (uint32_t i = 0; i < kBchSectionCount; ++i)
        h3d->sections[i] = s[i];
    h3d->appendStart = r.listStart;
    h3d->header = file;
    h3d->contents = s[kBchContents];
    h3d->filled = true;
    return int32_t(error);
}

// 0x003FCCF8
int32_t setUpBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* s) {
    BchCursors cursors;
    const int32_t error = prepareBch(h3d, file, fileSize, s, cursors);
    if (error < 0)
        return error;
    notPorted(0x003FC8DC);   // the shader set-up (h3d, the cursors, block B), then the header's bit 1 is set
}

}  // namespace display
}  // namespace albw
