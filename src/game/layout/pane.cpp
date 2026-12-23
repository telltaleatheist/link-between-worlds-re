// The layout's panes (docs/startup-world.md, "Start-up G-a").
#include "game/layout/pane.h"

#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "crt/cxa.h"
#include "game/common/not_ported.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/light_buffers.h"
#include "game/layout/material.h"
#include "platform/gfx/record/draw_record.h"

namespace nw {
namespace lyt {

namespace {

float floatOf(uint32_t w) {
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}

// The names' compare 0x00400074, 0x003FFEA8 and 0x0040064C share: up to 24 signed characters, equal up to a 0 or all
// 24. `name` is the caller's text (FIX (A): a read past `nameEnd` stops at `reader`).
bool sameName(const char* own, const char* name, const char* nameEnd, uint32_t reader) {
    for (uint32_t i = 0; i < 0x18; ++i) {
        if (nameEnd && name + i >= nameEnd)
            albw::originalFaults(reader, "a pane's name compared past the memory holding the name looked for");
        const int8_t a = int8_t(own[i]), b = int8_t(name[i]);
        if (a != b)
            return false;
        if (a == 0)
            return true;
    }
    return true;
}

}  // namespace

uint32_t typeInfoParent3ds(uint32_t typeInfo) {
    switch (typeInfo) {
    case 0x00714C94:
    case 0x00714C90:
    case 0x00714C6C:
    case 0x00714C9C:
    case 0x00714CA0:
        return Pane::kTypeInfo;
    case 0x0070B880:   // the game's text box
        return 0x00714C9C;
    case 0x0070B884:   // the game's part
        return Parts::kTypeInfo;
    default:
        return 0;
    }
}

bool isDerivedFrom(uint32_t typeInfo, uint32_t base) {
    for (uint32_t t = typeInfo; t; t = typeInfoParent3ds(t))
        if (t == base)
            return true;
    return false;
}

// 0x004001B4
void Pane::init() {
    parent = nullptr;
    flags = 0;
    userData = {};
    const float* const identity = albw::display::identityMatrix();   // behind the guard at 0x007270F4
    for (int i = 0; i < 12; ++i)   // 0x001119F4
        mtx[i] = identity[i];
    userMtx = nullptr;
}

// 0x00400254
Pane::Pane(ResPtr block, const BuildArgSet& args) {
    if (albw_gfx::record::told)   // ours: not the pane that was here before
        albw_gfx::record::told->forget_object(this);
    init();
    ResPtr translateAt = block + 0x2C, rotateAt = block + 0x38, scaleAt = block + 0x44, sizeAt = block + 0x4C;
    ResPtr alphaAt = block + 0xA, userInfoAt = block + 0x24;
    if (const ResPtr o = args.overrideBasicInfo) {
        const uint16_t u = args.overrideBasicUsage;
        if (u & 8)
            translateAt = o + 8;
        if (u & 0x40)
            rotateAt = o + 0x14;
        if (u & 0x20)
            scaleAt = o + 0x20;
        if (u & 0x10)
            sizeAt = o + 0x28;
        if (u & 0x80)
            alphaAt = o + 0x30;
        if (u & 4)
            userInfoAt = o;
    }
    basePosition = block.u8(9, 0x004002F8);
    nameLength = copyName(name, block.text(0xC, 0x00400310), 0x19, block.textEnd(), 0x00400310);
    userInfoLength = copyName(userInfo, userInfoAt.text(0, 0x00400344), 9, block.textEnd(), 0x00400344);
    userData = args.userData;
    for (int i = 0; i < 3; ++i) {
        translate[i] = translateAt.f32(4 * i, 0x00400374);
        rotate[i] = rotateAt.f32(4 * i, 0x00400380);
    }
    scale[0] = scaleAt.f32(0, 0x00400388);
    scale[1] = scaleAt.f32(4, 0x00400388);

    const bool unmagnified = args.magnify[0] == 0x3F800000 && args.magnify[1] == 0x3F800000;
    if (!args.overrideResBlockSet || unmagnified || (block.u8(0xB, 0x004003B0) & 1)) {
        size[0] = sizeAt.f32(0, 0x004003BC);
        size[1] = sizeAt.f32(4, 0x004003C4);
    } else if (!(block.u8(0xB, 0x004003B0) & 2)) {
        size[0] = sizeAt.f32(0, 0x00400410) * floatOf(args.magnify[0]);
        size[1] = sizeAt.f32(4, 0x0040041C) * floatOf(args.magnify[1]);
    } else {
        // The part's size grown by the magnification, spread by the base position (all of it from an edge, half from
        // the middle) and divided by the scales of the panes above up to a part (by type: the game's part is not one).
        const float x = (basePosition & 3) == 0 ? 1.0f : 0.5f;
        const float y = (basePosition >> 2 & 3) == 0 ? 1.0f : 0.5f;
        float sx = 1.0f, sy = 1.0f;
        for (Pane* p = args.parentPane; p && p->typeInfo3ds() != Parts::kTypeInfo; p = p->parent) {
            sx = sx * p->scale[0];
            sy = sy * p->scale[1];
        }
        const float psx = floatOf(args.partsSize[0]), psy = floatOf(args.partsSize[1]);
        const float dx = (psx * floatOf(args.magnify[0]) - psx) * x;
        const float dy = (psy * floatOf(args.magnify[1]) - psy) * y;
        size[0] = dx / (sx * scaleAt.f32(0, 0x00400464)) + sizeAt.f32(0, 0x0040047C);
        size[1] = dy / (sy * scaleAt.f32(4, 0x004004A4)) + sizeAt.f32(4, 0x004004A8);
    }
    alpha = globalAlpha = alphaAt.u8(0, 0x004004BC);
    flags = block.u8(8, 0x004004C8);
    if (args.overrideResBlockSet && (args.overrideBasicUsage & 1))
        flags = uint8_t((flags & 0xFE) | ((args.overrideBasicUsage & 2) ? 1 : 0));
    flags = uint8_t((flags & ~0x10) | 0x10);
}

// 0x00400074
Pane* Pane::findPaneByNameChild(const char* name_, const char* nameEnd) {
    if (sameName(name, name_, nameEnd, 0x00400088))
        return this;
    for (ListLink* l = children.prev; l != &children; l = l->prev) {
        Pane* child = static_cast<ItemLink<Pane>*>(l)->owner;
        if (Pane* found = child->findPaneByNameChild(name_, nameEnd))   // slot +0x4C
            return found;
    }
    return nullptr;
}

// 0x003FFEA8
Pane* Pane::findPaneByName(const char* name_, const char* nameEnd, bool recursive) {
    if (sameName(name, name_, nameEnd, 0x003FFEC0))
        return this;
    if (!recursive)
        return nullptr;
    for (ListLink* l = children.prev; l != &children; l = l->prev) {
        Pane* child = static_cast<ItemLink<Pane>*>(l)->owner;
        if (Pane* found = child->findPaneByNameChild(name_, nameEnd))   // slot +0x4C
            return found;
    }
    return nullptr;
}

// 0x00568B34: a plain pane has none.
uint8_t Pane::getMaterialNum() const { return 0; }
// 0x00568A60
Material* Pane::getMaterial(uint32_t) const { return nullptr; }

namespace {
// The name compared, up to 28 characters (inlined in both searches).
bool isNamed(const Material& m, ResPtr name, uint32_t reader) {
    for (uint32_t k = 0; k < 0x1C; ++k) {
        const uint8_t c = uint8_t(m.name[k]);
        if (c != name.u8(k, reader))
            return false;
        if (c == 0)
            break;
    }
    return true;
}
}  // namespace

// 0x003FFF48
Material* Pane::findMaterialByName(ResPtr name_, bool recursive) const {
    const uint8_t n = getMaterialNum();   // slot +0x24
    for (uint32_t i = 0; i < n; ++i) {
        Material* const m = getMaterial(i);   // slot +0x28
        if (!m)
            continue;
        if (isNamed(*m, name_, 0x003FFF9C))
            return m;
    }
    if (recursive && children.prev != &children)
        albw::notPorted(0x003FFFF8);   // each child's slot +0x50
    return nullptr;
}

// 0x003FF898
void Pane::appendChild(Pane* child) {
    children.insertAfter(&child->link, childCount);   // 0x00112364
    child->parent = this;
    child->flags = uint8_t((child->flags & ~0x10) | 0x10);
}

// 0x003FFE34
void Pane::prependChild(Pane* child) {
    children.prev->insertAfter(&child->link, childCount);   // 0x00112364
    child->parent = this;
    child->flags = uint8_t((child->flags & ~0x10) | 0x10);
}

// 0x003FF8D0. FIX (A): before a pane that is in no list, the original writes through null.
void Pane::insertChild(Pane* before, Pane* child) {
    if (!before->link.next)
        albw::originalFaults(0x00112370, "a pane put before one that has no parent");
    before->link.insertAfter(&child->link, childCount);   // 0x00112364
    child->parent = this;
    child->flags = uint8_t((child->flags & ~0x10) | 0x10);
}

// 0x003FF904
void Pane::removeChild(Pane* child) {
    ListLink::erase(&child->link, childCount);   // 0x00111EF0
    child->parent = nullptr;
}

namespace {

uint32_t panesUnder(const Pane& pane) {
    uint32_t n = 0;
    if (pane.childCount)
        for (const ListLink* l = pane.children.prev; l != &pane.children; l = l->prev)
            n += 1 + panesUnder(*static_cast<const ItemLink<Pane>*>(l)->owner);
    return n;
}

}  // namespace

// 0x0026E6DC. FIX (A): the original leaves the bytes as the heap's memory was.
void GameParts::roomForShown() {
    const uint32_t n = 1 + panesUnder(*this);
    void* const block = sead::allocFromHeap(n, nullptr, 4, n);   // 0x0010CEE0
    if (!block)
        return;
    shown.num = 0;
    shown.max = n;
    shown.bytes = static_cast<uint8_t*>(block);
    std::memset(shown.bytes, 0, n);
}

// 0x0040064C
Pane* Parts::findPaneByNameChild(const char* name_, const char* nameEnd) {
    return sameName(name, name_, nameEnd, 0x0040065C) ? this : nullptr;
}

// 0x004074A4
void TexCoordAry::reserve(uint8_t n) {
    if (cap >= n)
        return;
    if (coords) {
        albw::font::freeFirst(coords);   // 0x0040411C
        coords = nullptr;
        cap = 0;
        num = 0;
    }
    void* block = albw::font::allocateFirst(uint32_t(n) * 0x20, 4, sizeof(uint32_t[8]) * n);   // 0x00404138
    coords = static_cast<uint32_t(*)[8]>(block);
    if (block)
        cap = n;
}

// 0x004073FC. FIX (A): with no sets the original writes through null.
void TexCoordAry::copy(ResPtr src, uint8_t n) {
    if (num < n)
        num = n;
    for (uint32_t i = 0; i < n; ++i) {
        if (!coords)
            albw::originalFaults(0x0040743C, "a picture's texture coordinates copied with no room for them");
        for (uint32_t k = 0; k < 8; ++k)
            coords[i][k] = src.u32(0x20 * i + 4 * k, 0x00407430);
    }
}

// 0x004054E4
Picture::Picture(ResPtr block, ResPtr override, const BuildArgSet& args) : Pane(block, args) {
    albw_crt::vecCtor<uint32_t>(vtxColors, [](uint32_t* c) { *c = 0xFFFFFFFF; }, 4);   // 0x003E6760 each
    ResPtr src = override;
    const ResBlockSet* set;
    if (override) {
        set = args.overrideResBlockSet;
    } else {
        src = block;
        set = args.resBlockSet;
    }
    uint8_t n = src.u8(0x66, 0x0040552C);
    if (n > 3)
        n = 3;
    if (n)
        texCoords.reserve(n);
    for (uint32_t i = 0; i < 4; ++i)
        vtxColors[i] = src.u32(0x54 + 4 * i, 0x00405554);
    if (n && texCoords.cap)
        texCoords.copy(src + 0x68, n);
    const ResPtr list = set->materialList;
    const ResPtr res = list + int32_t(list.u32(0xC + 4 * int64_t(src.u16(0x64, 0x004055CC)), 0x004055D4));
    void* mem = albw::font::allocateFirst(Material::k3dsSize, 4, sizeof(Material));   // 0x00404138
    material = mem ? new (mem) Material(res, *set) : nullptr;
}

// 0x00405138. The content's colors are read a byte at a time and put together, as one little-endian word.
Window::Window(ResPtr block, ResPtr override, const BuildArgSet& args) : Pane(block, args) {
    albw_crt::vecCtor<uint32_t>(contentColors, [](uint32_t* c) { *c = 0xFFFFFFFF; }, 4);   // 0x003E6760 each
    ResPtr src = override;
    const ResBlockSet* set;
    if (override) {
        set = args.overrideResBlockSet;
    } else {
        src = block;
        set = args.resBlockSet;
    }
    const uint8_t bits = src.u8(0x65, 0x00405184);
    kind = uint8_t(bits >> 2 & 3);
    if (bits & 2)
        windowFlags = 1;
    if (bits & 1)
        windowFlags |= 2;
    if (bits & 0x10)
        windowFlags |= 4;
    const ResPtr content = src + int32_t(src.u32(0x68, 0x004051E0));
    uint8_t n = content.u8(0x12, 0x004051E8);
    if (n > 3)
        n = 3;
    if (n)
        texCoords.reserve(n);
    inflation[0] = src.u16(0x54, 0x00405200);
    inflation[1] = src.u16(0x56, 0x00405208);
    inflation[2] = src.u16(0x58, 0x00405210);
    inflation[3] = uint16_t(src.u16(0x5A, 0x00405218));   // ldrsh: compared as signed, nonzero all the same
    if (inflation[0] || inflation[1] || inflation[2] || inflation[3])
        windowFlags |= 8;
    if (kind == 1 || kind == 2) {
        if (kind == 1)
            frameSize[0] = src.u16(0x5C, 0x00405424);
        else
            frameSize[0] = uint16_t(albw_f32_to_u32(size[0]) - src.u16(0x5E, 0x00405464));   // vcvt.u32.f32
        frameSize[1] = src.u16(0x5E, kind == 1 ? 0x0040542C : 0x00405478);
        frameSize[2] = 0;
        frameSize[3] = 0;
        size[1] = float(src.u16(0x60, kind == 1 ? 0x0040543C : 0x00405488));
        flags |= 0x10;
    } else {
        frameSize[0] = src.u16(0x5C, 0x00405264);
        frameSize[1] = src.u16(0x5E, 0x0040526C);
        frameSize[2] = src.u16(0x60, 0x00405274);
        frameSize[3] = src.u16(0x62, 0x0040527C);
    }
    const ResPtr list = set->materialList;
    for (uint32_t i = 0; i < 4; ++i)
        contentColors[i] = content.u32(4 * i, 0x00405298);
    if (n && texCoords.cap)
        texCoords.copy(content + 0x14, n);
    const auto material = [&](uint16_t index, uint32_t reader) -> Material* {
        const ResPtr res = list + int32_t(list.u32(0xC + 4 * uint32_t(index), reader));
        void* mem = albw::font::allocateFirst(Material::k3dsSize, 4, sizeof(Material));   // 0x00404138
        return mem ? new (mem) Material(res, *set) : nullptr;
    };
    contentMaterial = material(content.u16(0x10, 0x00405308), 0x00405310);
    frameNum = 0;
    frames = nullptr;
    const uint8_t count = src.u8(0x64, 0x00405348);
    if (!count)
        return;
    void* mem = albw::font::allocateFirst(uint32_t(count) * 8, 4, sizeof(WindowFrame) * count);   // 0x00404138
    frames = mem ? new (mem) WindowFrame[count] : nullptr;
    if (frames)
        frameNum = count;
    const ResPtr table = src + int32_t(src.u32(0x6C, 0x0040539C));
    for (uint32_t i = 0; int32_t(frameNum) > int32_t(i); ++i) {
        const ResPtr frame = src + int32_t(table.u32(4 * i, 0x004053B8));
        frames[i].textureFlip = frame.u8(2, 0x004053C4);
        frames[i].material = material(frame.u16(0, 0x004053CC), 0x004053D4);
    }
}

// 0x005691D4
Material* Window::getMaterial(uint32_t i) const {
    if (i == 0)
        return contentMaterial;
    const uint8_t f = uint8_t(i - 1);
    return frameNum > f ? frames[f].material : nullptr;
}

// 0x00405024. FIX (A): a frame with no material has its name read through null in the original.
Material* Window::findMaterialByName(ResPtr name_, bool recursive) const {
    if (contentMaterial && isNamed(*contentMaterial, name_, 0x00405048))
        return contentMaterial;
    for (uint32_t i = 0; i < frameNum; ++i) {
        if (!frames[i].material)
            albw::originalFaults(0x00405098, "a window's frame with no material searched by name");
        if (isNamed(*frames[i].material, name_, 0x0040509C))
            return frames[i].material;
    }
    if (recursive)
        for (const ListLink* l = children.prev; l != &children; l = l->prev)
            if (Material* const m = static_cast<const ItemLink<Pane>*>(l)->owner->findMaterialByName(name_, true))
                return m;
    return nullptr;
}

// 0x003FFF2C
void Pane::setColorElement(uint8_t type, uint8_t value) {
    if (type == 0x10)
        alpha = value;
    else
        setVtxColorElement(type, value);   // slot +0x20
}

// 0x004054CC and 0x00405120. FIX (A): a byte past the four colors the original writes over what follows them.
void Picture::setVtxColorElement(uint8_t type, uint8_t value) {
    if (type >= sizeof vtxColors)
        albw::originalFaults(0x004054DC, "a color's byte past a picture's corners");
    reinterpret_cast<uint8_t*>(vtxColors)[type] = value;
}
void Window::setVtxColorElement(uint8_t type, uint8_t value) {
    if (type >= sizeof contentColors)
        albw::originalFaults(0x00405130, "a color's byte past a window's corners");
    reinterpret_cast<uint8_t*>(contentColors)[type] = value;
}

// 0x003FF924. The first character is copied whatever it is.
void Pane::setUserInfo(const char* text) {
    uint32_t n = 0;
    do {
        userInfo[n] = text[n];
        ++n;
    } while (text[n] && n < sizeof(userInfo) - 1);
    userInfo[n] = '\0';
    userInfoLength = n;
}

}  // namespace lyt
}  // namespace nw
