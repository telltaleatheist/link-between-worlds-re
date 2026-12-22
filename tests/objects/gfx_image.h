// What the framework's slot +0x98 (0x00322CF4) allocates and writes outside the GPU manager's own bookkeeping, written out in
// the 3DS layout (tests/objects/block_image.h): the two screen targets, the display state, the two 0x80-byte buffers of
// words, the words main's slot sets (0x00715160, 0x00714FC0, 0x00715148) and the setup the last screen applied (0x0079DF64).
// Vtables are written as the original's numbers.
#ifndef ALBW_TESTS_OBJECTS_GFX_IMAGE_H
#define ALBW_TESTS_OBJECTS_GFX_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/app/app_framework.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_start.h"
#include "sound_image.h"

namespace objtest {
namespace gfx_image {

using namespace albw::display;
using W = BlockImage::Writer;

// sead::ScreenSetup's 0x48 bytes, padding included (0x00110D44 copies it all): its two pointers are the framework's own.
inline void setup(W w, const sead::ScreenSetup& s, const void* pointee) {
    w.u32(0x00, s.m00);
    w.u8(0x04, s.m04);
    w.u8(0x05, s.m05);
    w.u8(0x06, 0);
    w.u8(0x07, 0);
    w.u32(0x08, uint32_t(s.m08));
    w.u32(0x0C, uint32_t(s.m0C));
    w.f32(0x10, s.m10);
    w.f32(0x14, s.m14);
    w.f32(0x18, s.m18);
    w.f32(0x1C, s.m1C);
    w.ptr(0x20, s.m20 ? pointee : nullptr);
    w.u32(0x24, s.m24);
    w.u8(0x28, s.m28);
    for (uint32_t i = 0x29; i < 0x2C; ++i)
        w.u8(i, 0);
    w.u32(0x2C, uint32_t(s.m2C));
    w.u32(0x30, uint32_t(s.m30));
    w.f32(0x34, s.m34);
    w.u8(0x38, s.m38);
    for (uint32_t i = 0x39; i < 0x3C; ++i)
        w.u8(i, 0);
    w.ptr(0x3C, s.m3C ? pointee : nullptr);
    w.u32(0x40, uint32_t(s.m40));
    w.u32(0x44, uint32_t(s.m44));
}

inline void target(BlockImage& img, const ScreenTarget& t, const sead::ScreenSetup& framework) {
    W w = img.block(&t);
    w.u32(0, 0x006F5880);
    w.f32(4, t.m04);
    w.f32(8, t.m08);
    for (int i = 0; i < 4; ++i)
        w.f32(0xC + 4 * i, t.rect[i]);
    setup(w.sub(0x1C), t.setup, &framework);
}

// 0x003CBB00's bytes (the writes it makes, no more), `self` the pointer the block's pointers hold.
inline void stateBlock(W w, const StateBlock& b, const void* self) {
    const uint8_t first[] = {b.m00, b.m01, b.m02, b.m03, b.m04, b.m05, b.m06, b.m07, b.m08, b.m09, b.m0A};
    for (uint32_t i = 0; i < sizeof first; ++i)
        w.u8(i, first[i]);
    w.ptr(0x0C, self);
    w.u8(0x10, b.m10);
    w.u8(0x11, b.m11);
    w.ptr(0x14, self);
    w.u8(0x18, b.m18);
    w.u8(0x19, b.m19);
    w.f32(0x1C, b.m1C);
    w.f32(0x20, b.m20);
    w.f32(0x24, b.m24);
    w.f32(0x28, b.m28);
    w.ptr(0x2C, self);
    w.u8(0x30, b.m30);
    w.u8(0x31, b.m31);
    w.u8(0x32, b.m32);
    w.ptr(0x34, self);
    w.u8(0x38, b.m38);
    w.u8(0x39, b.m39);
    w.u8(0x3C, b.m3C);
    w.u32(0x40, b.m40);
    w.u32(0x44, b.m44);
    w.u8(0x48, b.m48);
    w.u8(0x49, b.m49);
    w.u8(0x4A, b.m4A);
    w.ptr(0x4C, self);
    w.u8(0x50, b.m50);
    w.u8(0x54, b.m54);
    w.u8(0x55, b.m55);
    w.u8(0x56, b.m56);
    w.ptr(0x58, self);
    w.u8(0x5C, b.m5C);
    w.u8(0x5D, b.m5D);
    w.u8(0x5E, b.m5E);
    w.ptr(0x60, self);
    w.f32(0x64, b.m64);
    w.u8(0x68, b.m68);
    w.f32(0x6C, b.m6C);
    w.f32(0x70, b.m70);
    w.f32(0x74, b.m74);
    w.u8(0x78, b.m78);
    w.ptr(0x7C, self);
}

inline void displayState(BlockImage& img, const DisplayState& d) {
    W w = img.block(&d);
    sound_image::disposer(w, 0x006F4FE8, d);
    w.u32(0x10, 0);   // the thread holding the lock: none, as the guard leaves it
    w.u32(0x14, 0);
    sound_image::criticalSection(w.sub(0x18), d.lock);
    w.u32(0x34, 0);
    stateBlock(w.sub(0x54), d.block, &d.block);
    img.name(&d.block, w.address() + 0x54);
    w.u32(0xD4, d.mD4);
    w.u32(0xD8, d.mD8);
    w.u32(0xDC, d.mDC);
    w.u32(0xE0, d.mE0);
    w.u8(0xE4, d.mE4);
    w.u32(0xE8, d.mE8);
    w.u32(0xEC, d.mEC);
    w.u32(0xF0, d.mF0);
    w.u32(0xF4, d.mF4);
    w.u32(0xF8, d.mF8);
    w.u32(0xFC, d.mFC);
}

// The default render state the guard makes on its stack (0x00491260), at a made-up address both sides use.
constexpr uint32_t kRenderStateAt = 0xE8000000;
// A default render state at `w` (0x00491260): its block's own pointers point inside it.
inline void renderStateAt(BlockImage& img, W w, const RenderStateObject& r) {
    w.u32(0, 0x006F5CAC);
    w.u8(0x04, r.m04);
    w.u8(0x05, r.m05);
    w.u32(0x08, r.m08);
    w.u32(0x0C, r.m0C);
    w.u8(0x10, r.m10);
    w.u32(0x14, r.m14);
    w.u32(0x18, r.m18);
    w.u32(0x1C, r.m1C);
    w.u32(0x20, r.m20);
    w.u32(0x24, r.m24);
    w.u32(0x28, r.m28);
    w.f32(0x2C, r.m2C);
    w.f32(0x30, r.m30);
    w.f32(0x34, r.m34);
    w.f32(0x38, r.m38);
    w.u8(0x3C, r.m3C);
    w.u32(0x40, r.m40);
    w.f32(0x44, r.m44);
    w.u8(0x48, r.m48);
    w.u8(0x49, r.m49);
    w.u8(0x4A, r.m4A);
    w.u8(0x4B, r.m4B);
    w.u8(0x4C, r.m4C);
    w.u32(0x50, r.m50);
    w.u32(0x54, r.m54);
    w.u32(0x58, r.m58);
    w.u32(0x5C, r.m5C);
    w.u32(0x60, r.m60);
    w.u32(0x64, r.m64);
    W b = w.sub(0x68);
    struct Named {
        const StateBlock* p;
    } named{&r.block};
    img.name(named.p, w.address() + 0x68);
    stateBlock(b, r.block, named.p);
}

inline void renderState(BlockImage& img, const RenderStateObject& r) { renderStateAt(img, img.at(kRenderStateAt), r); }

// The words of the last screen applied (0x0079DF64) and the three words the slot sets.
inline void globals(BlockImage& img, const LastScreen& l) {
    W w = img.at(0x0079DF64);
    w.u32(0x00, l.m00);
    w.u8(0x04, l.m04);
    w.u8(0x05, l.m05);
    w.u32(0x08, uint32_t(l.m08));
    w.u32(0x0C, uint32_t(l.m0C));
    w.f32(0x10, l.m10);
    w.f32(0x14, l.m14);
    w.f32(0x18, l.m18);
    w.f32(0x1C, l.m1C);
    w.u32(0x24, l.m24);
    w.u8(0x28, l.m28);
    w.u32(0x2C, uint32_t(l.m2C));
    w.u32(0x30, uint32_t(l.m30));
    w.f32(0x34, l.m34);
    w.u8(0x38, l.m38);
    w.u32(0x40, uint32_t(l.m40));
    w.u32(0x44, uint32_t(l.m44));
}

// All of it, after the slot has run.
inline void write(BlockImage& img, const albw::AppFramework& fw) {
    for (const ScreenTarget* t : {fw.m11C, fw.m120})
        if (t)
            target(img, *t, fw.screens);
    img.name(&fw.screens, sead::Heap::address3ds(&fw) + 0xD4);
    if (const DisplayState* d = DisplayState::sInstance)
        displayState(img, *d);
    for (const albw::AppFramework::Pair16C& p : fw.m16C)
        if (p.buffer) {
            W w = img.block(p.buffer);
            for (uint32_t i = 0; i < p.m00; ++i)
                w.u32(4 * i, p.buffer[i]);
        }
    img.at(0x00715160).u32(0, DisplayState::sInstance ? sead::Heap::address3ds(DisplayState::sInstance) : 0);
    img.at(0x00714FC0).u32(0, albw::gpu::hooksObject() ? sead::Heap::address3ds(albw::gpu::hooksObject()) : 0);
    img.at(0x00715148).u32(0, currentTarget() ? sead::Heap::address3ds(currentTarget()) : 0);
    globals(img, lastScreen());
}

}  // namespace gfx_image
}  // namespace objtest

#endif
