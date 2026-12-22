// sead's controller wrappers: a controller base of their own that follows a controller, its buttons renumbered through a
// table (docs/input.md, "Controller wrappers"). A wrapper registered with a controller joins its second list and is
// worked out each frame after it (0x00489B3C).
#ifndef ALBW_GAME_SEAD_CONTROLLER_WRAPPER_H
#define ALBW_GAME_SEAD_CONTROLLER_WRAPPER_H

#include <cstdint>

#include "game/sead/controller_mgr.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"

namespace sead {

// sead::ControllerWrapperBase (vtable 0x006F6E2C, 0x150 bytes on the 3DS): a disposer that joins the heap holding it.
class ControllerWrapperBase : public IDisposer {
public:
    // 0x0049823C: 28 pad bits, no stick directions, the touch key at bit 15; enabled, following no controller.
    explicit ControllerWrapperBase(uint32_t address3ds);
    // 0x00498290 (0x0049828C enters it one instruction early): out of its controller's list.
    ~ControllerWrapperBase() override;

    // Slot +0x10: the controller's hold and pointer from before its frame (0x00489B3C).
    virtual void calc(uint32_t prevHold, bool prevPointerOn) = 0;
    // Slot +0x14, 0x0048F3D8: the base made idle (0x0048F3E0).
    virtual void setIdle() { base.setIdleBase(); }
    // Slot +0x18, 0x00498234: the base's 0x0048F338.
    virtual bool isIdle() { return base.isIdleBase(); }

    // 0x004981A4: out of the list of the controller it followed, into `c`'s; with `copyRepeatSetting`, `c`'s repeat
    // delays and pulses copied.
    void registerWith(Controller* c, bool copyRepeatSetting);

    // 0x0049816C: out of the list of the controller it follows, if any.
    void unregister();

    ControllerBase base;                           // +0x10
    Controller* controller = nullptr;              // +0x140
    uint8_t isEnable = 1;                          // +0x144
    TListNode<ControllerWrapperBase> node{this};   // +0x148: its place in the controller's wrappers
};

// sead::ControllerWrapper (vtable 0x006F6980, 0x190 bytes on the 3DS).
class ControllerWrapper : public ControllerWrapperBase {
public:
    static constexpr uint32_t k3dsSize = 0x190;

    // 0x0049481C: the table maps each of its pad bits to the same bit of the controller (0x006A8A6C: 0 to 27).
    explicit ControllerWrapper(uint32_t address3ds);

    // 0x004946A4: when enabled and following a connected controller, its hold renumbered through the table, its sticks,
    // triggers and pointer (the touch key held when the renumbered hold has it), and the derived bits from the
    // controller's previous hold renumbered the same way; otherwise idle. Then the idle count moved on or reset.
    void calc(uint32_t prevHold, bool prevPointerOn) override;

    // 0x004945FC (sead's setPadConfig): `padBitMax_` bits (above 32: nothing done) taken from `table`, the sticks'
    // start bits found in it (the entries 0x14 and 0x18) when `useStickBits`, else none, and the touch key's (the first
    // 0xF), else none.
    void setPadConfig(int32_t padBitMax_, const uint8_t* table, bool useStickBits);

    uint8_t padConfig[0x1C];   // +0x170: the controller's bit for each of this wrapper's
};

}  // namespace sead

#endif
