// The picture of one of Link's items (docs/game-menus.md, "The item's picture"): the part Cm_ItemIcon, shown as the item
// and its level have it. A cell of the Items page holds one, as do the picture dragged from a cell and the game's other
// windows that show an item. The binary has no type names; these are ours.
#ifndef ALBW_GAME_COMMON_UI_ITEM_ICON_H
#define ALBW_GAME_COMMON_UI_ITEM_ICON_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/sead/disposer.h"

namespace albw {

// (0x50 bytes; 0x0031BFA0, its disposer's vtable 0x006E0690: a node of its own at +0x10 that is in no list.)
struct ItemIcon : sead::IDisposer {
    static constexpr uint32_t k3dsSize = 0x50;
    static constexpr int16_t kOnOff = 0, kItem = 1, kAnims = 2;
    static constexpr int32_t kNone = 0x20;   // the number of what has no picture

    // What an item's number (0x0031BC9C) takes of the animation Item: the frame of its first picture, and a bit for each
    // level of the item that has one (bit 0 is level 1). The floats at 0x00714400 and the masks 0x005ED8FC writes beside them.
    struct Frames {
        uint8_t first, levels;
    };
    static const Frames kFrames[kNone];

    explicit ItemIcon(uint32_t address3ds);   // 0x0031BFA0, in the current heap
    ~ItemIcon() override;                     // 0x0031C00C: its layout taken off the list of those to be placed

    // 0x0031B220: its layout, the part `name` of `parent`, unless it has one.
    void setUp(LayoutHolder* parent, const sead::SafeString& name);
    void setOn(bool on);              // 0x0031BEC0: as in a chosen cell, or not
    void showPicture(bool shown);     // 0x0031B348
    bool pictureShown() const;        // 0x0054C850: its pane is there and shown
    // 0x0031B6A0: the picture of `item` at the level Link has it. None when he has not (or there is no Link), and the frame
    // is left as it was for a level with no picture. `leaveShown`: it is not shown if it was hidden.
    void setItem(int32_t item, bool leaveShown);
    // 0x0031BC9C: the number of `item` in kFrames; a bottle's is by what is in it.
    static int32_t numberOf(int32_t item);

    UiNode232540 node;                // +0x10: its layout at +0x2C
    LayoutPlay picture;               // +0x30: Item, held at a frame
    LayoutPlay onOff;                 // +0x3C: OnOff
    nw::lyt::Pane* pane = nullptr;    // +0x48: Item_00
    int32_t frame = -1;               // +0x4C: the frame of Item it is held at
};

}  // namespace albw

#endif
