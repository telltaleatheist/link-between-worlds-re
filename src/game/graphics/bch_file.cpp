// A .bch file's header and relocation, decompiled by hand into native objects (docs/bch.md).
#include "game/graphics/bch_file.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"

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

namespace {

// A relocated pointer word of the file (the word at `at`, as 0x003FCE5C left it): where it points (a part and an
// offset, the commands as read for type 3 once they moved), the host bytes there and how many bytes of the part
// follow them. FIX (A): a word the relocation didn't make an address in main memory (not in the table, a GPU form, a
// part in VRAM, past its part) is used by the original as an address the PC has nothing of (docs/fixes.md).
struct BchTarget {
    BchRef ref;
    const uint8_t* host = nullptr;
    uint32_t room = 0;
};
BchTarget follow(const H3dResource& h, BchRef at, uint32_t faultAt) {
    const BchRelocation* found = nullptr;
    for (const BchRelocation& r : h.relocations)   // a word the table names twice keeps its last
        if (r.at.section == at.section && r.at.offset == at.offset)
            found = &r;
    if (!found || !(found->type <= 4 || found->type == 9))
        originalFaults(faultAt, "a pointer of the file the relocation didn't make an address");
    BchTarget t;
    t.ref = found->to;
    uint8_t section = found->to.section;
    if (found->type == 3 && h.sections[kBchCommandsRead].isSet())
        section = kBchCommandsRead;
    const BchPlace& place = h.sections[section];
    const uint32_t size = le32(h.header + 0x20 + 4 * (section == kBchCommandsRead ? kBchCommands : section));
    if (!place.host || found->to.offset > size)
        originalFaults(faultAt, "a pointer of the file to a part the PC doesn't hold");
    t.host = place.host + found->to.offset;
    t.room = size - found->to.offset;
    return t;
}

const char* const kSlotNames[7] = {"TexMtx0", "TexMtx1", "TexMtx2", "TexTran",   // 0x003FCCC0
                                   "TexcMap", "MatAmbi", "MatDiff"};

// The zero words 0x003FC8DC puts after a list so that, with 0x003CC030's two, its length is a multiple of 16 bytes.
uint32_t* padCommands(uint32_t* out, uint32_t* start) {
    const uint32_t bytes = (uint32_t(out - start) * 4 & ~3u) + 8;
    if (bytes & 0xF)
        for (uint32_t k = 4 - ((bytes >> 2) & 3); k; --k)
            *out++ = 0;
    return out;
}

}  // namespace

// 0x003FC8DC. For each record (0x28 bytes read: +0 its binary, +4 the binary's size, 0 for none, +0x20 and +0x22 the
// vertex and geometry shader), in block A from its cursor (each aligned to 4) the object and setUp's work buffer, the
// object set up and its uniforms found; in block B from its cursor the three lists, each padded and ended by
// 0x003CC030. The record takes the lists and the object; the lists' addresses are moved from block B's heap block
// to block B when it is in VRAM. Block B's cursor is left after the last list.
void setUpShaders(H3dResource& h3d, BchCursors& cursors) {
    const BchPlace& contents = h3d.contents;
    if (!contents.host)
        originalFaults(0x003FC8F0, "no contents: its shader list is read through null");
    const uint32_t contentsSize = le32(h3d.header + 0x20);
    if (contentsSize < 0x1E)
        originalFaults(0x003FC8F4, "contents ending before their shader list: read past them");
    const uint32_t count = le16(contents.host + 0x1C);
    if (count == 0)
        return;
    const BchTarget list = follow(h3d, {kBchContents, 0x18}, 0x003FC8F0);
    if (uint64_t(count) * 4 > list.room)
        originalFaults(0x003FC908, "a shader list past the end of its part");
    for (uint32_t k = 0; k < count; ++k) {
        const BchTarget rec = follow(h3d, {list.ref.section, list.ref.offset + 4 * k}, 0x003FC908);
        if (rec.room < 0x28)
            originalFaults(0x003FC90C, "a shader record past the end of its part");
        if (le32(rec.host + 4) == 0)
            continue;
        // FIX (A): block A's and block B's room are the header's +0x38 and +0x3C; past them the original writes
        // into whatever follows them in its heap (docs/fixes.md).
        if (!cursors.a.host)
            originalFaults(0x00561978, "no block A: the shader object is written through null");
        const uint32_t objectAt = ((cursors.a.address3ds + cursors.aUsed + 3) & ~3u) - cursors.a.address3ds;
        if (uint64_t(objectAt) + BchShaderObject::k3dsSize > cursors.aSize)
            originalFaults(0x003FC938, "no room in block A for a shader object");
        cursors.aUsed = objectAt + BchShaderObject::k3dsSize;
        h3d.objects.emplace_back();   // 0x003CB558, 0x003CBE60 for the first three slots, the last four as made
        BchShaderObject& object = h3d.objects.back();
        nn::gr::Shader& shader = object.shader;

        const BchTarget binary = follow(h3d, {rec.ref.section, rec.ref.offset}, 0x003FC9B8);
        const uint32_t bytes = shader.workBytes(binary.host, binary.room);
        const uint32_t workAt = ((cursors.a.address3ds + cursors.aUsed + 3) & ~3u) - cursors.a.address3ds;
        if (bytes == 0)
            originalFaults(0x003FC9E4, "a shader with no work buffer: setUp writes through null");
        if (uint64_t(workAt) + bytes > cursors.aSize)
            originalFaults(0x003FC9E0, "no room in block A for a shader's work buffer");
        cursors.aUsed = workAt + bytes;
        const int32_t vertex = int16_t(le16(rec.host + 0x20));
        const int32_t geometry = int16_t(le16(rec.host + 0x22));
        // Aligned to 4: workAt is rounded to 4 on the 3DS address, which is a multiple of 4 here (prepareBch fails
        // on an unaligned block A, 0x003FCD38), and a host block starts max_align_t-aligned (sead::Heap::tryAlloc).
        shader.setUp(binary.host, binary.room, vertex, geometry,
                     reinterpret_cast<uint32_t*>(cursors.a.host + workAt), (cursors.aSize - workAt) / 4);
        if (geometry != -1)
            shader.mA0 = 3;
        for (int i = 0; i < 7; ++i)
            findUniform(shader, object.slots[i], kSlotNames[i]);   // 0x005616A0 (a vertex shader it lacks stops there)
        // FIX (A): a geometry shader the binary doesn't have: the lists read its constants' length and commands from
        // past the tables' written entries and copy that many words (docs/fixes.md).
        if (geometry < -1 || geometry >= shader.count)
            originalFaults(0x00561468, "a shader record naming a geometry shader its binary doesn't have");

        if (!cursors.b.host)
            originalFaults(0x005613F0, "no block B: the shader's commands are written through null");
        BchShaderSetUp setUp;
        setUp.record = rec.ref;
        setUp.object = &object;
        setUp.objectAt = objectAt;
        setUp.binary = binary.host;
        for (int list = 0; list < 3; ++list) {
            const uint64_t body = list == 0 ? shader.fullCommandWords() : shader.shaderCommandWords(list == 2);
            const uint64_t padded = ((body * 4 + 8) & 0xF) ? 4 - (((body * 4 + 8) >> 2) & 3) : 0;
            const uint64_t words = body + padded + 2;   // the padding and 0x003CC030's two
            if (cursors.bUsed + 4 * words > cursors.bSize)
                originalFaults(0x005613F0, "no room in block B for a shader's commands");
            // Aligned to 4: bUsed starts at 0 and grows only by whole words, and a host block starts
            // max_align_t-aligned (sead::Heap::tryAlloc).
            uint32_t* const start = reinterpret_cast<uint32_t*>(cursors.b.host + cursors.bUsed);
            uint32_t* end = list == 0 ? shader.writeFullCommands(start) : shader.writeShaderCommands(start, list == 2);
            end = endCommands(padCommands(end, start), true);   // 0x003CC030
            setUp.start[list] = cursors.bUsed;
            setUp.words[list] = uint32_t(end - start);
            cursors.bUsed += 4 * setUp.words[list];
        }
        h3d.shaders.push_back(setUp);
    }
}

// 0x003FCCF8
int32_t setUpBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* s) {
    BchCursors cursors;
    const int32_t error = prepareBch(h3d, file, fileSize, s, cursors);
    if (error < 0)
        return error;
    setUpShaders(*h3d, cursors);
    file[0x40] |= 2;   // the file is prepared
    return error;
}

}  // namespace display
}  // namespace albw
