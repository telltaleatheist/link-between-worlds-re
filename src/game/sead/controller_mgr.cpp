// The input task and what its prepare builds (controller_mgr.h), decompiled by hand.
#include "game/sead/controller_mgr.h"

#include <cfloat>
#include <climits>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/sead/controller_wrapper.h"
#include "game/sead/heap.h"
#include "game/sead/mathf.h"

namespace sead {

namespace {

// 0x005EDD90, the static initializer: the pointer that is not on the panel (0x00714EC8), as integers (0x00714ED0),
// and two pairs nothing here reads (0x00714ED8: -1, -1; 0x00714EE0: 0, 0).
const float kInvalidPointer[2] = {-FLT_MAX, -FLT_MAX};
const int32_t kInvalidPointerS32[2] = {INT_MIN, INT_MIN};

// 0x0072599C, sead's Vector2f::zero, set by a static initializer (0x005A8D38 to 0x005A8D4C).
const float kZero2[2] = {0.0f, 0.0f};

// The 3DS's button bits (nn::hid) as sead's pad bits, in the order 0x0048D4B4 tests them.
struct PadBit {
    uint32_t ctr, pad;
};
const PadBit kPadBits[] = {
    {1u << 0, 1u << 0},      // A
    {1u << 1, 1u << 1},      // B
    {1u << 3, 1u << 11},     // Start
    {1u << 4, 1u << 19},     // right
    {1u << 5, 1u << 18},     // left
    {1u << 6, 1u << 16},     // up
    {1u << 7, 1u << 17},     // down
    {1u << 8, 1u << 14},     // R
    {1u << 9, 1u << 13},     // L
    {1u << 10, 1u << 3},     // X
    {1u << 11, 1u << 4},     // Y
    {1u << 12, 1u << 7},     // bit 12 (no button on the 3DS)
    {1u << 2, 1u << 12},     // Select
    {1u << 28, 1u << 23},    // the Circle Pad's right
    {1u << 29, 1u << 22},    // left
    {1u << 30, 1u << 20},    // up
    {1u << 31, 1u << 21},    // down
};

// 0x0057E178's search, a sead DynamicCast to CtrDevice on its answer (slot 0 against 0x007275C4), as 0x0048D4B4 and
// 0x004982DC both do.
CtrDevice* ctrDevice(const ControllerMgr* mgr) {
    return dynamic_cast<CtrDevice*>(mgr->getControlDevice(2));
}

}  // namespace

// 0x0048BEE8
CtrDevice::CtrDevice(ControllerMgr* mgr_) : ControlDevice(mgr_) {
    id = 2;
    albw::InputLibrary& hid = albw::inputLibrary();
    hid.initialize();
    padReaderAt14 = albw::PadReader(hid.padDevice());   // 0x003D5684
    padReader = &padReaderAt14;
    touchPanel.device = hid.touchPanelDevice();
    touchPanelReader = &touchPanel;
    accelReader = hid.makeAccelerometerReader();
}

// 0x0048BDDC
void CtrDevice::calc() {
    albw::InputLibrary& hid = albw::inputLibrary();
    if (padReader->read(&pad))
        readFlags |= 1;
    else
        readFlags &= ~1u;
    if (hid.readTouchPanel(touchPanelReader, &touch))
        readFlags |= 2;
    else
        readFlags &= ~2u;
    if (accelReader && hid.readAccelerometer(accelReader, &accelRaw)) {
        readFlags |= 4;
        hid.convertAccelerometer(accelReader, accel, 1, &accelRaw);
    } else {
        readFlags &= ~4u;
    }
    if (debugPadReader && hid.readDebugPad(debugPadReader, debugPad))
        readFlags |= 8;
    else
        readFlags &= ~8u;
}

// 0x0048F99C
ControllerBase::ControllerBase(int32_t padBitMax_, int32_t leftStickCrossStartBit_, int32_t rightStickCrossStartBit_,
                               int32_t touchKeyBit_)
    : padBitMax(padBitMax_ > 32 ? 32 : padBitMax_),
      leftStickCrossStartBit(leftStickCrossStartBit_),
      rightStickCrossStartBit(rightStickCrossStartBit_),
      touchKeyBit(touchKeyBit_) {
    pointerS32[0] = kInvalidPointerS32[0];
    pointerS32[1] = kInvalidPointerS32[1];
    pointerBound[0] = FLT_MAX;
    pointerBound[1] = FLT_MAX;
    pointerBound[2] = -FLT_MAX;
    pointerBound[3] = -FLT_MAX;
    pointer[0] = kInvalidPointer[0];
    pointer[1] = kInvalidPointer[1];
    for (int i = 0; i < 32; ++i) {
        padRepeatDelays[i] = 30;
        padRepeatPulses[i] = 1;
    }
}

// 0x0048F4E4
uint32_t ControllerBase::getStickHold(uint32_t prevHold, const float stick[2], float holdThreshold,
                                      float releaseThreshold, int32_t startBit) const {
    const float x = stick[0];
    const float y = stick[1];
    const float length = __builtin_sqrtf(albw_vfp_mla(x * x, y, y));
    if (albw_fcmp_lo(length, releaseThreshold))
        return 0;
    const uint32_t up = albw_lsl(1, uint32_t(startBit));
    const uint32_t down = albw_lsl(1, uint32_t(startBit) + 1);
    const uint32_t left = albw_lsl(1, uint32_t(startBit) + 2);
    const uint32_t right = albw_lsl(1, uint32_t(startBit) + 3);
    if (!albw_fcmp_le(holdThreshold, length) && !((up | down | left | right) & prevHold))
        return 0;
    if (albw_fcmp_eq(x, 0.0f) && albw_fcmp_eq(y, 0.0f))
        return right;

    uint32_t angle;
    if (!albw_fcmp_lt(x, 0.0f)) {
        if (albw_fcmp_lt(y, 0.0f)) {
            const float ny = -y;
            if (albw_fcmp_lt(x, ny))
                angle = atanIdx(x / ny) + 0xC0000000u;
            else
                angle = 0u - atanIdx(ny / x);
        } else if (albw_fcmp_lt(x, y)) {
            angle = 0x40000000u - atanIdx(x / y);
        } else {
            angle = atanIdx(y / x);
        }
    } else if (!albw_fcmp_lt(y, 0.0f)) {
        const float nx = -x;
        if (albw_fcmp_lt(nx, y))
            angle = atanIdx(nx / y) + 0x40000000u;
        else
            angle = 0x80000000u - atanIdx(y / nx);
    } else if (albw_fcmp_hi(x, y)) {
        angle = 0xC0000000u - atanIdx(x / y);
    } else {
        angle = atanIdx(y / x) + 0x80000000u;
    }

    if (angle < 0x10000000u) return right;
    if (angle < 0x30000000u) return right | up;
    if (angle < 0x50000000u) return up;
    if (angle < 0x70000000u) return left | up;
    if (angle < 0x90000000u) return left;
    if (angle < 0xB0000000u) return left | down;
    if (angle < 0xD0000000u) return down;
    if (angle < 0xF0000000u) return right | down;
    return right;
}

// 0x0048F6C4
void ControllerBase::setPointerWithBound(bool isOn, bool touchKeyBound, const float pos[2]) {
    if (isOn) {
        if (albw_fcmp_gt(pointerBound[0], pointerBound[2]) || albw_fcmp_gt(pointerBound[1], pointerBound[3])) {
            pointer[0] = pos[0];
            pointer[1] = pos[1];
        } else if (albw_fcmp_ls(pointerBound[0], pos[0]) && albw_fcmp_ls(pos[0], pointerBound[2]) &&
                   albw_fcmp_ls(pointerBound[1], pos[1]) && albw_fcmp_ls(pos[1], pointerBound[3])) {
            pointer[0] = pos[0] - pointerBound[0];
            pointer[1] = pos[1] - pointerBound[1];
        } else {
            isOn = false;
        }
    }
    if (isOn)
        pointerFlag |= 1;
    else
        pointerFlag &= ~1u;
    if (touchKeyBit >= 0) {
        const uint32_t bit = albw_lsl(1, uint32_t(touchKeyBit));
        if (isOn && touchKeyBound)
            padHold |= bit;
        else
            padHold &= ~bit;
    }
    if (pointerFlag & 8) {
        if (!(pointerFlag & 1)) {
            pointer[0] = kInvalidPointer[0];
            pointer[1] = kInvalidPointer[1];
        }
        pointerFlag &= ~8u;
    }
}

// 0x0048F7D4
void ControllerBase::updateDerivativeParams(uint32_t prevHold, bool prevPointerOn) {
    uint32_t stickHold = 0;
    if (leftStickCrossStartBit >= 0)
        stickHold = getStickHold(prevHold, leftStick, leftStickHoldThreshold, leftStickReleaseThreshold,
                                 leftStickCrossStartBit);
    if (rightStickCrossStartBit >= 0)
        stickHold |= getStickHold(prevHold, rightStick, rightStickHoldThreshold, rightStickReleaseThreshold,
                                  rightStickCrossStartBit);
    uint32_t mask = 0;
    for (int32_t start : {leftStickCrossStartBit, rightStickCrossStartBit}) {
        if (start >= 0)
            for (uint32_t k = 0; k < 4; ++k)
                mask |= albw_lsl(1, uint32_t(start) + k);
    }
    padHold = (padHold & ~mask) | stickHold;
    padTrig = padHold & ~prevHold;
    padRelease = prevHold & ~padHold;
    padRepeat = 0;
    for (int32_t i = 0; i < padBitMax; ++i) {
        const uint32_t bit = albw_lsl(1, uint32_t(i));
        if (!(padHold & bit)) {
            padHoldCounts[i] = 0;
            continue;
        }
        const uint32_t pulse = padRepeatPulses[i];
        if (pulse != 0) {
            const uint32_t delay = padRepeatDelays[i];
            const uint32_t count = padHoldCounts[i];
            if (delay == count || (delay < count && (count - delay) % pulse == 0))   // 0x00110710, unsigned
                padRepeat |= bit;
        }
        padHoldCounts[i] += 1;
    }
    if (!prevPointerOn && (pointerFlag & 1))
        pointerFlag |= 2;
    else
        pointerFlag &= ~2u;
    if (prevPointerOn && !(pointerFlag & 1))
        pointerFlag |= 4;
    else
        pointerFlag &= ~4u;
    pointerS32[0] = albw_f32_to_s32(pointer[0]);
    pointerS32[1] = albw_f32_to_s32(pointer[1]);
}

// 0x0048F338
bool ControllerBase::isIdleBase() const {
    return padHold == 0 && !(pointerFlag & 1) && albw_fcmp_eq(leftStick[0], kZero2[0]) &&
           albw_fcmp_eq(leftStick[1], kZero2[1]) && albw_fcmp_eq(rightStick[0], kZero2[0]) &&
           albw_fcmp_eq(rightStick[1], kZero2[1]) && albw_fcmp_eq(leftAnalogTrigger, 0.0f) &&
           albw_fcmp_eq(rightAnalogTrigger, 0.0f);
}

// 0x0048F3E0. The hold counts are cleared up to the pad bits (the constructor keeps them at 32 or fewer).
void ControllerBase::setIdleBase() {
    padHold = 0;
    padTrig = 0;
    padRelease = 0;
    padRepeat = 0;
    pointerFlag = 0;
    for (int32_t i = 0; i < padBitMax; ++i)
        padHoldCounts[i] = 0;
    pointer[0] = kInvalidPointer[0];
    pointer[1] = kInvalidPointer[1];
    pointerS32[0] = kInvalidPointerS32[0];
    pointerS32[1] = kInvalidPointerS32[1];
    leftStick[0] = 0.0f;
    leftStick[1] = 0.0f;
    rightStick[0] = 0.0f;
    rightStick[1] = 0.0f;
    leftAnalogTrigger = 0.0f;
    rightAnalogTrigger = 0.0f;
}

// 0x0048F4A4. The bit is tested with ARM's register shift; the constructor keeps the count at 32 or fewer.
void ControllerBase::setPadRepeat(uint32_t mask, uint8_t delay, uint8_t pulse) {
    for (int32_t i = 0; i < padBitMax; ++i) {
        if (mask & albw_lsl(1, static_cast<uint32_t>(i))) {
            padRepeatDelays[i] = delay;
            padRepeatPulses[i] = pulse;
        }
    }
}

// 0x004982DC
bool AccelerometerAddon::calc() {
    CtrDevice* device = ctrDevice(controller->mgr);
    if (!device)
        albw::originalFaults(0x00498358, "no CTR device: its read flags are read at 0x1634");
    isValid = 0;
    if (device->readFlags & 4) {
        acceleration[0] = device->accel[0];
        acceleration[1] = device->accel[1];
        acceleration[2] = device->accel[2];
        raw[0] = device->accelRaw.x;
        raw[1] = device->accelRaw.y;
        raw[2] = device->accelRaw.z;
        isValid = 1;
    }
    return false;
}

// 0x00489B3C
void Controller::calc() {
    const bool prevPointerOn = base.pointerFlag & 1;
    const uint32_t prevHold = base.padHold;
    calcImpl();
    base.updateDerivativeParams(prevHold, prevPointerOn);
    bool idleAllowed = true;
    for (ListNode* n = addons.front(); n != addons.end(); n = n->next) {
        if (static_cast<TListNode<ControllerAddon>*>(n)->data->calc())
            idleAllowed = false;
    }
    if (idleAllowed && isIdle())
        base.idleFrame += 1;
    else
        base.idleFrame = 0;
    for (ListNode* n = wrappers.front(); n != wrappers.end(); n = n->next)
        static_cast<TListNode<ControllerWrapperBase>*>(n)->data->calc(prevHold, prevPointerOn);
}

// 0x00489C30
Controller::Controller(ControllerMgr* mgr_) : base(0x1C, 0x14, 0x18, 0xF), mgr(mgr_) {
    addons.offset = 4;
    wrappers.offset = 0x148;
}

// 0x0048D77C
CtrController::CtrController(ControllerMgr* mgr_) : Controller(mgr_) {
    id = 2;
    base.leftStickCrossStartBit = -1;
    base.rightStickCrossStartBit = -1;
}

// 0x0048D4B4
void CtrController::calcImpl() {
    CtrDevice* device = ctrDevice(mgr);
    if (!device)
        return;
    if (device->readFlags & 1) {
        const uint32_t ctr = device->pad.hold;
        uint32_t hold = 0;
        for (const PadBit& b : kPadBits) {
            if (ctr & b.ctr)
                hold |= b.pad;
        }
        base.padHold = hold;
        device->padReader->normalizeStick(&base.leftStick[0], &base.leftStick[1], device->pad.stickX,
                                          device->pad.stickY);
        base.rightStick[0] = 0.0f;
        base.rightStick[1] = 0.0f;
        base.leftAnalogTrigger = 0.0f;
        base.rightAnalogTrigger = 0.0f;
    }
    if (device->readFlags & 2) {
        const float pos[2] = {static_cast<float>(device->touch.x), static_cast<float>(device->touch.y)};
        base.setPointerWithBound(device->touch.touch == 1, true, pos);
    }
}

ControllerMgr* ControllerMgr::sInstance = nullptr;

// 0x0048D41C
ControllerMgr::ControllerMgr(const TaskFactoryArg& arg, uint32_t address3ds)
    : Task48D088(arg, "sead::ControllerMgr", address3ds) {
    devices.offset = 4;
    controllers.ptrNum = 0;
    controllers.ptrNumMax = 0;
    controllers.ptrs = nullptr;
}

// 0x0048D484
ControllerMgr::~ControllerMgr() {
    if (isInstance)
        sInstance = nullptr;
}

// 0x0048D1EC
void ControllerMgr::makeInstance(TaskBase* task) {
    if (!sInstance) {
        ControllerMgr* mgr = static_cast<ControllerMgr*>(task);
        sInstance = mgr;
        mgr->isInstance = 1;
    }
}

// 0x0048D288
void ControllerMgr::prepare() {
    // The task's word, when the original's type test (slot 0 against 0x00727604) finds a Parameter. The game's only
    // request (0x0048E718) leaves it null.
    const ControllerMgrParameter* param = static_cast<const ControllerMgrParameter*>(m2C);
    if (param) {
        controllers.allocBuffer(param->controllerMax, nullptr, 4);
        if (param->proc)
            param->proc->invoke(this);
        return;
    }
    controllers.allocBuffer(1, nullptr, 4);
    CtrDevice* device = albw::game_new_in<CtrDevice>(nullptr, 4, this);
    if (!device)
        albw::originalFaults(0x0010F1E4, "no room for the CTR device: its node is put in the list at address 4");
    devices.pushBack(&device->node);
    CtrController* controller = albw::game_new_in<CtrController>(nullptr, 4, this);
    if (controllers.ptrNum < controllers.ptrNumMax) {
        controllers.ptrs[controllers.ptrNum] = controller;
        controllers.ptrNum += 1;
    }
    AccelerometerAddon* addon = albw::game_new_in<AccelerometerAddon>(nullptr, 4, controller);
    if (!controller)
        albw::originalFaults(0x0048D3EC, "no room for the CTR controller: its addons' list read at 0x13C");
    if (!addon)
        albw::originalFaults(0x0010F1E4, "no room for the accelerometer addon: its node is put in the list at address 4");
    controller->addons.pushBack(&addon->node);
}

// 0x0048D210
void ControllerMgr::slot58() {
    for (ListNode* n = devices.front(); n != devices.end(); n = n->next)
        static_cast<TListNode<ControlDevice>*>(n)->data->calc();
    for (int32_t i = 0; i < controllers.ptrNum; ++i)
        controllers.at(i)->calc();
}

// 0x0057E178
ControlDevice* ControllerMgr::getControlDevice(uint8_t id) const {
    for (ListNode* n = devices.front(); n != devices.end(); n = n->next) {
        ControlDevice* device = static_cast<TListNode<ControlDevice>*>(n)->data;
        if (device->id == id)
            return device;
    }
    return nullptr;
}

// 0x006887A8
void* createControllerMgr(void* arg) {
    const TaskFactoryArg* a = static_cast<const TaskFactoryArg*>(arg);
    Heap* heap = a->make->heapForIndex();
    void* block = allocFromHeap(ControllerMgr::k3dsSize, heap, 4, sizeof(ControllerMgr));
    return block ? new (block) ControllerMgr(*a, Heap::address3ds(block)) : nullptr;
}

}  // namespace sead
