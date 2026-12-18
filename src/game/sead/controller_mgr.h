// The game's input task, the first task the root task makes: sead's ControllerMgr (names from sead's public decomp; not
// in this binary), with the 3DS's control device, its controller and the controller's accelerometer addon, as its
// prepare builds them (docs/input.md). nn::hid's readers are the platform layer's (game/sdk/input_library.h).
#ifndef ALBW_GAME_SEAD_CONTROLLER_MGR_H
#define ALBW_GAME_SEAD_CONTROLLER_MGR_H

#include <cstdint>

#include "game/sdk/input_library.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/task_scene.h"

namespace sead {

class Controller;
class ControllerMgr;

// A control device (vtable 0x006F50C8 at its end): what the manager keeps in its devices' list (node at +0x04).
class ControlDevice {
public:
    // Inlined in 0x0048BEE8: no links, the manager kept.
    explicit ControlDevice(ControllerMgr* mgr_) : mgr(mgr_) {}
    virtual ~ControlDevice() = default;
    ControlDevice(const ControlDevice&) = delete;
    ControlDevice& operator=(const ControlDevice&) = delete;

    TListNode<ControlDevice> node{this};   // +0x04
    uint8_t id = 0;                        // +0x0C: the kind of device the controllers look for (0x0057E178)
    ControllerMgr* mgr;                    // +0x10
};

// nn::hid's touch panel reader as 0x0048BEE8 builds it inline (0x10 bytes at +0x54).
struct TouchPanelReader {
    const void* device = nullptr;   // +0x00: 0x003D37F4's answer
    int32_t m04 = -1;               // +0x04
    int32_t m08 = -1;               // +0x08
    int32_t m0C = -1;               // +0x0C
};

// The 3DS's buttons, circle pad, touch panel and accelerometer (vtable 0x006F50AC, 0x1638 bytes, id 2). Its readers are
// nn::hid's, built at +0x14 (the pad) and +0x64 (the accelerometer) on the 3DS; the statuses they fill are read each
// frame (not ported here) and left as memory had them.
class CtrDevice : public ControlDevice {
public:
    static constexpr uint32_t k3dsSize = 0x1638;

    // 0x0048BEE8: nn::hid started, then the pad, touch panel and accelerometer readers made; no debug pad.
    explicit CtrDevice(ControllerMgr* mgr_);

    TouchPanelReader touchPanel;                           // +0x54
    albw::PadReader* padReader = nullptr;                  // +0x15BC: the reader at +0x14 on the 3DS
    TouchPanelReader* touchPanelReader = nullptr;          // +0x15D0: &touchPanel
    albw::AccelerometerReader* accelReader = nullptr;      // +0x15DC: the reader at +0x64 on the 3DS
    void* debugPadReader = nullptr;                        // +0x15F4: never set
    uint32_t readFlags = 0;                                // +0x1634: which reads succeeded (each frame)
};

// sead::ControllerBase, at +0x04 of a controller (0x130 bytes, no vtable of its own).
struct ControllerBase {
    // 0x0048F99C: `padBitMax` above 32 is taken as 32.
    ControllerBase(int32_t padBitMax_, int32_t leftStickCrossStartBit_, int32_t rightStickCrossStartBit_,
                   int32_t touchKeyBit_);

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

    ControllerBase base;    // +0x04
    uint8_t id = 0;         // +0x134
    ControllerMgr* mgr;     // +0x138
    OffsetList addons;      // +0x13C (its offset 4)
    OffsetList wrappers;    // +0x14C (its offset 0x148)
};

// The 3DS's controller (vtable 0x006F53C4, 0x15C bytes, id 2).
class CtrController : public Controller {
public:
    static constexpr uint32_t k3dsSize = 0x15C;

    // 0x0048D77C: no stick directions in the pad bits.
    explicit CtrController(ControllerMgr* mgr_);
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

    uint8_t isInstance = 0;           // +0xBC
    OffsetList devices;               // +0xC0 (its offset 4)
    PtrArray<Controller> controllers; // +0xD0
};

// 0x006887A8: the factory the root task's request names (0x0048E718), `void* (*)(void*)` as the task manager calls it.
void* createControllerMgr(void* arg);

}  // namespace sead

#endif
