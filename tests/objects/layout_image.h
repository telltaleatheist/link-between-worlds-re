// What the layout singleton's set-up (0x00503A8C), its archive load (0x00503CA4) and the font drawer's set-up
// (0x003FDFF4) write, in the 3DS layout (tests/objects/startup_render.py, 'rlyt', 'rarc' and 'rshb'). The bytes each
// writer marks are the ones the original writes (docs/startup-world.md, "Start-up F1").
#ifndef ALBW_TESTS_OBJECTS_LAYOUT_IMAGE_H
#define ALBW_TESTS_OBJECTS_LAYOUT_IMAGE_H

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "block_image.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/layout/layout_resource.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"
#include "str_tree_image.h"

namespace objtest {
namespace layout_image {

using W = BlockImage::Writer;
using sound_image::kNodes;

constexpr uint32_t kAllocators = 0x00714C80;

// The drawer's fields (at the singleton's +0xF0) and its block, every byte of it written.
inline void rectDrawer(BlockImage& img, W w, const albw::font::RectDrawer& d) {
    const uint32_t block3ds = d.block ? sead::Heap::address3ds(d.block) : 0;
    auto at = [&](const uint8_t* p) { return p ? block3ds + uint32_t(p - d.block) : 0u; };
    w.u32(0x00, block3ds);
    const albw::font::CommandBuffer* const bufs[2] = {&d.commands, &d.tail};
    for (uint32_t k = 0; k < 2; ++k) {
        W b = w.sub(4 + 0x10 * k);
        b.u32(0, at(bufs[k]->base));
        b.u32(4, bufs[k]->used);
        b.u32(8, bufs[k]->size);
        b.u8(0xC, bufs[k]->m0C);
    }
    w.u32(0x24, d.vertexAddress);
    w.u8(0x28, d.built);
    w.u8(0x29, d.m29);
    w.u8(0x2C, d.setUpDone);
    if (d.block) {
        const uint32_t size = uint32_t(d.tail.base - d.block) + albw::font::RectDrawer::kTailBytes +
                              albw::font::RectDrawer::kVertexBytes;
        img.block(d.block).bytes(0, d.block, size);
    }
}

// The set-up's writes: the factory put at the end of the resource manager's list (its node, the old last node's next,
// the list's last and count) named "arc", the two allocator words, the drawer (when `drawer`: not built before), and
// the archives' slots cleared.
inline void setUp(BlockImage& img, const albw::Object70B898& o, const sead::ResourceMgr& mgr,
                  const sead::ListNode* oldLast, bool drawer) {
    W w = img.block(&o);
    for (uint32_t i = 0; i < albw::Ring0070B898::kEntries; ++i)
        w.u32(0x10 + 4 * i, o.archives[i] ? sead::Heap::address3ds(o.archives[i]) : 0);
    if (drawer)
        rectDrawer(img, w.sub(0xF0), o.rectDrawer);
    const sead::ResourceFactory& f = o.factory;
    sound_image::listNode(img, w, 0x130, f.listNode);
    w.u32(0x13C, f.listNode.list == &mgr.factories ? sead::Heap::address3ds(&mgr) + 0x10 : 0);
    w.bytes(0x14C, f.ext.cstr(), uint32_t(std::strlen(f.ext.cstr()) + 1));
    const uint32_t head = sead::Heap::address3ds(&mgr) + 0x10;
    // A node of the list: its head, or a factory's node at +0x10.
    auto node = [&](const sead::ListNode* n) {
        const uint32_t at = n == &mgr.factories.startEnd
                                ? head
                                : static_cast<const sead::TListMember<sead::ResourceFactory>*>(n)->data->objectAddress3ds +
                                      0x10;
        img.name(n, at, kNodes);
        return at;
    };
    node(&mgr.factories.startEnd);
    node(f.listNode.prev);
    W m = img.at(head);
    m.ptr(0, mgr.factories.startEnd.prev, kNodes);
    m.u32(8, uint32_t(mgr.factories.count));
    if (oldLast == &mgr.factories.startEnd)
        m.ptr(4, mgr.factories.startEnd.next, kNodes);
    else if (oldLast != &f.listNode)   // its own node (a second set-up) is the singleton's, written above
        img.at(node(oldLast)).ptr(4, oldLast->next, kNodes);
    W a = img.at(kAllocators);
    a.u32(0, albw::font::gAllocators[0] ? sead::Heap::address3ds(&o) + 0x16C : 0);
    a.u32(4, albw::font::gAllocators[1] ? sead::Heap::address3ds(&o) + 0x16C : 0);
}

// A layout archive resource (layout_resource.h) and what its create_ made: every byte of the resource's block (the
// factory clears it), the archive's block (none of it written by code), the font links, and the texture holders and
// infos.
// `fromHolder`: the first of the accessor's holders to write (those before it were written by an earlier op);
// `archive` and `fonts`: whether to name the archive's block and write the font links.
inline void archiveResource(BlockImage& img, const albw::LayoutArchiveResource& r, std::size_t fromHolder = 0,
                            bool archive = true, bool fonts = true) {
    using nw::lyt::ListLink;
    using Map = nw::lyt::LayoutResourceAccessor::Textures;
    static const uint8_t kZero[albw::LayoutArchiveResource::k3dsSize] = {};
    W w = img.block(&r);
    const uint32_t at = w.address();
    w.bytes(0, kZero, albw::LayoutArchiveResource::k3dsSize);   // 0x0010E1C0
    w.u32(0, 0x006D3B80);
    w.u32(0xC, at);
    if (r.data && reinterpret_cast<uintptr_t>(r.data) >= 0x10000) {
        w.u32(0x14, sead::Heap::address3ds(r.data));
        if (archive)
            img.block(r.data);   // the read's bytes: the file device writes them, not the code
    }
    w.u32(0x18, r.dataSize);
    w.u32(0x1C, r.roundupSize);
    w.u32(0x20, r.flags);
    w.u32(0x24, 0x006F5B80);
    w.u32(0x28, at + 0x30);
    w.u32(0x2C, 0x80);
    w.bytes(0x30, r.name.buffer, 0x80);
    w.u8(0xB0, r.slotIndex);
    w.u8(0xB1, uint8_t(r.recordIndex));

    const nw::lyt::LayoutResourceAccessor& a = r.accessor;
    const uint32_t acc = at + albw::LayoutArchiveResource::kAccessorAt;
    W x = w.sub(albw::LayoutArchiveResource::kAccessorAt);
    x.u32(0, 0x006D7858);
    const nw::lyt::ArcExtractor& e = a.extractor;
    const uint32_t arc = e.archive ? sead::Heap::address3ds(e.archive) : 0;
    x.u32(0x04, arc);
    x.u32(0x08, e.fatSet ? arc + 0x14 : 0);
    x.u32(0x0C, e.namesOffset ? arc + e.namesOffset : 0);
    x.u32(0x10, uint32_t(e.entryCount));
    x.u32(0x14, e.entriesOffset ? arc + e.entriesOffset : 0);
    x.u32(0x18, e.dataSet ? arc + e.dataOffset : 0);
    x.u8(0x1C, e.endian);
    x.u32(0x20, a.archive ? sead::Heap::address3ds(a.archive) : 0);
    auto link = [&](const ListLink* l) -> uint32_t {
        if (!l)
            return 0;
        if (l == &a.fonts)
            return acc + 0x28;
        if (l == &a.m34)
            return acc + 0x34;
        return sead::Heap::address3ds(l);
    };
    x.u32(0x24, a.fontCount);
    x.u32(0x28, link(a.fonts.prev));
    x.u32(0x2C, link(a.fonts.next));
    x.u32(0x30, a.m30);
    x.u32(0x34, link(a.m34.prev));
    x.u32(0x38, link(a.m34.next));
    x.bytes(0x3C, a.root, 0x40);
    for (const ListLink* l = a.fonts.next; fonts && l && l != &a.fonts; l = l->next) {
        const auto* f = reinterpret_cast<const nw::lyt::FontRefLink*>(l);
        W b = img.block(f);
        b.u32(0, link(f->link.prev));
        b.u32(4, link(f->link.next));
        b.bytes(8, f->name, f->nameLength + 1);
        b.u32(0x88, f->font ? sead::Heap::address3ds(f->font) : 0);
        b.u8(0x8C, f->own);
    }

    auto node = [&](const Map::Node* n) {
        return n ? at + 0x144 + Map::Node::k3dsSize * uint32_t(n - a.nodes) : 0u;
    };
    auto info = [](const nw::lyt::TexInfo* i) { return i ? sead::Heap::address3ds(i) : 0u; };
    W m = w.sub(albw::LayoutArchiveResource::kAccessorAt + 0x7C);
    m.u32(0, node(a.textures.root));
    m.u32(4, node(a.textures.freeHead));
    m.u32(8, node(a.textures.nodes));
    m.u32(0xC, uint32_t(a.textures.count));
    m.u32(0x10, uint32_t(a.textures.most));
    for (int32_t i = 0; i < nw::lyt::LayoutResourceAccessor::kNodes; ++i) {
        const Map::Node& n = a.nodes[i];
        W b = w.sub(node(&n) - at);
        if (n.used) {
            b.u32(4, node(n.left));
            b.u32(8, node(n.right));
            b.u8(0xC, n.red);
            b.u32(0x10, 0x006F5988);
            b.u32(0x14, node(&n) + 0x20);
            b.u32(0x18, info(n.value));
            b.u32(0x1C, acc + 0x7C);
            b.bytes(0x20, n.keyBuffer, Map::kKeyBuffer);
        }
        b.u32(0, n.live ? StrTreeNodeVtable<Map>::kWord : node(n.nextFree));
    }
    for (std::size_t k = fromHolder; k < a.holders.size(); ++k) {
        nw::lyt::TexInfo* const* h = a.holders[k];
        img.block(h).u32(0, info(*h));
        const nw::lyt::TexInfo* t = *h;
        if (!t)
            continue;
        W b = img.block(t);
        b.u32(0, t->m00);
        b.u16(4, t->width);
        b.u16(6, t->height);
        if (t->loaded) {
            b.u8(8, t->format);
            b.u8(9, t->m09);
        }
        b.u16(0xC, t->realWidth);
        b.u16(0xE, t->realHeight);
        b.u32(0x10, t->physical);
    }
}

// The archive load's writes (0x00503CA4 from 0x00503DA8): the slot, its ring entry (the resource's +0xB4, the word
// 0xB4 for none), the ring's count and index when it had room (`count`: the count before), and the resource.
inline void archiveLoad(BlockImage& img, const albw::Object70B898& o, uint32_t index, int32_t count, bool loaded) {
    W w = img.block(&o);
    const sead::NamedResource* r = o.archives[index];
    w.u32(0x10 + 4 * index, r ? sead::Heap::address3ds(r) : 0);
    if (!loaded)
        return;
    w.u32(0xAC + 4 * index, (r ? sead::Heap::address3ds(r) : 0) + 0xB4);
    if (count < o.ring.ringSize) {
        int32_t at = count + o.ring.ringHead;
        if (at >= o.ring.ringSize)
            at -= o.ring.ringSize;
        w.u32(0x64, uint32_t(o.ring.ringCount));
        w.u32(0x68 + 4 * uint32_t(at), uint32_t(o.ring.ring[at]));
    }
    if (const auto* l = dynamic_cast<const albw::LayoutArchiveResource*>(r))
        archiveResource(img, *l);
}

}  // namespace layout_image
}  // namespace objtest

#endif
