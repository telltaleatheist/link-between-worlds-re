// Our side of startup_item_cell.py's op 'ritem': a cell of the Items page, the picture dragged from it, and their picture of
// an item.
#ifndef ALBW_TESTS_OBJECTS_ITEM_CELL_OPS_H
#define ALBW_TESTS_OBJECTS_ITEM_CELL_OPS_H

#include <string>
#include <vector>

#include "game/app/game_input.h"
#include "game/common/float_leaves.h"
#include "game/common/object_0070b850.h"
#include "game/common/ui_item_cell.h"
#include "game/common/world_objects.h"
#include "made_player.h"
#include "touch_button_ops.h"

namespace objtest {
namespace item_cell_ops {

using albw::ItemCell;
using albw::ItemDragPicture;
using albw::ItemIcon;
using e_ops::addr;
using e_ops::hex;
using touch_button_ops::put;

struct Node {
    ItemCell* cell;            // one of the two
    ItemDragPicture* drag;
    albw::UiNode232540& node() const { return cell ? static_cast<albw::UiNode232540&>(*cell) : *drag; }
    ItemIcon& icon() const { return cell ? cell->icon : drag->icon; }
    albw::StateMgrBase& states() const { return cell ? static_cast<albw::StateMgrBase&>(cell->cellState) : drag->dragState; }
};
inline std::vector<Node> gItems;

// Made-up objects, never constructed: what is read of them is set.
inline Bare<albw::Object70B850> gMenus;
inline Bare<albw::UiNode4B9A10> gMenu;
inline Bare<albw::GameInput> gInput;
inline Bare<albw::Object0070FB60> gLink;
inline Bare<albw::player::Player> gPlayer;
inline void* gStack[4];
inline uint32_t gWrapper;

#define ALBW_NAMED(name, entryAt, frameAt) {&B::enter##name, entryAt}, {&B::execute##name, frameAt},
struct CellHandlers {
    using B = ItemCell;
    static constexpr sound_image::PmfName<void (B::*)()> k[] = {ALBW_ITEM_CELL_STATES(ALBW_NAMED)};
};
struct DragHandlers {
    using B = ItemDragPicture;
    static constexpr sound_image::PmfName<void (B::*)()> k[] = {ALBW_ITEM_DRAG_STATES(ALBW_NAMED)};
};
#undef ALBW_NAMED

// The tables, as the original's words.
template <class B, class H>
std::string tablesText(const albw::StateMgr<B>& m) {
    const uint32_t enter = addr(m.enter);
    std::string out = ";t" + hex(addr(m.names) + 8);
    put(out, {enter, enter + 8 * B::kStates, addr(m.exit)});
    for (int32_t i = 0; i < 2 * B::kStates; ++i) {
        uint32_t at = 0;
        for (const auto& h : H::k)
            if (m.enter[i] == h.f) {
                at = h.address;
                break;
            }
        put(out, {at, 0});
    }
    for (int32_t i = 0; i < B::kStates; ++i)
        put(out, {m.exit[i] ? 1u : 0u, 0});
    for (int32_t i = 0; i < B::kStates; ++i)
        out += std::string(",") + m.names[i].cstr();
    return out;
}

inline std::string machineText(const albw::StateMgrBase& m, bool owned, const void* owner) {
    std::string out = ";m" + hex(m.count);
    put(out, {uint8_t(m.current), uint8_t(m.previous), m.stateCount, uint32_t(m.nameNum), owned ? addr(owner) : 0u});
    return out;
}

inline std::string iconText(const ItemIcon& i) {
    std::string out = ";c" + hex(i.node.m0F);
    put(out, {i.node.m18, addr(i.node.m1C), addr(i.node.m10)});
    anim_ops::playState(out, i.picture);
    anim_ops::playState(out, i.onOff);
    put(out, {addr(i.pane), uint32_t(i.frame)});
    return out;
}

inline std::string nodeText(const Node& it) {
    const albw::UiNode232540& n = it.node();
    std::string out = ";n" + hex(uint8_t(n.before));
    put(out, {uint8_t(n.state), uint8_t(n.next), n.m0F, n.m18, addr(n.m1C)});
    if (const ItemCell* const c = it.cell) {
        out += machineText(c->cellState, c->cellState.owner == c, c) + iconText(c->icon);
        anim_ops::playState(out, c->in);
        anim_ops::playState(out, c->out);
        anim_ops::playState(out, c->lit);
        anim_ops::playState(out, c->change);
        out += std::string(",") + c->name.cstr();
        put(out, {uint8_t(c->item), c->empty, c->finishNow, c->chosen});
        out += c->input ? touch_button_ops::inputText(*c->input) : ";-";
    } else {
        const ItemDragPicture& d = *it.drag;
        out += machineText(d.dragState, d.dragState.owner == &d, &d) + iconText(d.icon);
        anim_ops::playState(out, d.anim);
        anim_ops::playState(out, d.unused);
        put(out, {uint8_t(d.item)});
    }
    if (n.m1C && n.m1C->layout && n.m1C->layout->rootPane) {
        const nw::lyt::Pane& root = *n.m1C->layout->rootPane;
        out += ";r" + hex(addr(root.parent));
        put(out, {albw_f32_bits(root.translate[0]), albw_f32_bits(root.translate[1]), albw_f32_bits(root.translate[2]), root.flags});
    }
    return out;
}

inline std::string state() {
    std::string out;
    for (const Node& n : gItems)
        out += nodeText(n);
    return out + touch_button_ops::state();
}

inline bool op(const std::string& name, const std::vector<std::string>& w, sead::Heap* heap, std::string& answer) {
    if (name != "ritem")
        return false;
    const std::string& verb = w.at(0);
    const auto x = [&](size_t i) { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0u; };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    sead::ScopedCurrentHeapSetter current(heap);
    answer = "-";
    if (verb == "inits")
        return true;
    if (verb == "rename") {   // the holder's pane of that name, given another
        nw::lyt::Pane* const pane = anim_ops::gHolders.at(x(1))->findPane(sead::SafeString(anim_ops::textOf(w.at(2)).c_str()));
        const std::string to = anim_ops::textOf(w.at(3));
        std::memcpy(pane->name, to.c_str(), to.size() + 1);
        return true;
    }
    if (verb == "new") {
        Node n{nullptr, nullptr};
        const std::string part = anim_ops::textOf(w.at(3));
        albw::LayoutHolder* const parent = anim_ops::gHolders.at(x(2));
        std::string tables;
        if (x(1) == 0) {
            n.cell = albw::game_new<ItemCell>(parent, sead::SafeString(part.c_str()));
            tables = tablesText<ItemCell, CellHandlers>(n.cell->cellState);
        } else {
            n.drag = albw::game_new<ItemDragPicture>(parent, sead::SafeString(part.c_str()));
            tables = tablesText<ItemDragPicture, DragHandlers>(n.drag->dragState);
        }
        anim_ops::gHolders.push_back(n.node().m1C);
        anim_ops::gHolders.push_back(n.icon().node.m1C);
        gItems.push_back(n);
        answer = hex(addr(&n.node())) + tables + state();
        return true;
    }
    if (verb == "menus") {
        if (w[1] == "none") {
            albw::Object70B850::sInstance = nullptr;
            return true;
        }
        albw::Object70B850& m = gMenus.clear();
        albw::Object70B850::sInstance = &m;
        albw::GameInput::sInstance = &gInput.clear();
        gWrapper = x(2);
        gMenu.clear().m70 = uint8_t(x(2));
        m.m18.ptrNum = int32_t(x(1));
        m.m18.ptrs = gStack;
        for (void*& p : gStack)
            p = &gMenu.get();
        return true;
    }
    if (verb == "finger") {
        gMenus->m10[0] = f(1);
        gMenus->m10[1] = f(2);
        gInput->wrapper(int32_t(gWrapper & 3))->base.pointerFlag = x(3);
        return true;
    }
    if (verb == "link") {
        albw::Object0070FB60& link = gLink.clear();
        albw::player::Player& player = gPlayer.clear();
        albw::Object0070FB60::sInstance = w[1] == "none" ? nullptr : &link;
        link.m10 = w[1] == "ok" ? &player : nullptr;
        return true;
    }
    if (verb == "level")
        return gPlayer->part40C.m28[x(1)] = int32_t(x(2)), true;
    if (verb == "bottle")
        return gPlayer->part40C.mDC[x(1)] = x(2), true;
    if (verb == "number")
        return answer = hex(uint32_t(ItemIcon::numberOf(int32_t(x(1))))), true;
    if (verb == "chase" || verb == "step") {
        float v = f(1);
        const bool got = verb == "chase" ? albw::approach(v, f(2), f(3), f(4), f(5)) : albw::step_toward(v, f(2), f(3));
        answer = hex(got) + "," + hex(albw_f32_bits(v));
        return true;
    }
    const Node& it = gItems.at(x(1));
    albw::UiNode232540& n = it.node();
    ItemIcon& icon = it.icon();
    nw::lyt::Pane* const root = n.m1C && n.m1C->layout ? n.m1C->layout->rootPane : nullptr;
    std::string log;
    if (verb == "field") {
        const uint8_t v = uint8_t(x(3));
        switch (x(2)) {
        case 0xAC: it.drag->targetX = f(3); break;
        case 0xB0: it.drag->targetY = f(3); break;
        case 0xB4: it.drag->item = int8_t(v); break;
        case 0xE0: it.cell->item = int8_t(v); break;
        case 0xE1: it.cell->empty = v; break;
        case 0xE2: it.cell->finishNow = v; break;
        case 0xE3: it.cell->chosen = v; break;
        default: std::abort();
        }
        return true;
    }
    if (verb == "move") {
        root->translate[0] = f(2);
        root->translate[1] = f(3);
        return true;
    }
    if (verb == "put") {
        n.state = int8_t(x(2)), n.next = int8_t(x(3));
        return true;
    }
    if (verb == "log") {
        static albw::StateTimeline quiet;
        it.states().timeline = &quiet;
        return true;
    }
    if (verb == "iput") {
        icon.node.state = int8_t(x(2)), icon.node.next = int8_t(x(3));
        return true;
    }
    if (verb == "last") {
        nw::lyt::Pane* const parent = root->parent;
        parent->removeChild(root);
        parent->appendChild(root);
        return true;
    }
    if (verb == "next") {   // the other node's root drawn just after this one's
        nw::lyt::Pane* const parent = root->parent;
        nw::lyt::Pane* const other = gItems.at(x(2)).node().m1C->layout->rootPane;
        other->parent->removeChild(other);
        if (root->link.prev != &parent->children)
            parent->insertChild(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(root->link.prev)->owner, other);
        else
            parent->appendChild(other);
        return true;
    }
    if (verb == "anim") {
        albw::LayoutAnim& a = const_cast<albw::LayoutAnim&>(it.node().m1C->at(x(2), 0));
        a.speed = f(3), a.loop = uint8_t(x(4)), a.frame = f(5);
        return true;
    }
    if (verb == "nopane")
        return icon.pane = nullptr, true;
    if (verb == "noicon")
        return icon.node.m1C = nullptr, true;
    if (verb == "loose")
        return root->parent = nullptr, true;
    if (verb == "bare")
        return n.m1C = nullptr, true;
    if (verb == "rootless")
        return n.m1C->layout->rootPane = nullptr, true;
    if (verb == "in") {
        if (x(2) == 0xFFFFFFFF)
            n.input = nullptr;
        else
            n.input->flags = uint16_t(x(2)), n.input->m08 = x(3);
        return true;
    }
    if (verb == "to") {
        it.cell ? it.cell->cellState.changeState(int8_t(x(2))) : it.drag->dragState.changeState(int8_t(x(2)));
    } else if (verb == "exec") {
        it.states().current = int8_t(x(3));
        if (ItemCell* const c = it.cell)
            (c->*c->cellState.execute[x(2)])();
        else
            (it.drag->*it.drag->dragState.execute[x(2)])();
    } else if (verb == "call") {
        switch (x(2)) {
        case 0x14: n.startIn(); break;
        case 0x24: n.startShown(); break;
        case 0x28: n.shown(); break;
        case 0x2C: n.startOut(); break;
        case 0x34: n.hide(); break;
        default: std::abort();
        }
    } else if (verb == "steps") {
        for (uint32_t i = 0; i < x(2); ++i) {
            n.step();
            n.update();
            log += state();
        }
    } else if (verb == "icon") {
        icon.setItem(int32_t(x(2)), x(3) != 0);
    } else if (verb == "on") {
        icon.setOn(x(2) != 0);
    } else if (verb == "show") {
        icon.showPicture(x(2) != 0);
    } else if (verb == "setup") {
        const std::string part = anim_ops::textOf(w.at(3));
        icon.setUp(anim_ops::gHolders.at(x(2)), sead::SafeString(part.c_str()));
    } else if (verb == "drop") {
        icon.~ItemIcon();
    } else if (verb == "latedrop") {
        static Bare<albw::UiNode4B9A10> own;
        albw::UiNode4B9A10& object = own.clear();
        object.m68 = x(2);
        icon.node.m10 = &object;
        icon.setOn(x(3) != 0);
        icon.~ItemIcon();
        icon.node.m10 = nullptr;
    } else if (verb == "swap") {
        it.cell->swap(*gItems.at(x(2)).cell);
    } else {
        std::abort();
    }
    answer = log + state();
    return true;
}

}  // namespace item_cell_ops
}  // namespace objtest

#endif
