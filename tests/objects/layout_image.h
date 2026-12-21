// What the layout singleton's set-up (0x00503A8C), its archive load (0x00503CA4) and the font drawer's set-up
// (0x003FDFF4) write, in the 3DS layout (tests/objects/startup_render.py, 'rlyt', 'rarc' and 'rshb'). The bytes each
// writer marks are the ones the original writes (docs/startup-world.md, "Start-up F1").
#ifndef ALBW_TESTS_OBJECTS_LAYOUT_IMAGE_H
#define ALBW_TESTS_OBJECTS_LAYOUT_IMAGE_H

#include <cstdint>
#include <cstring>

#include "block_image.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "sound_image.h"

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

}  // namespace layout_image
}  // namespace objtest

#endif
