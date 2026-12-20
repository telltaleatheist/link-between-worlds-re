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
        w.u32(0x39 + 5 * i, 0xFFFFFFFFu);
        w.u8(0x39 + 5 * i + 4, 0);
    }
}

inline void filter(BlockImage& img, const PostEffectFilter& f) {
    W w = img.block(&f);
    w.u32(0x00, 0);
    w.u32(0x04, 0);
    w.u32(0x08, f.task ? f.task->address3ds : 0);
    w.u32(0x0C, 0);
    w.u32(0x10, uint32_t(f.m10));
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x14 + i, f.color[i]);
    w.u32(0x18, 0);
    w.u32(0x1C, 0);
    w.f32(0x20, f.m20);
    w.u32(0x24, 0);
    for (uint32_t i = 0; i < 3; ++i)
        w.f32(0x28 + 4 * i, f.m28[i]);
    for (uint32_t i = 0; i < 4; ++i)
        w.u8(0x34 + i, 0);
    if (f.task)
        filterTask(img, *f.task);
}

inline void holder(BlockImage& img, const PostEffectHolder& h) {
    W w = img.block(&h);
    sound_image::disposer(w, 0x006EF6AC, h.singletonDisposer);
    w.u32(0x10, h.filter ? h.filter->address3ds : 0);
    w.u32(0x14, h.m14);
    w.u32(0x18, h.m18);
    w.u32(0x1C, h.m1C);
    w.u32(0x20, h.m20);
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
        w.u32(0x3D68 + 4 * i, s.m3D68[i]);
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
    w.u32(0x7CD8, s.m7CD8);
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
