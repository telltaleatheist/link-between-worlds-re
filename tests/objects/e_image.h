// What start-up E makes (src/game/graphics/font_holder.h, res_font.h, src/game/input/pause_menu.h,
// src/game/common/object_0070b850.h, object_0070b898.h) written out in the 3DS layout (tests/objects/block_image.h),
// for startup_render.py's comparison.
#ifndef ALBW_TESTS_OBJECTS_E_IMAGE_H
#define ALBW_TESTS_OBJECTS_E_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "asset_image.h"
#include "block_image.h"
#include "boot_image.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/font_holder.h"
#include "game/graphics/res_font.h"
#include "game/input/pause_menu.h"
#include "inputprep_image.h"
#include "platform/ctr/le_bytes.h"
#include "sound_image.h"

namespace objtest {
namespace e_image {

using W = BlockImage::Writer;
using sound_image::a3;

constexpr uint32_t kFontHolder = 0x0070D780, kPauseHolder = 0x0070BD68, kObject850 = 0x0070B850,
                   kObject898 = 0x0070B898, kFontTable = 0x0076F090, kFontGuard = 0x0070D788,
                   kDefaultView = 0x0079DBA0;   // the static object the pause menu reads (pause_menu.h)

// A singleton's two words: the instance and its disposer.
template <class T>
inline void words(BlockImage& img, uint32_t at) {
    W w = img.at(at);
    w.u32(0, T::sInstance ? a3(T::sInstance) : 0);
    w.u32(4, T::sSingletonDisposer_ ? T::sSingletonDisposer_->objectAddress3ds : 0);
}

// A font file as the original leaves it, read whole into its block by the load: when the font converted it
// (0x004210B4), its offsets turned into addresses in place, each block up to one of a kind it does not know, and the
// magic made CFNU or FFNU once every block is done. Ours keeps the offsets (and marks the magic), so the words are
// made here from them.
// `rebuilt`: the file came in as CFNT or FFNT, so a CFNU or FFNU magic now is the rebuild's (0x004210B4), its offsets
// made addresses; a file that came in as CFNU or FFNU is left as it was.
inline void fontFile(BlockImage& img, const nw::font::FontFile& f, bool rebuilt = true) {
    using albw_ctr::le16;
    using albw_ctr::le32;
    W w = img.at(f.address3ds);
    w.bytes(0, f.bytes, f.size);
    const uint32_t magic = le32(f.bytes);
    const bool done = rebuilt && (magic == nw::font::kMagicCfnu || magic == nw::font::kMagicFfnu);
    // A file left as read: converted up to a block it does not know, or not at all when its header was refused.
    const bool partly = (magic == nw::font::kMagicCfnt && nw::font::isValidBinaryFile(f.bytes, magic, 0x03000000, 2)) ||
                        (magic == nw::font::kMagicFfnt && nw::font::isValidBinaryFile(f.bytes, magic, 0x04000000, 2));
    if (!done && !partly)
        return;
    const bool cfnt = magic == nw::font::kMagicCfnu || magic == nw::font::kMagicCfnt;
    auto move = [&](uint32_t at, bool always) {
        const uint32_t v = le32(f.bytes + at);
        if (always || v)
            w.u32(at, v + f.address3ds);
    };
    uint32_t block = le16(f.bytes + 6);
    for (uint32_t i = 0; i < le16(f.bytes + 0x10); ++i) {
        switch (le32(f.bytes + block)) {
        case nw::font::kBlockFinf:
            if (cfnt) {
                move(block + 0x10, true);
                move(block + 0x14, false);
                move(block + 0x18, false);
            } else {
                move(block + 0x14, true);
                move(block + 0x18, false);
                move(block + 0x1C, false);
            }
            break;
        case nw::font::kBlockCwdh: move(block + 0xC, false); break;
        case nw::font::kBlockCmap: move(block + 0x10, false); break;
        case nw::font::kBlockTglp: move(block + 0x1C, true); break;
        case nw::font::kBlockKrng: case nw::font::kBlockGlgr: break;
        default: return;
        }
        block += le32(f.bytes + block + 4);
    }
}

// Where the table's texts are on the 3DS: literals in 0x0013B020's pool (0x0013B3D0 the empty one, 0x0013B3D4 and
// 0x0013B3E8 the names). Ours are the table's own strings.
inline uint32_t literal3ds(const char* s) {
    if (s == albw::kFontFiles[0].name)
        return 0x0013B3D4;
    if (s == albw::kFontFiles[1].name)
        return 0x0013B3E8;
    if (s == albw::kFontFiles[0].folder || s == albw::kFontFiles[1].folder)
        return 0x0013B3D0;
    std::fprintf(stderr, "e_image: a font name not from the table\n");
    std::exit(2);
}

// The table at 0x0076F090 (two rows of two SafeStrings, vtable 0x006F5988) and its guard (0x0070D788, 1 once filled).
inline void fontTable(BlockImage& img, bool filled) {
    img.at(kFontGuard).u32(0, filled ? 1 : 0);
    if (!filled)
        return;
    W w = img.at(kFontTable);
    for (uint32_t i = 0; i < 2; ++i) {
        w.u32(0x10 * i, 0x006F5988);
        w.u32(0x10 * i + 4, literal3ds(albw::kFontFiles[i].folder));
        w.u32(0x10 * i + 8, 0x006F5988);
        w.u32(0x10 * i + 0xC, literal3ds(albw::kFontFiles[i].name));
    }
}

// nw::font's ResFont (0x48 bytes, vtable 0x006F0AF8); the holder's fonts (0x50 bytes) add the file's name.
inline W resFont(BlockImage& img, const nw::font::ResFont& g) {
    W w = img.block(&g);
    w.u32(0, 0x006F0AF8);
    w.u8(4, g.m04);
    w.u8(5, g.m05);
    const uint32_t file = g.file.bytes ? g.file.address3ds : 0;
    w.u32(8, file);
    if (g.file.bytes)
        w.u32(0xC, g.infoIsCopy ? w.address() + 0x2C : file + g.infoOffset);
    else
        w.u32(0xC, 0);
    const nw::font::TextureObject& t = g.texture;
    W x = w.sub(0x10);
    x.u32(0, t.handle);
    x.u32(4, t.physical);
    x.u16(8, t.height);
    x.u16(0xA, t.width);
    x.u16(0xC, t.sheets);
    x.u8(0xE, t.format);
    x.u8(0xF, t.m0F);
    x.u32(0x10, t.size8);
    w.u32(0x24, g.texture.param);
    w.u32(0x28, g.kerningOffset ? file + g.kerningOffset : 0);
    if (g.file.bytes) {
        if (g.infoIsCopy) {
            const nw::font::FontInformation& i = g.info;
            W y = w.sub(0x2C);
            y.u8(0, i.fontType);
            y.u8(1, i.height);
            y.u8(2, i.width);
            y.u8(3, i.ascent);
            y.u16(4, uint16_t(i.linefeed));
            y.u16(6, i.alterCharIndex);
            y.u16(8, i.defaultWidth);
            y.u8(0xA, i.defaultAdvance);
            y.u8(0xB, i.encoding);
            y.u32(0xC, file + i.glyphs);
            y.u32(0x10, i.widths ? file + i.widths : 0);
            y.u32(0x14, i.maps ? file + i.maps : 0);
        }
        w.u16(0x44, g.sheets);
        w.u16(0x46, uint16_t(g.baseline));
    }
    return w;
}

inline void font(BlockImage& img, const albw::GameFont& g) {
    W w = resFont(img, g);
    w.u32(0x48, 0x006F5988);
    w.u32(0x4C, literal3ds(g.name.cstr()));
}

// The holder: its disposer when made, and the slot of each font made (0x0013B020 writes a slot when it makes its
// font; with no room for one it stops, 0x00420F18).
inline void fontHolder(BlockImage& img, const albw::FontHolder& h, bool made, const bool (&fonts)[2]) {
    W w = img.block(&h);
    if (made)
        sound_image::disposer(w, 0x006EF5B8, h.singletonDisposer);
    for (int i = 0; i < 2; ++i)
        if (fonts[i])
            w.ptr(0x10 + 4 * i, h.fonts[i]);
}

// A page's base (0x00494CF8), at the page's 3DS address.
inline void page(BlockImage& img, W w, const albw::MenuPage& p) {
    sound_image::listNode(img, w, 0x10, p.pageNode);
    sound_image::listNode(img, w, 0x18, p.historyNode);
    w.ptr(0x20, p.input);
    w.ptr(0x24, p.m24);
    w.u32(0x28, p.m28);
    w.u32(0x2C, p.m2C);
    w.u32(0x30, p.m30);
    w.u32(0x34, p.view ? kDefaultView : 0);
    asset_image::safeString64(w.sub(0x38), p.name);
}

inline void item(BlockImage& img, W w, const albw::MenuItem& m) {
    w.u32(0, 0x006F546C);
    w.u32(4, uint32_t(m.index));
    w.u32(8, uint32_t(m.m08));
    w.u32(0xC, m.m0C);
    asset_image::safeString64(w.sub(0x10), m.text);
    sound_image::listNode(img, w, 0x5C, m.node);
}

inline void listPage(BlockImage& img, const albw::ListPage& p) {
    W w = img.block(&p);
    sound_image::disposer(w, 0x006F5488, p);
    page(img, w, p);
    sound_image::listImpl(img, w, 0x84, p.items);
    w.ptr(0x90, p.freeHead);
    w.ptr(0x94, p.slots);
    w.u32(0x98, uint32_t(p.maxItems));
    if (!p.slots)
        return;
    W s = img.block(p.slots);
    const auto* bytes = static_cast<const unsigned char*>(p.slots);
    for (int k = 0; k < 2; ++k) {
        const void* slot = bytes + k * sizeof(albw::MenuItem);
        img.name(slot, s.address() + k * albw::MenuItem::k3dsSize);
        bool used = false;
        for (const sead::ListNode* n = p.items.startEnd.next; n != &p.items.startEnd; n = n->next)
            used = used || static_cast<const sead::TListNode<albw::MenuItem>*>(n)->data == slot;
        if (used)
            item(img, s.sub(k * albw::MenuItem::k3dsSize), *static_cast<const albw::MenuItem*>(slot));
        else
            s.ptr(k * albw::MenuItem::k3dsSize, static_cast<const sead::ObjArray<albw::MenuItem>::FreeSlot*>(slot)->next);
    }
}

inline void viewport(W w, const albw::display::Viewport& v) {
    w.u32(0, 0x006F7A20);
    w.f32(4, v.min[0]);
    w.f32(8, v.min[1]);
    w.f32(0xC, v.max[0]);
    w.f32(0x10, v.max[1]);
    w.u8(0x14, v.posture);
}

inline void menuInput(BlockImage& img, W w, const albw::MenuInput& in) {
    img.name(&in, w.address());
    w.u32(0, 0x006F7A94);
    sound_image::offsetList(img, w, 4, in.pages);
    sound_image::offsetList(img, w, 0x14, in.history);
    w.ptr(0x24, in.current);
    w.u8(0x28, in.m28);
    w.ptr(0x2C, in.area);
    W r = w.sub(0x30);
    sound_image::disposer(r, 0x006F6980, in.wrapper);
    inputprep_image::controllerBase(r.sub(0x10), in.wrapper.base);
    w.u32(0x30 + 0x140, in.wrapper.controller ? a3(in.wrapper.controller) : 0);
    w.u8(0x30 + 0x144, in.wrapper.isEnable);
    if (const sead::Controller* c = in.wrapper.controller)   // its list of wrappers (+0x14C), which the node joins
        img.name(&c->wrappers.startEnd, a3(c) + 0x14C, sound_image::kNodes);
    sound_image::listNode(img, r, 0x148, in.wrapper.node);
    for (uint32_t i = 0; i < sizeof(in.wrapper.padConfig); ++i)
        r.u8(0x170 + i, in.wrapper.padConfig[i]);
    w.u8(0x1C0, in.m1C0);
    w.u32(0x1C4, kDefaultView);
    for (const sead::ListNode* n = in.pages.startEnd.next; n != &in.pages.startEnd; n = n->next)
        img.name(static_cast<const sead::TListNode<albw::MenuPage>*>(n)->data,
                 static_cast<const sead::TListNode<albw::MenuPage>*>(n)->data->objectAddress3ds);
}

// What showing a page changes, whole: the input's history (+0x14, its head and count), the page shown (+0x24) and
// each page's place in the history (+0x18).
inline void menuHistory(BlockImage& img, const albw::MenuInput& in, uint32_t at) {
    for (const sead::ListNode* n = in.pages.startEnd.next; n != &in.pages.startEnd; n = n->next) {
        const albw::MenuPage* p = static_cast<const sead::TListNode<albw::MenuPage>*>(n)->data;
        img.name(p, p->objectAddress3ds);
        img.name(&p->historyNode, p->objectAddress3ds + 0x18, sound_image::kNodes);
    }
    img.name(&in.history.startEnd, at + 0x14, sound_image::kNodes);
    W h = img.at(at + 0x14);
    h.ptr(0, in.history.startEnd.prev, sound_image::kNodes);
    h.ptr(4, in.history.startEnd.next, sound_image::kNodes);
    h.u32(8, uint32_t(in.history.count));
    img.at(at + 0x24).ptr(0, in.current);
    for (const sead::ListNode* n = in.pages.startEnd.next; n != &in.pages.startEnd; n = n->next) {
        const albw::MenuPage* p = static_cast<const sead::TListNode<albw::MenuPage>*>(n)->data;
        W w = img.at(p->objectAddress3ds + 0x18);
        w.ptr(0, p->historyNode.prev, sound_image::kNodes);
        w.ptr(4, p->historyNode.next, sound_image::kNodes);
    }
}

inline void pauseMenu(BlockImage& img, const albw::PauseMenu& m) {
    W w = img.block(&m);
    sound_image::disposer(w, 0x006E16DC, m);
    menuInput(img, w.sub(0x10), m.input);
    img.name(&m.area, w.address() + 0x1D8);
    viewport(w.sub(0x1D8), m.area);
    w.u8(0x1F0, m.m1F0);
    const albw::MenuPage* p = m.input.current;
    if (const auto* lp = dynamic_cast<const albw::ListPage*>(p))
        listPage(img, *lp);
}

inline void pauseHolder(BlockImage& img, const albw::PauseMenuHolder& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006F8000, h.singletonDisposer);
    w.ptr(0x10, h.menu);
    if (h.menu)
        pauseMenu(img, *h.menu);
}

// The default view's target (0x0079DBA0's +0x118), which the menu's input sets when it has none.
inline void defaultView(BlockImage& img) {
    img.at(kDefaultView + 0x118).ptr(0, albw::gDefaultView.m118);
}

inline void object850(BlockImage& img, const albw::Object70B850& o) {
    W w = img.block(&o);
    sound_image::disposer(w, 0x006EF5E8, o.singletonDisposer);
    w.f32(0x10, o.m10[0]);
    w.f32(0x14, o.m10[1]);
    w.u32(0x18, uint32_t(o.m18.ptrNum));
    w.u32(0x1C, uint32_t(o.m18.ptrNumMax));
    w.u32(0x20, w.address() + 0x24);
    w.u8(0xA4, o.mA4);
    w.u8(0xA5, o.mA5);
}

inline void object898(BlockImage& img, const albw::Object70B898& o) {
    W w = img.block(&o);
    sound_image::disposer(w, 0x006F8144, o.singletonDisposer);
    const albw::Ring0070B898& r = o.ring;
    w.u32(0x54, 0x006E36D4);
    w.u32(0x58, w.address() + 0x68);
    w.u32(0x5C, uint32_t(r.ringSize));
    w.u32(0x60, uint32_t(r.ringHead));
    w.u32(0x64, uint32_t(r.ringCount));
    // The entries: each an archive resource's part at +0xB4 once loaded (0x00503DD0); null as the constructor leaves them.
    for (int i = 0; i < albw::Ring0070B898::kEntries; ++i)
        w.u32(0xAC + 4 * i, r.entries[i] ? sead::Heap::address3ds(r.entries[i]) + 0xB4 : 0);
    // The drawer as 0x003FE044 leaves it (its two buffers cleared by 0x003E6A90); +0x24 is not written. The archives
    // at +0x10 are left by the constructor.
    const albw::font::RectDrawer& d = o.rectDrawer;
    w.ptr(0xF0, d.block);
    const albw::font::CommandBuffer* buffers[2] = {&d.commands, &d.tail};
    for (int k = 0; k < 2; ++k) {
        w.ptr(0xF4 + 0x10 * k, buffers[k]->base);
        w.u32(0xF8 + 0x10 * k, buffers[k]->used);
        w.u32(0xFC + 0x10 * k, buffers[k]->size);
        w.u8(0x100 + 0x10 * k, buffers[k]->m0C);
    }
    w.u8(0x118, d.built);
    w.u8(0x119, d.m29);
    w.u8(0x11C, d.setUpDone);
    W f = w.sub(0x120);
    sound_image::disposer(f, 0x006F6E94, o.factory);
    sound_image::listNode(img, f, 0x10, o.factory.listNode);
    f.u32(0x18, o.factory.listNode.data ? o.factory.listNode.data->objectAddress3ds : 0);
    f.u32(0x1C, 0);
    boot_image::safeString32(f.sub(0x20), o.factory.ext);
    w.u32(0x16C, 0x006F8128);
}

}  // namespace e_image
}  // namespace objtest

#endif
