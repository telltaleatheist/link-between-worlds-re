// The sound system's part of the root's prepare written out in the 3DS layout (tests/objects/block_image.h), for
// startup_soundprep.py's comparison: the blocks it makes, and whole the words it may change in objects made before it
// (startup_soundprep.py's PIECES, in the same places).
#ifndef ALBW_TESTS_OBJECTS_SOUNDPREP_IMAGE_H
#define ALBW_TESTS_OBJECTS_SOUNDPREP_IMAGE_H

#include <cstdint>
#include <vector>

#include "block_image.h"
#include "game/sound/sound_system.h"
#include "sound_image.h"

namespace objtest {
namespace soundprep_image {

using namespace albw::sound;
using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;

// startup_soundprep.py's made-up addresses.
constexpr uint32_t kAt = 0x20060000;
constexpr uint32_t kPlayers = kAt;
constexpr uint32_t kSoundHeap = kAt + 0x2000;
constexpr uint32_t kArchive = kAt + 0x2100;
constexpr uint32_t kBus0 = kAt + 0x2240;
constexpr uint32_t kBus1 = kAt + 0x2280;
constexpr uint32_t kOwner = kAt + 0x22C0;

inline void names(BlockImage& img, const std::vector<SoundPlayer>& players, EffectBus* const buses[2]) {
    for (size_t i = 0; i < players.size(); ++i)
        img.name(&players[i], kPlayers + 0x5C * uint32_t(i));
    const uint32_t at[2] = {kBus0, kBus1};
    for (int b = 0; b < 2; ++b) {
        img.name(&buses[b]->waiting.startEnd, at[b] + 0xC, kNodes);
        img.name(&buses[b]->running.startEnd, at[b] + 0x1C, kNodes);
        img.name(&buses[b]->leaving.startEnd, at[b] + 0x2C, kNodes);
    }
}

inline void holderPieces(BlockImage& img, const EffectHolder& h) {
    const uint32_t a = a3(&h);
    if (h.heap)
        img.name(h.heap, h.heap->objectAddress3ds);
    img.name(&h.node, a + 0x10, kNodes);
    W w = img.at(a + 4);
    w.ptr(0, h.wrapper);
    w.ptr(4, h.buffer);
    w.ptr(8, h.heap);
    w.ptr(0xC, h.node.prev, kNodes);
    w.ptr(0x10, h.node.next, kNodes);
    img.at(a + 0x18).u8(0, h.kind);
    img.at(a + 0x1C).ptr(0, h.params);
}

inline void busPieces(BlockImage& img, const EffectBus& b, uint32_t at) {
    img.at(at + 8).u8(0, uint8_t(b.busId));
    sound_image::listImpl(img, img.at(at + 0xC), 0, b.waiting);
    sound_image::listImpl(img, img.at(at + 0x1C), 0, b.running);
    sound_image::listImpl(img, img.at(at + 0x2C), 0, b.leaving);
    img.at(at + 0x3C).u8(0, b.m3C);
}

// An ObjArray's header alone (its buffer not listed): the numbers objArray writes there.
template <class T>
void arrayHeader(W w, const sead::ObjArray<T>& a) {
    const uint32_t work = a.work ? a3(a.work) : 0;
    const auto* bytes = static_cast<const unsigned char*>(a.work);
    w.u32(0, uint32_t(a.ptrNum));
    w.u32(4, uint32_t(a.ptrNumMax));
    w.u32(8, work ? work + uint32_t(a.ptrNumMax) * T::k3dsSize : 0);
    w.u32(0xC, a.freeHead ? work + uint32_t((reinterpret_cast<const unsigned char*>(a.freeHead) - bytes) / sizeof(T)) *
                                       T::k3dsSize
                          : 0);
    w.u32(0x10, work);
}

inline void params(BlockImage& img, const MusicMachine1& m) {
    if (const ReverbParams* r = m.reverbParams) {
        img.name(r, a3(r));
        sound_image::reverbParameter(img, img.at(a3(r) + 4), r->p);
    }
    if (const DelayParams* d = m.delayParams) {
        img.name(d, a3(d));
        sound_image::delayParameter(img, img.at(a3(d) + 4), d->p);
    }
}

// After an effect function called alone (startup_soundprep.py's objects): each holder's members, its wrapper, effect
// and buffer record whole, the two buses.
inline void objects(BlockImage& img, EffectBus* const buses[2]) {
    const MusicMachine1* m = SoundSystem::sInstance->machine1;
    const uint32_t at[2] = {kBus0, kBus1};
    for (int b = 0; b < 2; ++b) {
        img.name(&buses[b]->waiting.startEnd, at[b] + 0xC, kNodes);
        img.name(&buses[b]->running.startEnd, at[b] + 0x1C, kNodes);
        img.name(&buses[b]->leaving.startEnd, at[b] + 0x2C, kNodes);
    }
    if (m->fxHeap)
        img.name(m->fxHeap, m->fxHeap->objectAddress3ds);
    for (const void* p : {static_cast<const void*>(m->reverbParams), static_cast<const void*>(m->delayParams)})
        if (p)
            img.name(p, a3(p));
    if (m->reverbParams)
        img.name(&m->reverbParams->p, a3(m->reverbParams) + 4);
    if (m->delayParams)
        img.name(&m->delayParams->p, a3(m->delayParams) + 4);
    img.name(albw::gameTables().filterSizes, 0x00716150);
    for (const EffectHolder* h : {m->reverb, m->delay}) {
        if (!h)
            continue;
        holderPieces(img, *h);
        sound_image::effectBlocks(img, *h, false);
    }
    busPieces(img, *buses[0], kBus0);
    busPieces(img, *buses[1], kBus1);
}

// `made`: the prepare ran (the first time); otherwise it made nothing and only the pieces are listed.
inline void write(BlockImage& img, const std::vector<SoundPlayer>& players, EffectBus* const buses[2], bool made) {
    const SoundSystem* s = SoundSystem::sInstance;
    names(img, players, buses);
    const uint32_t sa = a3(s);
    W level = img.at(sa + 0x10);
    for (uint32_t i = 0; i < 4; ++i)
        level.u32(4 * i, uint32_t(s->m10[i]));
    img.at(sa + 0x78).u8(0, s->m78[0]);
    if (const Part107C90* p = s->part24) {
        const uint32_t pa = a3(p);
        if (made) {
            sound_image::volumeArrays(img, img.at(pa + 0x16C), *p);
        } else {
            arrayHeader(img.at(pa + 0x16C), p->volumes);
            arrayHeader(img.at(pa + 0x16C).sub(0x14), p->playerVolumes);
            arrayHeader(img.at(pa + 0x16C).sub(0x28), p->setters);
        }
    }
    if (const MusicMachine1* m = s->machine1) {
        const uint32_t ma = a3(m);
        if (m->fxHeap)
            img.name(m->fxHeap, m->fxHeap->objectAddress3ds);
        img.at(ma + 0x64).ptr(0, m->fxHeap);
        img.at(ma + 0xD8).u8(0, m->mD8);
        params(img, *m);
        for (const EffectHolder* h : {m->reverb, m->delay}) {
            if (!h)
                continue;
            holderPieces(img, *h);
            if (made) {
                sound_image::effectBlocks(img, *h);
            } else {   // made the first time: only pointed at
                if (h->wrapper)
                    img.name(h->wrapper, a3(h->wrapper));
                if (h->buffer)
                    img.name(h->buffer, a3(h->buffer));
            }
        }
    }
    busPieces(img, *buses[0], kBus0);
    busPieces(img, *buses[1], kBus1);
}

// 'pcalc': each volume ramp's numbers.
inline void ramps(BlockImage& img, const Part107C90& p) {
    for (int32_t i = 0; i < p.volumes.size(); ++i) {
        const Ramp* r = p.volumes.at(i);
        W w = img.at(a3(p.volumes.work) + uint32_t(r - static_cast<const Ramp*>(static_cast<const void*>(p.volumes.work))) *
                                              Ramp::k3dsSize + 4);
        w.f32(0, r->value);
        w.f32(4, r->target);
        w.f32(8, r->step);
        w.u32(0xC, r->frames);
    }
}

// 'pvol': the players' volumes.
inline void volumes(BlockImage& img, const std::vector<SoundPlayer>& players) {
    for (size_t i = 0; i < players.size(); ++i)
        img.at(kPlayers + 0x5C * uint32_t(i) + 0x3C).f32(0, players[i].volume);
}

}  // namespace soundprep_image
}  // namespace objtest

#endif
