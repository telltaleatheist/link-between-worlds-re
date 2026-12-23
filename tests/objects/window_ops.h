// Our side of startup_window.py's ops: the game's own messages' window as it runs.
#ifndef ALBW_TESTS_OBJECTS_WINDOW_OPS_H
#define ALBW_TESTS_OBJECTS_WINDOW_OPS_H

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "first_ops.h"
#include "game/sound/sound_system.h"

namespace objtest {
namespace window_ops {

using h_ops::hx;

inline uint32_t crc(const void* p, size_t n) {
    uint32_t c = 0xFFFFFFFF;
    for (size_t i = 0; i < n; ++i) {
        c ^= static_cast<const uint8_t*>(p)[i];
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}
inline std::string dots(std::initializer_list<uint32_t> v, char by = '.') {
    std::string out;
    for (uint32_t x : v)
        out += (out.empty() ? "" : std::string(1, by)) + hx(x);
    return out;
}
inline uint32_t f(float v) { return albw_f32_bits(v); }

inline std::string text(const albw::MessageText& t) {
    const uint32_t room = t.inner ? t.m20 : t.m06 ? t.bytes : 0;
    return dots({t.m06, t.m20, t.place, t.m24, t.m26, t.m28[0], t.m28[1], t.m28[2], t.m2B, uint8_t(t.m2C), t.m2D, t.inner, t.m2F, t.m30,
                 t.lines, t.maxLines, t.m36, t.m38, t.id, t.idAfter, t.idCount, t.m3E, t.m3F, t.m40, t.m41, t.m68, t.m6C, t.m70, uint32_t(t.m74),
                 t.tags != nullptr, t.text != nullptr, uint32_t(t.found.length), uint32_t(t.found.index), room ? crc(t.buffer, room) : 0}, ',');
}
inline std::string box(const nw::lyt::GameTextBox* b) {
    if (!b)
        return "-";
    return dots({b->textLength, b->bits, f(b->lineSpace), f(b->penStart[0]), f(b->penStart[1]), f(b->fontSize[0]), f(b->fontSize[1]), b->dispBuffer->drawn,
                 b->tags.owner != nullptr, b->textLength ? crc(b->text, 2u * b->textLength) : 0}, ',');
}
inline std::string play(const albw::LayoutPlay& p) { return dots({uint16_t(p.mode), uint16_t(p.index), p.layout != nullptr}); }
inline std::string anims(const albw::LayoutHolder& h) {
    std::string out;
    for (uint32_t i = 0; i < h.animCount; ++i) {
        const albw::LayoutAnim& a = h.anims[i];
        out += (i ? " " : "") + dots({f(a.frame), f(a.lastFrame), f(a.speed), a.turns, a.playing});
    }
    return out;
}
inline std::string input(const albw::UiInput* i) {
    return i ? dots({i->m08, i->buttons, i->flags, i->link.next || i->link.prev}) : "-";
}
inline std::string node(const albw::UiNode& n) { return dots({uint8_t(n.before), uint8_t(n.state), uint8_t(n.next), n.m18}); }
template <class M>
std::string machine(const M& m) { return dots({m.count, uint8_t(m.current), uint8_t(m.previous)}); }
template <size_t N>
std::string bytes(const uint8_t (&b)[N]) {
    std::string out;
    char two[3];
    for (uint8_t v : b) {
        std::snprintf(two, sizeof two, "%02x", v);
        out += two;
    }
    return out;
}

// What the window in SystemMessage is: 2 the system's own, 1 another kind's, 0 the one without its buttons; 'rwuse' puts the
// last two there, and nothing here reads what such a one has not.
inline int gLevel = 2;

inline std::string see() {
    const albw::SystemMessageWindow& w = *albw::SystemMessage::sInstance->window;
    std::string out = node(w) + ";" + machine(w.baseState) + ";" + (gLevel ? machine(w.state) : "-") + ";" +
                      dots({w.m84, w.textPlace, w.m89, w.m8A, w.mE0, w.mE2, w.mE3, gLevel && w.buttonsShown ? uint32_t(w.buttonsShown - w.buttonsIn) : 0xFF}, ',');
    if (gLevel > 1)
        out += "," + dots({w.m160, w.m161}, ',');
    out += ";";
    for (int i = 0; i < (gLevel ? 4 : 0); ++i)
        out += (i ? " " : "") + play(w.buttonsIn[i]);
    out += (gLevel > 1 ? " " + play(w.saveIcon) : "") + ";" + input(w.input) + ";" + hx(uint32_t(w.m58.count)) + ";" + text(*w.text);
    for (uint32_t i = 0; i < 4; ++i)
        out += ";" + text(*w.text->choice(i));
    out += ";" + box(w.textBox) + ";" + anims(*w.m1C) + ";";
    out += w.icon ? node(*w.icon) + " " + input(w.icon->input) + " " + play(w.icon->loop) + " " + anims(*w.icon->m1C) : "-";
    for (int i = 0; i < (gLevel ? 4 : 0); ++i) {
        const albw::MessageButton* const b = w.buttons[i];
        out += ";" + node(*b) + " " + machine(b->state) + " " + play(b->onOff) + " " + play(b->loop) + " " + dots({b->m78, b->m79}) + " " + input(b->input) + " " +
               box(b->text) + " " + anims(*b->m1C);
    }
    const albw::Object70B850& m = *albw::Object70B850::sInstance;
    out += ";" + dots({uint32_t(m.m18.ptrNum), m.isTop(&w), m.mA4, m.mA5}, ',');
    const albw::sound::SoundSystem* const s = albw::sound::SoundSystem::sInstance;
    const auto ramp = [](const albw::sound::Ramp& r) { return dots({f(r.value), f(r.target), f(r.step), uint32_t(r.frames)}, ','); };
    out += s ? ";" + dots({s->m74, s->m76}, ',') + "," + bytes(s->m78) + "," + ramp(*s->machine2->nodes.at(1))   // how loud the music is
              : ";-";
    const albw::SaveData* const save = albw::SaveData::sInstance;
    out += save ? ";" + hx(save->m9C0) + "," + bytes(save->m9B8) : ";-";
    return out;
}

inline std::string frame(bool lay, uint32_t pressed, uint32_t held, uint32_t panel) {
    albw::SystemMessageWindow& w = *albw::SystemMessage::sInstance->window;
    if (lay) {
        std::vector<nw::lyt::GameTextBox*> boxes = {w.textBox};
        for (int i = 0; i < (gLevel ? 4 : 0); ++i)
            boxes.push_back(w.buttons[i]->text);
        for (nw::lyt::GameTextBox* b : boxes)
            if (b && !b->dispBuffer->drawn)
                b->updateCommands(&albw::Object70B800::sInstance->drawers77C);
    }
    sead::ControllerBase& pad = albw::GameInput::sInstance->wrapper(w.m70)->base;
    pad.padTrig = pressed;
    pad.pointerFlag = panel;
    pad.padHold = held;
    albw::GameInput::step();
    return see();
}

inline albw::FoundMessage found(const std::vector<std::string>& words, size_t at) {
    albw::FoundMessage out;
    const bool file = words.at(at) != "f";
    at += !file;
    if (words.at(at) != "-")
    {
        const size_t slash = words[at].find('/');
        const std::string file = slash == std::string::npos ? "Common" : words[at].substr(0, slash);
        albw::MsgMgr::sInstance->findMessage(&out, sead::SafeString(file.c_str()), sead::SafeString(words[at].c_str() + (slash == std::string::npos ? 0 : slash + 1)));
    }
    std::u16string units;
    for (size_t i = at + 1; i < words.size(); ++i) {
        const std::string& w = words[i];
        if (w[0] >= 'A' && w[0] <= 'Z')
            units.append(w.size() > 1 ? std::stoul(w.substr(1), nullptr, 16) : 1, char16_t(w[0]));
        else
            units.push_back(char16_t(std::stoul(w, nullptr, 16)));
    }
    if (at + 1 < words.size()) {
        const uint32_t n = uint32_t(units.size());
        static std::vector<std::unique_ptr<uint16_t[]>> kept;   // the writer keeps where its text is
        kept.push_back(std::make_unique<uint16_t[]>(n + 1));
        uint16_t* const p = kept.back().get();
        std::memcpy(p, units.c_str(), 2 * n + 2);
        out.text = p;
        out.length = int32_t(2 * n);
        out.textEnd = p + n + 1;
    }
    if (!file)
        out.file = nullptr;
    return out;
}

inline std::string run(const std::vector<std::string>& words) {
    using albw::SystemMessage;
    using albw::sound::SoundSystem;
    SystemMessage& m = *SystemMessage::sInstance;
    albw::SystemMessageWindow& w = *m.window;
    albw::MessageText& t = *w.text;
    const std::string& what = words.at(0);
    if (what == "lost") {
        auto& root = albw::MsgMgr::sInstance->texts.root;
        const auto kept = root;
        root = nullptr;
        run({words.begin() + 1, words.end()});
        root = kept;
        return "-";
    }
    const auto a = [&](size_t i) { return uint32_t(std::stoul(words.at(i), nullptr, 16)); };
    if (what == "back") w.bringBack();
    else if (what == "leave") w.leave();
    else if (what == "clear") w.clearAnswer();
    else if (what == "hurry") return hx(t.hurry());
    else if (what == "write") t.write();
    else if (what == "shown") return hx(t.shown());
    else if (what == "full") return hx(t.pageFull());
    else if (what == "piece") t.nextPiece(a(1));
    else if (what == "icon") w.showSaveIcon(uint8_t(a(1)));
    else if (what == "iconend") w.endSaveIcon();
    else if (what == "talk") SoundSystem::talkStarted(SoundSystem::sInstance, int32_t(a(1)), uint16_t(a(2)));
    else if (what == "talkend") SoundSystem::talkEnded(SoundSystem::sInstance);
    else if (what == "talkn") SoundSystem::startTalk(SoundSystem::sInstance, sead::SafeString("SE_S_TALK_CHAR"));
    else if (what == "step") w.shown();
    else if (what == "chosen") return hx(w.chosen());
    else if (what == "log") {
        static albw::StateTimeline quiet;
        w.baseState.timeline = a(1) ? &quiet : nullptr;
        if (gLevel)
            w.state.timeline = w.baseState.timeline;
    } else if (what == "low") SoundSystem::sInstance->machine2->lowerNode();
    else if (what == "ask") {
        albw::SaveData& save = *albw::SaveData::sInstance;
        const auto kept = save.thread;
        if (words.size() > 1)
            save.thread = nullptr;
        const bool got = save.askFormat();
        save.thread = kept;
        return hx(got);
    }
    else if (what == "input") a(1) ? w.addInput(w.input) : w.removeInput(w.input);
    else if (what == "top") return hx(albw::Object70B850::sInstance->isTop(a(1) ? &w : nullptr));
    else if (what == "touch") return hx(albw::Object70B850::sInstance->touched(a(1) ? &w : nullptr));
    else if (what == "push") albw::Object70B850::sInstance->push(a(1) ? static_cast<albw::UiNode4B9A10*>(static_cast<void*>(w.buttons[a(1) - 1])) : &w);
    else if (what == "text") w.buttons[a(1)]->setText(t.choice(a(2)));
    else if (what == "open") m.open(SystemMessage::Message(a(1)));
    else if (what == "change") m.change(SystemMessage::Message(a(1)));
    else if (what == "close") m.close();
    else if (what == "sicon") m.showSaveIcon();
    else if (what == "siconend") m.endSaveIcon();
    else { std::fprintf(stderr, "rwdo: nothing called %s\n", what.c_str()); std::exit(2); }
    return "-";
}

inline void put(const std::string& n, uint32_t v) {
    albw::SystemMessageWindow& w = *albw::SystemMessage::sInstance->window;
    albw::MessageText& t = *w.text;
    alignas(albw::MessageButton) static char spare[sizeof(albw::MessageButton)];   // for a window without buttons
    albw::MessageButton& b = gLevel ? *w.buttons[0] : *reinterpret_cast<albw::MessageButton*>(spare);
    const auto set = [&](const char* name, auto& field) {
        if (n == name)
            field = static_cast<std::remove_reference_t<decltype(field)>>(v);
        return n == name;
    };
    const auto bits = [&](const char* name, float& field) {
        if (n == name)
            std::memcpy(&field, &v, 4);
        return n == name;
    };
    const auto none = [&](const char* name, auto*& field) {   // only null can be put there
        if (n == name)
            field = nullptr;
        return n == name;
    };
    if (n == "shown") {
        w.buttonsShown = v ? &w.buttonsIn[v] : nullptr;
        return;
    }
    albw::sound::SoundSystem& s = *albw::sound::SoundSystem::sInstance;
    static albw::LayoutAnim noAnim;
    albw::LayoutAnim& a = gLevel > 1 && w.saveIcon.index >= 0 ? w.m1C->anims[w.saveIcon.index] : noAnim;
    const bool done = bits("frame", a.frame) || bits("was", a.lastFrame) || bits("speed", a.speed) || bits("end_", a.frames) || set("round", a.turns) ||
        set("loops", a.loop) || set("plays", a.playing) || set("least", w.mE0) || set("whole", w.mE2) || set("gone", w.mE3) || set("large", w.m84) || set("count", w.m89) || set("at", w.m8A) ||
        none("box", w.textBox) || none("icon", w.icon) || set("base", w.baseState.current) || set("frames", w.baseState.count) || set("state", w.state.current) ||
        set("sicon", w.m160) || set("turns", w.m161) || set("sindex", w.saveIcon.index) || set("loop", w.buttonsIn[0].index) || set("two", w.buttonsIn[1].index) || bits("pen", w.penY) ||
        bits("space", w.lineSpace) || set("node", static_cast<albw::UiNode&>(w).state) || set("next", w.next) || set("pad", w.m70) ||
        set("end", t.m28[0]) || set("last", t.m28[1]) || set("begun", t.m28[2]) || set("page", t.m2B) || set("letter", t.m2D) || set("choices", t.m2F) ||
        set("bytes", t.m30) || set("most", t.maxLines) || set("left", t.m36) || set("stay", t.m38) || set("id", t.id) || set("action", t.m3E) ||
        set("fit", t.m3F) || set("plate", t.m41) || set("each", t.m24) || set("since", t.m26) || set("where", t.place) || set("length", t.m20) || none("text", t.text) ||
        set("room", t.bytes) || set("m70", t.m70) || set("n0", t.m60[0]) || set("n3", t.m60[3]) || set("cancel", t.choice(0)->m40) || set("inner", t.choice(0)->inner) ||
        set("bcan", b.m79) || set("bstate", b.state.current) || set("bplay", b.onOff.index) || none("btext", b.text) || none("thread", albw::SaveData::sInstance->thread) || set("yes", b.m78) ||
        set("open", albw::Object70B850::sInstance->m18.ptrNum) || set("letters", s.ring40->m86) || set("s74", s.m74) || set("s76", s.m76) || set("s7c", s.m78[4]) || set("s80", s.m78[8]);
    if (!done) {
        std::fprintf(stderr, "rwput: nothing called %s\n", n.c_str());
        std::exit(2);
    }
}

inline bool op(const std::string& op, const std::vector<std::string>& words, sead::Heap* heap, sead::TaskMgr* tm, std::string& answer) {
    if (op == "rwuse") {
        sead::ScopedCurrentHeapSetter current(heap);
        if (!albw::SystemMessage::sInstance)
            albw::SystemMessage::createInstance(nullptr);
        gLevel = words.at(0) == "B" ? 0 : 1;
        void* const block = sead::allocFromCurrentHeap(gLevel ? 0x154 : 0xE4, gLevel ? sizeof(albw::MessageWindow) : sizeof(albw::MessageWindowBase));
        const uint32_t at = sead::Heap::address3ds(block);
        albw::MessageWindowBase* const w =
            gLevel ? new (block) albw::MessageWindow(uint32_t(std::stoul(words[0], nullptr, 16)), at)
                   : new (block) albw::MessageWindowBase(sead::SafeString("Cm_MessageWindowNomalT"), sead::SafeString("T_3lines_00"), sead::SafeString(""), at);
        albw::SystemMessage::sInstance->window = static_cast<albw::SystemMessageWindow*>(w);
        albw::registerNode(w, 2);
        answer = see();
        return true;
    }
    if (op == "rwinit") {
        gLevel = 2;
        answer = "-";
        return true;
    }
    if (op != "rwsee" && op != "rwf" && op != "rwmsg" && op != "rwdo" && op != "rwput")
        return false;
    sead::ScopedCurrentHeapSetter current(heap);
    const auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    first_ops::gStopState = tm;
    if (op == "rwsee") {
        answer = see();
    } else if (op == "rwf") {
        answer.clear();
        for (uint32_t i = 0; i < (words.size() > 4 ? x(4) : 1); ++i)
            answer += (i ? "|" : "") + frame(x(0) != 0, i ? 0 : x(1), x(2), x(3));
    } else if (op == "rwput") {
        put(words.at(0), x(1));
        answer = "-";
    } else if (op == "rwdo") {
        answer = run(words);
        answer += ";" + see();
    } else {
        albw::SystemMessageWindow& w = *albw::SystemMessage::sInstance->window;
        const albw::FoundMessage m = found(words, 1);
        const char to = words.at(0)[0];
        answer = "-";
        if (to == 'n') w.setMessage(m);
        else if (to == 'c') w.changeMessage(m);
        else answer = hx((to == 't' ? w.text : w.text->choice(0))->begin(m));
        answer += ";" + see();
    }
    first_ops::gStopState = nullptr;
    return true;
}

}  // namespace window_ops
}  // namespace objtest

#endif
