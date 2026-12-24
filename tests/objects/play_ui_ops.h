// Our side of startup_play_ui.py's 'rown' (which says what the words are): the owner of the game's windows.
#ifndef ALBW_TESTS_OBJECTS_PLAY_UI_OPS_H
#define ALBW_TESTS_OBJECTS_PLAY_UI_OPS_H

#include <new>
#include <string>
#include <vector>

#include "first_ops.h"
#include "game/app/engine_singleton.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/common/play_screen.h"
#include "game/common/play_ui.h"

namespace objtest {
namespace play_ui_ops {

using h_ops::hx;
using Owner = albw::Object007142C8;

inline std::string gLog;
inline uint8_t gC5 = 0;
inline int gRows = 0;
inline sead::Heap* gHeapNow = nullptr;

struct Row : albw::RupeeRow {
    int number = 0;
    uint8_t want = 0;
    void tellKind() override { gLog += ";40," + hx(number); }
    bool wanted() override {
        gLog += ";44," + hx(number);
        return want != 0;
    }
};
inline Row* rows() {
    static Row* const all = new Row[4];   // never taken out
    return all;
}
inline albw::Object0070D858& race() {
    static albw::Object0070D858* const made = new albw::Object0070D858;
    return *made;
}
inline albw::Object00709DF8& room() {
    static albw::Object00709DF8* const made = new albw::Object00709DF8;
    return *made;
}
inline Owner::Window gWin1, gWin2;
inline albw::UiNode gDuelWindow;
inline Owner::Part80 gPage;
inline Owner::GameOver gOver;

inline albw::UiNode4B9A10* node(void* block) { return new (block) albw::UiNode4B9A10(0, sead::Heap::address3ds(block)); }
inline void note(uint32_t at, uint32_t arg) { gLog += ";" + hx(at) + "," + hx(arg); }

inline const albw::PlayUiParts kAnswers = {
    [](void* block, uint8_t* saved) -> Owner::Part80* {
        note(0x0043E278, uint32_t(saved - Owner::sInstance->m136) + 0x136);
        gPage.node = node(block);
        return &gPage;
    },
    [](void* block) -> albw::UiNode4B9A10* {
        note(0x00442EAC, 0);
        return node(block);
    },
    [](void* block) -> Owner::GameOver* {
        note(0x0046C0FC, 0);
        gOver.node = node(block);
        gOver.mC5 = gC5;
        return &gOver;
    },
    [](void* block) -> albw::UiNode4B9A10* {
        note(0x00462CB0, 0);
        return node(block);
    },
    [](albw::RupeeCount& c) {
        note(0x004B92E4, 0);
        for (int i = 0; i < gRows; ++i)
            c.idle.ptrs[i] = static_cast<albw::RupeeRow*>(&rows()[i]);
        c.idle.array.ptrNum = gRows;
    },
    [](void* block, uint32_t) -> albw::CommonText* {
        note(0x0044F34C, 0);
        return static_cast<albw::CommonText*>(node(block));
    },
};

inline std::string uiNode(const albw::UiNode4B9A10* n) {
    if (!n)
        return ":-";
    return ":" + hx(uint8_t(n->before)) + "." + hx(uint8_t(n->state)) + "." + hx(uint8_t(n->next)) + "." + hx(n->m0F) + "." + hx(n->m18) + "." + hx(n->m68) + "." + hx(n->m70);
}

inline std::string layout(const albw::UiNode4B9A10& n) {
    const albw::LayoutHolder* const h = n.m1C;
    std::string out;
    for (const albw::LayoutPlay* p : {&n.in, &n.out})
        out += "," + hx(uint16_t(p->mode)) + "." + hx(uint16_t(p->index)) + "." + hx(albw_f32_bits(p->from)) + "." + hx(p->layout ? p->layout == h : 2);
    out += "," + hx(h->flags) + "," + hx(h->animCount);
    for (uint32_t i = 0; i < h->animCount; ++i) {
        const albw::LayoutAnim& a = h->anims[i];
        out += "," + hx(albw_f32_bits(a.frame)) + "," + hx(albw_f32_bits(a.speed)) + "," + hx(a.started) + "," + hx(a.playing);
    }
    return out;
}

inline const albw::UiNode* nodeNamed(const Owner& o, const std::string& name) {
    if (name == "page") return o.m80 ? o.m80->node : nullptr;
    if (name == "dim") return o.dimScreen;
    if (name == "dimb") return o.dimScreenB;
    if (name == "play") return o.playScreen;
    if (name == "pause") return o.pause;
    if (name == "over") return o.gameOver ? o.gameOver->node : nullptr;
    if (name == "wipe") return o.wipe;
    if (name == "count") return o.rupeeCount ? o.rupeeCount->node : nullptr;
    return o.m110;
}

inline std::string named(const Owner& o, const void* a) {
    for (const char* name : {"page", "dim", "dimb", "play", "pause", "over", "wipe", "count", "text"})
        if (a && static_cast<const void*>(nodeNamed(o, name)) == a)
            return name;
    return a ? "?" : "-";
}

template <class T>
std::string list(const T& buffer) {
    std::string out = hx(uint32_t(buffer.array.ptrNum)) + "/" + hx(uint32_t(buffer.array.ptrNumMax)) + "[";
    for (int i = 0; i < buffer.array.ptrNum; ++i) {
        const auto* const row = static_cast<const Row*>(static_cast<albw::RupeeRow*>(buffer.ptrs[i]));
        out += (i ? "," : "") + hx(row ? uint32_t(row->number) : 0xFFu);
    }
    return out + "]";
}

using Func = void (albw::RupeeCount::*)();
inline uint32_t handler(Func f) {
    using C = albw::RupeeCount;
    const std::pair<Func, uint32_t> all[] = {{&C::enterIdle, 0x231444}, {&C::enterItemIn, 0x1E3338}, {&C::enterItemOut, 0x1E3688},
                                             {&C::stepIdle, 0x1E38D0},  {&C::stepItemIn, 0x1E3270},  {&C::stepItemOut, 0x1E3304}};
    for (const auto& [at, address] : all)
        if (f == at)
            return address;
    return f == nullptr ? 0 : 0xBAD;
}

inline std::string state(bool made) {
    const Owner* const p = Owner::sInstance;
    if (!p)
        return ";none";
    const Owner& o = *p;
    std::string out = ";o";
    const auto put = [&](uint32_t v) { out += "," + hx(v); };
    const auto half = [&](int v) { put(uint16_t(v)); };
    put(o.slot1.table ? (o.slot1.table == &o.table1 ? 0x40 : 0xBAD) : 0), put(o.slot1.heap != nullptr), put(o.slot1.window != nullptr), half(o.slot1.kind);
    half(o.m26), half(o.m28), half(o.m2A), half(o.m2C), put(o.m30), put(o.m34), put(o.m38), put(uint32_t(o.m3C));
    put(uint32_t(o.table1.count)), put(o.table1.makers);
    put(o.slot2.table != nullptr), put(o.slot2.heap != nullptr), put(o.slot2.window != nullptr), half(o.slot2.kind);
    put(uint32_t(o.table2.count)), put(o.table2.makers);
    put(o.slot3.table != nullptr), put(o.slot3.heap != nullptr), put(o.slot3.window != nullptr), half(o.slot3.kind);
    put(uint32_t(o.table3.count)), put(o.table3.makers);
    put(o.m80 != nullptr), put(o.dimScreen != nullptr), put(o.dimScreenB != nullptr), put(o.m8C), put(o.mA0), put(o.mB0);
    for (uint32_t v : o.mD4)
        put(v);
    put(o.playScreen != nullptr), put(o.itemWheel != nullptr), put(o.pause != nullptr), put(o.gameOver != nullptr), put(o.wipe != nullptr), put(o.itemGuide != nullptr);
    for (uint32_t v : o.mFC)
        put(v);
    put(o.m110 != nullptr), put(o.m114 != nullptr), put(o.m118 != nullptr);
    for (uint32_t v : o.m11C)
        put(v);
    put(o.m12C != nullptr), put(o.rupeeCount != nullptr), put(uint8_t(o.m134));
    out += ",";
    for (uint8_t b : o.m136) {
        static const char* const kDigits = "0123456789abcdef";
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    put(o.m338), put(o.m33C), put(o.m33D), put(o.m33E), put(o.m340);
    const auto rowStates = [&] {
        out += ";rows";
        for (int i = 0; i < gRows; ++i)
            out += "," + hx(uint8_t(rows()[i].state)) + "." + hx(uint8_t(rows()[i].next));
        return out;
    };
    if (!made)
        return rowStates();
    out += ";w|page" + uiNode(o.m80 ? o.m80->node : nullptr) + "|pause" + uiNode(o.pause) + "|over" + uiNode(o.gameOver ? o.gameOver->node : nullptr) + "|wipe" + uiNode(o.wipe);
    put(o.gameOver ? o.gameOver->mC5 : 0);
    out += "|dim" + uiNode(o.dimScreen);
    if (o.dimScreen)
        out += layout(*o.dimScreen) + "," + hx(o.dimScreen->inMenus);
    out += "|dimb" + uiNode(o.dimScreenB);
    if (o.dimScreenB)
        out += layout(*o.dimScreenB);
    out += "|text" + uiNode(o.m110);
    if (o.m110 && o.m110->m1C) {
        out += layout(*o.m110);
        for (const nw::lyt::Pane* w : o.m110->words)
            put(w ? w->flags : 0x100);
    }
    out += "|play" + uiNode(o.playScreen);
    if (const Owner::Part12C* const d = o.m12C) {
        out += "|duel";
        put(d->m10), put(d->m11), put(d->m12), put(d->m13);
        for (uint32_t v : d->m14)
            put(v);
        for (uint32_t v : d->m2C)
            put(v);
        put(d->window != nullptr);
    }
    if (const albw::RupeeCount* const c = o.rupeeCount) {
        out += "|count";
        put(uint16_t(c->play.mode)), put(uint16_t(c->play.index)), put(albw_f32_bits(c->play.from)), put(c->play.layout != nullptr);
        const auto& m = c->machine;
        put(m.count), put(uint8_t(m.current)), put(uint8_t(m.previous)), put(m.stateCount), put(uint32_t(m.nameNum));
        for (int i = 0; i < 3; ++i)
            out += "," + std::string(m.names[i].cstr());
        for (const Func* table : {m.enter, m.execute})
            for (int i = 0; i < 3; ++i)
                out += "," + hx(handler(table[i])) + ".0";
        for (int i = 0; i < 3; ++i)
            out += std::string(",") + (m.exit[i] ? "BAD" : "0") + ".0";
        put(m.owner == c);
        out += ";i" + list(c->idle) + ";s" + list(c->showing);
        put(c->m6C), put(c->m70), put(c->flags);
        out += uiNode(c->node);
        const albw::LayoutHolder* const h = c->node->m1C;
        put(h->flags), put(h->animCount);
        uint32_t shown = 0;
        std::vector<const nw::lyt::Pane*> todo{h->layout->rootPane};
        while (!todo.empty()) {
            const nw::lyt::Pane* const at = todo.back();
            todo.pop_back();
            shown += at->flags & 1;
            for (const nw::lyt::ListLink* l = at->children.prev; l != &at->children; l = l->prev)
                todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
        put(shown);
    }
    out += ";ui";
    const sead::PtrArrayImpl& ui = albw::Object70B800::sInstance->mE10.array;
    for (int i = 0; i < ui.ptrNum; ++i)
        out += (i ? "," : "") + named(o, ui.ptrs[i]);
    const auto& open = albw::Object70B850::sInstance ? albw::Object70B850::sInstance->m18 : decltype(albw::Object70B850::sInstance->m18){};
    out += ";menus" + hx(uint32_t(open.ptrNum)) + ":";
    for (int i = 0; i < open.ptrNum; ++i)
        out += (i ? "," : "") + named(o, open.ptrs[i]);
    return rowStates();
}

inline bool gMade = false;
inline sead::Heap* gBefore = nullptr;   // while an op runs: the heap made current again at a stop

inline bool op(const std::string& op, const std::vector<std::string>& w, sead::Heap* heap, sead::TaskMgr* tm, std::string& answer) {
    if (op != "rown")
        return false;
    const std::string& verb = w.at(0);
    const std::string what = w.size() > 1 ? w[1] : "";
    const auto x = [&](size_t i) -> uint32_t { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0; };
    albw::gPlayUiParts = kAnswers;
    gLog.clear();
    const auto say = [&](uint32_t got, const std::string& more = std::string()) {
        answer = hx(got) + gLog + state(gMade) + more + ";" + hx(heap->getFreeSize());
    };
    Owner* const o = Owner::sInstance;
    const auto window = [&](const std::string& name) -> albw::UiNode* {
        if (name == "slot1") return o->slot1.window;
        if (name == "slot2") return o->slot2.window;
        if (name == "duel") return o->m12C->window;
        return const_cast<albw::UiNode*>(nodeNamed(*o, name));
    };
    answer = "-";
    first_ops::gStopState = tm;
    gBefore = heap;   // the original's side leaves it current after a stop
    sead::ScopedCurrentHeapSetter current(heap);
    if (verb == "names") {   // ours are made as they are used
    } else if (verb == "make") {
        Owner::sInstance = nullptr;
        Owner::sSingletonDisposer_ = nullptr;
        gMade = false;
        Owner::createInstance(nullptr);
        say(0);
    } else if (verb == "again") {
        Owner::createInstance(nullptr);
        say(Owner::sInstance == o ? 0 : 1);
    } else if (verb == "none") {
        Owner::sInstance = nullptr;
    } else if (verb == "m25") {
        albw::EngineSingleton::sInstance->m25 = uint8_t(x(1));
    } else if (verb == "c5") {
        gC5 = uint8_t(x(1));
    } else if (verb == "rows") {
        gRows = int(x(1));
        for (int i = 0; i < 4; ++i) {
            rows()[i].number = i;
            rows()[i].state = rows()[i].next = 0;
            rows()[i].want = 0;
        }
    } else if (verb == "windows") {
        gMade = true;
        const sead::Heap* const before = sead::HeapMgr::getCurrentHeap();
        o->makeWindows();
        say(0, ";" + hx(sead::HeapMgr::getCurrentHeap() == before));
    } else if (verb == "text") {   // the common words made alone, in the current heap
        void* const block = sead::allocFromCurrentHeap(albw::CommonText::k3dsSize, sizeof(albw::CommonText));
        o->m110 = new (block) albw::CommonText(sead::Heap::address3ds(block));
        say(0);
    } else if (verb == "count") {   // the rupee count made alone, in the current heap
        void* const block = sead::allocFromCurrentHeap(albw::RupeeCount::k3dsSize, sizeof(albw::RupeeCount));
        o->rupeeCount = new (block) albw::RupeeCount;
        say(0);
    } else if (verb == "see") {
        say(0);
    } else if (verb == "step") {
        o->step();
        const albw::EngineSingleton* const e = albw::EngineSingleton::sInstance;
        say(0, e ? ";m18b" + hx(static_cast<const albw::AppFramework*>(e->m1C)->m18B) : "");
    } else if (verb == "hides") {
        say(o->hidesPlayScreen());
    } else if (verb == "node") {
        albw::UiNode& n = *window(what);
        n.state = int8_t(x(2)), n.next = int8_t(x(3)), n.before = int8_t(x(4));
    } else if (verb == "win1" || verb == "win2") {
        Owner::Window& win = verb == "win1" ? gWin1 : gWin2;
        win.state = win.next = win.before = 0;
        win.m88 = what == "none" || what == "there" ? 0 : uint8_t(x(1));
        (verb == "win1" ? o->slot1 : o->slot2).window = what == "none" ? nullptr : &win;
    } else if (verb == "duel") {
        gDuelWindow.state = gDuelWindow.next = gDuelWindow.before = 0;
        o->m12C->window = what == "none" ? nullptr : &gDuelWindow;
    } else if (verb == "set") {
        if (what == "m114") o->m114 = x(2) ? &gDuelWindow : nullptr;
        else if (what == "m118") o->m118 = x(2) ? &gDuelWindow : nullptr;
        else o->m33E = uint16_t(x(2));
    } else if (verb == "race") {
        albw::Object0070D858::sInstance = what == "none" ? nullptr : &race();
        if (what != "none")
            race().m70 = uint8_t(x(1)), race().m2E2 = uint8_t(x(2)), race().m2E3 = uint8_t(x(3));
    } else if (verb == "room") {
        albw::Object00709DF8::sInstance = what == "none" ? nullptr : &room();
        if (what != "none")
            room().room.kind = int8_t(x(1));
    } else if (verb == "lose") {
        if (what == "engine") albw::EngineSingleton::sInstance = nullptr;
        else if (what == "menus") albw::Object70B850::sInstance = nullptr;
        else if (what == "play") o->playScreen = nullptr;
        else if (what == "dim") o->dimScreen = nullptr;
        else if (what == "over") o->gameOver = nullptr;
        else if (what == "duel") o->m12C = nullptr;
        else if (what == "count") o->rupeeCount = nullptr;
        else if (what == "text") o->m110 = nullptr;
        else if (what == "page") o->m80 = nullptr;
        else if (what == "slot1") o->slot1.window = nullptr;
        else if (what == "slot2") o->slot2.window = nullptr;
    } else if (verb == "word") {
        o->m110->show(int32_t(x(1)));
        say(0);
    } else if (verb == "shown") {
        o->m110->shown();
        say(0);
    } else if (verb == "dim") {
        albw::UiNode4B9A10* const n = what == "dim" ? static_cast<albw::UiNode4B9A10*>(o->dimScreen) : o->dimScreenB;
        if (what == "dim")
            o->dimScreen->inMenus = uint8_t(x(3));
        if (w.at(2) == "in") n->startIn();
        else if (w[2] == "out") n->startOut();
        else n->hide();
        say(0);
    } else if (verb == "kind") {
        o->rupeeCount->tellKind();
        say(0);
    } else if (verb == "rstep") {
        o->rupeeCount->step();
        say(0);
    } else if (verb == "row") {
        Row& row = rows()[x(1)];
        row.state = int8_t(x(2)), row.next = int8_t(x(3)), row.want = uint8_t(x(4));
    } else if (verb == "list") {
        auto& buffer = what == "idle" ? o->rupeeCount->idle : o->rupeeCount->showing;
        for (size_t i = 2; i < w.size(); ++i)
            buffer.ptrs[i - 2] = x(i) == 0xFF ? nullptr : static_cast<albw::RupeeRow*>(&rows()[x(i)]);
        buffer.array.ptrNum = int(w.size() - 2);
    } else if (verb == "rflags") {
        o->rupeeCount->flags = uint8_t(x(1));
    } else if (verb == "rstate") {
        o->rupeeCount->machine.current = int8_t(x(1));
    } else {
        answer = "unknown rown " + verb;
    }
    first_ops::gStopState = nullptr;
    gBefore = nullptr;
    return true;
}

}  // namespace play_ui_ops
}  // namespace objtest

#endif
