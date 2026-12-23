// Our side of startup_touch_button.py's op 'rtb': the main game's menus' buttons, and what stands beside them.
#ifndef ALBW_TESTS_OBJECTS_TOUCH_BUTTON_OPS_H
#define ALBW_TESTS_OBJECTS_TOUCH_BUTTON_OPS_H

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "game/common/fissure_marks.h"
#include "game/common/map_parts.h"
#include "game/common/ui_touch_button.h"
#include "game/sead/controller_mgr.h"
#include "layout_anim_ops.h"
#include "sound_image.h"

namespace objtest {
namespace touch_button_ops {

using albw::ToggleButton;
using albw::TouchButton;
using albw::TouchDecideButton;
using albw::UiInput;
using albw::UiNode;
using e_ops::addr;
using e_ops::hex;

inline std::string gNotes;
inline uint32_t gBusy;
inline bool gNoting;   // not while one is made: the original's slots are noted once it is

inline void note(uint32_t slot) {
    if (gNoting)
        gNotes += ";s" + hex(slot);
}

struct NotedTouch : albw::MapArrowButton {
    void hide() override { TouchButton::hide(); }   // the plain button's
    void showIdle() override { note(0x40); }
    void showPush() override { note(0x44); }
    void showDecide() override { note(0x48); }
    void showCancel() override { note(0x4C); }
    void showInvalid() override { note(0x50); }
    bool animPlaying() override { return note(0x54), gBusy != 0; }
};
struct NotedToggle : ToggleButton {
    void showOff() override { note(0x40); }
    void showPushOff() override { note(0x44); }
    void showCancelOff() override { note(0x48); }
    void showTurnOn() override { note(0x4C); }
    void showOn() override { note(0x50); }
    void showPushOn() override { note(0x54); }
    void showCancelOn() override { note(0x58); }
    void showTurnOff() override { note(0x5C); }
    void showInvalid() override { note(0x60); }
    bool animPlaying() override { return note(0x64), gBusy != 0; }
};

struct Button {
    TouchButton* touch;    // one of the two
    ToggleButton* toggle;
    albw::UiNode1B6E04& node() const { return touch ? static_cast<albw::UiNode1B6E04&>(*touch) : *toggle; }
    albw::StateMgrBase& states() const { return touch ? static_cast<albw::StateMgrBase&>(touch->buttonState) : toggle->buttonState; }
    TouchDecideButton* decide() const { return dynamic_cast<TouchDecideButton*>(touch); }
};
inline std::vector<Button> gButtons;

#define ALBW_NAMED(name, entryAt, frameAt) {&B::enter##name, entryAt}, {&B::execute##name, frameAt},
template <class T>
struct Handlers;
template <>
struct Handlers<TouchButton> {
    using B = TouchButton;
    static constexpr sound_image::PmfName<void (B::*)()> k[] = {ALBW_TOUCH_BUTTON_STATES(ALBW_NAMED)};
};
template <>
struct Handlers<ToggleButton> {
    using B = ToggleButton;
    static constexpr sound_image::PmfName<void (B::*)()> k[] = {ALBW_TOGGLE_BUTTON_STATES(ALBW_NAMED)};
};
#undef ALBW_NAMED

inline void put(std::string& out, std::initializer_list<uint32_t> v) {
    for (uint32_t w : v)
        out += "," + hex(w);
}

template <class B>
std::string madeText(const B& b) {
    const albw::StateMgr<B>& m = b.buttonState;
    std::string out = ";t" + hex(addr(m.names) + 8);
    const uint32_t enter = addr(m.enter);
    put(out, {enter, enter + 0x20, addr(m.exit)});
    for (int32_t i = 0; i < 2 * B::kStates; ++i) {
        uint32_t at = 0;
        for (const auto& h : Handlers<B>::k)
            if (m.enter[i] == h.f)
                at = h.address;
        put(out, {at, 0});
    }
    for (int32_t i = 0; i < B::kStates; ++i)
        put(out, {m.exit[i] ? 1u : 0u, 0});
    for (int32_t i = 0; i < B::kStates; ++i)
        out += std::string(",") + m.names[i].cstr();
    return out;
}

inline std::string crcOf(const void* p, size_t n) { return ";" + hex(title_ops::crc(p, n)); }

inline std::string inputText(const UiInput& i) {
    std::string out = ";i" + hex(addr(i.node));
    put(out, {addr(i.pane), i.m08, i.buttons, i.m10, uint8_t(i.level), i.flags, i.link.prev != nullptr, i.link.next != nullptr});
    return out;
}

inline std::string buttonText(const Button& b) {
    const albw::UiNode1B6E04& n = b.node();
    const albw::StateMgrBase& m = b.states();
    std::string out = ";b" + hex(uint8_t(n.before));
    put(out, {uint8_t(n.state), uint8_t(n.next), n.m0F, n.m18, addr(n.m1C)});
    anim_ops::playState(out, n.in);
    anim_ops::playState(out, n.out);
    out += ";m" + hex(m.count);
    const bool owned = b.touch ? b.touch->buttonState.owner == b.touch : b.toggle->buttonState.owner == b.toggle;
    put(out, {uint8_t(m.current), uint8_t(m.previous), m.stateCount, uint32_t(m.nameNum), owned});
    if (b.touch)
        put(out, {b.touch->canPress, b.touch->accepted, b.touch->pushed, b.touch->done});
    else
        put(out, {b.toggle->canPress, b.toggle->on, b.toggle->pushed, b.toggle->done});
    if (const TouchDecideButton* const d = b.decide()) {
        anim_ops::playState(out, d->anim);
        put(out, {d->shortcut});
    }
    return out + (n.input ? inputText(*n.input) : ";-");
}

// The texts of the layouts, which an animation colors: 'ranim' leaves them out.
inline void textState(std::string& out, const nw::lyt::Layout& layout) {
    std::vector<const nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        const nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        if (auto* const t = dynamic_cast<const nw::lyt::TextBox*>(p)) {
            out += ";x" + hex(t->colors[0]) + "," + hex(t->colors[1]) + "," + hex(t->bits);
            if (t->material)
                anim_ops::materialState(out, *t->material);
        }
        for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
}

inline std::string state() {
    std::string out;
    for (const Button& b : gButtons)
        out += buttonText(b);
    std::string layouts = anim_ops::state();
    std::vector<const albw::LayoutHolder*> seen;
    for (const albw::LayoutHolder* const h : anim_ops::gHolders)
        if (std::find(seen.begin(), seen.end(), h) == seen.end()) {
            seen.push_back(h);
            if (h->layout && h->layout->rootPane)
                textState(layouts, *h->layout);
        }
    return out + crcOf(layouts.data(), layouts.size());
}

// --- the dungeon map and the pin ---
template <class X>
std::string mapOp(X x) {
    static UiInput inputs[4];
    static albw::DungeonFloorButton floors[4];
    static albw::DungeonMapNode map;
    for (uint32_t i = 0; i < 4; ++i) {
        inputs[i].flags = uint16_t(0xFFFF >> i);
        floors[i].mB5 = 0;
        floors[i].input = x(3) == 2 && i == 1 ? nullptr : &inputs[i];
        map.floors[i] = x(3) == 1 && i == 2 ? nullptr : &floors[i];
    }
    map.m44C = 0;
    map.up = x(3) == 3 ? nullptr : dynamic_cast<albw::MapArrowButton*>(gButtons.at(x(1)).touch);
    map.down = x(3) == 4 ? nullptr : dynamic_cast<albw::MapArrowButton*>(gButtons.at(x(2)).touch);
    map.refuseTouches();
    std::string out = hex(map.m44C);
    for (uint32_t i = 0; i < 4; ++i)
        put(out, {floors[i].mB5, inputs[i].flags});
    return out + state();
}

template <class X>
std::string pinOp(X x) {
    albw::StuckPinNode pin;
    UiInput in;
    nw::lyt::Pane* const root = anim_ops::gHolders.at(x(1))->layout->rootPane;
    pin.m1C = anim_ops::gHolders.at(x(1));
    pin.anim.mode = albw::LayoutPlay::Backward;
    pin.anim.index = 1;
    pin.anim.layout = pin.m1C;
    pin.large = x(3) ? root : nullptr;
    in.pane = root;
    in.m08 = 5;
    in.flags = uint16_t(x(2));
    pin.input = x(4) ? nullptr : &in;
    pin.enterStandL();
    std::string out;
    anim_ops::playState(out, pin.anim);
    put(out, {in.pane == pin.large, in.m08, in.flags});
    return out + state();
}

// --- a node's others ---
struct Others : albw::UiButtonNode {
    static constexpr uint32_t k3dsSize = 0xC8;
};
inline Others* gOthers;

inline uint32_t nodePlace(const void* node, uint32_t none = 0xFF) {
    for (uint32_t i = 0; i < anim_ops::gNodes.size(); ++i)
        if (anim_ops::gNodes[i].node == node)
            return i;
    return none;
}

template <class X>
std::string othersOp(const std::string& verb, X x) {
    auto& nodes = anim_ops::gNodes;
    if (verb == "others") {
        gOthers = albw::game_new<Others>();
        gOthers->m10 = x(1) < nodes.size() ? dynamic_cast<albw::UiNode4B9A10*>(nodes[x(1)].node) : nullptr;
    } else if (verb == "oin") {
        gOthers->othersIn = uint8_t(x(1));
    } else {
        verb == "oadd" ? gOthers->addOther(nodes.at(x(1)).node) : gOthers->removeOther(nodes.at(x(1)).node);
    }
    std::string out = hex(gOthers->othersIn) + ";" + hex(uint32_t(gOthers->others.ptrNum));
    for (int32_t i = 0; i < gOthers->others.ptrNum; ++i)
        put(out, {nodePlace(gOthers->others.ptrs[i])});
    for (const auto& n : nodes) {
        auto* const l = dynamic_cast<albw::UiNode4B9A10*>(n.node);
        if (!l)
            continue;
        out += ";l" + hex(uint32_t(l->m48.count));
        for (const sead::ListNode* at = l->m48.front(); at != l->m48.end(); at = at->next)
            put(out, {nodePlace(static_cast<const albw::UiNodeLink*>(at)->owner)});
    }
    for (const auto& n : nodes)
        put(out, {n.node->m10 ? nodePlace(static_cast<const UiNode*>(n.node->m10)) : 0xEEu});
    return out;
}

// --- the fissures' marks ---
inline albw::FissureMarks* gMarks;
inline albw::FissureMesh* gMeshes[4];

inline uint32_t bitsOf(float v) { return albw_f32_bits(v); }

inline std::string marksText() {
    using Mark = albw::FissureMarks::Mark;
    const albw::FissureMarks& s = *gMarks;
    std::string out = hex(uint32_t(s.current)) + "," + hex(uint32_t(s.used.count));
    for (const sead::ListNode* at = s.used.front(); at != s.used.end(); at = at->next) {
        const Mark& m = *static_cast<const sead::TListNode<Mark>*>(at)->data;
        out += ";" + hex(uint32_t(&m - s.marks));
        anim_ops::words(out, m.corners, 18);
        put(out, {m.kind});
    }
    out += ";f";
    for (const Mark* m = s.free; m; m = m->nextFree)
        put(out, {uint32_t(m - s.marks)});
    out += ";c";
    anim_ops::words(out, s.colors, 8);
    put(out, {bitsOf(s.phase), bitsOf(s.blend)});
    for (const albw::FissureMesh* m : gMeshes) {
        out += ";q" + hex(m->vertexCount) + "," + hex(m->quads) + crcOf(m->positions, sizeof m->positions) + crcOf(&m->vertex, 0x6A0);
        for (uint32_t r = 0; r < 12; ++r) {
            const nn::gr::ConstAttribute& c = m->vertex.consts[r];
            put(out, {c.set});
            if (c.set || r == 2)
                anim_ops::words(out, c.values, 4);
        }
    }
    return out;
}

template <class X>
std::string marksOp(const std::string& verb, const std::vector<std::string>& w, X x) {
    if (verb == "mnew") {
        gMarks = new albw::FissureMarks();
        for (uint32_t i = 0; i < 4; ++i) {
            gMeshes[i] = new albw::FissureMesh();
            std::fill(std::begin(gMeshes[i]->positions), std::end(gMeshes[i]->positions), 0.0f);
        }
        for (uint32_t s = 0; s < 2; ++s)
            for (uint32_t i = 0; i < x(1 + s); ++i)
                gMarks->meshes[s].array.pushBack(gMeshes[2 * s + i]);
        gMarks->colorSymbol.reg = 2;
        return marksText();
    }
    const auto symbolOf = [](uint32_t reg) {
        nn::gr::AttributeSymbol s;
        s.reg = uint8_t(reg);
        return s;
    };
    if (verb == "mset") {
        const uint32_t v = x(2);
        if (w[1] == "phase") gMarks->phase = albw_f32_from_bits(v);
        else if (w[1] == "blend") gMarks->blend = albw_f32_from_bits(v);
        else if (w[1] == "count") gMarks->used.count = int32_t(v);
        else if (w[1] == "nofree") gMarks->free = nullptr;
        else if (w[1] == "gone") gMarks->meshes[v >> 1].array.ptrs[v & 1] = nullptr;
        else gMarks->colorSymbol.reg = uint8_t(v);
        return "-";
    }
    if (verb == "mquads") {
        gMeshes[x(1)]->quads = x(2);
        return "-";
    }
    if (verb == "madd") {
        const float place[2] = {albw_f32_from_bits(x(1)), albw_f32_from_bits(x(2))};
        gMarks->add(place, x(3));
    } else if (verb == "marray") {
        gMeshes[x(1)]->vertex.enableArray(symbolOf(x(2)), 0x20000000, 11);
    } else if (verb == "mconst") {
        const float values[4] = {albw_f32_from_bits(x(4)), albw_f32_from_bits(x(5)), albw_f32_from_bits(x(6)), albw_f32_from_bits(x(7))};
        gMeshes[x(1)]->vertex.setConstant(symbolOf(x(2)), uint8_t(x(3)), values);
    } else if (verb == "mclear") {
        gMarks->clear();
    } else if (verb == "mbuild") {
        gMarks->build();
    } else if (verb == "mstep") {
        gMarks->update();
    } else {
        std::abort();
    }
    return marksText();
}

inline bool op(const std::string& name, const std::vector<std::string>& w, sead::Heap* heap, std::string& answer) {
    if (name != "rtb")
        return false;
    static albw::StateTimeline quiet;
    const std::string& verb = w.at(0);
    const auto x = [&](size_t i) { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0u; };
    sead::ScopedCurrentHeapSetter current(heap);
    gNotes.clear();
    answer = "-";
    if (verb == "new") {
        gNoting = false;
        Button b{nullptr, nullptr};
        if (x(1) == 1) {
            const std::string part = anim_ops::textOf(w.at(3));
            b.touch = albw::game_new<TouchDecideButton>(anim_ops::gHolders.at(x(2)), sead::SafeString(part.c_str()));
            anim_ops::gHolders.push_back(b.touch->m1C);
        } else if (x(1) == 0) {
            b.touch = albw::game_new<NotedTouch>();
        } else {
            b.toggle = albw::game_new<NotedToggle>();
        }
        gNoting = true;
        gButtons.push_back(b);
        answer = hex(addr(&b.node())) + (b.touch ? madeText(*b.touch) : madeText(*b.toggle)) + state();
        return true;
    }
    if (verb == "busy") {
        gBusy = x(1);
        return true;
    }
    if (verb == "others" || verb == "oadd" || verb == "orem" || verb == "oin")
        return answer = othersOp(verb, x), true;
    if (verb == "dmap")
        return answer = mapOp(x), true;
    if (verb == "pin")
        return answer = pinOp(x), true;
    if (verb[0] == 'm')
        return answer = marksOp(verb, w, x), true;
    const Button& b = gButtons.at(x(1));
    albw::UiNode1B6E04& n = b.node();
    TouchButton* const t = b.touch;
    ToggleButton* const g = b.toggle;
    std::string log;
    uint32_t got = 0;
    if (verb == "bare") {
        n.m1C = nullptr;
        return true;
    }
    if (verb == "log") {
        b.states().timeline = &quiet;
        return true;
    }
    if (verb == "put") {
        n.state = n.next = w.size() > 2 ? int8_t(x(2)) : int8_t(UiNode::kShown);
        return true;
    }
    if (verb == "in") {
        if (x(2) == 0xFFFFFFFF)
            n.input = nullptr;
        else
            n.input->flags = uint16_t(x(2)), n.input->m08 = x(3);
        return true;
    }
    if (verb == "field") {
        const uint8_t v = uint8_t(x(3));
        switch (x(2)) {
        case 0x5C: (t ? t->canPress : g->canPress) = v; break;
        case 0x5D: (t ? t->accepted : g->on) = v; break;
        case 0x5E: (t ? t->pushed : g->pushed) = v; break;
        case 0x5F: (t ? t->done : g->done) = v; break;
        case 0x60: b.decide()->anim.mode = int16_t(x(3)); break;
        case 0x68: b.decide()->anim.layout = anim_ops::gHolders.at(x(3)); break;
        case 0x62: b.decide()->anim.index = int16_t(x(3)); break;
        default: b.decide()->shortcut = x(3); break;
        }
        return true;
    }
    if (verb == "over") {
        n.m1C = anim_ops::gHolders.at(x(2));
        t ? t->attachInput() : n.input->setUp(&n, n.m1C);
    } else if (verb == "to") {
        t ? t->buttonState.changeState(int8_t(x(2))) : g->buttonState.changeState(int8_t(x(2)));
    } else if (verb == "exec") {
        b.states().current = int8_t(x(3));
        t ? (t->*t->buttonState.execute[x(2)])() : (g->*g->buttonState.execute[x(2)])();
    } else if (verb == "call") {
        switch (x(2)) {
        case 0x14: n.startIn(); break;
        case 0x28: n.shown(); break;
        case 0x2C: n.startOut(); break;
        case 0x34: n.hide(); break;
        case 0x40: t->showIdle(); break;
        case 0x44: t->showPush(); break;
        case 0x48: t->showDecide(); break;
        case 0x4C: t->showCancel(); break;
        case 0x50: t->showInvalid(); break;
        case 0x54: got = t->animPlaying(); break;
        default: std::abort();
        }
    } else if (verb == "do") {
        switch (x(2)) {
        case 0x002BEE80: t->enable(); break;
        case 0x002BEE00: t->disable(); break;
        case 0x002BF3B0: t->disableAlways(); break;
        case 0x002BEDE8: dynamic_cast<albw::MapArrowButton&>(*t).MapArrowButton::hide(); break;
        case 0x002BF8D4: g->setOn(x(3) != 0); break;
        case 0x002BF950: g->setOff(x(3) != 0); break;
        case 0x002BF908: g->startOutForGood(); break;
        case 0x002BF830: g->shown(); break;
        default: std::abort();
        }
    } else if (verb == "speed") {
        b.decide()->anim.setSpeed(albw_f32_from_bits(x(2)));
    } else if (verb == "steps") {
        for (uint32_t i = 0; i < x(2); ++i) {
            n.step();
            n.update();
            log += gNotes + state();
            gNotes.clear();
        }
    } else if (verb == "finger") {
        const nw::lyt::Pane* const p = n.input->pane;
        const float on[2] = {p ? p->mtx[3] : 0.0f, p ? p->mtx[7] : 0.0f}, off[2] = {10000.0f, 10000.0f};
        got = n.input->touch(x(2) != 0, x(3) != 0, x(2) == 1 && p ? on : off);
    } else if (verb == "pad") {
        sead::ControllerBase pad(0, 0, 0, 0);
        pad.padTrig = x(2);
        pad.padHold = x(3);
        got = n.input->pressShortcut(pad);
    } else {
        std::abort();
    }
    answer = hex(got) + log + gNotes + state();
    return true;
}

}  // namespace touch_button_ops
}  // namespace objtest

#endif
