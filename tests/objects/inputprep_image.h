// The input task and what its prepare builds (src/game/sead/controller_mgr.h) written out in the 3DS layout
// (tests/objects/block_image.h), for startup_inputprep.py's comparison. nn::hid's readers are the library's: their bytes
// (+0x14 and +0x64 of the device) are not written on either side.
#ifndef ALBW_TESTS_OBJECTS_INPUTPREP_IMAGE_H
#define ALBW_TESTS_OBJECTS_INPUTPREP_IMAGE_H

#include <cstdint>

#include "block_image.h"
#include "game/sead/controller_mgr.h"
#include "sound_image.h"
#include "tasks_image.h"

namespace objtest {
namespace inputprep_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::kNodes;

constexpr uint32_t kTouchDevice = 0x0079D0A0;   // 0x003D37F4's answer on the 3DS
constexpr uint32_t kInstance = 0x00714EE8;

// An element's node in a list whose offset is 4.
inline void node(BlockImage& img, W w, const sead::ListNode& n) { sound_image::listNode(img, w, 4, n); }

inline void device(BlockImage& img, const sead::CtrDevice& d, const void* touchDevice) {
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
    w.u32(0x15BC, d.padReader ? me + 0x14 : 0);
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

// The task and every block its prepare made, and the instance word.
inline void write(BlockImage& img, const sead::ControllerMgr& m, const void* touchDevice) {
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
               touchDevice);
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
}

}  // namespace inputprep_image
}  // namespace objtest

#endif
