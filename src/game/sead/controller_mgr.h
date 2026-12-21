// The game's input task, the first task the root task makes: sead's ControllerMgr (names from sead's public decomp; not
// in this binary), with the 3DS's control device, its controller and the controller's accelerometer addon, as its
// prepare builds them (docs/input.md). nn::hid's pad reader is decompiled (game/sdk/pad_reader.h); its other readers are the
// platform layer's (game/sdk/input_library.h).
#ifndef ALBW_GAME_SEAD_CONTROLLER_MGR_H
#define ALBW_GAME_SEAD_CONTROLLER_MGR_H

#include <cstdint>

#include "game/sdk/input_library.h"
#include "game/sdk/pad_reader.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/task_scene.h"

namespace sead {

class Controller;
class ControllerMgr;
class ControllerWrapperBase;

// A control device (vtable 0x006F50C8 at its end): what the manager keeps in its devices' list (node at +0x04).
class ControlDevice {
public:
    // Inlined in 0x0048BEE8: no links, the manager kept.
    explicit ControlDevice(ControllerMgr* mgr_) : mgr(mgr_) {}
    virtual ~ControlDevice() = default;
    ControlDevice(const ControlDevice&) = delete;
    ControlDevice& operator=(const ControlDevice&) = delete;

    virtual void calc() = 0;   // slot +0x10: each frame, before the controllers

    TListNode<ControlDevice> node{this};   // +0x04
    uint8_t id = 0;                        // +0x0C: the kind of device the controllers look for (0x0057E178)
    ControllerMgr* mgr;                    // +0x10
};

// The 3DS's buttons, circle pad, touch panel and accelerometer (vtable 0x006F50AC, 0x1638 bytes, id 2). Its readers are
// nn::hid's, built at +0x14 (the pad) and +0x64 (the accelerometer) on the 3DS; the statuses they fill are read each
// frame by its calc; the constructor leaves them as memory had them.
class CtrDevice : public ControlDevice {
public:
    static constexpr uint32_t k3dsSize = 0x1638;

    // 0x0048BEE8: nn::hid started, then the pad, touch panel and accelerometer readers made; no debug pad.
    explicit CtrDevice(ControllerMgr* mgr_);

    // 0x0048BDDC: each reader read, and +0x1634's bits set for those that read something (1 the pad, 2 the touch
    // panel, 4 the accelerometer, 8 the debug pad).
    void calc() override;

    albw::PadReader padReaderAt14;                         // +0x14
    albw::TouchPanelReader touchPanel;                     // +0x54
    albw::PadReader* padReader = nullptr;                  // +0x15BC: &padReaderAt14
    albw::PadStatus pad;                                   // +0x15C0
    albw::TouchPanelReader* touchPanelReader = nullptr;    // +0x15D0: &touchPanel
    albw::TouchPanelStatus touch;                          // +0x15D4
    albw::AccelerometerReader* accelReader = nullptr;      // +0x15DC: the reader at +0x64 on the 3DS
    albw::AccelerometerStatus accelRaw;                    // +0x15E0
    float accel[3];                                        // +0x15E8
    void* debugPadReader = nullptr;                        // +0x15F4: never set
    uint8_t debugPad[0x3C];                                // +0x15F8
    uint32_t readFlags = 0;                                // +0x1634
};

// sead::ControllerBase, at +0x04 of a controller (0x130 bytes, no vtable of its own).
struct ControllerBase {
    // 0x0048F99C: `padBitMax` above 32 is taken as 32.
    ControllerBase(int32_t padBitMax_, int32_t leftStickCrossStartBit_, int32_t rightStickCrossStartBit_,
                   int32_t touchKeyBit_);

    // 0x0048F7D4: the sticks' directions put in the pad bits, then what was pressed, released and repeated since
    // `prevHold`, the hold counts, and the pointer's touch and release flags (2, 4) from `prevPointerOn`.
    void updateDerivativeParams(uint32_t prevHold, bool prevPointerOn);
    // 0x0048F4E4: a stick's direction as one or two of the four bits from `startBit` (up, down, left, right), in
    // eight sectors of 45 degrees: none below `releaseThreshold`, and below `holdThreshold` only while one of the four
    // was held in `prevHold`. A stick at exactly 0 past both gives right (docs/input.md).
    uint32_t getStickHold(uint32_t prevHold, const float stick[2], float holdThreshold, float releaseThreshold,
                          int32_t startBit) const;
    // 0x0048F6C4: the pointer, on or off (flag 1); in the bound, made relative to its corner, or anywhere when the
    // bound is empty; the touch key's bit held while on and `touchKeyBound`.
    void setPointerWithBound(bool isOn, bool touchKeyBound, const float pos[2]);
    // 0x0048F338: nothing held, the pointer off, both sticks and both triggers at 0.
    bool isIdleBase() const;
    // 0x0048F3E0: nothing held, pressed, released or repeated, every hold count below the pad bits cleared, the pointer
    // off and invalid, both sticks and both triggers at 0.
    void setIdleBase();
    // 0x0048F4A4 (sead's setPadRepeat): each pad bit below the count whose bit is in `mask` gets the delay and pulse.
    void setPadRepeat(uint32_t mask, uint8_t delay, uint8_t pulse);

    uint32_t padTrig = 0;                     // +0x00
    uint32_t padRelease = 0;                  // +0x04
    uint32_t padRepeat = 0;                   // +0x08
    uint32_t pointerFlag = 0;                 // +0x0C
    int32_t pointerS32[2];                    // +0x10: the invalid pointer's integers (0x00714ED0)
    float pointerBound[4];                    // +0x18: FLT_MAX twice, then -FLT_MAX twice
    uint32_t padHoldCounts[32] = {};          // +0x28
    uint8_t padRepeatDelays[32];              // +0xA8: 30 each
    uint8_t padRepeatPulses[32];              // +0xC8: 1 each
    float leftStickHoldThreshold = 0.5f;      // +0xE8
    float rightStickHoldThreshold = 0.5f;     // +0xEC
    float leftStickReleaseThreshold = 0.25f;  // +0xF0
    float rightStickReleaseThreshold = 0.25f; // +0xF4
    int32_t padBitMax;                        // +0xF8
    int32_t leftStickCrossStartBit;           // +0xFC
    int32_t rightStickCrossStartBit;          // +0x100
    int32_t touchKeyBit;                      // +0x104
    int32_t idleFrame = 0;                    // +0x108
    uint32_t padHold = 0;                     // +0x10C
    float pointer[2];                         // +0x110: the invalid pointer (0x00714EC8)
    float leftStick[2] = {};                  // +0x118
    float rightStick[2] = {};                 // +0x120
    float leftAnalogTrigger = 0.0f;           // +0x128
    float rightAnalogTrigger = 0.0f;          // +0x12C
};

// What a controller's addons' list holds (node at +0x04).
class ControllerAddon {
public:
    explicit ControllerAddon(Controller* controller_) : controller(controller_) {}
    virtual ~ControllerAddon() = default;
    ControllerAddon(const ControllerAddon&) = delete;
    ControllerAddon& operator=(const ControllerAddon&) = delete;

    // Slot +0x10, each frame after the controller's own: true keeps the controller from counting as idle.
    virtual bool calc() = 0;

    TListNode<ControllerAddon> node{this};   // +0x04
    uint8_t id = 0;                          // +0x0C
    Controller* controller;                  // +0x10
};

// The accelerometer's addon (vtable 0x006F6E50, 0x2C bytes).
class AccelerometerAddon : public ControllerAddon {
public:
    static constexpr uint32_t k3dsSize = 0x2C;

    // 0x004983C0
    explicit AccelerometerAddon(Controller* controller_) : ControllerAddon(controller_) { id = 1; }

    // 0x004982DC: the CTR device's accelerations and raw numbers taken when it read some (valid), never true.
    bool calc() override;

    uint8_t isValid = 0;            // +0x14
    float acceleration[3] = {};     // +0x18
    int16_t raw[3] = {};            // +0x24
};

// sead::Controller (vtable 0x006F43E4): the base at +0x04, then its id, its manager and two lists.
class Controller {
public:
    // 0x00489C30: the base with 28 pad bits, the left stick's directions from bit 20, the right stick's from bit 24
    // and the touch key at bit 15.
    explicit Controller(ControllerMgr* mgr_);
    virtual ~Controller() = default;
    Controller(const Controller&) = delete;
    Controller& operator=(const Controller&) = delete;

    // Slot +0x10, 0x00489B3C: read (calcImpl), the derived bits worked out, the addons run, the idle count (the base's
    // +0x108) moved on or reset, and the wrappers run.
    virtual void calc();
    virtual bool isConnected() { return true; }   // slot +0x14: 0x0057D214
    virtual void calcImpl() = 0;                  // slot +0x18
    // Slot +0x1C, 0x0048F330 (the base's 0x0048F338).
    virtual bool isIdle() { return base.isIdleBase(); }

    ControllerBase base;    // +0x04
    uint8_t id = 0;         // +0x134
    ControllerMgr* mgr;     // +0x138
    OffsetList addons;      // +0x13C (its offset 4)
    OffsetList wrappers;    // +0x14C (its offset 0x148): the wrappers following it (game/sead/controller_wrapper.h)
};

// The 3DS's controller (vtable 0x006F53C4, 0x15C bytes, id 2).
class CtrController : public Controller {
public:
    static constexpr uint32_t k3dsSize = 0x15C;

    // 0x0048D77C: no stick directions in the pad bits.
    explicit CtrController(ControllerMgr* mgr_);

    // 0x0048D4B4: from the manager's CTR device: the 3DS's buttons as sead's pad bits and the Circle Pad as the left
    // stick when the pad read something, and the touch panel as the pointer when it did.
    void calcImpl() override;
};

// sead::ControllerMgr::Parameter: what a task's word may give the prepare (the type 0x00727604). The game's one caller
// gives none.
struct ControllerMgrParameter {
    int32_t controllerMax;                  // +0x04
    IDelegate1<ControllerMgr*>* proc;       // +0x08
};

// sead::ControllerMgr (vtable 0x006F5360, 0xDC bytes, "sead::ControllerMgr"), a calc task. Its instance is kept at
// 0x00714EE8.
class ControllerMgr : public Task48D088 {
public:
    static constexpr uint32_t k3dsSize = 0xDC;

    // 0x0048D41C; the name's text is at 0x0048D46C.
    ControllerMgr(const TaskFactoryArg& arg, uint32_t address3ds);
    ~ControllerMgr() override;   // 0x0048D484

    // 0x0048D1EC, the callback the root task's request names: the instance, if there is none.
    static void makeInstance(TaskBase* task);
    static ControllerMgr* sInstance;   // 0x00714EE8

    // 0x0048D288: with no parameter, one controller's room, the CTR device, the CTR controller and its accelerometer
    // addon, each from the current heap.
    void prepare() override;
    // Slot +0x58, its method each frame, 0x0048D210: each device's calc, then each controller's.
    void slot58() override;
    // 0x0057E178: the first device of kind `id`, or null.
    ControlDevice* getControlDevice(uint8_t id) const;

    uint8_t isInstance = 0;           // +0xBC
    OffsetList devices;               // +0xC0 (its offset 4)
    PtrArray<Controller> controllers; // +0xD0
};

// 0x006887A8: the factory the root task's request names (0x0048E718), `void* (*)(void*)` as the task manager calls it.
void* createControllerMgr(void* arg);

}  // namespace sead

#endif
