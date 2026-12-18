// The input task and what its prepare builds (controller_mgr.h), decompiled by hand.
#include "game/sead/controller_mgr.h"

#include <cfloat>
#include <climits>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace sead {

namespace {

// 0x005EDD90, the static initializer: the pointer that is not on the panel (0x00714EC8), as integers (0x00714ED0),
// and two pairs nothing here reads (0x00714ED8: -1, -1; 0x00714EE0: 0, 0).
const float kInvalidPointer[2] = {-FLT_MAX, -FLT_MAX};
const int32_t kInvalidPointerS32[2] = {INT_MIN, INT_MIN};

}  // namespace

// 0x0048BEE8
CtrDevice::CtrDevice(ControllerMgr* mgr_) : ControlDevice(mgr_) {
    id = 2;
    albw::InputLibrary& hid = albw::inputLibrary();
    hid.initialize();
    padReader = hid.makePadReader();
    touchPanel.device = hid.touchPanelDevice();
    touchPanelReader = &touchPanel;
    accelReader = hid.makeAccelerometerReader();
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

// 0x006887A8
void* createControllerMgr(void* arg) {
    const TaskFactoryArg* a = static_cast<const TaskFactoryArg*>(arg);
    Heap* heap = a->make->heapForIndex();
    void* block = allocFromHeap(ControllerMgr::k3dsSize, heap, 4, sizeof(ControllerMgr));
    return block ? new (block) ControllerMgr(*a, Heap::address3ds(block)) : nullptr;
}

}  // namespace sead
