// Our side of startup_file_choice.py's verbs of 'rtitle': the list's choices, start and back at work.
#ifndef ALBW_TESTS_OBJECTS_FILE_CHOICE_OPS_H
#define ALBW_TESTS_OBJECTS_FILE_CHOICE_OPS_H

#include <string>

#include "file_button_ops.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace objtest {
namespace title_ops {

using albw::FileSelectButton;
using albw::FileSelectChoice;
using albw::UiPushButton;

inline FileSelectButton& choiceAt(uint32_t k) {
    albw::FileSelectList& l = *static_cast<albw::FileSelectList*>(FileSelectScreens::sInstance->files);
    return k < 6 ? *l.choices[k] : k == 6 ? *l.start : *l.back;
}

inline UiNode* nodeAt(uint32_t n) {
    if (n == 0x9F)
        return nullptr;
    if (n < 8)
        return &choiceAt(n);
    return n < 0xB ? static_cast<UiNode*>(&fileButton(n - 8)) : fileButton(n - 0xB).contents;
}

struct ChoiceAttach : UiPushButton {
    static void attach(UiPushButton& b) { (b.*&ChoiceAttach::attachInput)(); }
};

struct ChoiceExits : UiPushButton {
    void exit(int32_t next) { log(4, {uint8_t(next)}); }
};

inline std::string choiceText(const FileSelectButton& b) {
    std::string out = ";c";
    words(out, {b.buttonState.count, uint8_t(b.buttonState.current), uint8_t(b.buttonState.previous), uint8_t(b.before), uint8_t(b.state),
                uint8_t(b.next), b.m18, b.decided, b.byKeys});
    if (auto* const c = dynamic_cast<const FileSelectChoice*>(&b))
        words(out, {c->pressed, c->over});
    if (b.input)
        words(out, {b.input->flags, b.input->m08});
    for (const albw::LayoutPlay* p : {&b.touchOff, &b.touchOn, &b.selecting, &b.deciding, &b.waiting, &b.m9C})
        out += playText(*p);
    if (!b.m1C)
        return out;
    std::string anims;
    animText(anims, *b.m1C);
    return out + "," + h_ops::hx(crc(anims.data(), anims.size()));
}

inline std::string panesText(const FileSelectButton& b) {
    if (!b.m1C)
        return "";
    const std::vector<albw::LayoutHolder*> was = anim_ops::gHolders;
    anim_ops::gHolders = {b.m1C};
    const std::string out = anim_ops::state();
    anim_ops::gHolders = was;
    return crcText(out);
}

inline void stepChoice(FileSelectButton& b) {
    b.step();
    b.update();
}

inline bool choiceMoving(const FileSelectButton& b) {
    return b.in.playing() || b.out.playing() || b.touchOff.playing() || b.touchOn.playing() || b.selecting.playing() ||
           b.deciding.playing();
}

// The nodes under the list and their input objects, in order, with the lists' counts.
inline void family(std::string& out) {
    const albw::UiNode4B9A10& l = *FileSelectScreens::sInstance->files;
    const auto nameOf = [](auto same) {
        for (uint32_t n = 0; n < 0xE; ++n)
            if (same(nodeAt(n)))
                return n;
        return 0xFFu;
    };
    out += ";" + h_ops::hx(uint32_t(l.m48.count));
    for (const sead::ListNode* at = l.m48.front(); at != l.m48.end(); at = at->next)
        words(out, {nameOf([&](const UiNode* n) { return &n->link == at; })});
    out += ";" + h_ops::hx(uint32_t(l.m58.count));
    for (const sead::ListNode* at = l.m58.front(); at != l.m58.end(); at = at->next)
        words(out, {nameOf([&](const UiNode* n) { return n->input && &n->input->link == at; })});
}

inline void ownSound(FileSelectButton& b, uint32_t how, bool plain, bool record, std::string& out) {
    namespace snd = albw::sound;
    albw::LayoutHolder* const h = b.m1C;
    nw::lyt::GameLayout* const layout = h->layout;
    nw::lyt::Pane* const root = layout->rootPane;
    if (how == 3) h->layout = nullptr;
    if (how == 4) layout->rootPane = nullptr;
    snd::Part10A464 kept(0);
    const bool got = snd::SoundSystem::startOwn(snd::SoundSystem::sInstance, sead::SafeString("SE_S_X"),
                                                how == 1 || how == 2 ? nullptr : h, record ? &kept : nullptr, plain);
    h->layout = layout;
    layout->rootPane = root;
    out += ";" + h_ops::hx(got);
    if (!record)
        return;
    if (const snd::Entry109A64* e = kept.entry)
        words(out, {uint32_t(e->mE0), uint32_t(e->mE4), e->m10F});
    else
        out += ",-";
}

template <class X>
bool choiceOp(const std::string& verb, const std::vector<std::string>& w, X x, std::string& out) {
    static albw::StateTimeline told, quiet;
    albw::UiNode4B9A10& files = *FileSelectScreens::sInstance->files;
    if (verb == "cothers") {
        FileButton& b = fileButton(x(0));
        b.others.ptrNum = int32_t(x(1));
        for (uint32_t i = 0; i < 3; ++i)
            b.otherPtrs[i] = nodeAt(0xB + i);
        return true;
    }
    if (verb == "cnosystem") {
        albw::sound::SoundSystem::sInstance = nullptr;
        return true;
    }
    if (verb == "cfam") {
        for (uint32_t i = 0; i < 3; ++i)
            words(out += ";" + h_ops::hx(fileButton(i).othersIn), {fileButton(i).contents->m10 != nullptr});
        family(out);
        return true;
    }
    if (verb == "cunder" || verb == "cout" || verb == "clink") {
        UiNode* const n = nodeAt(x(0));
        if (verb == "cunder") {
            n->m0F = uint8_t(x(1));
            if (n->input)
                n->input->level = int8_t(x(2));
            files.addChild(n);
        } else if (verb == "cout") {
            files.removeChild(n);
            out += ";" + h_ops::hx(n->m10 ? 1 : 0);
        } else {
            sead::ListNode& l = n->input->link;
            l.prev = x(1) ? &l : nullptr;
            l.next = x(2) ? &l : nullptr;
            return true;
        }
        family(out);
        return true;
    }
    if (verb == "csound") {
        ownSound(choiceAt(x(0)), x(1), x(2) != 0, x(3) != 0, out);
        return true;
    }
    if (verb == "calso") {
        namespace snd = albw::sound;
        snd::Part10A464 none(0), kept(0);
        none.alsoSound(sead::SafeString("SE_S_Y"));
        snd::SoundSystem::startOwn(snd::SoundSystem::sInstance, sead::SafeString("SE_S_X"), nullptr, &kept, true);
        snd::Entry109A64& e = *kept.entry;
        auto* const was = e.handle->sound;
        e.m109 = uint8_t(x(0));
        e.handle->sound = x(1) ? reinterpret_cast<snd::LibrarySound*>(&e) : nullptr;   // only whether there is one is read
        kept.alsoSound(sead::SafeString("SE_S_Y"));
        e.handle->sound = was;
        e.m109 = 1;
        words(out += ";" + h_ops::hx(uint32_t(e.mE0)), {uint32_t(e.mE4), e.m10F});
        return true;
    }
    if (verb == "cnew") {
        const std::string part = anim_ops::textOf(w.at(2));
        const sead::SafeString name(part.c_str());
        FileSelectButton* const b = x(0) == 0 ? albw::game_new<FileSelectChoice>(files.m1C, name)
                                              : albw::game_new<FileSelectButton>(files.m1C, name);
        out += choiceText(*b) + panesText(*b);
        return true;
    }
    static const char* const kVerbs[] = {"cto",   "cchange", "cin",   "cbyte",  "cwait", "cbare",
                                         "ccall", "cexec",   "cquiet", "csteps", "cwalk", "cattach"};
    bool known = false;
    for (const char* v : kVerbs)
        known = known || verb == v;
    if (!known)
        return false;
    FileSelectButton& b = choiceAt(x(0));
    albw::StateMgr<UiPushButton>& m = b.buttonState;
    if (verb == "cto") {
        m.changeState(int8_t(x(1)));
    } else if (verb == "cchange") {
        const std::string how = w.size() > 4 ? w[4] : "";
        const auto has = [&](char c) { return how.find(c) != std::string::npos; };
        const int8_t from = int8_t(x(1)), to = int8_t(x(2));
        const auto enter = has('n') ? m.enter[to] : nullptr;
        m.current = from;
        m.timeline = has('l') ? &told : nullptr;
        if (has('n'))
            m.enter[to] = nullptr;
        if (has('x'))
            m.exit[from] = static_cast<albw::StateMgr<UiPushButton>::ExitFunc>(&ChoiceExits::exit);
        m.changeState(to);
        if (has('n'))
            m.enter[to] = enter;
        if (has('x'))
            m.exit[from] = nullptr;
    } else if (verb == "cin") {
        if (x(1) == 0xFFFFFFFF)
            b.input = nullptr;
        else
            b.input->flags = uint16_t(x(1)), b.input->m08 = x(2);
        return true;
    } else if (verb == "cbyte") {
        (x(1) == 0x8C   ? b.decided
         : x(1) == 0xA9 ? static_cast<albw::FileSelectChoice&>(b).pressed
                        : b.byKeys) = uint8_t(x(2));
        return true;
    } else if (verb == "cwait") {
        b.deciding.index = x(1) == 1 ? int16_t(-1) : x(1) ? int16_t(0x40) : FileSelectButton::kDecide;
        return true;
    } else if (verb == "cbare") {
        b.m1C = nullptr;
        return true;
    } else if (verb == "cquiet") {
        m.timeline = &quiet;
        return true;
    } else if (verb == "cattach") {
        ChoiceAttach::attach(b);
    } else if (verb == "ccall") {
        switch (x(1)) {
        case 0x14: b.startIn(); break;
        case 0x28: b.shown(); break;
        case 0x34: b.hide(); break;
        }
    } else if (verb == "cexec") {
        m.current = int8_t(x(2));
        (b.*m.execute[x(1)])();
    } else if (verb == "csteps") {
        b.state = b.next = UiNode::kShown;
        for (uint32_t n = 0; n < x(1); ++n) {
            stepChoice(b);
            out += choiceText(b);
        }
    } else {   // cwalk
        for (int8_t to = 0; to < UiPushButton::kStates; ++to) {
            b.state = b.next = UiNode::kShown;
            m.changeState(int8_t(x(1)));
            b.input->flags = uint16_t(x(3));
            for (uint32_t n = 0; n < x(2); ++n)
                stepChoice(b);
            out += choiceText(b);
            m.changeState(to);
            out += choiceText(b);
            for (int n = 0; n < 200 && (n < 3 || choiceMoving(b)); ++n) {
                stepChoice(b);
                out += choiceText(b);
            }
            out += panesText(b);
        }
        return true;
    }
    out += choiceText(b) + panesText(b);
    return true;
}

}  // namespace title_ops
}  // namespace objtest

#endif
