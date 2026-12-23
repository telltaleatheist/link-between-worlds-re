// The parts of the maps that touch the menus' buttons (map_parts.h), decompiled by hand.
#include "game/common/map_parts.h"

#include "game/common/not_ported.h"

namespace albw {

// 0x002BF358, which runs on into 0x002BF3B0 with the second arrow. FIX (A): with a floor's button, its input object or an arrow
// missing, the original goes through null.
void DungeonMapNode::refuseTouches() {
    m44C = 1;
    for (DungeonFloorButton* const floor : floors) {
        if (!floor)
            originalFaults(0x002BF384, "a floor's button the dungeon map does not have");
        floor->mB5 = 1;
        if (!floor->input)
            originalFaults(0x002BF38C, "a floor's button with no input object");
        floor->input->flags &= uint16_t(~UiInput::kHasPane);
    }
    for (MapArrowButton* const arrow : {up, down}) {
        if (!arrow)
            originalFaults(0x002BF3BC, "an arrow the dungeon map does not have");
        arrow->disableAlways();   // 0x002BF3B0
    }
}

// 0x002C0044, which runs on into 0x002C00A8
void StuckPinNode::enterStandL() {
    anim.stop();   // 0x00231448
    anim.layout = m1C;
    anim.index = kSwitchMap;
    anim.mode = LayoutPlay::Forward;
    anim.holdAtEnd();   // 0x00231524
    if (!input)   // FIX (A)
        originalFaults(0x002C0080, "a pin with no input object");
    input->pane = large;
    input->flags = uint16_t(large ? input->flags | UiInput::kHasPane : input->flags & ~UiInput::kHasPane);
    input->reset();
}

void MapArrowButton::hide() {
    TouchButton::hide();   // 0x002BF3EC
    disable();
}

}  // namespace albw
