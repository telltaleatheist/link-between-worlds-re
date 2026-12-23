// The parts of the dungeon map and of the field map's pins that touch the menus' own buttons and input objects
// (docs/game-menus.md, "The touch button"). Each class has only the members these use: its constructor, named at it, has the rest.
#ifndef ALBW_GAME_COMMON_MAP_PARTS_H
#define ALBW_GAME_COMMON_MAP_PARTS_H

#include <cstdint>

#include "game/common/file_select_button.h"
#include "game/common/ui_touch_button.h"

namespace albw {

// A floor's button beside the dungeon map (constructor 0x004764BC).
struct DungeonFloorButton : UiNode232540 {
    uint8_t mB5 = 0;   // +0xB5: 1 when it takes no more touches
};

// The dungeon map's arrows (constructor 0x00484238, vtable 0x006F3C98), the touch button over a layout of their own.
struct MapArrowButton : TouchButton {
    void hide() override;   // 0x002BEDE8, which runs on into 0x002BEE00: and it can't be touched until it is let again
};

// The dungeon map (constructor 0x00468DB8).
struct DungeonMapNode : UiButtonNode {
    static constexpr int32_t kFloors = 4;
    void refuseTouches();   // 0x002BF358: from now on nothing on it can be touched

    DungeonFloorButton* floors[kFloors] = {};   // +0x108
    MapArrowButton* up = nullptr;               // +0x11C: the arrows
    MapArrowButton* down = nullptr;             // +0x120
    uint8_t m44C = 0;                           // +0x44C: 1 when it takes no more touches
};

// A pin stuck in the field map (constructor 0x00456468).
struct StuckPinNode : UiNode1B6E04 {
    static constexpr int16_t kSwitchMap = 4;
    void enterStandL();   // 0x002C0044: it stands on the large map: it is touched on its large picture

    LayoutPlay anim;                 // +0x38
    nw::lyt::Pane* large = nullptr;   // +0xA0: B_PinL_00
};

}  // namespace albw

#endif
