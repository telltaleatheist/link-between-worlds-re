// What the classes of the menus' Items page (ui_item_cell.h, ui_item_slot.h) make themselves with: a layout of their own
// that is a part of the page's, and their states.
#ifndef ALBW_GAME_COMMON_UI_ITEM_PARTS_H
#define ALBW_GAME_COMMON_UI_ITEM_PARTS_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/state_mgr.h"
#include "game/sead/heap.h"

namespace albw {

// A state's name and handlers, null where it has none.
template <class B>
struct ItemStateRow {
    const char* name;
    typename StateMgr<B>::Func enter, execute;
    typename StateMgr<B>::ExitFunc exit = nullptr;
};

// The builders' inlined tables and names, filled in the states' order; no state is entered.
template <class B>
void makeItemStates(B& owner, StateMgr<B>& states, const ItemStateRow<B> (&rows)[B::kStates], uint32_t faultEnter,
                    uint32_t faultExit) {
    states.owner = &owner;
    states.allocTables(B::kStates, nullptr, nullptr, faultEnter, faultExit);   // 0x0010BA78
    states.allocNames(B::kStates);                                             // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < B::kStates; ++i) {
        states.setStateName(i, sead::SafeString(rows[i].name), 0x0010BEE4);   // 0x0010BEC4
        states.enter[i] = rows[i].enter;
        states.execute[i] = rows[i].execute;
        states.exit[i] = rows[i].exit;
    }
}

// The layout a node makes for itself: the part `part` of the page's.
inline LayoutHolder* makePartOf(UiNode232540& node, LayoutHolder* parent, const sead::SafeString& part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "no room for a menu item's layout holder");
    holder->attach(parent, part);   // 0x00168100
    node.m1C = holder;
    node.m18 |= 0x10;
    return holder;
}

}  // namespace albw

#endif
