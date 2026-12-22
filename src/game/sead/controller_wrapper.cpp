// sead's controller wrappers, decompiled by hand.
#include "game/sead/controller_wrapper.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"

namespace sead {

// 0x0049823C
ControllerWrapperBase::ControllerWrapperBase(uint32_t address3ds) : IDisposer(address3ds), base(0x1C, -1, -1, 0xF) {}

// 0x00498290
ControllerWrapperBase::~ControllerWrapperBase() { unregister(); }

// 0x0049816C
void ControllerWrapperBase::unregister() {
    if (Controller* c = controller) {
        node.erase_();
        --c->wrappers.count;
        controller = nullptr;
    }
}

// 0x004981A4
void ControllerWrapperBase::registerWith(Controller* c, bool copyRepeatSetting) {
    if (Controller* old = controller) {
        node.erase_();
        --old->wrappers.count;
        controller = nullptr;
    }
    if (!c)
        albw::originalFaults(0x004981E0, "a wrapper registered with no controller: its list's offset is read at 0x158");
    c->wrappers.pushBack(&node);
    controller = c;
    if (copyRepeatSetting) {
        std::memcpy(base.padRepeatDelays, c->base.padRepeatDelays, sizeof(base.padRepeatDelays));
        std::memcpy(base.padRepeatPulses, c->base.padRepeatPulses, sizeof(base.padRepeatPulses));
    }
}

// 0x0049481C. The table it copies (0x006A8A6C) holds each bit's own number.
ControllerWrapper::ControllerWrapper(uint32_t address3ds) : ControllerWrapperBase(address3ds) {
    for (uint32_t i = 0; i < sizeof(padConfig); ++i)
        padConfig[i] = static_cast<uint8_t>(i);
}

// 0x004946A4. Each bit is tested with ARM's register shift (a table entry of 32 or more names no bit).
void ControllerWrapper::calc(uint32_t prevHold, bool prevPointerOn) {
    if (isEnable && controller && controller->isConnected()) {
        const ControllerBase& from = controller->base;
        uint32_t hold = 0;
        for (int32_t i = 0; i < base.padBitMax; ++i) {
            if (from.padHold & albw_lsl(1, padConfig[i]))
                hold |= albw_lsl(1, static_cast<uint32_t>(i));
        }
        base.padHold = hold;
        // The sticks and triggers are copied as words.
        std::memcpy(base.leftStick, from.leftStick, sizeof(base.leftStick));
        std::memcpy(base.rightStick, from.rightStick, sizeof(base.rightStick));
        std::memcpy(&base.leftAnalogTrigger, &from.leftAnalogTrigger, 4);
        std::memcpy(&base.rightAnalogTrigger, &from.rightAnalogTrigger, 4);
        const bool touchKey =
            base.touchKeyBit >= 0 && (base.padHold & albw_lsl(1, static_cast<uint32_t>(base.touchKeyBit))) != 0;
        base.setPointerWithBound((from.pointerFlag & 1) != 0, touchKey, from.pointer);
        uint32_t prev = 0;
        for (int32_t i = 0; i < base.padBitMax; ++i) {
            if (prevHold & albw_lsl(1, padConfig[i]))
                prev |= albw_lsl(1, static_cast<uint32_t>(i));
        }
        base.updateDerivativeParams(prev, prevPointerOn);
    } else {
        setIdle();
    }
    if (isIdle())
        base.idleFrame += 1;
    else
        base.idleFrame = 0;
}

// 0x004945FC. FIX (A): past 28 bits the original copies the table on past the wrapper's own 28 (into what follows it
// in its owner), and a negative count copies until it faults; ours stops there (docs/fixes.md).
void ControllerWrapper::setPadConfig(int32_t padBitMax_, const uint8_t* table, bool useStickBits) {
    if (padBitMax_ > 0x20)
        return;
    base.padBitMax = padBitMax_;
    if (padBitMax_ < 0 || padBitMax_ > int32_t(sizeof(padConfig)))
        albw::originalFaults(0x00494628, "a wrapper's pad table of more than 28 bits (or a negative count), copied past its own");
    std::memcpy(padConfig, table, std::size_t(padBitMax_));   // 0x0010E3C4
    base.leftStickCrossStartBit = -1;
    base.rightStickCrossStartBit = -1;
    if (useStickBits) {
        for (int32_t i = 0; i < padBitMax_; ++i) {
            if (table[i] == 0x14)
                base.leftStickCrossStartBit = i;
            else if (table[i] == 0x18)
                base.rightStickCrossStartBit = i;
        }
    }
    base.touchKeyBit = -1;
    for (int32_t i = 0; i < padBitMax_; ++i) {
        if (table[i] == 0xF) {
            base.touchKeyBit = i;
            return;
        }
    }
}

}  // namespace sead
