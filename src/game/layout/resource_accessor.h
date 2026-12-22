// The layout archives' resource accessor (at +0xB4 of the archive resource, layout_resource.h): an archive read in
// place (arc_extractor.h), the fonts it knows by name, and the textures under "timg/" it has loaded, kept by name in a
// tree of 384 nodes (docs/startup-world.md, "Start-up F2"). The binary has no type names; the class names follow
// NintendoWare's layout library (ArcResourceAccessor, FontRefLink, TexInfo), whose shapes these match; the tree is
// sead's FixedStrTreeMap (str_tree_map.h).
#ifndef ALBW_GAME_LAYOUT_RESOURCE_ACCESSOR_H
#define ALBW_GAME_LAYOUT_RESOURCE_ACCESSOR_H

#include <cstdint>
#include <vector>

#include "game/layout/arc_extractor.h"
#include "game/layout/res_ptr.h"
#include "game/sead/safe_string.h"
#include "game/sead/str_tree_map.h"

namespace nw {
namespace font {
class Font;
}
namespace lyt {

// A link of a ring list (8 bytes: prev, then next); a list's head links to itself.
struct ListLink {
    ListLink() : prev(this), next(this) {}
    explicit ListLink(std::nullptr_t) : prev(nullptr), next(nullptr) {}
    ListLink(const ListLink&) = delete;
    ListLink& operator=(const ListLink&) = delete;
    // 0x00112364 (the code albw::sound::Ring::insertAfter is): `link` just after this one, `count` one more.
    void insertAfter(ListLink* link, uint32_t& count) {
        link->prev = this;
        link->next = next;
        next = link;
        link->next->prev = link;
        count += 1;
    }
    // 0x00111EF0: `link` taken out, `count` one less.
    static void erase(ListLink* link, uint32_t& count) {
        link->prev->next = link->next;
        link->next->prev = link->prev;
        count -= 1;
        link->prev = nullptr;
        link->next = nullptr;
    }
    ListLink* prev;   // +0x00
    ListLink* next;   // +0x04
};

// A loaded texture (0x14 bytes, from the current heap): its size, format and where its image is for the GPU.
struct TexInfo {
    static constexpr uint32_t k3dsSize = 0x14;
    uint32_t m00 = 0;          // +0x00: 0 (the original's texture object handle; none is made here)
    uint16_t width = 0;        // +0x04
    uint16_t height = 0;       // +0x06
    uint8_t format = 0;        // +0x08: left as the heap had it until a texture is loaded
    uint8_t m09 = 0;           // +0x09: bits 2 and 3 of the image block's +0x0F
    uint16_t realWidth = 0;    // +0x0C: the width rounded up to a power of two from the format's least
    uint16_t realHeight = 0;   // +0x0E
    uint32_t physical = 0;     // +0x10: the image's physical address
    bool loaded = false;       // ours: whether +0x08 and +0x09 were written
};

// 0x003FD738: the BFLIM file of `size` bytes at `data` loaded into `info` (its image's size and format, the GPU's view
// of its bytes): false when the header at its end is not a FLIM's or it has no "imag" block. `extractor` holds the
// archive the file is in (ours: where the reads are bounded, FIX (A)).
bool loadTexture(TexInfo* info, const ArcExtractor& extractor, const DataRef& data, uint32_t size);

// 0x003E6680: the block after `previous` in the binary file whose header is at `header` (the first block when
// `previous` is 0): 0 when it does not end before the file's end, or for a file with no blocks. All three are 3DS
// addresses, added and compared as the original's 32-bit pointers are; the reads are of `file`'s archive. A header
// whose byte-order mark is not 0xFEFF is read byte-swapped.
uint32_t nextBlock(const ArcExtractor& extractor, const DataRef& file, uint32_t header, uint32_t previous);

// A font the accessor knows by name (0x90 bytes, from the font allocator, 0x003FDE18).
struct FontRefLink {
    static constexpr uint32_t k3dsSize = 0x90;
    ListLink link{nullptr};        // +0x00
    char name[0x80];               // +0x08: written up to its 0 (the rest as the allocator gave it)
    const void* font = nullptr;    // +0x88
    uint8_t own = 0;               // +0x8C
    uint32_t nameLength = 0;       // ours: the bytes written before the name's 0
};

// What a layout asks for its files and textures (vtable 0x006EFE98): an archive's accessor, or the layout singleton's
// ring of them (object_0070b898.h).
class ResourceAccessor {
public:
    ResourceAccessor() = default;
    ResourceAccessor(const ResourceAccessor&) = delete;
    ResourceAccessor& operator=(const ResourceAccessor&) = delete;
    virtual ~ResourceAccessor() = default;

    // Slot +0x0C: the file "<type>/<name>" as a place in the archive holding it, its size into `size` when given; null
    // when there is none. A file whose archive's data start was never set stops at `reader` (FIX (A)).
    virtual ResPtr getResourcePtr(uint32_t type, const char* name, uint32_t* size, uint32_t reader) = 0;
    // Slot +0x10: the font named `name` (a text ending at most at `nameEnd`), loaded if it was not; null when there is none.
    virtual const nw::font::Font* getFont(const char* name, const char* nameEnd) = 0;
    // Slot +0x14: the loaded texture named `name` (a text ending at most at `nameEnd`), null when there is none.
    virtual const TexInfo* getTexture(const char* name, const char* nameEnd) = 0;
};

// The layout archives' accessor's base (vtable 0x006EFF18 over 0x006EFE98, 0x7C bytes; 0x003FF260).
class ArcResourceAccessor : public ResourceAccessor {
public:
    ArcResourceAccessor() = default;   // 0x003FF260

    // 0x003FF1AC: the archive's tables found and the archive kept, the root copied (at most 63 characters); false,
    // with neither kept, when the archive is refused. `size` is ours (FIX (A)).
    bool attach(const uint8_t* archive_, uint32_t size, const char* rootFolder);
    // 0x003FDE18 (0x003FDE0C's call): a link for `font` named `name` made with the font allocator and put first in the
    // list; null, with nothing listed, when the allocator has no room.
    FontRefLink* registerFont(const char* name, const void* font, uint8_t own);
    // 0x003FDEA8: the font listed under `name` (the names compared as signed characters, up to 0x80 of them), the
    // list walked from its last; null when none is. FIX (A): a name read past `nameEnd` stops the port.
    const nw::font::Font* findFont(const char* name, const char* nameEnd) const;
    // Slot +0x10 (0x003FF20C; no class overrides it): the font listed under `name`, else the one slot +0x1C loads,
    // then listed as the accessor's own; null when there is none.
    const nw::font::Font* getFont(const char* name, const char* nameEnd) override;
    // Slot +0x1C (0x003FE108; no class overrides it): the file "font/<name>" made a font with the font allocator;
    // null when there is no such file, it is empty, there is no room, or it is not a font (the font then destroyed
    // and given back).
    const nw::font::Font* loadFont(const char* name);

    // Slot +0x0C (0x003FF0D8): the file "<root>/<type>/<name>" ("<type>/<name>" when the root is "."), its size into
    // `size` when given; null when the archive has no such file.
    virtual DataRef getResource(uint32_t type, const char* name, uint32_t* size);
    ResPtr getResourcePtr(uint32_t type, const char* name, uint32_t* size, uint32_t reader) override {
        return ResPtr::of(extractor, getResource(type, name, size), reader);
    }
    // Slot +0x14: the loaded texture named `name` (a text ending at most at `nameEnd`), null when there is none. The
    // base's (0x003FF088) is not ported.
    const TexInfo* getTexture(const char* name, const char* nameEnd) override;
    // Slot +0x18 (0x003FE0B8): the texture "timg/<name>" loaded into `info`; false when there is none or it is empty or
    // not a texture.
    virtual bool loadTexture(TexInfo* info, const char* name);

    ArcExtractor extractor;             // +0x04
    const uint8_t* archive = nullptr;   // +0x20
    uint32_t fontCount = 0;             // +0x24
    ListLink fonts;                     // +0x28
    uint32_t m30 = 0;                   // +0x30: a second list, empty (nothing here adds to it)
    ListLink m34;                       // +0x34
    char root[0x40] = {};               // +0x3C: the constructor sets only the first byte; the resource's clear the rest
};

// The accessor the layout archive resource holds (vtable 0x006D7858, made by 0x006892D0): the base and the texture
// tree with its 384 nodes (+0x90 to the resource's end).
class LayoutResourceAccessor : public ArcResourceAccessor {
public:
    using Textures = sead::StrTreeMap<TexInfo*, 0x41>;
    static constexpr int32_t kNodes = 0x180;

    LayoutResourceAccessor();

    // 0x0026E810: the texture `name` loaded (slot +0x18) into a TexInfo from the current heap, named through a 4-byte
    // holder, and put in the tree; with the tree full, a node of that name only takes the new TexInfo.
    void addTexture(const char* name);
    // Slot +0x14 (0x0026EA80): the tree's texture of that name (its key compared by signed characters, up to 0x40000,
    // the same text found at once), null when there is none.
    const TexInfo* getTexture(const char* name, const char* nameEnd) override;

    Textures textures;                 // +0x7C
    Textures::Node nodes[kNodes];      // +0x90: the tree's nodes, 0x64 bytes each
    std::vector<TexInfo**> holders;    // ours: the holders addTexture made, for the tests' image
};

}  // namespace lyt
}  // namespace nw

#endif
