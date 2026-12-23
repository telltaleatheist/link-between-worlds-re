// Our side of startup_item_slot.py's op 'ritsl': the X and Y buttons of the Items page.
#ifndef ALBW_TESTS_OBJECTS_ITEM_SLOT_OPS_H
#define ALBW_TESTS_OBJECTS_ITEM_SLOT_OPS_H

#include <string>
#include <vector>

#include "game/common/ui_item_slot.h"
#include "item_cell_ops.h"

namespace objtest {
namespace item_slot_ops {

using albw::ItemSlot;
using albw::Object007142C8;
using e_ops::addr;
using e_ops::hex;
using touch_button_ops::put;

struct SlotHandlers {
    using B = ItemSlot;
#define ALBW_NAMED(name, entryAt, frameAt) {&B::enter##name, entryAt}, {&B::execute##name, frameAt},
    static constexpr sound_image::PmfName<void (B::*)()> k[] = {ALBW_ITEM_SLOT_STATES(ALBW_NAMED)};
#undef ALBW_NAMED
};

// Made-up objects, never constructed: what is read of them is set.
inline Bare<Object007142C8> gUi;
inline Object007142C8::ItemWheel gWheel;
inline albw::ItemSlotPage gPage;
inline Bare<albw::UiNode4B9A10> gOther;
inline std::vector<ItemSlot*> gSlots;
inline std::string gNotes;
inline uint32_t gMay, gAllows, gFramed;

inline void noted(char kind, bool own, std::initializer_list<uint32_t> args = {}) {
    gNotes += std::string(";") + kind + hex(own);
    put(gNotes, args);
}

inline void hook() {
    albw::gItemSlotParts = {
        [](Object007142C8::ItemWheel* w, int32_t way, int32_t z) { noted('h', w == &gWheel, {uint32_t(way), uint32_t(z)}); },
        [](Object007142C8::ItemWheel* w, int32_t way) { noted('t', w == &gWheel, {uint32_t(way)}); },
        [](Object007142C8::ItemWheel* w) {
            noted('m', w == &gWheel);
            return gMay != 0;
        },
        [](Object007142C8* u) {
            noted('a', u == &gUi.get());
            return gAllows != 0;
        },
        [](Object007142C8* u, const float* at, bool isY) {
            noted('s', u == &gUi.get(), {albw_f32_bits(at[0]), albw_f32_bits(at[1]), uint32_t(isY)});
        },
        [](Object007142C8* u) { noted('f', u == &gUi.get()); },
        [](Object007142C8* u) { noted('c', u == &gUi.get()); },
        [](Object007142C8* u) {
            noted('q', u == &gUi.get());
            return gFramed != 0;
        },
        [](const char* name, const albw::LayoutHolder* at) {
            size_t i = 0;
            while (i < gSlots.size() && gSlots[i]->m1C != at)
                ++i;
            gNotes += ";n" + hex(uint32_t(i)) + "," + name;
        },
    };
}

inline std::string slotText(const ItemSlot& s) {
    std::string out = ";n" + hex(uint8_t(s.before));
    put(out, {uint8_t(s.state), uint8_t(s.next), s.m0F, s.m18, addr(s.m1C), s.m10 != nullptr});
    out += item_cell_ops::machineText(s.slotState, s.slotState.owner == &s, &s) + item_cell_ops::iconText(s.icon);
    anim_ops::playState(out, s.look);
    anim_ops::playState(out, s.mark);
    anim_ops::playState(out, s.top);
    anim_ops::playState(out, s.bottom);
    put(out, {s.page == &gPage, addr(s.all), uint8_t(s.item), albw_f32_bits(s.frameY), uint16_t(s.held), s.isY, s.opened});
    put(out, {albw_f32_bits(s.mE8), albw_f32_bits(s.mEC)});
    out += s.input ? touch_button_ops::inputText(*s.input) : ";-";
    if (s.m1C && s.m1C->layout && s.m1C->layout->rootPane) {
        const nw::lyt::Pane& root = *s.m1C->layout->rootPane;
        out += ";r" + hex(albw_f32_bits(root.mtx[3]));
        put(out, {albw_f32_bits(root.mtx[7]), root.flags});
    }
    return out;
}

inline std::string state() {
    std::string out;
    for (const ItemSlot* s : gSlots)
        out += slotText(*s);
    return out + ";w" + hex(gWheel.m122) + touch_button_ops::state();
}

inline bool op(const std::string& name, const std::vector<std::string>& w, sead::Heap* heap, std::string& answer) {
    if (name != "ritsl")
        return false;
    const std::string& verb = w.at(0);
    const auto x = [&](size_t i) { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0u; };
    sead::ScopedCurrentHeapSetter current(heap);
    hook();
    gNotes.clear();
    answer = "-";
    if (verb == "new") {
        const std::string part = anim_ops::textOf(w.at(2));
        ItemSlot* const s =
            albw::game_new<ItemSlot>(anim_ops::gHolders.at(0), sead::SafeString(part.c_str()), &gPage, x(1) != 0);
        const std::string tables = item_cell_ops::tablesText<ItemSlot, SlotHandlers>(s->slotState);
        anim_ops::gHolders.push_back(s->m1C);
        anim_ops::gHolders.push_back(s->icon.node.m1C);
        gSlots.push_back(s);
        answer = gNotes + hex(addr(s)) + tables + state();
        return true;
    }
    if (verb == "flags") {
        if (!albw::Object0070B728::sInstance)
            albw::Object0070B728::createInstance(nullptr);
        albw::Object0070B728::sInstance->setFlag(0x383, x(1) != 0);
        return true;
    }
    if (verb == "ui") {
        Object007142C8& u = gUi.clear();
        gWheel = {};
        Object007142C8::sInstance = w[1] == "none" ? nullptr : &u;
        u.itemWheel = w[1] == "1" ? &gWheel : nullptr;
        return true;
    }
    if (verb == "answer")
        return gMay = x(1), gAllows = x(2), gFramed = x(3), true;
    if (verb == "page")
        return gPage.mD0 = uint8_t(x(1)), gPage.m30C = uint8_t(x(2)), true;
    if (verb == "pad") {
        sead::ControllerBase& base = item_cell_ops::gInput->wrapper(int32_t(item_cell_ops::gWrapper & 3))->base;
        base.padTrig = x(1), base.padHold = x(2);
        return true;
    }
    ItemSlot& s = *gSlots.at(x(1));
    std::string log;
    if (verb == "top") {
        gOther.clear().m70 = uint8_t(item_cell_ops::gWrapper);
        s.m10 = x(2) ? &item_cell_ops::gMenu.get() : &gOther.get();
        return true;
    }
    if (verb == "put")
        return s.state = int8_t(x(2)), s.next = int8_t(x(3)), true;
    if (verb == "log") {
        static albw::StateTimeline quiet;
        s.slotState.timeline = &quiet;
        return true;
    }
    if (verb == "noicon")
        return s.icon.pane = nullptr, true;
    if (verb == "pane")
        return s.input->pane = nullptr, true;
    if (verb == "in") {
        if (x(2) == 0xFFFFFFFF)
            s.input = nullptr;
        else
            s.input->flags = uint16_t(x(2)), s.input->m08 = x(3);
        return true;
    }
    if (verb == "item")
        return s.item = int8_t(x(2)), true;
    if (verb == "field") {
        if (x(2) == 0xF0)
            s.frameY = albw_f32_from_bits(x(3));
        else if (x(2) == 0xF4)
            s.held = int16_t(x(3));
        else
            s.opened = uint8_t(x(3));
        return true;
    }
    if (verb == "anim") {
        albw::LayoutAnim& a = const_cast<albw::LayoutAnim&>(s.m1C->at(x(2), 0));
        a.speed = albw_f32_from_bits(x(3)), a.loop = uint8_t(x(4)), a.frame = albw_f32_from_bits(x(5));
        return true;
    }
    if (verb == "rootless")
        return s.m1C->layout->rootPane = nullptr, true;
    if (verb == "to") {
        s.slotState.changeState(int8_t(x(2)));
    } else if (verb == "exec") {
        s.slotState.current = int8_t(x(3));
        (s.*s.slotState.execute[x(2)])();
    } else if (verb == "call") {
        if (x(2) != 0x28)
            std::abort();
        s.shown();
    } else if (verb == "steps") {
        for (uint32_t i = 0; i < x(2); ++i) {
            s.step();
            s.update();
            log += gNotes + state();
            gNotes.clear();
        }
    } else if (verb == "icon") {
        s.icon.setItem(int32_t(x(2)), false);
    } else {
        std::abort();
    }
    answer = log + gNotes + state();
    return true;
}

}  // namespace item_slot_ops
}  // namespace objtest

#endif
