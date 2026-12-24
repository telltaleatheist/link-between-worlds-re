// A .bch file's header and relocation, decompiled by hand into native objects (docs/bch.md).
#include "game/graphics/bch_file.h"

#include <algorithm>
#include <cstring>
#include <map>

#include "game/common/not_ported.h"
#include "game/graphics/display.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/viewport.h"
#include "game/sdk/gr_texture.h"
#include "game/sdk/gx.h"
#include "crt/arm_float.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"
#include "platform/gfx/record/file_lists.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;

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

namespace {

uint64_t placeOf(BchRef r) { return uint64_t(r.section) << 32 | r.offset; }

// Ours: the order relocationAt looks words up in (an animation reads hundreds of them each frame).
void sortRelocations(H3dResource& h) {
    std::vector<uint32_t>& order = h.relocationsByPlace;
    order.resize(h.relocations.size());
    for (uint32_t i = 0; i < order.size(); ++i)
        order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        return placeOf(h.relocations[a].at) < placeOf(h.relocations[b].at);
    });
}

}  // namespace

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
        sortRelocations(*h3d);
        h3d->given.clear();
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

// The place `to` in `h`'s file, its bytes held at `place` (one of the file's parts, or the commands as read).
BchTarget placeAt(const H3dResource& h, uint8_t place, BchRef to, uint32_t faultAt) {
    const BchPlace& p = h.sections[place];
    if (!h.header || place > kBchCommandsRead)
        originalFaults(faultAt, "a pointer of the file to a part the PC doesn't hold");
    const uint32_t size = le32(h.header + 0x20 + 4 * (place == kBchCommandsRead ? kBchCommands : place));
    if (!p.host || to.offset > size)
        originalFaults(faultAt, "a pointer of the file to a part the PC doesn't hold");
    BchTarget t;
    t.ref = to;
    t.host = p.host + to.offset;
    t.room = size - to.offset;
    t.file = &h;
    t.place = place;
    return t;
}

const BchRelocation* relocationAt(const H3dResource& h, BchRef at) {
    const BchRelocation* found = nullptr;
    if (h.relocationsByPlace.size() == h.relocations.size()) {
        const auto after = std::upper_bound(
            h.relocationsByPlace.begin(), h.relocationsByPlace.end(), placeOf(at),
            [&](uint64_t place, uint32_t i) { return place < placeOf(h.relocations[i].at); });
        if (after == h.relocationsByPlace.begin())
            return nullptr;
        found = &h.relocations[after[-1]];
        return placeOf(found->at) == placeOf(at) ? found : nullptr;
    }
    for (const BchRelocation& r : h.relocations)   // a word the table names twice keeps its last
        if (r.at.section == at.section && r.at.offset == at.offset)
            found = &r;
    return found;
}

BchTarget follow(const H3dResource& h, BchRef at, uint32_t faultAt) {
    const BchRelocation* found = relocationAt(h, at);
    if (!found || !(found->type <= 4 || found->type == 9))
        originalFaults(faultAt, "a pointer of the file the relocation didn't make an address");
    uint8_t place = found->to.section;
    if (found->type == 3 && h.sections[kBchCommandsRead].isSet())
        place = kBchCommandsRead;
    return placeAt(h, place, found->to, faultAt);
}

const char* const kSlotNames[7] = {"TexMtx0", "TexMtx1", "TexMtx2", "TexTran",   // 0x003FCCC0
                                   "TexcMap", "MatAmbi", "MatDiff"};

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
            albw_gfx::record::tell_list_begins();
            uint32_t* end = list == 0 ? shader.writeFullCommands(start) : shader.writeShaderCommands(start, list == 2);
            end = endCommands(padCommands(end, start), true);   // 0x003CC030
            const BchPlace& called = h3d.sections[kBchBlockB];   // where the GPU finds it: block B may go there from the heap
            albw_gfx::record::tell_list_ends((called.isSet() ? called : cursors.b).address3ds + cursors.bUsed);
            setUp.start[list] = cursors.bUsed;
            setUp.words[list] = uint32_t(end - start);
            cursors.bUsed += 4 * setUp.words[list];
        }
        // A file set up a second time (BchResource::leaveVram) has the record's words written again: in place, as the
        // uniform records name it.
        const auto known = std::find_if(h3d.shaders.begin(), h3d.shaders.end(), [&](const BchShaderSetUp& su) {
            return su.record.section == rec.ref.section && su.record.offset == rec.ref.offset;
        });
        if (known != h3d.shaders.end())
            *known = setUp;
        else
            h3d.shaders.push_back(setUp);
    }
}

namespace {

// Our renderer told what the file's own lists do (docs/draw-record.md, "The lists in the model files"): they are read the first time, and told
// again when its parts have moved.
void tellLists(H3dResource& h, const uint8_t* file, uint32_t fileSize) {
    namespace record = albw_gfx::record;
    if (!record::told)
        return;
    if (!h.lists)
        h.lists = record::read_file_lists(file, fileSize);
    if (h.lists)
        record::tell_file_lists(*h.lists, {h.sections[kBchCommands].address3ds, nn::gx::virtualToPhysical(h.sections[kBchData].address3ds),
                                           nn::gx::virtualToPhysical(h.sections[kBchDataExt].address3ds)});
}

}  // namespace

// 0x003FCCF8
int32_t setUpBch(H3dResource* h3d, uint8_t* file, uint32_t fileSize, const BchPlace* s) {
    BchCursors cursors;
    const int32_t error = prepareBch(h3d, file, fileSize, s, cursors);
    if (error < 0)
        return error;
    setUpShaders(*h3d, cursors);
    tellLists(*h3d, file, fileSize);
    file[0x40] |= 2;   // the file is prepared
    return error;
}

namespace {

void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = uint8_t(v >> 8 * i);
}

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

const BchBinding* boundAt(const H3dResource& h, BchRef at) {
    const BchBinding* found = nullptr;
    for (const BchBinding& b : h.bindings)
        if (b.at.section == at.section && b.at.offset == at.offset)
            found = &b;
    return found;
}

// Whether the word at `at` is not 0 as the original reads it: what 0x003FC460 wrote there, else a relocated word (an
// address: the part's address and the offset), else the file's own word. FIX (A): a word in a GPU form, or past its
// part, is read by the original where the PC has nothing of it (docs/fixes.md).
bool isSet(const H3dResource& h, BchRef at, uint32_t faultAt) {
    if (const BchBinding* b = boundAt(h, at))
        return b->file != nullptr;
    if (const BchRelocation* r = relocationAt(h, at)) {
        if (!(r->type <= 4 || r->type == 9))
            originalFaults(faultAt, "a pointer of the file the relocation made a GPU form");
        uint8_t place = r->to.section;
        if (r->type == 3 && h.sections[kBchCommandsRead].isSet())
            place = kBchCommandsRead;
        return h.sections[place].address3ds + r->to.offset != 0;
    }
    const uint8_t place =
        at.section == kBchCommands && h.sections[kBchCommandsRead].isSet() ? kBchCommandsRead : at.section;
    const BchTarget w = placeAt(h, place, at, faultAt);
    if (w.room < 4)
        originalFaults(faultAt, "a word of the file past the end of its part");
    return le32(w.host) != 0;
}

// Where the word at `at` points: what 0x003FC460 wrote there, else the relocated word's place (follow).
BchTarget target(const H3dResource& h, BchRef at, uint32_t faultAt) {
    if (const BchBinding* b = boundAt(h, at)) {
        if (!b->file)
            originalFaults(faultAt, "a pointer the material set-up left 0, read through");
        return placeAt(*b->file, b->place, b->to, faultAt);
    }
    return follow(h, at, faultAt);
}

// The word at `word` (in `from`) stored into `h`'s word at `at`, as the original copies it: its place, or 0. FIX (A):
// a word the relocation didn't make an address is copied by the original as a number that names nothing on the PC
// (docs/fixes.md).
void bindTo(H3dResource& h, BchRef at, const H3dResource& from, BchRef word, uint32_t faultAt) {
    BchBinding b;
    b.at = at;
    if (const BchBinding* x = boundAt(from, word)) {
        b.file = x->file;
        b.to = x->to;
        b.place = x->place;
    } else if (isSet(from, word, faultAt)) {
        const BchTarget t = follow(from, word, faultAt);
        b.file = t.file;
        b.to = t.ref;
        b.place = t.place;
    }
    h.bindings.push_back(b);
}

// Entry `i` of the contents' list whose pointer is at `listAt` (in `from`) stored into `h`'s word at `at`.
void bindEntry(H3dResource& h, BchRef at, const H3dResource& from, uint32_t listAt, uint32_t i, uint32_t faultAt) {
    const BchTarget list = follow(from, {kBchContents, listAt}, faultAt);
    if (uint64_t(i) * 4 + 4 > list.room)
        originalFaults(faultAt, "a section's entry past the end of its list's part");
    bindTo(h, at, from, plus(list.ref, 4 * i), faultAt);
}

// The name the word at `at` points to, and its length (0x00103CBC, strlen). FIX (A): one with no end in its part is
// read by the original on into whatever follows it (docs/fixes.md).
struct Name {
    const char* text;
    uint32_t length;
    bool operator==(const Name& o) const {   // 0x0010FBAC (strcmp), of which only 0 is used
        return length == o.length && std::memcmp(text, o.text, length) == 0;
    }
};
Name nameAt(const H3dResource& h, BchRef at, uint32_t faultAt) {
    const BchTarget t = target(h, at, faultAt);
    const void* end = std::memchr(t.host, 0, t.room);
    if (!end)
        originalFaults(faultAt, "a name with no end in its part");
    return {reinterpret_cast<const char*>(t.host), uint32_t(static_cast<const uint8_t*>(end) - t.host)};
}

// 0x003FC354: the texture units' commands (0x00563710 with its clear, padded, then 0x003CC030's two) written over the
// material's command list (its pointer at `listAt`, its length in words after it). When the commands moved to VRAM
// they are written where the commands were read, and the length is left as it was; else the length is set too.
// FIX (A): a list that is not a relocated pointer into the commands (when they moved), or that runs past its part,
// is written by the original where the PC has nothing of it (docs/fixes.md).
void writeTextureList(H3dResource& h, BchRef listAt, const nn::gr::UnitSet& set, const BchPlace& commandsRead,
                      const BchPlace& commands) {
    uint32_t words[nn::gr::kTextureCommandWords + 5];
    albw_gfx::record::tell_list_begins();
    uint32_t* end = nn::gr::writeTextureCommands(set, words, true);   // 0x00563710
    end = endCommands(padCommands(end, words), true);                  // 0x003CC030
    const uint32_t n = uint32_t(end - words);
    const bool moved = commandsRead.isSet() && commands.isSet();
    BchTarget list;
    if (moved) {
        const BchRelocation* r = relocationAt(h, listAt);
        if (!r || r->type != 2)
            originalFaults(0x003FC378, "a material's command list not in the commands, while they are in VRAM");
        list = placeAt(h, kBchCommandsRead, r->to, 0x003FC388);
    } else {
        list = target(h, listAt, 0x003FC3B4);
    }
    if (uint64_t(n) * 4 > list.room)
        originalFaults(0x003FC3BC, "a material's texture commands past the end of their part");
    for (uint32_t k = 0; k < n; ++k)
        put32(list.host + 4 * k, words[k]);
    albw_gfx::record::tell_list_ends(h.sections[moved ? uint8_t(kBchCommands) : list.place].address3ds + list.ref.offset);   // where the GPU finds it
    if (!moved)   // the list's pointer is stored back as it was
        put32(placeAt(h, listAt.section, listAt, 0x003FC454).host + 4, n);
    BchTextureList written;
    written.at = listAt;
    written.place = list.place;
    written.offset = list.ref.offset;
    written.words = n;
    written.lengthSet = !moved;
    h.textureLists.push_back(written);
}

}  // namespace

bool bchIsSet(const H3dResource& h, BchRef at, uint32_t faultAt) { return isSet(h, at, faultAt); }

BchTarget bchTarget(const H3dResource& h, BchRef at, uint32_t faultAt) { return target(h, at, faultAt); }

const char* bchName(const H3dResource& h, BchRef at, uint32_t& length, uint32_t faultAt) {
    const Name n = nameAt(h, at, faultAt);
    length = n.length;
    return n.text;
}

uint32_t bchWordValue(const H3dResource& h, BchRef at, uint32_t faultAt) {
    const BchBinding* bound = nullptr;
    for (const BchBinding& b : h.bindings)
        if (b.at.section == at.section && b.at.offset == at.offset)
            bound = &b;
    if (bound)
        return bound->file ? bound->file->sections[bound->place].address3ds + bound->to.offset : 0;
    const BchRelocation* moved = nullptr;
    for (const BchRelocation& r : h.relocations)
        if (r.at.section == at.section && r.at.offset == at.offset)
            moved = &r;
    if (moved) {
        if (moved->type > 4 && moved->type != 9)
            originalFaults(faultAt, "a word of the file in a GPU form, read as a number");
        const BchPlace& base = (moved->type == 3 && h.sections[kBchCommandsRead].isSet())
                                   ? h.sections[kBchCommandsRead] : h.sections[moved->to.section];
        return base.address3ds + moved->to.offset;
    }
    return le32(bchBytes(h, at, 4, faultAt));
}

const uint8_t* bchBytes(const H3dResource& h, BchRef at, uint32_t bytes, uint32_t faultAt) {
    const uint8_t place =
        at.section == kBchCommands && h.sections[kBchCommandsRead].isSet() ? kBchCommandsRead : at.section;
    const BchTarget w = placeAt(h, place, at, faultAt);
    if (w.room < bytes)
        originalFaults(faultAt, "bytes of the file past the end of their part");
    return w.host;
}

// 0x00564ABC. The tree's nodes (12 bytes: a bit's number, the left and right nodes' numbers, a name) are walked from
// node 0's left while the bit numbers fall, by the name's bit (0 past its end); the entry is the node's number less
// one, when the node's name is the one looked for. The bit numbers fall at each step, so the walk ends.
uint16_t findName(const H3dResource& h, uint32_t countAt, const char* name, uint32_t length) {
    // FIX (A): no contents, or contents ending before the section's words, are read where the PC has nothing of them
    // (docs/fixes.md).
    if (!h.contents.host || !h.header)
        originalFaults(0x00564AC0, "no contents: a section's name tree is read through null");
    if (le32(h.header + 0x20) < countAt + 8)
        originalFaults(0x00564AC0, "contents ending before a section's name tree: read past them");
    return findName(h, BchRef{kBchContents, countAt}, name, length);
}

uint16_t findName(const H3dResource& h, BchRef countAt, const char* name, uint32_t length) {
    const uint8_t* const count = bchBytes(h, countAt, 8, 0x00564AC0);
    const BchTarget tree = follow(h, plus(countAt, 4), 0x00564ACC);
    auto node = [&](uint32_t k) {
        if (uint64_t(k) * 12 + 12 > tree.room)
            originalFaults(0x00564AE4, "a name tree's node past the end of its part");
        return tree.host + 12 * k;
    };
    const uint8_t* const root = node(0);
    uint32_t k = le16(root + 4);
    if (le16(count) == 0)
        return 0xFFFF;
    const uint8_t* p = node(k);
    if (le32(root) > le32(p)) {
        for (;;) {
            const uint32_t bit = le32(p);
            const uint32_t byte = bit >> 3;
            const bool right = byte < length && (uint8_t(name[byte]) >> (bit & 7) & 1);
            k = le16(p + (right ? 6 : 4));
            const uint8_t* const next = node(k);
            const bool falls = bit > le32(next);
            p = next;
            if (!falls)
                break;
        }
    }
    const BchRef word = plus(tree.ref, 12 * k + 8);
    if (!isSet(h, word, 0x00564B48))
        return 0xFFFF;
    if (!(nameAt(h, word, 0x00564B50) == Name{name, length}))
        return 0xFFFF;
    return uint16_t(k - 1);
}

BchRef bchEntryAt(const H3dResource& h, uint32_t listAt, uint32_t i, uint32_t faultAt) {
    const BchTarget list = follow(h, {kBchContents, listAt}, faultAt);
    if (uint64_t(i) * 4 + 4 > list.room)
        originalFaults(faultAt, "an entry past the end of its list's part");
    return plus(list.ref, 4 * i);
}

// 0x003FC460. Each material (0x2C bytes) is read: +0x00 its parameters (+0x08 the shader, +0x104 its name; +0x8C to
// +0xA0 six LUT entries, +0xD4 to +0xE8 their tables' names, +0xEC to +0x100 the entries' names), +0x04 to +0x0C its
// three textures, +0x10 its command list and length, +0x18 its three texture mappers (0x10 bytes each), +0x1C to
// +0x24 the textures' names. A shader, LUT table or texture is the entry of the name's number in the contents'
// shaders (+0x18), LUTs (+0x30) or textures (+0x24); a LUT entry the first of the table's (0x10 bytes each, their
// name at +0x0C) with the name, else 0. Each texture there is put in its unit of a set (0x003CD3DC): its format
// (+0x18) and levels (+0x19, less one) and its mapper's bytes.
uint32_t bindMaterials(H3dResource& h, BchRef modelAt, const H3dResource* names, const BchPlace& commandsRead,
                       const BchPlace& commands) {
    // FIX (A) throughout: records past their parts, and a file to look names up in that is missing, are read where
    // the PC has nothing of them (docs/fixes.md).
    auto lookIn = [&](uint32_t faultAt) -> const H3dResource& {
        if (!names)
            originalFaults(faultAt, "no file to look a material's names up in: its contents are read through null");
        return *names;
    };
    uint32_t error = 0;
    const BchTarget model = target(h, modelAt, 0x003FC478);
    if (model.room < 0x3A)
        originalFaults(0x003FC478, "a model past the end of its part");
    const uint32_t count = le16(model.host + 0x38);
    if (count == 0)
        return 0;
    const BchTarget materials = target(h, plus(model.ref, 0x34), 0x003FC4A8);
    for (uint32_t m = 0; m < count; ++m) {
        if (uint64_t(m) * 0x2C + 0x28 > materials.room)
            originalFaults(0x003FC4A8, "a material past the end of its part");
        const BchRef mat = plus(materials.ref, 0x2C * m);

        if (isSet(h, mat, 0x003FC4AC)) {
            const BchTarget params = target(h, mat, 0x003FC4B4);
            if (params.room < 0x108)
                originalFaults(0x003FC4B4, "a material's parameters past the end of their part");
            if (!isSet(h, plus(params.ref, 8), 0x003FC4B4)) {
                const H3dResource& in = lookIn(0x003FC4C0);
                const Name n = nameAt(h, plus(params.ref, 0x104), 0x003FC4D0);
                const uint16_t i = findName(in, 0x1C, n.text, n.length);
                if (i == 0xFFFF)
                    error |= 0x80000010;
                else
                    bindEntry(h, plus(params.ref, 8), in, 0x18, i, 0x003FC508);
            }
            for (uint32_t l = 0; l < 6; ++l) {
                const BchRef slot = plus(params.ref, 0x8C + 4 * l);
                const BchRef table = plus(params.ref, 0xD4 + 4 * l);
                const BchRef sampler = plus(params.ref, 0xEC + 4 * l);
                if (isSet(h, slot, 0x003FC518) || !isSet(h, table, 0x003FC524) || !isSet(h, sampler, 0x003FC530))
                    continue;
                const H3dResource& in = lookIn(0x003FC53C);
                const Name n = nameAt(h, table, 0x003FC548);
                const uint16_t i = findName(in, 0x34, n.text, n.length);
                if (i == 0xFFFF) {
                    error |= 0x80000020;
                    continue;
                }
                const BchTarget list = follow(in, {kBchContents, 0x30}, 0x003FC588);
                if (uint64_t(i) * 4 + 4 > list.room)
                    originalFaults(0x003FC588, "a section's entry past the end of its list's part");
                const BchTarget lut = target(in, plus(list.ref, 4 * i), 0x003FC590);
                if (lut.room < 8)
                    originalFaults(0x003FC590, "a LUT table past the end of its part");
                const uint32_t entries = le32(lut.host + 4) & 0x0FFFFFFF;   // the end is its count * 16 on (wrapping)
                BchBinding b;
                b.at = slot;
                if (entries) {
                    const Name wanted = nameAt(h, sampler, 0x003FC5B0);
                    const BchTarget first = target(in, lut.ref, 0x003FC594);
                    for (uint32_t e = 0; e < entries; ++e) {
                        if (uint64_t(e) * 16 + 16 > first.room)
                            originalFaults(0x003FC5A8, "a LUT entry past the end of its part");
                        if (nameAt(*first.file, plus(first.ref, 16 * e + 0xC), 0x003FC5B0) == wanted) {
                            b.file = first.file;
                            b.to = plus(first.ref, 16 * e);
                            b.place = first.place;
                            break;
                        }
                    }
                }
                h.bindings.push_back(b);
            }
        }

        nn::gr::UnitSet set;   // 0x003CD3DC
        nn::gr::Unit* const units[3] = {&set.first.unit, &set.second.unit, &set.others[0].unit};
        uint8_t* const kinds[3] = {&set.first.kind, &set.second.kind, &set.others[0].kind};
        uint32_t found = 0;
        for (uint32_t i = 0; i < 3; ++i) {
            const BchRef slot = plus(mat, 4 + 4 * i);
            const BchRef nameWord = plus(mat, 0x1C + 4 * i);
            if (!isSet(h, slot, 0x003FC62C) && isSet(h, nameWord, 0x003FC63C)) {
                const H3dResource& in = lookIn(0x003FC648);
                const Name n = nameAt(h, nameWord, 0x003FC654);
                const uint16_t k = findName(in, 0x28, n.text, n.length);
                if (k == 0xFFFF) {
                    error |= 0x80000008;
                } else {
                    bindEntry(h, slot, in, 0x24, k, 0x003FC690);
                    ++found;
                }
            }
            if (!isSet(h, slot, 0x003FC69C))
                continue;
            const BchTarget tex = target(h, slot, 0x003FC6B0);
            if (tex.room < 0x1A)
                originalFaults(0x003FC6B0, "a texture past the end of its part");
            const BchTarget maps = target(h, plus(mat, 0x18), 0x003FC6C0);
            if (uint64_t(i) * 16 + 16 > maps.room)
                originalFaults(0x003FC6C0, "a texture mapper past the end of its part");
            const uint8_t* const map = maps.host + 16 * i;
            nn::gr::Unit& u = *units[i];
            u.m08 = tex.host[0x18];
            u.m0A = map[1];
            u.m09 = map[2];
            u.m0B = map[3];
            u.m0C = map[4];
            u.m10 = albw_f32_from_bits(le32(map + 8));
            u.m14[0] = map[5];
            u.m14[1] = uint8_t(tex.host[0x19] - 1);
            for (uint32_t j = 0; j < 4; ++j)
                u.m14[2 + j] = map[0xC + j];
            *kinds[i] = map[0];   // the original's three cases all store it
        }
        if (found)
            writeTextureList(h, plus(mat, 0x10), set, commandsRead, commands);
    }
    return error;
}

// 0x003FD1EC. A light record's two LUT entries (+0x4C and +0x50), each, when it is 0 and both its table's name (+0x5C,
// +0x64) and its sampler's (+0x60, +0x68) are set, looked up in `luts`' LUTs as a material's are (0x003FC460): the
// table by name (0x00564ABC), then its entries (0x10 bytes, the name at +0x0C) for the sampler (0x0010FBAC), the
// entry or 0. A table not found leaves the word and gives 0x80000020.
uint32_t bindLightLuts(H3dResource& h, BchRef record, const H3dResource* luts) {
    struct Slot {
        uint32_t slot, table, sampler;
        uint32_t pcSlot, pcTable, pcSampler, pcContents, pcName, pcList, pcEntry, pcLut, pcFirst, pcCompare;
    };
    static const Slot kSlots[2] = {
        {0x4C, 0x5C, 0x60, 0x003FD1FC, 0x003FD20C, 0x003FD218, 0x003FD224, 0x003FD230, 0x003FD258, 0x003FD260,
         0x003FD268, 0x003FD26C, 0x003FD27C},
        {0x50, 0x64, 0x68, 0x003FD2AC, 0x003FD2B8, 0x003FD2C4, 0x003FD2D0, 0x003FD2DC, 0x003FD304, 0x003FD30C,
         0x003FD314, 0x003FD318, 0x003FD328},
    };
    uint32_t error = 0;
    for (const Slot& s : kSlots) {
        const BchRef slot = plus(record, s.slot);
        const BchRef table = plus(record, s.table);
        const BchRef sampler = plus(record, s.sampler);
        if (isSet(h, slot, s.pcSlot) || !isSet(h, table, s.pcTable) || !isSet(h, sampler, s.pcSampler))
            continue;
        if (!luts)   // FIX (A): no LUT file's prepared file, its contents read through null
            originalFaults(s.pcContents, "no LUT file to look a light's tables up in");
        const Name n = nameAt(h, table, s.pcName);
        const uint16_t i = findName(*luts, 0x34, n.text, n.length);
        if (i == 0xFFFF) {
            error |= 0x80000020;
            continue;
        }
        const BchTarget list = follow(*luts, {kBchContents, 0x30}, s.pcList);
        if (uint64_t(i) * 4 + 4 > list.room)
            originalFaults(s.pcEntry, "a LUT's entry past the end of its list's part");
        const BchTarget lut = target(*luts, plus(list.ref, 4 * i), s.pcEntry);
        if (lut.room < 8)
            originalFaults(s.pcLut, "a LUT table past the end of its part");
        const uint32_t entries = le32(lut.host + 4) & 0x0FFFFFFF;   // the end is its count * 16 on (wrapping)
        BchBinding b;
        b.at = slot;
        if (entries) {
            const Name wanted = nameAt(h, sampler, s.pcCompare);
            const BchTarget first = target(*luts, lut.ref, s.pcFirst);
            for (uint32_t e = 0; e < entries; ++e) {
                if (uint64_t(e) * 16 + 16 > first.room)
                    originalFaults(s.pcCompare, "a LUT entry past the end of its part");
                if (nameAt(*first.file, plus(first.ref, 16 * e + 0xC), s.pcCompare) == wanted) {
                    b.file = first.file;
                    b.to = plus(first.ref, 16 * e);
                    b.place = first.place;
                    break;
                }
            }
        }
        h.bindings.push_back(b);
    }
    return error;
}

namespace {

// Where a word of the file at `at` is held: the commands as read for a word of the commands once they moved.
uint8_t wordPlace(const H3dResource& h, uint8_t section) {
    return section == kBchCommands && h.sections[kBchCommandsRead].isSet() ? kBchCommandsRead : section;
}

uint64_t wordKey(uint8_t place, uint32_t offset) { return uint64_t(place) << 32 | offset; }

// The number the relocation left in a word (0x003FCE5C's second table): the place's 3DS address, or a GPU form of it.
uint32_t relocatedWord(const H3dResource& h, const BchRelocation& r, uint32_t vramPhysical) {
    const uint8_t place = r.type == 3 ? wordPlace(h, r.to.section) : r.to.section;
    const uint32_t a = h.sections[place].address3ds + r.to.offset;
    switch (r.type) {
    case 5:
    case 10:
        return nn::gx::virtualToPhysical(a) >> 3;
    case 6:
    case 8:
    case 11:
    case 13:
        return nn::gx::virtualToPhysical(a) - vramPhysical;
    case 7:
    case 12:
        return (nn::gx::virtualToPhysical(a) - vramPhysical) | 0x80000000u;
    case 14:
        return vramPhysical >> 3;
    default:
        return a;
    }
}

// What 0x003FD0C8 has written so far, by place and offset: each word's number.
using Written = std::map<uint64_t, uint32_t>;

// 0x003FC784: each word of the relocation table, in its order, turned back into a number: the number in it (the one
// the relocation left, or what was written since), type 3's moved from the commands as read to the commands, types 5
// to 8 and 10 to 13 taken instead from the next word of block A's list (the place, as the relocation listed it), less
// the address of the part its type is relative to (types 14 and 15: the contents). A word of the relocation's own
// type 15 is not in `h.relocations`: a table with one fails the relocation, so its file is never prepared. The answer
// is the error bits: 0.
uint32_t unrelocateBch(H3dResource& h, Written& now) {
    const uint32_t vramPhysical = nn::gx::virtualToPhysical(bankStart(0x20000));
    size_t listed = 0;
    for (const BchRelocation& r : h.relocations) {
        const uint8_t place = wordPlace(h, r.at.section);
        const uint64_t key = wordKey(place, r.at.offset);
        const auto it = now.find(key);
        uint32_t v = it != now.end() ? it->second : relocatedWord(h, *relocationAt(h, r.at), vramPhysical);
        if (r.type == 3) {
            if (h.sections[kBchCommandsRead].isSet())
                v += h.sections[kBchCommands].address3ds - h.sections[kBchCommandsRead].address3ds;
        } else if ((r.type >= 5 && r.type <= 8) || (r.type >= 10 && r.type <= 13)) {
            // FIX (A): a header whose bit 2 was cleared after the relocation has the original read block A's list on
            // past the places the relocation listed (docs/fixes.md).
            if (listed >= h.appended.size())
                originalFaults(0x003FC844, "block A's list read past the places the relocation listed");
            const BchRef& to = h.appended[listed++];
            v = h.sections[to.section].address3ds + to.offset;
        }
        v -= h.sections[baseOf(r.type)].address3ds;
        now[key] = v;
        h.released.push_back({place, r.at.offset});
    }
    return 0;
}

}  // namespace

void bchGive(H3dResource& h, BchRef at, uint32_t value) {
    for (BchGiven& g : h.given) {
        if (g.at.section == at.section && g.at.offset == at.offset) {
            g.value = value;
            return;
        }
    }
    h.given.push_back({at, value});
}

uint32_t bchWordAsRead(const H3dResource& h, BchRef at, uint32_t faultAt) {
    for (const BchGiven& g : h.given)
        if (g.at.section == at.section && g.at.offset == at.offset)
            return g.value;
    for (const BchBinding& b : h.bindings)
        if (b.at.section == at.section && b.at.offset == at.offset)
            return bchWordValue(h, at, faultAt);
    const BchRelocation* moved = nullptr;
    for (const BchRelocation& r : h.relocations)
        if (r.at.section == at.section && r.at.offset == at.offset)
            moved = &r;
    if (moved && moved->type > 4 && moved->type != 9)
        return relocatedWord(h, *moved, nn::gx::virtualToPhysical(bankStart(0x20000)));
    return bchWordValue(h, at, faultAt);
}

// 0x003FD0C8. FIX (A) throughout: a prepared file, a file or a record that isn't there, a pointer the relocation didn't
// make an address and records past their parts are read or written by the original where the PC has nothing of them
// (docs/fixes.md).
uint32_t releaseBch(H3dResource* h3d) {
    if (!h3d)
        originalFaults(0x003FD0D4, "no prepared file to let go of: its file read through null");
    H3dResource& h = *h3d;
    if (!h.header)
        originalFaults(0x003FD0E0, "a prepared file with no file: its flags read through null");
    const uint8_t flags = h.header[0x40];
    if (!(flags & 2))
        return 0;
    if (flags & 4)
        return 0x80000010;
    h.released.clear();   // a file set up again since: its words are the relocation's again
    Written now;
    // A pointer word of the file, as read now: one cleared already is read through null.
    auto pointerAt = [&](BchRef at, uint32_t faultAt) {
        const auto it = now.find(wordKey(wordPlace(h, at.section), at.offset));
        if (it != now.end())
            originalFaults(faultAt, "a pointer of the file cleared by the release: read through null");
        return target(h, at, faultAt);
    };
    auto clear = [&](BchRef at, uint32_t faultAt) {
        const uint8_t place = wordPlace(h, at.section);
        const BchTarget w = placeAt(h, place, at, faultAt);
        if (w.room < 4)
            originalFaults(faultAt, "a word of the file past the end of its part");
        put32(w.host, 0);
        now[wordKey(place, at.offset)] = 0;
        h.released.push_back({place, at.offset});
        h.bindings.erase(std::remove_if(h.bindings.begin(), h.bindings.end(),
                                        [&](const BchBinding& b) {
                                            return b.at.section == at.section && b.at.offset == at.offset;
                                        }),
                         h.bindings.end());
    };
    if (!h.contents.host || le32(h.header + 0x20) < 0x42)
        originalFaults(0x003FD0FC, "no contents, or contents that end before their lists");
    const uint32_t models = le16(h.contents.host + 4);
    if (models) {
        const BchTarget list = pointerAt({kBchContents, 0}, 0x003FD110);
        for (uint32_t i = 0; i < models; ++i) {
            if (uint64_t(i) * 4 + 4 > list.room)
                originalFaults(0x003FD110, "a model's entry past the end of its list's part");
            const BchTarget model = pointerAt(plus(list.ref, 4 * i), 0x003FD114);
            if (model.room < 0x3A)
                originalFaults(0x003FD114, "a model past the end of its part");
            const uint32_t count = le16(model.host + 0x38);
            if (!count)
                continue;
            const BchTarget materials = pointerAt(plus(model.ref, 0x34), 0x003FD130);
            for (uint32_t m = 0; m < count; ++m) {
                if (uint64_t(m) * 0x2C + 0x10 > materials.room)
                    originalFaults(0x003FD130, "a material past the end of its part");
                const BchRef mat = plus(materials.ref, 0x2C * m);
                const auto cleared = now.find(wordKey(wordPlace(h, mat.section), mat.offset));
                if (cleared == now.end() && isSet(h, mat, 0x003FD130)) {
                    const BchTarget params = target(h, mat, 0x003FD13C);
                    if (params.room < 0xA4)
                        originalFaults(0x003FD13C, "a material's parameters past the end of their part");
                    clear(plus(params.ref, 8), 0x003FD13C);
                    for (uint32_t off = 0x8C; off <= 0xA0; off += 4)
                        clear(plus(params.ref, off), 0x003FD140);
                }
                for (uint32_t off = 4; off <= 0xC; off += 4)
                    clear(plus(mat, off), 0x003FD158);
            }
        }
    }
    const uint32_t entries = le16(h.contents.host + 0x40);
    if (entries) {
        const BchTarget list = pointerAt({kBchContents, 0x3C}, 0x003FD194);
        for (uint32_t i = 0; i < entries; ++i) {
            if (uint64_t(i) * 4 + 4 > list.room)
                originalFaults(0x003FD194, "an entry past the end of its list's part");
            const BchTarget e = pointerAt(plus(list.ref, 4 * i), 0x003FD19C);
            if (e.room < 0x29)
                originalFaults(0x003FD19C, "an entry past the end of its part");
            if (e.host[0x28] & 8) {
                clear(plus(e.ref, 0x4C), 0x003FD1A4);
                clear(plus(e.ref, 0x50), 0x003FD1A8);
            }
        }
    }
    const uint32_t error = unrelocateBch(h, now);
    for (const auto& w : now)
        put32(h.sections[uint8_t(w.first >> 32)].host + uint32_t(w.first), w.second);
    h.header[0x40] &= uint8_t(~2u);
    h.header = nullptr;
    h.relocations.clear();
    h.relocationsByPlace.clear();
    h.textureLists.clear();
    h.given.clear();
    return error;
}

}  // namespace display
}  // namespace albw
