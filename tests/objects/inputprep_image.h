// The input task and what its prepare builds (src/game/sead/controller_mgr.h) written out in the 3DS layout
// (tests/objects/block_image.h), for startup_inputprep.py's comparison. nn::hid's accelerometer reader is the library's:
// its bytes (+0x64 of the device) are not written on either side.
#ifndef ALBW_TESTS_OBJECTS_INPUTPREP_IMAGE_H
#define ALBW_TESTS_OBJECTS_INPUTPREP_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/app/game_input.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/controller_wrapper.h"
#include "sound_image.h"
#include "tasks_image.h"

namespace objtest {
namespace inputprep_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;

constexpr uint32_t kTouchDevice = 0x0079D0A0;   // 0x003D37F4's answer on the 3DS
constexpr uint32_t kPadDevice = 0x0079D098;     // 0x003D55A8's
constexpr uint32_t kInstance = 0x00714EE8;

// An element's node in a list whose offset is 4.
inline void node(BlockImage& img, W w, const sead::ListNode& n) { sound_image::listNode(img, w, 4, n); }

// The pad reader (src/game/sdk/pad_reader.h) at +0x14 of the device.
inline void padReader(W w, const albw::PadReader& r, const void* padDevice) {
    if (r.device == padDevice)
        w.u32(0x14, kPadDevice);
    else
        w.ptr(0x14, r.device);
    w.u32(0x18, uint32_t(r.m04));
    const albw::StickClamp& k = r.clamp;
    for (int i = 0; i < 3; ++i) {
        w.u16(0x20 + 2 * i, uint16_t(k.minimum[i]));
        w.u16(0x26 + 2 * i, uint16_t(k.maximum[i]));
    }
    w.u8(0x2C, k.mode);
    w.u16(0x2E, uint16_t(k.range));
    w.f32(0x30, k.scale);
    w.f32(0x34, k.radius);
    w.f32(0x38, k.speed);
    w.f32(0x3C, k.lastLength);
    w.f32(0x40, k.lastChange);
    w.u32(0x4C, uint32_t(r.m38));
    w.u32(0x50, uint32_t(r.m3C));
    if (r.readOnce)   // from the first read that got as far as the buttons
        w.u32(0x1C, r.lastHold);
    w.u8(0x44, r.first);
}

inline void device(BlockImage& img, const sead::CtrDevice& d, const void* touchDevice, const void* padDevice) {
    W w = img.block(&d);
    const uint32_t me = w.address();
    w.u32(0, 0x006F50AC);
    node(img, w, d.node);
    w.u8(0xC, d.id);
    w.ptr(0x10, d.mgr);
    if (d.touchPanel.device == touchDevice)
        w.u32(0x54, kTouchDevice);
    else
        w.ptr(0x54, d.touchPanel.device);
    w.u32(0x58, uint32_t(d.touchPanel.m04));
    w.u32(0x5C, uint32_t(d.touchPanel.m08));
    w.u32(0x60, uint32_t(d.touchPanel.m0C));
    if (d.padReader)
        padReader(w, d.padReaderAt14, padDevice);
    w.u32(0x15BC, d.padReader ? me + 0x14 : 0);
    if (d.padReader && d.padReaderAt14.readOnce) {
        w.u32(0x15C0, d.pad.hold);
        w.u32(0x15C4, d.pad.trigger);
        w.u32(0x15C8, d.pad.release);
        w.u16(0x15CC, uint16_t(d.pad.stickX));
        w.u16(0x15CE, uint16_t(d.pad.stickY));
    }
    w.u32(0x15D0, d.touchPanelReader ? me + 0x54 : 0);
    w.u32(0x15DC, d.accelReader ? me + 0x64 : 0);
    w.ptr(0x15F4, d.debugPadReader);
    w.u32(0x1634, d.readFlags);
}

inline void controllerBase(W w, const sead::ControllerBase& b) {
    w.u32(0, b.padTrig);
    w.u32(4, b.padRelease);
    w.u32(8, b.padRepeat);
    w.u32(0xC, b.pointerFlag);
    w.u32(0x10, uint32_t(b.pointerS32[0]));
    w.u32(0x14, uint32_t(b.pointerS32[1]));
    for (int i = 0; i < 4; ++i)
        w.f32(0x18 + 4 * i, b.pointerBound[i]);
    for (int i = 0; i < 32; ++i) {
        w.u32(0x28 + 4 * i, b.padHoldCounts[i]);
        w.u8(0xA8 + i, b.padRepeatDelays[i]);
        w.u8(0xC8 + i, b.padRepeatPulses[i]);
    }
    w.f32(0xE8, b.leftStickHoldThreshold);
    w.f32(0xEC, b.rightStickHoldThreshold);
    w.f32(0xF0, b.leftStickReleaseThreshold);
    w.f32(0xF4, b.rightStickReleaseThreshold);
    w.u32(0xF8, uint32_t(b.padBitMax));
    w.u32(0xFC, uint32_t(b.leftStickCrossStartBit));
    w.u32(0x100, uint32_t(b.rightStickCrossStartBit));
    w.u32(0x104, uint32_t(b.touchKeyBit));
    w.u32(0x108, uint32_t(b.idleFrame));
    w.u32(0x10C, b.padHold);
    w.f32(0x110, b.pointer[0]);
    w.f32(0x114, b.pointer[1]);
    w.f32(0x118, b.leftStick[0]);
    w.f32(0x11C, b.leftStick[1]);
    w.f32(0x120, b.rightStick[0]);
    w.f32(0x124, b.rightStick[1]);
    w.f32(0x128, b.leftAnalogTrigger);
    w.f32(0x12C, b.rightAnalogTrigger);
}

inline void controller(BlockImage& img, const sead::CtrController& c) {
    W w = img.block(&c);
    w.u32(0, 0x006F53C4);
    controllerBase(w.sub(4), c.base);
    w.u8(0x134, c.id);
    w.ptr(0x138, c.mgr);
    sound_image::offsetList(img, w, 0x13C, c.addons);
    sound_image::offsetList(img, w, 0x14C, c.wrappers);
}

inline void addon(BlockImage& img, const sead::AccelerometerAddon& a) {
    W w = img.block(&a);
    w.u32(0, 0x006F6E50);
    node(img, w, a.node);
    w.u8(0xC, a.id);
    w.ptr(0x10, a.controller);
    w.u8(0x14, a.isValid);
    for (int i = 0; i < 3; ++i) {
        w.f32(0x18 + 4 * i, a.acceleration[i]);
        w.u16(0x24 + 2 * i, uint16_t(a.raw[i]));
    }
}

constexpr uint32_t kGameInput = 0x007124F0;   // the game's input singleton and its disposer

// A controller wrapper in the game's singleton (the game's vtable 0x006E6E20; the base's 0x006F6E2C once destroyed).
inline void wrapper(BlockImage& img, W w, const sead::ControllerWrapper& r) {
    sound_image::disposer(w, 0x006E6E20, r);
    controllerBase(w.sub(0x10), r.base);
    w.ptr(0x140, r.controller);
    w.u8(0x144, r.isEnable);
    sound_image::listNode(img, w, 0x148, r.node);
    for (uint32_t i = 0; i < sizeof(r.padConfig); ++i)
        w.u8(0x170 + i, r.padConfig[i]);
}

inline void settings(W w, const albw::InputSettings& s) {
    w.u32(0, s.m00);
    w.u32(4, s.m04);
    w.u32(8, s.m08);
    w.u32(0xC, s.m0C);
    w.u32(0x10, s.m10);
    w.u32(0x14, s.m14);
    w.u32(0x18, s.m18);
    w.u32(0x1C, s.m1C);
    w.u16(0x20, s.m20);
    w.u16(0x22, s.m22);
    w.u16(0x24, s.m24);
    for (uint32_t i = 0; i < sizeof(s.m26); ++i)
        w.u8(0x26 + i, s.m26[i]);
    w.u32(0x8C, s.m8C);
    for (uint32_t i = 0; i < sizeof(s.m90); ++i)
        w.u8(0x90 + i, s.m90[i]);
    for (uint32_t i = 0; i < sizeof(s.m112); ++i)
        w.u8(0x112 + i, s.m112[i]);
    for (uint32_t i = 0; i < 4; ++i) {
        w.u32(0x120 + 4 * i, s.m120[i]);
        w.u32(0x138 + 4 * i, s.m138[i]);
    }
    w.u32(0x130, s.m130);
    w.u16(0x134, s.m134);
    w.u16(0x148, s.m148);
    w.u32(0x14C, s.m14C);
    for (uint32_t i = 0; i < sizeof(s.m150); ++i)
        w.u8(0x150 + i, s.m150[i]);
    w.u8(0x354, s.m354);
}

// The game's input singleton (game/app/game_input.h) and its two words.
inline void gameInput(BlockImage& img, const albw::GameInput& g) {
    W w = img.block(&g);
    sound_image::disposer(w, 0x006EF62C, g);
    for (int32_t i = 0; i < albw::GameInput::kWrappers; ++i)
        wrapper(img, w.sub(0x10 + 0x190 * uint32_t(i)), *g.wrapper(i));
    w.u32(0x650, g.m650);
    w.u32(0x654, g.m654);
    w.u32(0x658, g.m658);
    w.u32(0x65C, g.m65C);
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x660 + 4 * i, g.random.state[i]);
    w.u8(0x670, g.m670);
    w.u8(0x671, g.m671);
    w.u8(0x672, g.m672);
    w.u8(0x673, g.m673);
    if (g.bufferSize)
        settings(w.sub(0x674), g.settings);
    w.u32(0xA74, g.bufferSize);
    if (g.buffer)
        img.block(g.buffer);   // made, never written
    w.ptr(0xA78, g.buffer);
    if (g.name == albw::GameInput::kDefaultName)
        w.u32(0xA7C, 0x006FC390);
    else
        w.ptr(0xA7C, g.name);
}

inline void gameInputWords(BlockImage& img) {
    W w = img.at(kGameInput);
    w.u32(0, albw::GameInput::sInstance ? a3(albw::GameInput::sInstance) : 0);
    w.u32(4, albw::GameInput::sSingletonDisposer_ ? a3(albw::GameInput::sSingletonDisposer_) : 0);
}

// The task and every block its prepare made, and the instance word; with `gameInputMade`, the game's input singleton
// (when there is one) and its two words.
inline void write(BlockImage& img, const sead::ControllerMgr& m, const void* touchDevice, const void* padDevice,
                  bool gameInputMade = false) {
    W w = writeTask(img, m);
    sound_image::offsetList(img, w, 0xC0, m.devices);
    w.u32(0xD0, uint32_t(m.controllers.ptrNum));
    w.u32(0xD4, uint32_t(m.controllers.ptrNumMax));
    w.ptr(0xD8, m.controllers.ptrs);
    if (m.controllers.ptrs) {
        W arr = img.block(m.controllers.ptrs);
        for (int32_t i = 0; i < m.controllers.ptrNumMax; ++i)
            if (i < m.controllers.ptrNum)
                arr.ptr(4 * uint32_t(i), m.controllers.ptrs[i]);
    }
    for (const sead::ListNode* n = m.devices.front(); n != m.devices.end(); n = n->next)
        device(img, *static_cast<const sead::CtrDevice*>(static_cast<const sead::TListNode<sead::ControlDevice>*>(n)->data),
               touchDevice, padDevice);
    for (int32_t i = 0; i < m.controllers.ptrNum; ++i) {
        const auto* c = static_cast<const sead::CtrController*>(m.controllers.ptrs[i]);
        if (!c)
            continue;
        controller(img, *c);
        for (const sead::ListNode* n = c->addons.front(); n != c->addons.end(); n = n->next)
            addon(img, *static_cast<const sead::AccelerometerAddon*>(
                           static_cast<const sead::TListNode<sead::ControllerAddon>*>(n)->data));
    }
    img.at(kInstance).u32(0, sead::ControllerMgr::sInstance ? a3(sead::ControllerMgr::sInstance) : 0);
    if (gameInputMade) {
        if (albw::GameInput::sInstance)
            gameInput(img, *albw::GameInput::sInstance);
        gameInputWords(img);
    }
}

}  // namespace inputprep_image
}  // namespace objtest

#endif
