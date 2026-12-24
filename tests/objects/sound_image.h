// The sound system's start written out in the 3DS layout (tests/objects/block_image.h), for startup_run.py's comparison
// of every block the start allocates: the singleton, each member and what each member allocates, and the two words
// the start sets (0x00711F50 and 0x00714CB8). Vtables and code addresses are written as the original's numbers.
#ifndef ALBW_TESTS_OBJECTS_SOUND_IMAGE_H
#define ALBW_TESTS_OBJECTS_SOUND_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "block_image.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"

namespace objtest {
namespace sound_image {

using namespace albw::sound;
using W = BlockImage::Writer;

inline uint32_t a3(const void* p) { return sead::Heap::address3ds(p); }

// A pointer to member as the original's 8-byte entry: the function's address and an adjustment of 0.
template <class F>
struct PmfName {
    F f;
    uint32_t address;
};

template <class F, std::size_t N>
void pmf(W w, uint32_t off, F f, const PmfName<F> (&names)[N]) {
    uint32_t at = 0;
    if (f) {
        for (const PmfName<F>& n : names)
            if (n.f == f)
                at = n.address;
        if (!at) {
            std::fprintf(stderr, "sound_image: a handler with no address at 0x%08X\n", w.address() + off);
            std::exit(2);
        }
    }
    w.u32(off, at);
    w.u32(off + 4, 0);
}

using M1 = MusicMachine1;
using M2 = MusicMachine2;
using M3 = MusicMachine3;
const PmfName<void (M1::*)()> kM1[] = {
    {&M1::execute0025B618, 0x0025B618}, {&M1::execute00259350, 0x00259350}, {&M1::execute0025B614, 0x0025B614},
    {&M1::execute00259D28, 0x00259D28}, {&M1::execute0025A258, 0x0025A258}, {&M1::execute00259E44, 0x00259E44},
    {&M1::execute0025A668, 0x0025A668}, {&M1::execute0025A4B0, 0x0025A4B0}, {&M1::execute0025A878, 0x0025A878},
    {&M1::execute0025AC00, 0x0025AC00}, {&M1::execute0025A374, 0x0025A374}, {&M1::enter0025AEE8, 0x0025AEE8},
    {&M1::execute0025AE88, 0x0025AE88}, {&M1::execute00259800, 0x00259800}, {&M1::execute00259C6C, 0x00259C6C},
    {&M1::execute0025A56C, 0x0025A56C}, {&M1::execute00259850, 0x00259850}, {&M1::execute00259460, 0x00259460},
    {&M1::execute00259388, 0x00259388}, {&M1::execute0025A460, 0x0025A460}};
const PmfName<void (M1::*)(int32_t)> kM1Exit[] = {{&M1::exit0025AE8C, 0x0025AE8C}};
const PmfName<void (M2::*)()> kM2[] = {
    {&M2::execute00293F30, 0x00293F30}, {&M2::execute00295ABC, 0x00295ABC}, {&M2::execute00296434, 0x00296434},
    {&M2::call002960B4, 0x002960B4},    {&M2::call0029699C, 0x0029699C},    {&M2::call002968E0, 0x002968E0},
    {&M2::call00296844, 0x00296844}};
const PmfName<void (M2::*)(int32_t)> kM2Exit[] = {{nullptr, 0}};
const PmfName<void (M3::*)()> kM3[] = {
    {&M3::enter00258998, 0x00258998},   {&M3::enter00258830, 0x00258830},   {&M3::enter00257E5C, 0x00257E5C},
    {&M3::enter0025825C, 0x0025825C},   {&M3::enter00258778, 0x00258778},   {&M3::enter00258B2C, 0x00258B2C},
    {&M3::enter00258C68, 0x00258C68},   {&M3::execute00257A3C, 0x00257A3C}, {&M3::execute00257A68, 0x00257A68},
    {&M3::execute002587A8, 0x002587A8}, {&M3::execute002583E4, 0x002583E4}, {&M3::execute0025915C, 0x0025915C},
    {&M3::execute00257A38, 0x00257A38}, {&M3::execute0025808C, 0x0025808C}, {&M3::execute002585A0, 0x002585A0},
    {&M3::execute0025862C, 0x0025862C}, {&M3::execute00258890, 0x00258890}, {&M3::execute00258B6C, 0x00258B6C}};
const PmfName<void (M3::*)(int32_t)> kM3Exit[] = {{nullptr, 0}};
const PmfName<void (Entry109A64::*)(float)> kEntry109A64[] = {
    {&Entry109A64::handle0048BCD8, 0x0048BCD8}, {&Entry109A64::handle001DFEB4, 0x001DFEB4},
    {&Entry109A64::handle001DF678, 0x001DF678}, {&Entry109A64::handle001DF968, 0x001DF968},
    {&Entry109A64::handle001DF7F0, 0x001DF7F0}};
const PmfName<void (Pool1078C0Hook::*)(float)> kHook[] = {{&Pool1078C0Hook::call002974F0, 0x002974F0},
                                                     {&Pool1078C0Hook::call002975CC, 0x002975CC}};

// A ring or list head whose own address the writer knows: its two words.
// List nodes and rings are named in a space of their own (a node can sit at the start of a host object whose 3DS
// object has a vtable before it).
constexpr int kNodes = 1;

inline void ringAt(W w, uint32_t off, const void* host, const void* prev, const void* next, BlockImage& img) {
    img.name(host, w.address() + off, kNodes);
    w.ptr(off, prev, kNodes);
    w.ptr(off + 4, next, kNodes);
}

inline void ring(BlockImage& img, W w, uint32_t off, const Ring& r) { ringAt(w, off, &r, r.prev, r.next, img); }
inline void listNode(BlockImage& img, W w, uint32_t off, const sead::ListNode& n) {
    ringAt(w, off, &n, n.prev, n.next, img);
}
inline void listImpl(BlockImage& img, W w, uint32_t off, const sead::ListImpl& l) {
    listNode(img, w, off, l.startEnd);
    w.u32(off + 8, uint32_t(l.count));
}
inline void offsetList(BlockImage& img, W w, uint32_t off, const sead::OffsetList& l) {
    listImpl(img, w, off, l);
    w.u32(off + 0xC, uint32_t(l.offset));
}

// A disposer's place in its heap's list: the heap's head (at +0x40 of the heap) or another disposer's node.
inline uint32_t disposerNode(const sead::ListNode* n, const sead::IDisposer& d) {
    if (!n)
        return 0;
    if (d.disposerHeap && n == &d.disposerHeap->disposers.startEnd)
        return d.disposerHeap->objectAddress3ds + 0x40;
    return static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data->objectAddress3ds + 8;
}

inline void disposer(W w, uint32_t vtable, const sead::IDisposer& d) {
    w.u32(0, vtable);
    w.u32(4, d.disposerHeap ? d.disposerHeap->objectAddress3ds : 0);
    w.u32(8, disposerNode(d.listNode.prev, d));
    w.u32(0xC, disposerNode(d.listNode.next, d));
}

inline void criticalSection(W w, const sead::CriticalSection& cs) {
    disposer(w, 0x006F5B20, cs);
    w.u32(0x10, 1);   // the nn::os critical section as 0x0010DEB0 leaves it
    w.u32(0x14, 0);
    w.u32(0x18, 0);
}

inline void ramp(BlockImage& img, W w, const Ramp& r) {
    img.name(&r, w.address());
    w.u32(0, 0x006F43D0);
    w.f32(4, r.value);
    w.f32(8, r.target);
    w.f32(0xC, r.step);
    w.u32(0x10, r.frames);
    w.ptr(0x14, r.onDone);
}

template <class D, class F, std::size_t N>
void delegate(BlockImage& img, W w, uint32_t vtable, const D& d, const PmfName<F> (&names)[N]) {
    img.name(&d, w.address());
    w.u32(0, vtable);
    w.ptr(4, d.object);
    pmf(w, 8, d.method, names);
}

// An ObjArray and its buffer: the free list the buffer was made with (each slot pointing at the next), the pointers,
// then each object written by `each` (over the free list's word where it writes the same bytes).
template <class T, class F>
void objArray(BlockImage& img, W w, const sead::ObjArray<T>& a, F each) {
    w.u32(0, uint32_t(a.ptrNum));
    w.u32(4, uint32_t(a.ptrNumMax));
    w.ptr(0xC, a.freeHead);
    if (!a.work) {
        w.u32(8, 0);
        w.u32(0x10, 0);
        return;
    }
    const uint32_t n = uint32_t(a.ptrNumMax);
    W b = img.at(a3(a.work));
    const uint32_t pointers = b.address() + n * T::k3dsSize;
    w.u32(8, pointers);
    w.u32(0x10, b.address());
    for (uint32_t i = 0; i < n; ++i)
        b.u32(i * T::k3dsSize, i + 1 < n ? b.address() + (i + 1) * T::k3dsSize : 0);
    for (int32_t i = 0; i < a.ptrNum; ++i) {
        img.name(a.at(i), b.address() + uint32_t(i) * T::k3dsSize);
        b.ptr(n * T::k3dsSize + 4 * uint32_t(i), a.at(i));
    }
    for (int32_t i = 0; i < a.ptrNum; ++i)
        each(b.sub(uint32_t(i) * T::k3dsSize), *a.at(i));
}

// The state machine's 0x24 bytes and its three blocks: the enter and execute table, the exit table, the names.
template <class T, class F, class X, std::size_t N, std::size_t M>
void stateMgr(BlockImage& img, W w, const albw::StateMgr<T>& s, const PmfName<F> (&names)[N],
              const PmfName<X> (&exitNames)[M]) {
    w.u32(0, s.count);
    w.u8(4, uint8_t(s.current));
    w.u8(5, uint8_t(s.previous));
    w.u8(6, s.stateCount);
    w.u32(8, uint32_t(s.nameNum));
    w.u32(0x10, 0);
    w.ptr(0x14, s.owner);
    const uint32_t n = s.stateCount;
    if (s.names) {
        W nb = img.at(a3(s.names));
        w.u32(0xC, nb.address() + 8);
        nb.u32(0, albw::StateMgrBase::kName3dsSize);
        nb.u32(4, uint32_t(s.nameNum));
        for (int32_t i = 0; i < s.nameNum; ++i) {
            W r = nb.sub(8 + albw::StateMgrBase::kName3dsSize * uint32_t(i));
            const char* text = s.names[i].buffer;
            r.u32(0, 0x006F5BBC);
            r.u32(4, r.address() + 0xC);
            r.u32(8, 24);
            r.u8(0xC + 23, uint8_t(text[23]));
            r.bytes(0xC, text, uint32_t(std::strlen(text)) + 1);
        }
    } else {
        w.u32(0xC, 0);
    }
    if (s.enter) {
        W t = img.at(a3(s.enter));
        w.u32(0x18, t.address());
        w.u32(0x1C, t.address() + 8 * n);
        for (uint32_t i = 0; i < n; ++i) {
            pmf(t, 8 * i, s.enter[i], names);
            pmf(t, 8 * (n + i), s.execute[i], names);
        }
    } else {
        w.u32(0x18, 0);
        w.u32(0x1C, 0);
    }
    if (s.exit) {
        W t = img.at(a3(s.exit));
        w.u32(0x20, t.address());
        for (uint32_t i = 0; i < n; ++i)
            pmf(t, 8 * i, s.exit[i], exitNames);
    } else {
        w.u32(0x20, 0);
    }
}

inline void part10C428(BlockImage& img, W w, const Part10C428& p, uint32_t vtable) {
    w.u32(0, vtable);
    w.ptr(4, p.archive, 1);   // the archive player's +0x04 (part10B64C names it in space 1)
    for (uint32_t i = 0; i < 4; ++i) {
        W q = w.sub(8 + 0x10 * i);
        q.u32(0, p.parts[i].m00);
        ring(img, q, 4, p.parts[i].ring);
        q.u32(0xC, p.parts[i].m0C);
    }
    w.f32(0x48, p.m48);
    w.f32(0x4C, p.m4C);
    w.f32(0x50, p.m50);
    w.u8(0x54, p.m54);
    w.u8(0x55, p.m55);
}

inline void node10B7D8(BlockImage& img, W w, const Node10B7D8& n) {
    w.u32(0, 0x006F5784);
    w.f32(4, n.value);
    w.f32(8, n.target);
    w.f32(0xC, n.step);
    w.u32(0x10, n.frames);
    w.ptr(0x14, n.onDone);
    w.u8(0x18, n.m18);
    w.ptr(0x1C, n.parent);
    offsetList(img, w, 0x20, n.children);
    listNode(img, w, 0x30, n.childNode);
}

inline void machine3(BlockImage& img, W w, const MusicMachine3& m) {
    listNode(img, w, 0, m.node);
    w.ptr(8, m.owner);
    w.ptr(0xC, m.handle.sound);
    w.u8(0x10, m.startResult);
    stateMgr(img, w.sub(0x14), m.state, kM3, kM3Exit);
    w.u32(0x38, m.m38);
    w.u32(0x3C, m.m3C);
    w.u32(0x40, uint32_t(m.m40));
    for (uint32_t i = 0; i < 7; ++i)
        w.u32(0x44 + 4 * i, m.m44[i]);
    w.u16(0x60, m.m60);
    w.u16(0x62, m.m62);
    for (uint32_t i = 0; i < 9; ++i)
        w.u8(0x64 + i, m.m64[i]);
}

inline void machine2(BlockImage& img, const MusicMachine2& m) {
    W w = img.block(&m);
    objArray(img, w, m.machines, [&](W e, const MusicMachine3& x) { machine3(img, e, x); });
    for (uint32_t i = 0; i < 5; ++i)
        offsetList(img, w, 0x14 + 0x10 * i, m.lists[i]);
    part10C428(img, w.sub(0x64), m.part64, 0x006F0248);
    w.ptr(0xBC, m.player0);
    w.ptr(0xC0, m.player1);
    stateMgr(img, w.sub(0xC4), m.state, kM2, kM2Exit);
    for (uint32_t i = 0; i < 4; ++i)
        delegate(img, w.sub(0xE8 + 0x10 * i), 0x006F7710, m.delegates[i], kM2);
    w.u32(0x128, m.m128);
    node10B7D8(img, w.sub(0x12C), m.root);
    img.name(&m.root, w.address() + 0x12C);
    objArray(img, w.sub(0x164), m.nodes, [&](W e, const Node10B7D8& x) { node10B7D8(img, e, x); });
    objArray(img, w.sub(0x178), m.ramps, [&](W e, const Ramp& x) { ramp(img, e, x); });
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x18C + 4 * i, uint32_t(m.m18C[i]));
    w.u16(0x19C, m.m19C);
    w.u16(0x19E, m.m19E);
    w.u32(0x1A0, m.m1A0);
    w.u8(0x1A4, m.m1A4);
    w.u8(0x1A5, m.m1A5);
    w.u8(0x1A6, m.m1A6);
    w.u32(0x1A8, m.m1A8);
}

// The game's effects (game/sound/sound_effects.h): a holder's members from +0x04, and the blocks it holds.
inline void reverbParameter(BlockImage& img, W w, const DspReverbParameter& p) {
    img.name(&p, w.address());
    img.name(albw::gameTables().filterSizes, 0x00716150);
    w.u32(0, p.earlyMs);
    w.u32(4, p.fusedMs);
    w.u32(8, p.preDelayMs);
    w.f32(0xC, p.coloration);
    w.f32(0x10, p.damping);
    w.ptr(0x14, p.filterSizes);
    w.f32(0x18, p.earlyGain);
    w.f32(0x1C, p.fusedGain);
    w.u8(0x20, p.highPass);
}
inline void delayParameter(BlockImage& img, W w, const DspDelayParameter& p) {
    img.name(&p, w.address());
    w.u32(0, p.delayMs);
    w.f32(4, p.feedback);
    w.f32(8, p.damping);
    w.u8(0xC, p.surround);
}
// `buffer`: the work buffer's own block listed too (it is new); otherwise only pointed at.
inline void effectBlocks(BlockImage& img, const EffectHolder& h, bool buffer = true) {
    if (h.wrapper) {
        W w = img.block(h.wrapper);
        const bool reverb = dynamic_cast<const ReverbWrapper*>(h.wrapper) != nullptr;   // a kind may be recorded over it
        w.u32(0, reverb ? 0x006F5AF8 : 0x006F5AD0);
        const DspEffect* fx = reverb ? static_cast<const DspEffect*>(static_cast<const ReverbWrapper*>(h.wrapper)->effect)
                                     : static_cast<const DspEffect*>(static_cast<const DelayWrapper*>(h.wrapper)->effect);
        w.ptr(4, fx);
        w.ptr(8, h.wrapper->param());
        if (fx) {
            W e = img.block(fx);
            e.u32(0, fx->buffer ? fx->physical - 0x0C000000u : 0);   // by the address it kept: the block may be freed
            e.u32(4, fx->physical);
            e.u32(8, fx->size);
            e.u8(0xC, fx->assigned);
            e.u8(0xD, fx->m0D);
            e.u8(0xE, fx->m0E);
            e.u8(0xF, fx->m0F);
            e.ptr(0x10, reverb ? static_cast<const void*>(static_cast<const DspReverb*>(fx)->param)
                               : static_cast<const void*>(static_cast<const DspDelay*>(fx)->param));
        }
    }
    if (const EffectBuffer* b = h.buffer) {
        W r = img.block(b);
        disposer(r, 0x006F5230, *b);
        r.u32(0x10, b->size);
        r.ptr(0x14, b->block);
        r.ptr(0x18, b->heap);
        if (b->heap)
            img.name(b->heap, b->heap->objectAddress3ds);
        if (b->block && buffer)
            img.block(b->block);
        else if (b->block)
            img.name(b->block, a3(b->block));
    }
}
inline void effectHolder(BlockImage& img, W x, const EffectHolder& e) {
    if (e.heap)
        img.name(e.heap, e.heap->objectAddress3ds);
    x.ptr(4, e.wrapper);
    x.ptr(8, e.buffer);
    x.ptr(0xC, e.heap);
    listNode(img, x, 0x10, e.node);
    x.u8(0x18, e.kind);
    x.ptr(0x1C, e.params);
    effectBlocks(img, e);
}

inline void machine1(BlockImage& img, const MusicMachine1& m) {
    W w = img.block(&m);
    stateMgr(img, w, m.state, kM1, kM1Exit);
    const auto room = [&w](uint32_t at, const albw::Room& r) {
        w.u8(at, uint8_t(r.kind));
        w.u32(at + 4, uint32_t(r.number));
        w.u16(at + 8, uint16_t(r.m08));
        w.u8(at + 10, r.m0A);
    };
    room(0x24, m.room24);
    room(0x30, m.room30);
    w.u32(0x3C, m.m3C);
    w.u32(0x40, m.m40);
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x44 + 4 * i, uint32_t(m.m44[i]));
    w.u32(0x54, m.m54);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x58 + 4 * i, m.m58[i]);
    if (m.fxHeap)
        img.name(m.fxHeap, m.fxHeap->objectAddress3ds);
    w.ptr(0x64, m.fxHeap);
    w.ptr(0x68, m.reverb);
    w.ptr(0x6C, m.reverbParams);
    w.ptr(0x70, m.delay);
    w.ptr(0x74, m.delayParams);
    for (const EffectHolder* e : {m.reverb, m.delay}) {
        if (!e)
            continue;
        W x = img.block(e);
        x.u32(0, 0x006F675C);
        effectHolder(img, x, *e);
    }
    if (const ReverbParams* e = m.reverbParams) {
        W x = img.block(e);
        x.u32(0, 0x006F71E4);
        reverbParameter(img, x.sub(4), e->p);
    }
    if (const DelayParams* e = m.delayParams) {
        W x = img.block(e);
        x.u32(0, 0x006F70E4);
        delayParameter(img, x.sub(4), e->p);
    }
    W p = w.sub(0x78);
    const Part10A464& q = m.part78;
    disposer(p, 0x006D68BC, q);
    p.ptr(0x10, q.entry);
    p.u32(0x14, q.m14);
    p.u32(0x2C, q.m2C);
    p.u32(0x30, q.m30);
    p.u32(0x34, uint32_t(q.m34));
    p.u32(0x38, uint32_t(q.m38));
    p.u32(0x3C, uint32_t(q.m3C));
    p.u32(0x40, uint32_t(q.m40));
    p.u32(0x44, q.m44);
    p.u32(0x48, q.m48);
    p.u32(0x4C, q.m4C);
    p.u8(0x50, q.m50);
    p.u8(0x51, q.m51);
    p.u32(0x58, q.m58);
    w.u8(0xD8, m.mD8);
    w.u8(0xD9, m.mD9);
    w.u8(0xDA, m.mDA);
    w.u8(0xDB, m.mDB);
}

inline void entry109994(BlockImage& img, W w, const Entry109994& e) {
    w.u32(0, 0x006CE070);
    disposer(w.sub(4), 0x006CE0A4, e.disposer);
    w.ptr(0x14, e.part);
    listNode(img, w, 0x18, e.node);
    listNode(img, w, 0x20, e.node20);
    listImpl(img, w, 0x28, e.list28);
    w.u32(0x34, e.m34);
    w.u32(0x38, e.m38);
    w.u32(0x3C, uint32_t(e.m3C));
    w.f32(0x40, e.m40);
    w.f32(0x44, e.m44);
    w.u8(0x48, e.m48);
    w.u8(0x49, e.m49);
    w.u8(0x4A, e.m4A);
    w.u8(0x4B, e.m4B);
    w.u8(0x4C, e.m4C);
    w.u8(0x4D, e.m4D);
    if (const Part109994* p = e.part) {
        W x = img.block(p);
        x.u32(0, 0x006F59B0);
        const Part10C484& c = p->part;
        part10C428(img, x.sub(4), c, 0x006F59F8);
        x.u32(0x5C, 0x006F5A1C);
        x.ptr(0x60, c.manager);
        x.ptr(0x64, c.player, 1);   // the archive player's +0x04, as at the actor's +0x04
        x.u32(0x68, c.m64);
        for (uint32_t i = 0; i < 6; ++i)
            x.f32(0x6C + 4 * i, c.m68[i]);
        x.u8(0x84, c.m80);
        x.u8(0x85, c.m81);
        x.u8(0x86, c.m82);
    }
}

inline void entry109A64(BlockImage& img, W w, const Entry109A64& e) {
    listNode(img, w, 0, e.node00);
    listNode(img, w, 8, e.node);
    listNode(img, w, 0x10, e.node10);
    listNode(img, w, 0x18, e.node18);
    ringAt(w, 0x20, &e.handle20, e.handle20.sound, e.handle, img);   // the handle's sound (none) and +0x24
    w.ptr(0x28, e.owner);
    w.ptr(0x2C, e.record);
    w.u8(0x30, e.m30);
    w.u32(0x34, e.m34);
    w.u32(0x4C, e.m4C);
    w.u32(0x50, e.m50);
    w.u32(0x54, uint32_t(e.m54));
    w.u32(0x58, uint32_t(e.m58));
    w.u32(0x5C, uint32_t(e.m5C));
    w.u32(0x60, uint32_t(e.m60));
    w.u32(0x64, e.m64);
    w.u32(0x68, e.m68);
    w.u32(0x6C, e.m6C);
    w.u8(0x70, e.m70);
    w.u8(0x71, e.m71);
    w.u32(0x78, e.m78);
    for (uint32_t i = 0; i < 5; ++i)
        delegate(img, w.sub(0x90 + 0x10 * i), 0x006F7ADC, e.delegates[i], kEntry109A64);
    objArray(img, w.sub(0x7C), e.ramps, [&](W x, const Ramp& r) { ramp(img, x, r); });
    w.u32(0xE0, uint32_t(e.mE0));
    w.u32(0xE4, uint32_t(e.mE4));
    w.u32(0xE8, e.mE8);
    w.u32(0xEC, e.mEC);
    w.u32(0xF0, e.mF0);
    w.u32(0xF4, e.mF4);
    w.u32(0xF8, e.mF8);
    w.u32(0xFC, e.mFC);
    w.f32(0x100, e.m100);
    w.f32(0x104, e.m104);
    const uint8_t bytes[10] = {e.m108, e.m109, e.m10A, e.m10B, e.m10C, e.m10D, e.m10E, e.m10F, e.m110, e.m111};
    for (uint32_t i = 0; i < 10; ++i)
        w.u8(0x108 + i, bytes[i]);
    w.ptr(0x114, e.actor);
    w.f32(0x118, e.m118);
    for (uint32_t i = 0; i < 6; ++i)
        w.f32(0x11C + 4 * i, e.m11C[i]);
    w.f32(0x134, e.m134);
}

inline void entry10A4CC(BlockImage& img, W w, const Entry10A4CC& e) {
    listNode(img, w, 0, e.node);
    offsetList(img, w, 8, e.list08);
    w.u32(0x18, e.m18);
    w.u32(0x1C, e.m1C);
    w.u32(0x20, e.m20);
    w.u32(0x24, uint32_t(e.m24));
    w.u32(0x28, uint32_t(e.m28));
    w.u16(0x2C, e.m2C);
    w.u16(0x2E, e.m2E);
    for (uint32_t i = 0; i < 5; ++i)
        ramp(img, w.sub(0x30 + 0x18 * i), e.ramps[i]);
    w.u8(0xA8, e.mA8);
}

inline void part1064F8(BlockImage& img, const Part1064F8& p) {
    W w = img.block(&p);
    w.u32(0, 0x006C7BC0);
    listNode(img, w, 4, p.node);
    w.ptr(0xC, p.part0C);
    w.ptr(0x10, p.params);
    w.ptr(0x14, p.work);
    w.ptr(0x18, p.part18);
    w.ptr(0x1C, p.floats1C);
    w.ptr(0x20, p.floats20);
    w.ptr(0x24, p.floats24);
    w.u32(0x28, 0x006F5108);
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x2C + 4 * i, p.matrix[i]);
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x5C + 4 * i, p.m5C[i]);
    w.ptr(0x8C, p.player);
    for (uint32_t i = 0; i < 4; ++i)
        w.f32(0x90 + 4 * i, p.m90[i]);
    img.name(&p.m5C[9], w.address() + 0x80);
    w.u8(0xA0, p.mA0);
    w.u8(0xA1, p.mA1);
    w.u8(0xA2, p.mA2);
    if (const Part10C51C* c = p.part0C) {
        W x = img.block(c);
        x.u32(0, 0x006F02FC);
        x.u32(4, 0x006F031C);
        x.u32(8, c->m08);
        x.u32(0xC, c->listenerCount);
        ring(img, x, 0x10, c->listeners);
        x.ptr(0x18, c->angles);
        x.u32(0x1C, c->m1C);
        x.f32(0x20, c->m20);
        x.f32(0x24, c->m24);
        x.u32(0x28, uint32_t(c->m28));
        x.u32(0x2C, c->m2C);
        x.u32(0x30, c->m30);
        x.u32(0x34, c->m34);
        x.u8(0x38, c->m38);
    }
    if (const Params10C5EC* q = p.params) {
        W x = img.block(q);
        for (uint32_t i = 0; i < 18; ++i)
            x.f32(4 * i, q->m00[i]);
        x.f32(0x48, q->m48);
        x.f32(0x4C, q->m4C);
        x.f32(0x50, q->m50);
        x.u32(0x54, q->m54);
        x.f32(0x58, q->m58);
        x.f32(0x5C, q->m5C);
        x.u8(0x60, q->m60);
        ring(img, x, 0x64, q->link);
    }
    if (const Part109D78* d = p.part18) {
        W x = img.block(d);
        x.u32(0, 0x006D68A0);
        x.f32(4, d->a04);
        x.f32(8, d->a08);
        x.f32(0xC, d->a0C);
        x.f32(0x10, d->a10);
        x.ptr(0x14, d->owner);
        x.ptr(0x18, d->at80);
        x.f32(0x1C, d->m1C);
        x.f32(0x20, d->m20);
        x.f32(0x24, d->m24);
        ramp(img, x.sub(0x28), d->ramp);
        x.f32(0x40, d->m40);
        x.f32(0x44, d->m44);
        x.u8(0x48, d->m48);
    }
    for (const Floats6* f : {p.floats1C, p.floats20, p.floats24}) {
        if (!f)
            continue;
        W x = img.block(f);
        x.f32(0, f->m00);
        x.f32(4, f->m04);
        x.f32(8, f->m08);
        x.u32(0xC, f->m0C);
        x.f32(0x10, f->m10);
        x.f32(0x14, f->m14);
    }
}

inline void systemParams(W w, const SystemParams& q, bool last = true) {
    w.u32(0, q.m00);
    w.u32(4, q.m04);
    w.u32(8, q.m08);
    w.u32(0xC, q.m0C);
    w.u32(0x10, q.m10);
    w.u32(0x14, q.m14);
    w.u32(0x18, q.m18);
    w.u8(0x1C, q.m1C);
    w.u8(0x1D, q.m1D);
    w.u8(0x1E, q.m1E);   // +0x1F: never written (m1F)
    if (last)
        w.u32(0x20, uint32_t(q.m20));
}

// A framework part: a Part107CFC (vtables 0x006E07F8, 0x006E0844) or the base the audio manager makes (0x006F572C,
// 0x006F5778).
inline void part10B6E0(BlockImage& img, const Part10B6E0& p, bool final_) {
    W w = img.block(&p);
    w.u32(0, final_ ? 0x006E07F8 : 0x006F572C);
    w.u32(4, final_ ? 0x006E0844 : 0x006F5778);
    w.u32(8, p.m08);
    w.u32(0xC, p.m0C);
    w.u32(0x10, p.m10);
    w.u32(0x14, p.m14);
    if (p.workHeap)
        img.name(p.workHeap, p.workHeap->objectAddress3ds);
    w.ptr(0x18, p.workHeap);
    w.ptr(0x1C, p.work);
    w.u32(0x20, p.workSize);
    w.u8(0x24, p.m24);
    w.u8(0x25, p.m25);
    w.u8(0x26, p.m26);
    w.u32(0x28, uint32_t(p.m28));
    w.u8(0x2C, p.m2C);
    systemParams(w.sub(0x30), p.params);
    w.u8(0x54, p.paramsSet);
    w.ptr(0x58, p.userWork);
    w.u8(0x5C, p.userWorkOnly);
    w.u8(0x5D, p.started);
    offsetList(img, w, 0x60, p.list60);
    criticalSection(w.sub(0x70), p.cs);
}

inline void part107CFC(BlockImage& img, const Part107CFC& p) { part10B6E0(img, p, true); }

// The archive player's three arrays (`w` at its +0x16C): a volume ramp, the player it sets and the delegate between, for each
// sound player (0x00320F90).
inline void volumeArrays(BlockImage& img, W w, const Part107C90& p) {
    objArray(img, w, p.volumes, [&](W e, const Ramp& r) { ramp(img, e, r); });
    objArray(img, w.sub(0x14), p.playerVolumes, [&](W e, const PlayerVolume& v) { e.ptr(0, v.player); });
    objArray(img, w.sub(0x28), p.setters, [&](W e, const sead::Delegate1<PlayerVolume, float>& d) {
        e.u32(0, 0x006F7BCC);
        e.ptr(4, d.object);
        e.u32(8, d.method ? 0x00320EBC : 0);
        e.u32(0xC, 0);
    });
}

// An archive player: a Part107C90 (vtables 0x006E0790, 0x006E07D4, 0x006E07EC at +0x11C, and its arrays) or the base
// the audio manager makes (0x006F56C4, 0x006F5708, 0x006F5720).
inline void part10B64C(BlockImage& img, const Part10B64C& p, const Part107C90* final_) {
    W w = img.block(&p);
    w.u32(0, final_ ? 0x006E0790 : 0x006F56C4);
    w.u32(4, final_ ? 0x006E07D4 : 0x006F5708);
    w.u32(8, p.m08);
    w.u32(0xC, p.m0C);
    w.u32(0x10, p.self10 == &p ? w.address() + 4 : 0);
    img.name(&p, w.address() + 4, 1);   // nw::snd's archive player, what an actor set up holds
    w.u32(0x14, p.m14[0]);
    w.u32(0x18, p.m14[1]);
    w.u32(0x1C, p.playerCount);
    w.ptr(0x20, p.players);
    w.u32(0x24, p.m24[0]);
    w.u32(0x28, p.m24[1]);
    w.u32(0x2C, p.m2C);
    ring(img, w, 0x30, p.ring30);
    w.u32(0x38, p.m38);
    ring(img, w, 0x3C, p.ring3C);
    w.u32(0x44, 0x006F0580);
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x48 + 4 * i, p.m48[i]);
    ring(img, w, 0x5C, p.ring5C);
    w.u32(0x64, p.m64);
    ring(img, w, 0x68, p.ring68);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x70 + 4 * i, p.m70[i]);
    ring(img, w, 0x7C, p.ring7C);
    w.u32(0x84, p.m84);
    ring(img, w, 0x88, p.ring88);
    w.u32(0x90, 0x006F0568);
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x94 + 4 * i, p.m94[i]);
    ring(img, w, 0xA8, p.ringA8);
    w.u32(0xB0, p.mB0);
    ring(img, w, 0xB4, p.ringB4);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0xBC + 4 * i, p.mBC[i]);
    ring(img, w, 0xC8, p.ringC8);
    w.u32(0xD0, p.mD0);
    ring(img, w, 0xD4, p.ringD4);
    w.u32(0xF4, p.mF4);
    w.u32(0xF8, 0x006F08E4);
    w.u32(0xFC, w.address() + 0x104);
    w.u32(0x100, p.m100);
    w.u32(0x104, 0x006F0914);
    for (uint32_t i = 0; i < 5; ++i)
        w.u32(0x108 + 4 * i, p.m108[i]);
    w.u32(0x11C, final_ ? 0x006E07EC : 0x006F5720);
    w.ptr(0x120, p.streamBuffer);
    w.u32(0x124, p.streamSize);
    w.ptr(0x128, p.playerBuffer);
    w.u32(0x12C, p.playerSize);
    w.u32(0x130, p.playerNeed);
    w.u32(0x134, p.m134);
    w.ptr(0x138, p.userBuffer);
    w.u32(0x13C, p.userSize);
    w.ptr(0x140, p.part140);
    w.ptr(0x144, p.soundHeap);
    w.u8(0x148, p.m148);
    criticalSection(w.sub(0x14C), p.cs);
    w.u8(0x168, p.m168);
    if (final_)
        volumeArrays(img, w.sub(0x16C), *final_);
    if (const Part10CAAC* c = p.part140) {
        W x = img.block(c);
        x.u32(0, 0x006F6C94);
        x.u32(4, c->m04);
        x.u32(8, c->m08);
        x.u32(0xC, 0x006F6CB4);
        x.u32(0x10, c->m10);
        x.u16(0x214, c->m214);
        x.u8(0x216, c->m216);
        x.u32(0x218, c->m218);
        x.u32(0x21C, c->m21C);
        x.u32(0x220, c->m220);
        x.u32(0x224, c->m224);
        x.u32(0x228, c->m228);
        x.u8(0x22C, c->m22C);
    }
}

inline void part107C90(BlockImage& img, const Part107C90& p) { part10B64C(img, p, &p); }

inline void archive1097A4(BlockImage& img, W x, const Archive1097A4& a) {
    x.u32(0, 0x006F7064);
    x.u8(4, a.kind);
    if (a.heap)
        img.name(a.heap, a.heap->objectAddress3ds);
    x.ptr(8, a.heap);
    x.u32(0xC, a.soundHeapSize);
    x.u32(0x10, a.extra);
    x.f32(0x14, a.scale);
    x.u32(0x18, a.m18);
    x.u32(0x1C, a.m1C);
    x.u32(0x20, 0x006F5988);
    x.ptr(0x24, a.path.str);
    x.u32(0x28, a.memory);
    x.ptr(0x2C, a.mgr);
}

// Everything the start made, from the instance; the two words it sets.
inline void write(BlockImage& img) {
    img.name(kSoundArchivePath, 0x00106010);
    img.name(albw::gameTables().filterSizes, 0x00716150);
    img.name(&gAngles0079D15C, 0x0079D15C);
    W g = img.at(0x00711F50);
    g.ptr(0, SoundSystem::sInstance);
    g.u32(4, SoundSystem::sSingletonDisposer_ ? SoundSystem::sSingletonDisposer_->objectAddress3ds : 0);
    W word = img.at(0x00714CB8);
    const SoundSystem* s = SoundSystem::sInstance;
    if (!s)
        return;
    word.u32(0, g00714CB8);   // the start's last store
    W w = img.block(s);
    disposer(w, 0x006F80D8, s->singletonDisposer);
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x10 + 4 * i, uint32_t(s->m10[i]));
    w.ptr(0x20, s->part20);
    w.ptr(0x24, s->part24);
    w.ptr(0x28, s->links);
    w.ptr(0x2C, s->archive);
    w.ptr(0x30, s->part30);
    w.ptr(0x34, s->part34);
    w.ptr(0x38, s->pool38);
    w.ptr(0x3C, s->pool3C);
    w.ptr(0x40, s->ring40);
    w.ptr(0x44, s->list44);
    w.ptr(0x48, s->pool48);
    w.ptr(0x4C, s->machine2);
    w.ptr(0x50, s->machine1);
    w.ptr(0x54, s->commands);
    w.ptr(0x58, s->player);
    w.ptr(0x5C, s->shadowLink);
    for (uint32_t i = 0; i < 3; ++i)
        w.u32(0x60 + 4 * i, s->m60[i]);
    w.u32(0x6C, uint32_t(s->m6C));
    w.u32(0x70, uint32_t(s->m70));
    w.u16(0x74, s->m74);
    w.u16(0x76, s->m76);
    for (uint32_t i = 0; i < 12; ++i)
        w.u8(0x78 + i, s->m78[i]);
    if (s->part20)
        part107CFC(img, *s->part20);
    if (s->part24)
        part107C90(img, *s->part24);
    if (const Links109758* l = s->links) {
        W x = img.block(l);
        x.u32(0, 0x006F6E1C);
        x.ptr(4, l->framework);
        x.ptr(8, l->third);
        x.ptr(0xC, l->player);
        x.ptr(0x10, l->holder);
        offsetList(img, x, 0x14, l->list14);
    }
    if (const Archive1097A4* a = s->archive) {
        W x = img.block(a);
        x.u32(0, 0x006F7064);
        archive1097A4(img, x, *a);
    }
    if (const Part1095EC* p = s->part30) {
        W x = img.block(p);
        x.u32(0, 0x006F5270);
        listNode(img, x, 4, p->node);
        x.ptr(0xC, p->mgr);
        x.u32(0x10, uint32_t(p->busCount));
        x.u8(0x14, p->started);
        x.ptr(0x18, p->buses);
    }
    if (s->part34)
        part1064F8(img, *s->part34);
    if (const Pool1078C0* p = s->pool38) {
        W x = img.block(p);
        objArray(img, x, p->entries, [&](W e, const Entry109994& v) { entry109994(img, e, v); });
        offsetList(img, x, 0x14, p->list14);
        offsetList(img, x, 0x24, p->list24);
        img.name(&p->hook34, x.address() + 0x34);
        x.ptr(0x34, p->hook34.pool);
        delegate(img, x.sub(0x38), 0x006F7BB4, p->delegate38, kHook);
        img.name(&p->hook48, x.address() + 0x48);
        x.ptr(0x48, p->hook48.pool);
        delegate(img, x.sub(0x4C), 0x006F7BC0, p->delegate4C, kHook);
        ramp(img, x.sub(0x5C), p->ramp5C);
        ramp(img, x.sub(0x74), p->ramp74);
        x.f32(0x8C, p->m8C);
        x.f32(0x90, p->m90);
    }
    if (const Pool107AF8* p = s->pool3C) {
        W x = img.block(p);
        objArray(img, x, p->entries, [&](W e, const Entry109A64& v) { entry109A64(img, e, v); });
        offsetList(img, x, 0x14, p->list14);
        offsetList(img, x, 0x24, p->list24);
        x.u8(0x34, p->m34);
    }
    if (const Ring106FC4* r = s->ring40) {
        W x = img.block(r);
        part10C428(img, x, *r, 0x006F0248);
        listImpl(img, x, 0x58, r->list58);
        x.u32(0x64, r->m64);
        for (uint32_t i = 0; i < 4; ++i)
            x.u32(0x68 + 4 * i, r->m68[i]);
        x.u32(0x78, uint32_t(r->m78));
        x.u32(0x7C, uint32_t(r->m7C));
        x.u32(0x80, r->m80);
        x.u8(0x84, r->m84);
        x.u8(0x85, r->m85);
        x.u8(0x86, r->m86);
    }
    if (const List107AE0* l = s->list44)
        offsetList(img, img.block(l), 0, *l);
    if (const Pool107E6C* p = s->pool48) {
        W x = img.block(p);
        objArray(img, x, p->entries, [&](W e, const Entry10A4CC& v) { entry10A4CC(img, e, v); });
        offsetList(img, x, 0x14, p->list14);
        offsetList(img, x, 0x24, p->list24);
        x.ptr(0x34, p->list34);
        if (p->list34)
            offsetList(img, img.block(p->list34), 0, *p->list34);
    }
    if (s->machine2)
        machine2(img, *s->machine2);
    if (s->machine1)
        machine1(img, *s->machine1);
    if (const Commands107D38* c = s->commands) {
        W x = img.block(c);
        for (uint32_t i = 0; i < 17; ++i) {
            const sead::Delegate1<Commands107D38, int32_t>& d = c->commands[i];
            img.name(&d, x.address() + 0x10 * i);
            x.u32(0x10 * i, 0x006F7B3C);
            x.ptr(0x10 * i + 4, d.object);
            uint32_t at = 0;
            static const uint32_t kAddresses[17] = {0x003217B0, 0x00321738, 0x0032181C, 0x00321800, 0x0032140C,
                                                    0x00321610, 0x0032153C, 0x00321690, 0x00321634, 0x00321560,
                                                    0x00321570, 0x00321650, 0x003213FC, 0x003214AC, 0x003214F4,
                                                    0x00321678, 0x00321660};
            for (uint32_t k = 0; k < 17; ++k)
                if (d.method == Commands107D38::kCommands[k])
                    at = kAddresses[k];
            x.u32(0x10 * i + 8, at);
            x.u32(0x10 * i + 0xC, 0);
        }
    }
}

}  // namespace sound_image
}  // namespace objtest

#endif
