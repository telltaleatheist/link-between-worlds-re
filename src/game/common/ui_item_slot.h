// One of the two buttons of the menus' Items page an item is put on, X and Y (docs/game-menus.md, "The X and Y buttons"). The
// states' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_UI_ITEM_SLOT_H
#define ALBW_GAME_COMMON_UI_ITEM_SLOT_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/common/ui_item_icon.h"
#include "game/common/world_objects.h"

namespace albw {

// The states, each with its enter and frame handlers' addresses. Hide and Set have an exit handler too. An empty handler of
// several states is at its own address in each.
#define ALBW_ITEM_SLOT_STATES(X)         \
    X(OffIdle, 0x00423CFC, 0x00423790)   \
    X(BarIn, 0x004239F0, 0x004233C0)     \
    X(BarTap, 0x00423AE4, 0x00423520)    \
    X(BarDecide, 0x00423DAC, 0x00423958) \
    X(Slot, 0x00423934, 0x00423E30)      \
    X(BarWait, 0x00423C9C, 0x00423734)   \
    X(BarOut, 0x00423AA8, 0x004234F8)    \
    X(PushOn, 0x00423C78, 0x0042370C)    \
    X(OnIdle, 0x00423C00, 0x004236AC)    \
    X(OnPush, 0x00423C74, 0x004236E8)    \
    X(Hide, 0x00423868, 0x00423DFC)      \
    X(Set, 0x0042376C, 0x00423DD4)       \
    X(Disable, 0x00423CA0, 0x00423738)   \
    X(Open, 0x004238C0, 0x00423E00)      \
    X(Change, 0x00423BDC, 0x00423684)

// What a slot reads of its page, the Items page (0x0047C084). Nothing else of the page is read.
struct ItemSlotPage {
    uint8_t mD0 = 0;    // +0xD0: the wheel is not to be opened
    uint8_t m30C = 0;   // +0x30C: nor then
};

// What a slot calls of windows that are not ported (the wheel of items, the item frame and the base page), each stopping at
// its address, and its sounds. The tests put their own answers in their place.
struct ItemSlotParts {
    void (*holdWheel)(Object007142C8::ItemWheel*, int32_t way, int32_t);   // 0x0045F6B0: 0 still, 1 up, 2 down
    void (*turnWheel)(Object007142C8::ItemWheel*, int32_t way);            // 0x0045F6F8: one step
    bool (*wheelMayOpen)(Object007142C8::ItemWheel*);                      // 0x00576874
    bool (*pageAllowsWheel)(Object007142C8*);                              // 0x0058DE90: the base page's answer
    void (*showFrame)(Object007142C8*, const float at[2], bool isY);       // 0x0051B2AC
    void (*flashFrame)(Object007142C8*);                                   // 0x0051B220
    void (*closeFrame)(Object007142C8*);                                   // 0x0051B6D0
    bool (*frameTouched)(Object007142C8*);                                 // 0x0058DC40: the finger on the item frame
    void (*sound)(const char* name, const LayoutHolder* heardAt);          // 0x00533078
};
extern ItemSlotParts gItemSlotParts;

// (0xF8 bytes; 0x00423F68, vtable 0x006F0C90.) Its layout is the part `part` of its page's. The page sets `item`, shows its
// picture, and changes its states.
struct ItemSlot : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0xF8;
#define ALBW_SLOT_STATE(name, entryAt, frameAt) name,
    enum State : int8_t { ALBW_ITEM_SLOT_STATES(ALBW_SLOT_STATE) kStates };
#undef ALBW_SLOT_STATE
    static constexpr int16_t kTouchOnOff = 0, kTouchDecide = 1, kScroll = 2, kScrollTop = 3, kScrollBottom = 4, kScrollDecide = 5,
        kSelect = 6, kSelectEmpty = 7, kDefault = 8, kDisable = 9, kNormal = 10, kShortCut = 11, kOpenNormal = 12,
        kOpenShortCut = 13, kChangeShortCut = 14, kInIcon = 15, kSetAnim = 16, kOutIcon = 17, kAnims = 18;

    ItemSlot(LayoutHolder* parent, const sead::SafeString& part, ItemSlotPage* page, bool isY);
    void shown() override;   // 0x00423480

#define ALBW_SLOT_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                            \
    void execute##name();
    ALBW_ITEM_SLOT_STATES(ALBW_SLOT_HANDLERS)
#undef ALBW_SLOT_HANDLERS
    void exitHide(int32_t next);   // 0x0042383C
    void exitSet(int32_t next);    // 0x0042373C

    StateMgr<ItemSlot> slotState;   // +0x38
    ItemSlotPage* page;             // +0x5C
    ItemIcon icon;                  // +0x60
    LayoutPlay look;                // +0xB0: the button's own animation
    LayoutPlay mark;                // +0xBC: Normal or ShortCut
    LayoutPlay top, bottom;         // +0xC8, +0xD4: the two arrows of the wheel
    nw::lyt::Pane* all = nullptr;   // +0xE0: N_BtnAll_00
    int8_t item = -1;               // +0xE4: the item on it, -1 for none
    float mE8 = 0.0f, mEC = 0.0f;   // +0xE8: nothing here reads them
    float frameY = 0.0f;            // +0xF0: the height the finger's way up or down is measured from
    int16_t held = 0;               // +0xF4: frames of BarTap the screen has been held
    uint8_t isY = 0;                // +0xF6
    uint8_t opened = 1;             // +0xF7: 0 from Disable until Open is over

private:
    UiInput& inputAt(uint32_t reader) const;   // FIX (A): with none, the original goes through null
    void touchable(bool yes, uint32_t reader);
    void start(LayoutPlay& play, int16_t index);
    void arrows(int32_t way);
    int32_t fingerWay(uint32_t reader) const;
    float fingerY(uint32_t reader) const;
};

}  // namespace albw

#endif
