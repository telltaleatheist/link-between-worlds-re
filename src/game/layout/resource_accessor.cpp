// The layout archives' resource accessor (resource_accessor.h), decompiled by hand.
#include "game/layout/resource_accessor.h"

#include <cstring>
#include <new>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/crt/c_string.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/res_font.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"
#include "platform/gfx/record/draw_record.h"

namespace nw {
namespace lyt {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

constexpr uint32_t kMagicFlim = 0x4D494C46;   // "FLIM"
constexpr uint32_t kBlockImag = 0x67616D69;   // "imag"
constexpr uint32_t kTypeTimg = 0x74696D67;    // 'timg'
constexpr uint32_t kTypeFont = 0x666F6E74;    // 'font' (0x003FE190)

// The least size of a texture's side for each of the 25 formats (the u16 at +0x0C of the 20-byte rows at 0x006A8864;
// formats 20 to 24 have 0).
constexpr uint16_t kLeastSide[25] = {8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0x10, 8, 8, 8, 8, 8, 8, 8, 8, 8, 0, 0, 0, 0, 0};

uint16_t roundUp(uint16_t side, uint16_t least) {
    uint16_t r = least;
    while (r != 0 && side > r)
        r = uint16_t(r << 1);
    return r;
}

uint32_t swap32(uint32_t v) { return v >> 24 | (v >> 8 & 0xFF00) | (v << 8 & 0xFF0000) | v << 24; }

// 0x003E35DC: `size` bytes at `data` flushed from the cache (FIX (A): the GSP's call is the renderer's).
void flushDataCache(const void* data, uint32_t address, uint32_t size) {
    if (albw::gpu::GpuDriver* d = albw::gpu::State::instance().driver)
        d->flushDataCache(data, address, size);
    albw_gfx::record::tell_changed(data, nn::gx::virtualToPhysical(address), size);
}

}  // namespace

// 0x003E6680
uint32_t nextBlock(const ArcExtractor& x, const DataRef& file, uint32_t header, uint32_t previous) {
    const uint32_t base = x.address3ds(0) + uint32_t(file.offset);
    // `n` bytes at the 3DS address `at` of the file's archive
    auto bytes = [&](uint32_t at, uint32_t n, uint32_t reader) {
        return x.read(file, int64_t(int32_t(at - base)), n, reader);
    };
    const uint8_t* h = bytes(header, 0x14, 0x003E6680);   // the header isValidBinaryFile (0x003E6600) read already
    const bool native = le16(h + 4) == 0xFEFF;
    uint32_t next;
    if (previous) {
        const uint32_t size = le32(bytes(previous + 4, 4, native ? 0x003E6694 : 0x003E66D4));
        next = previous + (native ? size : swap32(size));
    } else {
        if (le16(h + 0x10) == 0)
            return 0;
        const uint16_t headerSize = le16(h + 6);
        next = header + (native ? headerSize : uint16_t(headerSize >> 8 | headerSize << 8));
    }
    const uint32_t fileSize = le32(h + 0xC);
    const uint32_t end = header + (native ? fileSize : swap32(fileSize));
    return end > next ? next : 0;
}

// 0x003FD738. FIX (A): a format past the 25 rows reads the words after the table; ours stops there. With no TexInfo
// (no room for one) the original writes it through null.
bool loadTexture(TexInfo* info, const ArcExtractor& x, const DataRef& data, uint32_t size) {
    const uint32_t base = x.address3ds(0) + uint32_t(data.offset);
    auto bytes = [&](uint32_t at, uint32_t n, uint32_t reader) {
        return x.read(data, int64_t(int32_t(at - base)), n, reader);
    };
    const uint32_t imageSize = le32(bytes(base + size - 4, 4, 0x003FD74C));
    const uint32_t header = base + ((imageSize + 3) & ~3u);
    if (!nw::font::isValidBinaryFile(bytes(header, 0x14, 0x003E6600), kMagicFlim, 0x03000000, 1))   // 0x003E6600
        return false;
    uint32_t imag = 0, block = 0;
    for (int32_t i = 0; int32_t(le16(bytes(header + 0x10, 2, 0x003FD7A8))) > i; ++i) {
        block = nextBlock(x, data, header, block);   // 0x003E6680
        if (!block)   // the original reads the block's magic at address 0 and faults
            albw::originalFaults(0x003FD79C, "a texture's block read through null");
        if (le32(bytes(block, 4, 0x003FD79C)) == kBlockImag)
            imag = block;
    }
    if (!imag)
        return false;
    const uint8_t* b = bytes(imag, 0x10, 0x003FD7C0);
    const uint8_t format = b[0xE];
    if (format >= 25)
        albw::originalFaults(0x003FD7DC, "a texture format past the table of 25");
    const uint16_t width = le16(b + 8), height = le16(b + 0xA);
    const uint16_t realWidth = roundUp(width, kLeastSide[format]);
    const uint16_t realHeight = roundUp(height, kLeastSide[format]);
    flushDataCache(bytes(base, 0, 0x003FD814), base, imageSize);   // 0x003E35DC
    const uint32_t physical = nn::gx::virtualToPhysical(base);       // 0x001139F8
    if (!info)   // the original writes it at address 0x10 and faults
        albw::originalFaults(0x003FD848, "a texture loaded into a null TexInfo");
    info->physical = physical;
    info->m00 = 0;
    info->width = width;
    info->height = height;
    info->realWidth = realWidth;
    info->realHeight = realHeight;
    info->format = format;
    info->m09 = uint8_t(b[0xF] >> 2 & 3);
    info->loaded = true;
    return true;
}

// 0x003FF1AC
bool ArcResourceAccessor::attach(const uint8_t* archive_, uint32_t size, const char* rootFolder) {
    if (!extractor.prepare(archive_, size))   // 0x003FD9B4
        return false;
    archive = archive_;
    copyName(root, rootFolder, 0x40, nullptr, 0x003FF1EC);
    return true;
}

// 0x003FDE18. FIX (A): with no first font allocator the original calls through null.
FontRefLink* ArcResourceAccessor::registerFont(const char* name, const void* font, uint8_t own) {
    void* block = albw::font::allocateFirst(FontRefLink::k3dsSize, 4, sizeof(FontRefLink));   // 0x00404138
    if (!block)
        return nullptr;
    auto* link = new (block) FontRefLink;
    link->nameLength = copyName(link->name, name, 0x80, nullptr, 0x003FDE70);
    link->font = font;
    link->own = own;
    fonts.insertAfter(&link->link, fontCount);   // 0x00112364
    return link;
}

// 0x003FDEA8
const nw::font::Font* ArcResourceAccessor::findFont(const char* name, const char* nameEnd) const {
    for (const ListLink* l = fonts.prev; l != &fonts; l = l->prev) {
        const auto* link = reinterpret_cast<const FontRefLink*>(l);   // the link is the entry's start
        for (int32_t i = 0;; ++i) {
            if (nameEnd && name + i >= nameEnd)
                albw::originalFaults(0x003FDEC4, "a font's name read past its file");
            const int8_t c = int8_t(name[i]);
            if (c != int8_t(link->name[i]))
                break;
            if (c == 0 || i + 1 >= 0x80)
                return static_cast<const nw::font::Font*>(link->font);
        }
    }
    return nullptr;
}

// 0x003FF20C
const nw::font::Font* ArcResourceAccessor::getFont(const char* name, const char* nameEnd) {
    if (const nw::font::Font* font = findFont(name, nameEnd))   // 0x003FDEA8
        return font;
    const nw::font::Font* font = loadFont(name);   // slot +0x1C
    if (font)
        registerFont(name, font, 1);   // 0x003FDE18
    return font;
}

// 0x003FE108
const nw::font::Font* ArcResourceAccessor::loadFont(const char* name) {
    uint32_t size = 0;
    const DataRef data = getResource(kTypeFont, name, &size);   // slot +0x0C
    if (data.null || !size)
        return nullptr;
    if (data.outside)   // the data's start was never set: the file's start is no memory of ours
        albw::originalFaults(0x003FE15C, "a font file whose archive's data start was never set");
    void* block = albw::font::allocateFirst(nw::font::ResFont::k3dsSize, 4, sizeof(nw::font::ResFont));   // 0x00404138
    if (!block)
        return nullptr;
    auto* font = new (block) nw::font::ResFont;   // 0x00421244
    nw::font::FontFile file;
    // The archive is in the heap the resource read it into, as on the 3DS, where the font's set-up converts it in
    // place.
    file.bytes = const_cast<uint8_t*>(extractor.read(data, 0, size, 0x00420F24));
    file.size = size;
    file.address3ds = extractor.address3ds(uint32_t(data.offset));
    if (font->setResource(file))   // 0x00420F0C
        return font;
    font->~ResFont();   // slot +0x04, 0x0042125C
    albw::font::freeFirst(block);   // 0x0040411C
    return nullptr;
}

// 0x003FF0D8
DataRef ArcResourceAccessor::getResource(uint32_t type, const char* name, uint32_t* size) {
    const char kind[5] = {char(type >> 24), char(type >> 16), char(type >> 8), char(type), 0};
    char path[0x100];
    if (root[0] == '.' && root[1] == 0)
        albw::boundedFormat(path, 0x100, 0xFF, "%s/%s", kind, name);        // 0x003E6AA8
    else
        albw::boundedFormat(path, 0x100, 0xFF, "%s/%s/%s", root, kind, name);
    const int32_t entry = extractor.findEntry(path);   // 0x003FDB08
    if (entry == -1)
        return {};
    FileRange range;
    const DataRef data = extractor.fileData(entry, &range);   // 0x003FD944
    if (size)
        *size = range.size;
    return data;
}

// 0x003FE0B8
bool ArcResourceAccessor::loadTexture(TexInfo* info, const char* name) {
    uint32_t size = 0;
    const DataRef data = getResource(kTypeTimg, name, &size);   // slot +0x0C
    if (data.null || size == 0)
        return false;
    return nw::lyt::loadTexture(info, extractor, data, size);   // 0x003FD738
}

// 0x003FF088
const TexInfo* ArcResourceAccessor::getTexture(const char*, const char*) { albw::notPorted(0x003FF088); }

// 0x006892D0 from +0xB4: the base (0x003FF260), then the tree over its nodes, each naming the next.
LayoutResourceAccessor::LayoutResourceAccessor() { textures.useNodes(nodes, kNodes); }

// 0x0026E810. FIX (A): with no room for the holder the original writes the TexInfo's address through null.
void LayoutResourceAccessor::addTexture(const char* name) {
    auto** holder = static_cast<TexInfo**>(sead::allocFromCurrentHeap(4, sizeof(TexInfo*)));   // 0x0010BAB4
    if (holder)
        *holder = nullptr;
    void* block = sead::allocFromCurrentHeap(TexInfo::k3dsSize, sizeof(TexInfo));
    TexInfo* info = block ? new (block) TexInfo : nullptr;
    if (!holder)
        albw::originalFaults(0x0026E86C, "no room for a texture's holder: written through null");
    *holder = info;
    holders.push_back(holder);
    loadTexture(info, name);                           // slot +0x18 (0x003FE0B8)
    textures.put(sead::SafeString(name), *holder);     // inlined from 0x0026E888
}

// 0x0026EA80. FIX (A): a name read past `nameEnd` stops where the original reads on.
const TexInfo* LayoutResourceAccessor::getTexture(const char* name, const char* nameEnd) {
    const Textures::Node* n = textures.root;
    while (n) {
        int32_t c = 0;
        if (name != n->key) {
            for (int32_t i = 0; i < 0x40000; ++i) {
                if (nameEnd && name + i >= nameEnd)
                    albw::originalFaults(0x0026EAF8, "a texture's name compared past the memory holding it");
                const int8_t a = int8_t(name[i]), b = int8_t(n->key[i]);
                if (a == 0 && b == 0)
                    break;
                if (a == 0 || (b != 0 && a < b)) {
                    c = -1;
                    break;
                }
                if (b == 0 || a > b) {
                    c = 1;
                    break;
                }
            }
        }
        if (c == 0)
            return n->value;
        n = c < 0 ? n->left : n->right;
    }
    return nullptr;
}

}  // namespace lyt
}  // namespace nw
