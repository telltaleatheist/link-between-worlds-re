// The AudioTask's prepare written out in the 3DS layout (tests/objects/block_image.h), for startup_audioprep.py's
// comparison: the blocks it makes, and whole the words it may change in objects made before it (startup_audioprep.py's
// pieces(), in the same places).
#ifndef ALBW_TESTS_OBJECTS_AUDIOPREP_IMAGE_H
#define ALBW_TESTS_OBJECTS_AUDIOPREP_IMAGE_H

#include <cstdint>
#include <set>
#include <vector>

#include "block_image.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_system.h"
#include "sound_image.h"
#include "soundprep_image.h"

namespace objtest {
namespace audioprep_image {

using namespace albw::sound;
using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;

// startup_audioprep.py takes these from startup_soundprep.py.
constexpr uint32_t kPlayers = soundprep_image::kPlayers;
constexpr uint32_t kSoundHeap = soundprep_image::kSoundHeap;

inline void named(BlockImage& img, const void* p) {
    if (p)
        img.name(p, a3(p));
}

// An aux bus as 0x0048CB18 makes it (vtable 0x006F525C).
inline void bus(BlockImage& img, const EffectBus& b) {
    W w = img.block(&b);
    w.u32(0, 0x006F525C);
    w.ptr(4, b.owner);
    w.u8(8, uint8_t(b.busId));
    sound_image::offsetList(img, w, 0xC, b.waiting);
    sound_image::offsetList(img, w, 0x1C, b.running);
    sound_image::offsetList(img, w, 0x2C, b.leaving);
    w.u8(0x3C, b.m3C);
}

// The manager (vtable 0x006F762C) with its disposer (0x006F761C) at +0x04.
inline void manager(BlockImage& img, const AudioMgr& m) {
    W w = img.block(&m);
    w.u32(0, 0x006F762C);
    sound_image::disposer(w.sub(4), 0x006F761C, m.singletonDisposer);
    w.ptr(0x14, m.framework);
    w.ptr(0x18, m.third);
    w.ptr(0x1C, m.player);
    w.ptr(0x20, m.holder);
    sound_image::offsetList(img, w, 0x24, m.members);
    if (m.heap)
        img.name(m.heap, m.heap->objectAddress3ds);
    w.ptr(0x34, m.heap);
    w.u8(0x38, m.started);
    w.u8(0x39, m.ownsFramework);
    w.u8(0x3A, m.ownsThird);
    w.u8(0x3B, m.ownsPlayer);
}

inline void third(BlockImage& img, const Part493EAC& t) {
    W w = img.block(&t);
    w.u32(0, 0x006F6778);
    w.ptr(4, t.mgr);
    w.u8(8, t.m08);
    w.u8(9, t.state);
    w.f32(0xC, t.m0C);
}

using Blocks = std::set<const void*>;

// Every block the manager and the start make that is there now: 'aprep' lists only those not there before it.
inline Blocks live() {
    Blocks out;
    const SoundSystem* s = SoundSystem::sInstance;
    const AudioMgr* m = AudioMgr::sInstance;
    auto add = [&](const void* p) {
        if (p)
            out.insert(p);
    };
    add(s->part20);   // the sound system's parts, made before
    add(s->part24);
    if (m) {
        add(m);
        add(m->third);
        add(m->framework);
        add(m->player);
        if (m->framework) {
            add(m->framework->work);
            add(m->framework->userWork);
        }
        if (m->player) {
            add(m->player->streamBuffer);
            add(m->player->playerBuffer);
            add(m->player->userBuffer);
        }
    }
    if (const Part1095EC* b = s->part30) {
        add(b->buses);
        for (int32_t i = 0; b->buses && i < b->busCount; ++i)
            add(b->buses[i]);
    }
    if (s->part34)
        add(s->part34->work);
    return out;
}

// A block the start made that only the library writes into (hooked on the original's side): listed, nothing in it.
inline void empty(BlockImage& img, const void* p, const Blocks& before) {
    if (p && !before.count(p))
        img.block(p);
}

inline void frameworkPieces(BlockImage& img, const Part10B6E0& f) {
    const uint32_t a = a3(&f);
    named(img, f.work);
    named(img, f.userWork);
    if (f.workHeap)
        img.name(f.workHeap, f.workHeap->objectAddress3ds);
    W w = img.at(a + 0x1C);
    w.ptr(0, f.work);
    w.u32(4, f.workSize);
    w.u8(8, f.m24);
    w.u8(9, f.m25);
    w.u8(0xA, f.m26);
    W v = img.at(a + 0x28);
    v.u32(0, uint32_t(f.m28));
    v.u8(4, f.m2C);
    sound_image::systemParams(img.at(a + 0x30), f.params, false);
    img.at(a + 0x50).u32(0, uint32_t(f.params.m20));
    img.at(a + 0x54).u8(0, f.paramsSet);
    img.at(a + 0x58).ptr(0, f.userWork);
    W u = img.at(a + 0x5C);
    u.u8(0, f.userWorkOnly);
    u.u8(1, f.started);
}

inline void playerPieces(BlockImage& img, const Part10B64C& p, const int* soundHeap) {
    const uint32_t a = a3(&p);
    named(img, p.streamBuffer);
    named(img, p.playerBuffer);
    named(img, p.userBuffer);
    W w = img.at(a + 0x120);
    w.ptr(0, p.streamBuffer);
    w.u32(4, p.streamSize);
    w.ptr(8, p.playerBuffer);
    w.u32(0xC, p.playerSize);
    w.u32(0x10, p.playerNeed);
    w.u32(0x14, p.m134);
    w.ptr(0x18, p.userBuffer);
    w.u32(0x1C, p.userSize);
    img.at(a + 0x144).u32(0, p.soundHeap == soundHeap ? kSoundHeap : 0);   // made only by makeSoundHeap
}

// After 'aprep': every block the prepare made, and the pieces of the sound system's objects.
inline void write(BlockImage& img, const std::vector<SoundPlayer>& players, const int* soundHeap, const Blocks& before) {
    for (size_t i = 0; i < players.size(); ++i)
        img.name(&players[i], kPlayers + 0x5C * uint32_t(i));
    img.name(soundHeap, kSoundHeap);
    const SoundSystem* s = SoundSystem::sInstance;
    const AudioMgr* m = AudioMgr::sInstance;
    for (const void* p : {static_cast<const void*>(s->part20), static_cast<const void*>(s->part24),
                          static_cast<const void*>(s->archive), static_cast<const void*>(s->part30),
                          static_cast<const void*>(s->part34)})
        named(img, p);
    W pair = img.at(0x007165A0);
    pair.u32(0, a3(m));
    pair.u32(4, m ? a3(m) + 4 : 0);
    auto made = [&](const void* p) { return p && !before.count(p); };
    if (m) {
        if (made(m))
            manager(img, *m);
        else
            img.name(&m->members.startEnd, a3(m) + 0x24, kNodes);
        if (!made(m))   // the pointers it holds name these, and the parts' pointers to it
            for (const void* p : {static_cast<const void*>(m), static_cast<const void*>(m->framework),
                                  static_cast<const void*>(m->player), static_cast<const void*>(m->third)})
                named(img, p);
        if (made(m->third))
            third(img, *m->third);
        if (made(m->framework))
            sound_image::part10B6E0(img, *m->framework, false);
        if (made(m->player))
            sound_image::part10B64C(img, *m->player, nullptr);
        if (m->framework) {
            empty(img, m->framework->work, before);
            empty(img, m->framework->userWork, before);
        }
        if (m->player) {
            empty(img, m->player->streamBuffer, before);
            empty(img, m->player->playerBuffer, before);
            empty(img, m->player->userBuffer, before);
        }
    }
    if (const Links109758* l = s->links) {
        img.name(&l->list14.startEnd, a3(l) + 0x14, kNodes);
        W w = img.at(a3(l) + 4);
        w.ptr(0, l->framework);
        w.ptr(4, l->third);
        w.ptr(8, l->player);
        w.ptr(0xC, l->holder);
        sound_image::offsetList(img, w, 0x10, l->list14);
    }
    if (s->part20)
        frameworkPieces(img, *s->part20);
    if (s->part24)
        playerPieces(img, *s->part24, soundHeap);
    if (s->archive)
        img.at(a3(s->archive) + 0x2C).ptr(0, s->archive->mgr);
    if (const Part1095EC* b = s->part30) {
        W w = img.at(a3(b) + 4);
        sound_image::listNode(img, w, 0, b->node);
        w.ptr(8, b->mgr);
        w.u32(0xC, uint32_t(b->busCount));
        w.u8(0x10, b->started);
        img.at(a3(b) + 0x18).ptr(0, b->buses);
        if (made(b->buses)) {
            W arr = img.block(b->buses);
            for (int32_t i = 0; i < b->busCount; ++i) {
                arr.ptr(4 * uint32_t(i), b->buses[i]);
                if (b->buses[i])
                    bus(img, *b->buses[i]);
            }
        } else {
            named(img, b->buses);
        }
    }
    if (const Part1064F8* t = s->part34) {
        sound_image::listNode(img, img.at(a3(t) + 4), 0, t->node);
        img.at(a3(t) + 0x14).ptr(0, t->work);
        empty(img, t->work, before);
        if (!made(t->work))
            named(img, t->work);
        if (Part10C51C* c = t->part0C) {
            W w = img.at(a3(c) + 0xC);
            w.u32(0, c->listenerCount);
            sound_image::ring(img, w, 4, c->listeners);
        }
        if (Params10C5EC* q = t->params)
            sound_image::ring(img, img.at(a3(q) + 0x64), 0, q->link);
    }
}

}  // namespace audioprep_image
}  // namespace objtest

#endif
