// A cell of the menus' Items page and the picture that is dragged from it to X or Y (docs/game-menus.md, "Items"). The
// states' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_UI_ITEM_CELL_H
#define ALBW_GAME_COMMON_UI_ITEM_CELL_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/common/ui_item_icon.h"

namespace albw {

// The states of both, each with its enter and frame handlers' addresses. None has an exit handler. An empty handler
// of several states is at its own address in each.
#define ALBW_ITEM_CELL_STATES(X)        \
    X(Idle, 0x0031BE60, 0x00422244)     \
    X(Push, 0x004221EC, 0x00422274)     \
    X(Off, 0x004221A4, 0x00422218)      \
    X(Hide, 0x004221C8, 0x00422240)     \
    X(On, 0x00422144, 0x004221F0)
#define ALBW_ITEM_DRAG_STATES(X)        \
    X(Idle, 0x0042299C, 0x00422B88)     \
    X(Pick, 0x004229B8, 0x00422B8C)     \
    X(Drag, 0x00422954, 0x00422A48)     \
    X(Drop, 0x00422978, 0x00422AB4)     \
    X(End, 0x00422950, 0x00422A44)

#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();

// (0xE4 bytes; 0x00422298, vtable 0x006F0BC4.) Its layout is the part `part` of its page's. It does not read Link: the
// page sets `item` and `empty` and shows the item's picture.
struct ItemCell : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0xE4;
    enum State : int8_t { ALBW_ITEM_CELL_STATES(ALBW_STATE_NAME) kStates };
    static constexpr int16_t kGet = 0, kLost = 1, kIn = 2, kOnOff = 3, kOut = 4, kEmpty = 5, kAnims = 6;

    ItemCell(LayoutHolder* parent, const sead::SafeString& part);
    void startIn() override;      // 0x0042210C
    void startShown() override;   // 0x004220F0
    void shown() override;        // 0x00421D88
    void startOut() override;     // 0x00422178

    // 0x00421E00: the two cells change places: their roots' positions, and which pane each root hangs under.
    void swap(ItemCell& other);

    ALBW_ITEM_CELL_STATES(ALBW_STATE_HANDLERS)

    StateMgr<ItemCell> cellState;          // +0x38
    sead::FixedSafeString<16> name;        // +0x5C: its part's, cut to 15 characters
    ItemIcon icon;                         // +0x78
    LayoutPlay lit;                        // +0xC8: OnOff, and Empty
    LayoutPlay change;                     // +0xD4: In and Out
    int8_t item = -1;                      // +0xE0: the item in it
    uint8_t empty = 0;                     // +0xE1: Link does not have it
    uint8_t finishNow = 0;                 // +0xE2: the next way in or out is at its end at once
    uint8_t chosen = 0;                    // +0xE3: the one the page is on
};

// (0xB8 bytes; 0x00422CC4, vtable 0x006F0C08.) The item's picture away from its cell. The page gives it the item and
// where it is to go, and changes its states.
struct ItemDragPicture : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0xB8;
    enum State : int8_t { ALBW_ITEM_DRAG_STATES(ALBW_STATE_NAME) kStates };
    static constexpr int16_t kTouchOnOff = 0, kDragAnim = 1, kAnims = 2;

    ItemDragPicture(LayoutHolder* parent, const sead::SafeString& part);
    void startIn() override;   // 0x00422934
    void shown() override;     // 0x004228BC
    void hide() override;      // 0x002324FC, which runs on into 0x0023251C: Idle, then gone

    ALBW_ITEM_DRAG_STATES(ALBW_STATE_HANDLERS)

    StateMgr<ItemDragPicture> dragState;   // +0x20
    ItemIcon icon;                         // +0x44
    LayoutPlay anim;                       // +0x94
    LayoutPlay unused;                     // +0xA0
    float targetX = 0.0f, targetY = 0.0f;  // +0xAC: the cell it came from; not written by the constructor
    int8_t item = -1;                      // +0xB4

private:
    // FIX (A): with no layout or no root in it, the original goes through null at the one or the other.
    nw::lyt::Pane* root(uint32_t noLayout, uint32_t noRoot) const;
    void place(float x, float y, uint32_t noLayout);
    void play(int16_t index);
};

#undef ALBW_STATE_NAME
#undef ALBW_STATE_HANDLERS

}  // namespace albw

#endif
