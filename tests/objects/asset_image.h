// The asset singleton (0x00272570) and what it makes, in the 3DS layout (tests/objects/startup_render.py, 'rasset'):
// the singleton, its three scene environments, its twenty switch environments, the post-effect filter's holder, the
// filter and its task. The bytes each writer marks are the ones the original writes (docs/render-task.md, "The asset
// singleton").
#ifndef ALBW_TESTS_OBJECTS_ASSET_IMAGE_H
#define ALBW_TESTS_OBJECTS_ASSET_IMAGE_H

#include <algorithm>
#include <cstring>
#include <map>

#include "block_image.h"
#include "game/graphics/asset_singleton.h"
#include "instance_image.h"
#include "sound_image.h"

namespace objtest {
namespace asset_image {

using W = BlockImage::Writer;
using namespace albw::display;

constexpr uint32_t kAsset = 0x0070BC60;    // the singleton and its disposer
constexpr uint32_t kHolder = 0x0070BB80;   // the filter's holder and its disposer

// sead::FixedSafeString<64> (vtable 0x006F5C98): the pointer to its buffer at +0x0C, its room, the characters and
// their end, and the buffer's last byte (set when the string is made). A reset ends the string at its first byte and
// leaves the rest, so the bytes written are those of the longest text it has held: each string's longest is kept from
// one image to the next (a case's run images the singleton after every call that can copy into it).
inline void safeString64(W w, const sead::FixedSafeString<64>& s) {
    static std::map<uint32_t, uint32_t> longest;
    uint32_t& n = longest[w.address()];
    n = std::max(n, uint32_t(std::strlen(s.cstr())));
    w.u32(0, 0x006F5C98);
    w.u32(4, w.address() + 0xC);
    w.u32(8, 0x40);
    w.bytes(0xC, s.cstr(), n + 1);
    w.u8(0xC + 0x3F, 0);
}

// The color block (0x0016A878): every byte of it written.
inline void colors(W w, const EnvColors& c) {
    for (int i = 0; i < 4; ++i) {
        w.u32(8 * i, uint32_t(c.counts[i]));
        w.u32(8 * i + 4, w.address() + EnvColors::kOffsets[i]);
    }
    for (uint32_t k = 0; k < 38; ++k)
        w.u32(0x20 + 4 * k, c.words[k]);
}

// An environment as 0x001B8C78 makes it, then as reset (0x001B8B1C), its owner and the reader leave it.
inline void sceneEnv(W w, uint32_t vtable, const SceneEnv& e) {
    w.u32(0, vtable);
    safeString64(w.sub(0x04), e.name);
    for (uint32_t i = 0; i < 3; ++i)
        safeString64(w.sub(0x50 + 0x4C * i), e.characters[i]);
    for (uint32_t i = 0; i < 3; ++i)
        safeString64(w.sub(0x134 + 0x4C * i), e.backgrounds[i]);
    for (uint32_t i = 0; i < 2; ++i)
        safeString64(w.sub(0x218 + 0x4C * i), e.fogs[i]);
    safeString64(w.sub(0x2B0), e.colorSet);
    safeString64(w.sub(0x2FC), e.postEffect);
    for (uint32_t i = 0; i < 4; ++i)
        w.f32(0x348 + 4 * i, e.postEffectColor[i]);
    for (uint32_t i = 0; i < 4; ++i)
        w.f32(0x358 + 4 * i, e.ambient[i]);
    colors(w.sub(0x380), e.colors);
    w.u8(0x57A, e.postEffectFlags);
    w.u8(0x57B, e.fixedFlags);
    w.u8(0x57E, e.m57E);
    if (e.wasReset) {
        for (uint32_t i = 0; i < 2; ++i)
            for (uint32_t k = 0; k < 3; ++k)
                w.f32(0x368 + 0xC * i + 4 * k, e.fixed[i][k]);
        for (uint32_t i = 0; i < 3; ++i)
            w.f32(0x568 + 4 * i, e.effect[i]);
        w.u16(0x574, e.m574);
        w.u16(0x576, e.m576);
        w.u8(0x578, uint8_t(e.m578));
        w.u8(0x579, e.m579);
        w.u8(0x57C, e.m57C);
        w.u8(0x57D, e.changed);
        w.u8(0x57F, e.m57F);
        w.u8(0x580, e.follow);
        w.u16(0x582, e.m582);
        w.u8(0x584, e.m584);
    }
    if (e.kindSet)
        w.u8(0x581, uint8_t(e.kind));
}

// 0x00300BE4's environment: the named one's string, then its count, room and the pointer to its numbers.
inline void switchEnv(W w, const SwitchSceneEnv& e) {
    sceneEnv(w, 0x006DE878, e);
    safeString64(w.sub(0x588), e.envName);
    w.u32(0x5D4, uint32_t(e.count));
    w.u32(0x5D8, uint32_t(e.capacity));
    w.u32(0x5DC, w.address() + 0x5E0);
}

// The filter's task (0x58 bytes, all cleared first by 0x00110490).
inline void filterTask(BlockImage& img, const FilterTask& t) {
    W w = img.block(&t);
    const uint32_t at = w.address();
    for (uint32_t i = 0; i < 0x58; ++i)
        w.u8(i, 0);
    sound_image::disposer(w, 0x006E62C8, t);
    w.u32(0x18, at);
    w.u32(0x20, at + 0x24);
    w.u32(0x24, 0x006F7B6C);   // the delegate: its vtable, the task, and slot +0x08 as the ABI's pair (0x0069C6F0)
    w.u32(0x28, at);
    w.u32(0x2C, 8);
    w.u32(0x30, 1);
    for (uint32_t i = 0; i < 6; ++i) {
        w.u32(0x39 + 5 * i, t.entries[i].word);
        w.u8(0x39 + 5 * i + 4, t.entries[i].flag);
    }
}

// The task's node as the filter's set-up (0x0016CF38) attached it to the first mesh's links (0x004CE68C), the list's
// one member: the list's head (the links' +0x04) before and after it.
inline void filterTaskAttached(BlockImage& img, const PostEffectFilter& f) {
    const FilterTask& t = *f.task;
    if (!t.attachment.attached || !f.instance)
        return;
    const MeshLinks* const l = linksOf(*f.instance, t.attachment.node.list);
    if (!l)
        return;
    W w = img.block(&t);
    const uint32_t head = sound_image::a3(l) + 4;
    w.u32(0x10, head);
    w.u32(0x14, head);
    w.u32(0x1C, head);
    w.u8(0x38, t.attachment.attached);
}

inline void filter(BlockImage& img, const PostEffectFilter& f) {
    W w = img.block(&f);
    w.u32(0x00, instanceAddress(f.instance));
    w.u32(0x04, f.resource ? sead::Heap::address3dsOf(dynamic_cast<const void*>(f.resource)) : 0);
    w.u32(0x08, f.task ? f.task->address3ds : 0);
    w.u32(0x0C, f.animator ? f.animator->address3ds : 0);
    w.u32(0x10, uint32_t(f.m10));
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x14 + i, f.color[i]);
    w.u32(0x18, f.m18);
    w.u32(0x1C, f.m1C);
    w.f32(0x20, f.m20);
    w.u32(0x24, f.heap ? sound_image::a3(f.heap) : 0);
    for (uint32_t i = 0; i < 3; ++i)
        w.f32(0x28 + 4 * i, f.m28[i]);
    w.u8(0x34, f.m34);
    w.u8(0x35, f.m35);
    w.u8(0x36, f.scroll);
    w.u8(0x37, f.morningFog);
    if (f.task) {
        filterTask(img, *f.task);
        filterTaskAttached(img, f);
    }
}

// A model's animator (0x0016A2FC, 0x0016A2A4, 0x0016A02C): its block, its table, its two play arrays, its slots and
// the slots' block of targets and frames.
inline void animator(BlockImage& img, const ModelAnimator& a) {
    W w = img.block(&a);
    const uint32_t at = w.address();
    w.u32(0x00, uint32_t(a.kind));
    w.u32(0x04, uint32_t(a.tableSize));
    w.u32(0x08, a.table ? sound_image::a3(a.table) : 0);
    const AnimatorArray<AnimatorPlay>* plays[2] = {&a.plays0, &a.plays1};
    for (uint32_t k = 0; k < 2; ++k) {
        const AnimatorArray<AnimatorPlay>& p = *plays[k];
        w.u32(0x0C + 12 * k, uint32_t(p.num));
        w.u32(0x10 + 12 * k, uint32_t(p.max));
        w.u32(0x14 + 12 * k, p.ptr ? sound_image::a3(p.ptr) : 0);
        if (!p.ptr)
            continue;
        W x = img.block(p.ptr);
        for (int32_t i = 0; i < p.max; ++i) {
            const AnimatorPlay& e = p.ptr[i];
            W y = x.sub(AnimatorPlay::k3dsSize * uint32_t(i));
            y.u32(0x00, uint32_t(e.m00));
            y.u32(0x04, e.m04 ? sound_image::a3(e.m04) : 0);
            y.f32(0x08, e.m08);
            y.f32(0x0C, e.m0C);
            y.f32(0x10, e.m10);
            y.f32(0x14, e.m14);
            y.u32(0x18, e.m18);
            y.u8(0x1C, e.m1C);
            if (e.m20Set)
                y.f32(0x20, e.m20);
            y.u8(0x24, e.m24);
            y.u8(0x25, e.m25);
            y.u8(0x26, e.m26);
        }
    }
    w.u32(0x24, uint32_t(a.next.count));
    w.u32(0x28, uint32_t(AnimatorRequest::kRoom));
    w.u32(0x2C, at + 0x30);
    w.u32(0x78, uint32_t(a.next.frames));
    w.u8(0x7C, a.next.keep);
    w.u32(0x80, a.m80);
    w.u8(0x84, a.m84);
    w.u8(0x85, a.ready);
    w.f32(0x88, a.m88);
    w.f32(0x8C, a.m8C);
    w.u32(0x90, uint32_t(a.slotCount));
    w.u32(0x94, a.slots ? sound_image::a3(a.slots) : 0);
    w.u32(0x98, uint32_t(a.stepNum));
    w.u32(0x9C, uint32_t(a.stepMax));
    w.u32(0xA0, a.steps ? sound_image::a3(a.steps) : 0);
    w.u32(0xA4, a.effects ? 1 : 0);
    if (a.table) {
        W x = img.block(a.table);
        for (int32_t i = 0; i < a.tableSize; ++i)
            x.u32(4 * uint32_t(i), a.table[i] ? sead::Heap::address3ds(a.table[i]) : 0);
    }
    // the slots' block, by where each array sits in it
    const uint32_t block = a.slotBlock ? sound_image::a3(a.slotBlock) : 0;
    auto in = [&](const void* p) {
        return block + uint32_t(static_cast<const uint8_t*>(p) - static_cast<const uint8_t*>(a.slotBlock));
    };
    if (a.slots) {
        W x = img.block(a.slots);
        if (a.slotBlock)
            img.block(a.slotBlock);
        for (int32_t i = 0; i < a.slotCount; ++i) {
            const AnimatorSlot& s = a.slots[i];
            W y = x.sub(AnimatorSlot::k3dsSize * uint32_t(i));
            y.u32(0x0, s.targets.data ? in(s.targets.data) : 0);
            y.u32(0x4, s.targets.size);
            y.u32(0x8, s.frames.data ? in(s.frames.data) : 0);
            y.u32(0xC, s.frames.size);
            if (s.m10Set)
                y.u8(0x10, s.m10);
            if (s.m11Set)
                y.u8(0x11, s.m11);
            if (s.targets.data) {
                W t = img.at(block).sub(in(s.targets.data) - block);
                for (uint32_t k = 0; k < s.targets.size; ++k)
                    t.u16(2 * k, s.targets.data[k]);
            }
            if (s.frames.data) {
                W t = img.at(block).sub(in(s.frames.data) - block);
                for (uint32_t k = 0; k < s.frames.size; ++k) {
                    const H3dFrame& e = s.frames.data[k];
                    t.u32(32 * k + 0x0, e.key);
                    t.u32(32 * k + 0x4, uint32_t(e.rounds));
                    t.f32(32 * k + 0x8, e.from);
                    t.f32(32 * k + 0xC, e.until);
                }
            }
        }
    }
}

// What 'rfset' compares (startup_render.py): the filter and its task, the animator, each animation's object, each of
// the instance's material states' flags, and the instance's +0x134 and +0x164. When the set-up destroyed the filter's
// old heap: its +0x0C cleared (or the new animator), and the task's place in its heap's list of disposers (+0x0C, the
// next one's node), which the old heap left.
inline void filterSetUp(BlockImage& img, const PostEffectFilter& f, bool destroyedHeap) {
    // what the set-up writes of the filter: +0x00 to +0x24 but its task (+0x08), and +0x34 to +0x37
    W w = img.block(&f);
    w.u32(0x00, instanceAddress(f.instance));
    w.u32(0x04, f.resource ? sead::Heap::address3dsOf(dynamic_cast<const void*>(f.resource)) : 0);
    const auto* file = dynamic_cast<const BchResource*>(f.resource);
    if (destroyedHeap || (file && file->animations.ptrNum > 0))   // an animator made only for a file with animations
        w.u32(0x0C, f.animator ? f.animator->address3ds : 0);
    if (destroyedHeap && f.task && f.task->disposerHeap) {
        const sead::ListNode* const n = f.task->listNode.next;
        const sead::Heap* const h = f.task->disposerHeap;
        img.block(f.task).u32(0x0C, n == &h->disposers.startEnd
                                        ? h->objectAddress3ds + 0x40
                                        : static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data->objectAddress3ds + 8);
    }
    w.u32(0x10, uint32_t(f.m10));
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x14 + i, f.color[i]);
    w.u32(0x18, f.m18);
    w.u32(0x1C, f.m1C);
    w.f32(0x20, f.m20);
    w.u32(0x24, f.heap ? sound_image::a3(f.heap) : 0);
    w.u8(0x34, f.m34);
    w.u8(0x35, f.m35);
    w.u8(0x36, f.scroll);
    w.u8(0x37, f.morningFog);
    if (const FilterTask* t = f.task) {   // and of its task: the attachment and the first entry
        img.block(t).u32(0x39, t->entries[0].word);
        img.block(t).u8(0x3D, t->entries[0].flag);
        filterTaskAttached(img, f);
    }
    if (f.animator) {
        animator(img, *f.animator);
        for (int32_t i = 0; i < f.animator->tableSize; ++i)
            if (const BchAnimation* an = f.animator->table[i])
                objtest::writeBchAnimationObject(img, *an);
    }
    if (const ModelInstance* inst = f.instance) {
        const uint32_t at = instanceAddress(inst);
        img.at(at + 0x134).u32(0, inst->m134);
        img.at(at + 0x164).u32(0, inst->flags);
        if (const BchStateSet* s = inst->states) {
            const uint32_t base = sound_image::a3(s->block);
            for (uint32_t i = 0; i < s->count; ++i)
                img.at(base + BchMaterialState::k3dsSize * i).u16(0, s->states[i].flags);
        }
    }
}

inline void holder(BlockImage& img, const PostEffectHolder& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006EF6AC, h.singletonDisposer);
    w.u32(0x10, h.filter ? h.filter->address3ds : 0);
    w.u32(0x14, h.m14 ? sound_image::a3(h.m14) : 0);
    w.u32(0x18, h.m18 ? sound_image::a3(h.m18) : 0);
    w.u32(0x1C, h.m1C ? sound_image::a3(h.m1C) : 0);
    w.u32(0x20, h.m20 ? sound_image::a3(h.m20) : 0);
    w.u32(0x58, h.heap ? sound_image::a3(h.heap) : 0);
    w.u8(0x5C, h.m5C);
    w.u8(0x5D, h.m5D);
    if (h.filter)
        filter(img, *h.filter);
}

inline void assetSingleton(BlockImage& img, const AssetSingleton& s) {
    W w = img.block(&s);
    const uint32_t at = w.address();
    sound_image::disposer(w, 0x006EF6BC, s.singletonDisposer);
    static constexpr uint32_t kEnvVtables[3] = {0x006CEF1C, 0x006CEF1C, 0x006E6300};
    for (uint32_t i = 0; i < 3; ++i) {
        const SceneEnv* e = s.environments[i];
        w.u32(0x10 + 4 * i, e ? e->address3ds : 0);
        if (!e)
            continue;
        W ew = img.block(e);
        sceneEnv(ew, kEnvVtables[i], *e);
        if (i == 2)
            safeString64(ew.sub(0x588), static_cast<const NamedSceneEnv*>(e)->envName);
    }
    w.u32(0x1C, uint32_t(s.poolCount));
    w.u32(0x20, uint32_t(s.poolCapacity));
    w.u32(0x24, at + 0x28);
    for (uint32_t i = 0; i < 10; ++i)
        switchEnv(w.sub(0x28 + 0x620 * i), s.pool[i]);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x3D68 + 4 * i, s.inUse[i] ? s.inUse[i]->address3ds : 0);
    w.u32(0x3D74, uint32_t(s.switchCount));
    w.u32(0x3D78, uint32_t(s.switchCapacity));
    w.u32(0x3D7C, at + 0x3D80);
    for (uint32_t i = 0; i < 10; ++i)
        switchEnv(w.sub(0x3D80 + 0x620 * i), s.switches[i]);
    colors(w.sub(0x7AC0), s.colors);
    w.u32(0x7CA8, s.sceneEnv ? sound_image::a3(s.sceneEnv) : 0);
    w.u32(0x7CAC, uint32_t(s.m7CAC));
    w.u32(0x7CB4, uint32_t(s.m7CB4));
    w.u32(0x7CB8, uint32_t(s.m7CB8));
    w.u32(0x7CBC, uint32_t(s.m7CBC));
    w.u32(0x7CC0, at + 0x7CC4);
    w.u32(0x7CD8, s.m7CD8 ? s.m7CD8->address3ds : 0);
}

// The two singletons' globals: each instance and its disposer, as the call wrote them.
inline void globals(BlockImage& img, bool asset, bool holder) {
    if (asset) {
        W w = img.at(kAsset);
        w.u32(0, AssetSingleton::sInstance ? AssetSingleton::sInstance->address3ds : 0);
        w.u32(4, AssetSingleton::sSingletonDisposer_ ? AssetSingleton::sInstance->address3ds : 0);
    }
    if (holder) {
        W w = img.at(kHolder);
        PostEffectHolder* const h = PostEffectHolder::sInstance;
        w.u32(0, h ? sound_image::a3(h) : 0);
        w.u32(4, PostEffectHolder::sSingletonDisposer_ && h ? sound_image::a3(h) : 0);
    }
}

}  // namespace asset_image
}  // namespace objtest

#endif
