// What the singleton at 0x0070B800 (0x0012DF9C, 0x0012EEE8) and the screen capture it holds write, in the 3DS layout
// (tests/objects/startup_render.py, 'rgui'; docs/startup-world.md, "Start-up F3"). The bytes each writer marks are
// the ones the original writes.
#ifndef ALBW_TESTS_OBJECTS_GAME_UI_IMAGE_H
#define ALBW_TESTS_OBJECTS_GAME_UI_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "block_image.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/light_buffers.h"
#include "render_image.h"
#include "sound_image.h"

namespace objtest {
namespace game_ui_image {

using W = BlockImage::Writer;
using sound_image::a3;

constexpr uint32_t kInstance = 0x0070B800;   // the instance and its disposer

// A handler of the capture's table as the original stores it: a virtual one as its slot's offset and 1.
struct Handler {
    albw::StateMgr<albw::ScreenCapture>::Func f;
    uint32_t word0, word1;
};
const Handler kHandlers[] = {
    {&albw::ScreenCapture::enterSleep, 4, 1},          {&albw::ScreenCapture::executeSleep, 8, 1},
    {&albw::ScreenCapture::enterReady, 0xC, 1},        {&albw::ScreenCapture::executeReady, 0x10, 1},
    {&albw::ScreenCapture::executeCapture, 0x002319D0, 0}};

inline void handler(W w, uint32_t off, albw::StateMgr<albw::ScreenCapture>::Func f) {
    uint32_t a = 0, b = 0;
    if (f) {
        bool found = false;
        for (const Handler& h : kHandlers)
            if (h.f == f) {
                a = h.word0;
                b = h.word1;
                found = true;
            }
        if (!found) {
            std::fprintf(stderr, "game_ui_image: a handler with no address at 0x%08X\n", w.address() + off);
            std::exit(2);
        }
    }
    w.u32(off, a);
    w.u32(off + 4, b);
}

// The capture's state machine (as sound_image::stateMgr, with the table's virtual handlers).
inline void stateMgr(BlockImage& img, W w, const albw::StateMgr<albw::ScreenCapture>& s) {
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
            handler(t, 8 * i, s.enter[i]);
            handler(t, 8 * (n + i), s.execute[i]);
        }
    } else {
        w.u32(0x18, 0);
        w.u32(0x1C, 0);
    }
    if (s.exit) {
        W t = img.at(a3(s.exit));
        w.u32(0x20, t.address());
        for (uint32_t i = 0; i < n; ++i) {
            t.u32(8 * i, 0);
            t.u32(8 * i + 4, 0);
        }
    } else {
        w.u32(0x20, 0);
    }
}

inline void screenCapture(BlockImage& img, const albw::ScreenCapture& c) {
    W w = img.block(&c);
    w.u32(0, 0x006D3B20);
    w.u32(4, c.m04);
    render_image::commandList(w.sub(8), c.commands);
    stateMgr(img, w.sub(0x4C), c.state);
    w.u8(0x82, c.m82);
    // the command buffer (left as the heap had it) and the records (cleared)
    if (c.commands.commands)
        img.block(c.commands.commands);
    if (c.commands.records) {
        W r = img.block(c.commands.records);
        for (uint32_t i = 0; i < c.commands.recordCapacity * 28; ++i)
            r.u8(i, static_cast<const uint8_t*>(c.commands.records)[i]);
    }
}

inline void captureNode(BlockImage& img, const albw::CaptureNode& n) {
    W w = img.block(&n);
    w.u32(0, 0x006D7798);
    w.u32(4, n.m04);
    w.u32(8, n.m08);
    w.u8(0xC, n.m0C);
    w.u8(0xD, n.m0D);
    w.u8(0xE, n.m0E);
    w.u8(0xF, n.m0F);
    w.u32(0x10, n.m10 ? a3(n.m10) : 0);
    w.u32(0x14, n.m14);
    w.u32(0x18, n.m18);
    w.u32(0x1C, n.m1C);
    w.u16(0x20, uint16_t(n.m20));
    w.u16(0x22, uint16_t(n.m22));
    w.f32(0x24, n.m24);
    w.u32(0x28, n.m28);
    w.u16(0x2C, uint16_t(n.m2C));
    w.u16(0x2E, uint16_t(n.m2E));
    w.f32(0x30, n.m30);
    w.u32(0x34, n.m34);
    sound_image::disposer(w.sub(0x38), 0x006D77EC, n.disposer);
    sound_image::offsetList(img, w, 0x48, n.m48);
    sound_image::offsetList(img, w, 0x58, n.m58);
    w.u32(0x68, n.m68);
    w.u32(0x6C, n.m6C);
    w.u8(0x70, n.m70);
    w.u32(0x74, n.capture ? a3(n.capture) : 0);
    w.u32(0x7C, n.m7C);
    w.u32(0x80, n.m80);
    w.f32(0x84, n.m84);
    w.f32(0x88, n.m88);
    w.u8(0x8E, n.m8E);
    if (n.capture)
        screenCapture(img, *n.capture);
}

// A drawer (0x00420110 and 0x00403FCC, its last vtable `vtable`).
inline void drawer(W w, const albw::FontDrawerBase& d, uint32_t vtable) {
    w.u32(0, vtable);
    w.u32(4, d.rect.block ? a3(d.rect.block) : 0);
    const albw::font::CommandBuffer* const bufs[2] = {&d.rect.commands, &d.rect.tail};
    for (uint32_t k = 0; k < 2; ++k) {
        W b = w.sub(8 + 0x10 * k);
        b.u32(0, bufs[k]->base ? a3(bufs[k]->base) : 0);
        b.u32(4, bufs[k]->used);
        b.u32(8, bufs[k]->size);
        b.u8(0xC, bufs[k]->m0C);
    }
    w.u8(0x2C, d.rect.built);
    w.u8(0x2D, d.rect.m29);
    w.u8(0x30, d.rect.setUpDone);
    w.u8(0x31, d.m31);
    w.u8(0x32, d.m32);
    w.u8(0x33, d.m33);
    w.u8(0x34, d.m34);
    w.u8(0x35, d.m35);
    for (uint32_t i = 0; i < 4; ++i) {
        w.f32(0x5FC + 4 * i, d.m5FC[i]);
        w.u32(0x60C + 4 * i, d.m60C[i]);
    }
}

inline void matrices(W w, const albw::Object70B800Matrices& m) {
    w.u32(0, 0x006F021C);
    for (uint32_t i = 0; i < 16; ++i)
        w.f32(4 + 4 * i, m.m04[i]);
    for (uint32_t i = 0; i < 12; ++i) {
        w.f32(0x44 + 4 * i, m.m44[i]);
        w.f32(0x74 + 4 * i, m.m74[i]);
    }
    w.f32(0xA4, m.mA4);
    w.f32(0xA8, m.mA8);
    w.u32(0xAC, m.mAC);
    w.u32(0xB0, m.mB0);
    w.u8(0xB7, m.mB7);
    w.u8(0xB8, m.mB8);
    w.u8(0xB9, m.mB9);
    w.u8(0xBA, m.mBA);
    w.u8(0xBB, m.mBB);
    w.u32(0xBC, m.mBC);
    w.u32(0xC4, m.mC4);
}

template <int N>
void ptrArray(W w, const albw::PtrArrayBuffer<N>& p) {
    w.u32(0, uint32_t(p.array.ptrNum));
    w.u32(4, uint32_t(p.array.ptrNumMax));
    w.u32(8, p.array.ptrs ? w.address() + 0xC : 0);
}

// The singleton and what it made.
inline void singleton(BlockImage& img, const albw::Object70B800& s) {
    W w = img.block(&s);
    sound_image::disposer(w, 0x006C6370, s.disposer);
    sound_image::disposer(w.sub(0x10), 0x006EF598, s.singletonDisposer);
    drawer(w.sub(0x20), s.drawers20, 0x006EE410);
    matrices(w.sub(0x6B4), s.matrices);
    drawer(w.sub(0x77C), s.drawers77C, 0x006EE410);
    ptrArray(w.sub(0xE10), s.mE10);
    for (uint32_t i = 0; i < 2; ++i)
        ptrArray(w.sub(0xF1C + 0x28C * i), s.mF1C[i]);
    w.u32(0x1434, s.capture ? a3(s.capture) : 0);
    w.u8(0x1438, s.m1438);
    for (uint32_t i = 0; i < 24; ++i)
        w.f32(0x155C + 4 * i, s.stereo.values[i]);
    for (uint32_t i = 0; i < 3; ++i) {
        w.u32(0x182C + 8 * i, s.m182C[i].vram);
        w.u32(0x1830 + 8 * i, s.m182C[i].words);
    }
    w.u32(0x1844, s.m1844);
    w.u32(0x1848, s.m1848);
    w.u32(0x184C, s.m184C);
    if (s.capture)
        captureNode(img, *s.capture);
}

// The instance words, and the identity matrices made the first time (`made44`, `made34`).
inline void globals(BlockImage& img, bool instance, bool made44, bool made34) {
    if (instance) {
        W w = img.at(kInstance);
        w.u32(0, albw::Object70B800::sInstance ? a3(albw::Object70B800::sInstance) : 0);
        w.u32(4, albw::Object70B800::sSingletonDisposer_ ? albw::Object70B800::sSingletonDisposer_->objectAddress3ds : 0);
    }
    if (made44) {
        img.at(0x007270F8).u32(0, albw::gIdentity44Guard);
        for (uint32_t i = 0; i < 16; ++i)
            img.at(0x007AF2D4).f32(4 * i, albw::gIdentity44[i]);
    }
    if (made34) {
        img.at(0x007270F4).u32(0, albw::display::gIdentityGuard);
        for (uint32_t i = 0; i < 12; ++i)
            img.at(0x007AF2A4).f32(4 * i, albw::display::gIdentity[i]);
    }
}

}  // namespace game_ui_image
}  // namespace objtest

#endif
