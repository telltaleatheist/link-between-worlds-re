// The engine singleton and the boot records written out in the 3DS layout (tests/objects/block_image.h), for
// startup_boot.py's comparison: what the singleton's start (0x0014A834) writes, the words it and the listeners' list
// keep in globals, and what the boot record's name copy writes into the record the loader returned.
#ifndef ALBW_TESTS_OBJECTS_BOOT_IMAGE_H
#define ALBW_TESTS_OBJECTS_BOOT_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "block_image.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/sead/heap.h"
#include "sound_image.h"

namespace objtest {
namespace boot_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;

constexpr uint32_t kInstance = 0x00712468;    // the singleton and its disposer
constexpr uint32_t kListeners = 0x0079DB94;   // the head of the list the listeners join (the count at +0x08)

// sead::FixedSafeString<32> as 0x00297C44 leaves it: the vtable (0x006F5BF8), the pointer to its buffer at +0x0C, its
// room, then the characters and their end, and the last byte of the buffer (set when the string is made).
inline void safeString32(W w, const sead::FixedSafeString<32>& s) {
    w.u32(0, 0x006F5BF8);
    w.u32(4, w.address() + 0xC);
    w.u32(8, 0x20);
    const std::size_t length = std::strlen(s.cstr());
    w.bytes(0xC, s.cstr(), uint32_t(length + 1));
    w.u8(0xC + 0x1F, 0);
}

// One listener (0x3C bytes): a disposer, its node in the list at 0x0079DB94, the pointer to its delegate, the delegate
// (the vtable, the object, the member function as the ARM ABI's pair of words) and the byte that says it is listed.
template <class D>
void listener(BlockImage& img, W w, const D& l, uint32_t vtable, uint32_t delegateVtable,
              uint32_t member, bool listed) {
    sound_image::disposer(w, vtable, l);
    img.name(&l, w.address());
    sound_image::listNode(img, w, 0x10, l.node);
    w.ptr(0x18, l.node.data);
    w.ptr(0x1C, l.node.list);
    img.name(&l.delegate, w.address() + 0x24);
    w.ptr(0x20, &l.delegate);
    w.u32(0x24, delegateVtable);
    w.ptr(0x28, l.delegate.object);
    w.u32(0x2C, member);
    w.u32(0x30, 0);
    w.u8(0x38, listed ? 1 : 0);
}

// The list the listeners join, as a global, after a singleton's start: its head's end and count and the last node's
// next word; the head's own next word only when the list was empty before (`oldLast` null). After a destruction all
// of it (`oldLast` null, `whole`).
inline void listeners(BlockImage& img, bool whole = true, const sead::ListNode* oldLast = nullptr) {
    using Listener = albw::EngineListener<sead::Delegate<albw::EngineSingleton>>;
    img.name(&albw::EngineSingleton::sListeners, kListeners);
    // The nodes of singletons made before (and left behind) are in the list too.
    for (const sead::ListNode* n = albw::EngineSingleton::sListeners.front(); n != albw::EngineSingleton::sListeners.end();
         n = n->next)
        img.name(n, static_cast<const sead::TListNode<Listener>*>(n)->data->objectAddress3ds + 0x10, kNodes);
    W head = img.at(kListeners);
    const sead::ListImpl& list = albw::EngineSingleton::sListeners;
    img.name(&list.startEnd, kListeners, kNodes);
    head.ptr(0, list.startEnd.prev, kNodes);
    if (whole || !oldLast)
        head.ptr(4, list.startEnd.next, kNodes);
    head.u32(8, uint32_t(list.count));
    if (oldLast)
        img.at(static_cast<const sead::TListNode<Listener>*>(oldLast)->data->objectAddress3ds + 0x14)
            .ptr(0, oldLast->next, kNodes);
}

// The two words at 0x00712468: the instance and its disposer.
inline void instanceWords(BlockImage& img) {
    W w = img.at(kInstance);
    w.ptr(0, albw::EngineSingleton::sInstance);
    w.ptr(4, albw::EngineSingleton::sSingletonDisposer_);
}

// Everything 0x0014AE80 writes of the singleton, its destruction's changes left out.
inline void engine(BlockImage& img, const albw::EngineSingleton& e) {
    W w = img.block(&e);
    sound_image::disposer(w, 0x006EF5D8, e);
    w.u32(0x10, e.m10);
    w.ptr(0x14, e.rootTask);
    w.u32(0x18, e.m18 ? sead::Heap::address3ds(e.m18) : 0);   // a heap block's address; null has no block
    w.u32(0x1C, e.m1C ? sead::Heap::address3ds(e.m1C) : 0);
    w.u8(0x20, e.m20);
    w.u8(0x21, e.m21);
    w.u8(0x22, e.m22);
    w.u8(0x23, e.m23);
    w.u8(0x24, e.m24);
    w.u8(0x25, e.m25);
    w.u32(0x28, uint32_t(reinterpret_cast<uintptr_t>(e.m28)));   // only 'binv' sets it, to a number
    W l = w.sub(0x2C);   // the names (0x00297C44)
    l.u8(0, e.locale.m00);
    l.u8(1, e.locale.m01);
    l.u8(2, e.locale.m02);
    l.u8(3, e.locale.m03);
    l.u16(4, e.locale.m04);
    safeString32(l.sub(8), e.locale.region);
    safeString32(l.sub(0x34), e.locale.language);
    l.u16(0x62, e.locale.m62);
    for (uint32_t i = 0; i < sizeof e.locale.address; ++i)
        l.u8(0x64 + i, e.locale.address[i]);
    const uint32_t tail[6] = {e.locale.m106C, e.locale.m1070, e.locale.m1074, e.locale.m1078, e.locale.m107C,
                              e.locale.m1080};
    for (uint32_t i = 0; i < 6; ++i)
        l.u32(0x106C + 4 * i, tail[i]);
    listener(img, w.sub(0x10B0), e.listenerA, 0x006F54FC, 0x006F7AC4, 0x0014A9B4, e.listenerA.connected);
    listener(img, w.sub(0x10EC), e.listenerB, 0x006F54DC, 0x006F7AB8, 0x0014A830, e.listenerB.registered);
    w.ptr(0x1128, e.backgroundLoad);
    w.ptr(0x112C, e.save);
    w.ptr(0x1130, e.gameCoin);
    if (e.block)
        img.name(e.block, a3(e.block));
    w.ptr(0x1134, e.block);
    w.u8(0x1138, e.m1138);
    w.u32(0x113C, e.m113C);
    w.u16(0x1140, e.m1140);
    w.u8(0x1142, e.m1142);
    if (e.block)
        img.block(e.block);   // the 0x10000 bytes: nothing written
}

// What 0x00297AD8 writes of the settings at +0x2C: the region, both names (the language's as far as its longest copy,
// "US_English" and its end), the language, the country, the simple address, the two flags and the user name.
inline void systemSettings(BlockImage& img, const albw::EngineSingleton& e) {
    const albw::BootLocale& l = e.locale;
    W w = img.at(a3(&e) + 0x2C);
    w.u8(1, l.m01);
    w.u8(2, l.m02);
    w.u8(3, l.m03);
    w.bytes(0x8 + 0xC, l.region.cstr(), 3);
    w.bytes(0x34 + 0xC, l.language.cstr(), 11);
    w.u8(0x60, l.region3ds);
    w.u16(0x62, l.m62);
    w.bytes(0x64, l.address, sizeof l.address);
    w.bytes(0x106C, &l.m106C, 0x18);
}

// What 0x001E06D0 writes into the record: its name (as far as it was copied) and the two bytes after the table.
inline void record(BlockImage& img, const albw::ArchiveRecord& r) {
    W name = img.at(a3(&r) + 0x60);
    name.bytes(0, r.name.cstr(), uint32_t(std::strlen(r.name.cstr()) + 1));
    W w = img.at(a3(&r) + 0xE0);
    w.u8(0, r.slotIndex);
    w.u8(1, r.index);
}

}  // namespace boot_image
}  // namespace objtest

#endif
