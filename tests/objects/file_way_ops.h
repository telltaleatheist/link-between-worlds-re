// Our side of startup_file_way.py's verbs of 'rtitle': the file select's list coming in, standing still and answering.
#ifndef ALBW_TESTS_OBJECTS_FILE_WAY_OPS_H
#define ALBW_TESTS_OBJECTS_FILE_WAY_OPS_H

#include <cstring>
#include <string>
#include <vector>

#include "file_choice_ops.h"
#include "game/app/game_input.h"
#include "game/app/save_data.h"
#include "game/common/message_window.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/sound/sound_system.h"
#include "platform/ctr/le_bytes.h"

namespace objtest {
namespace title_ops {

albw::FileSelectList& list();
std::string line();

inline uint32_t nameCrc(const char16_t* s) {
    size_t n = 0;
    while (s && s[n])
        ++n;
    return crc(s, 2 * n);
}
inline uint32_t whose(const albw::FileStateNode* contents) {
    for (uint32_t i = 0; i < 3; ++i)
        if (fileButton(i).contents == contents)
            return i;
    return 9;
}

// The functions with no port, answered as startup_file_way.py's `answers` does.
inline void answerWay() {
    albw::gFileNameParts = {
        [](albw::FileStateNode* c, const char16_t* name) { log(0x0047FD30, {whose(c), nameCrc(name)}); },
        [](albw::FileStateNode* c) { log(0x0047FE10, {whose(c)}); },
        [](albw::GameInput& input, const char16_t* name) {
            log(0x0019AC24, {&input == albw::GameInput::sInstance, nameCrc(name)});
            input.m671 = 1;
            input.m672 = 0;
        },
    };
}
// As they are with nothing answered.
inline const albw::FileNameParts gNameStops = albw::gFileNameParts;
inline void (*gFileSelect)(albw::TaskFileSelect*) = albw::gFileSelectParts.fileSelect;

inline std::string hexBytes(const void* p, size_t n) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t b = static_cast<const uint8_t*>(p)[i];
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

inline std::string wayBox(const nw::lyt::GameTextBox* b) {
    if (!b)
        return "/-";
    return "/" + h_ops::hx(b->flags) + "," + h_ops::hx(b->bits) + "," + h_ops::hx(albw_f32_bits(b->fontSize[0])) + "," +
           h_ops::hx(b->textLength) + "," + h_ops::hx(b->dispBuffer ? b->dispBuffer->drawn : 2) + "," +
           (b->text ? hexBytes(b->text, 2 * size_t(b->textLength) + 2) : "");
}

// The list; the same one after the screens it hangs on are taken away ('wlose e').
inline albw::FileSelectList* gKept = nullptr;
inline albw::FileSelectList& wayList() { return gKept ? *gKept : list(); }

// The list's draw between the drawer's begin and end, as startup_file_way.py's `_drawn` does it: set in render_ops.cpp.
inline std::string (*gWayDrawn)(albw::FileSelectList& n, bool matrices) = nullptr;

inline std::string wayText() {
    const albw::FileSelectList& n = wayList();
    std::string out = ";w", plays;
    for (const albw::StateMgr<albw::FileSelectList>* m : {&n.screenState, &n.headLineState})
        words(out, {m->count, uint8_t(m->current), uint8_t(m->previous)});
    const char* const label = n.m1F8.cstr();
    words(out, {uint8_t(n.before), uint8_t(n.state), uint8_t(n.next), n.m18, uint32_t(n.m48.count), uint32_t(n.m58.count),
                uint32_t(n.m210), uint32_t(n.m214), n.m218, n.m224, n.m228, n.m22C, n.m230, n.m234, crc(label, std::strlen(label)),
                nameCrc(n.m220)});
    if (const albw::GameInput* i = albw::GameInput::sInstance)
        words(out, {i->m671, i->m672});
    for (const albw::LayoutPlay& p : n.icons)
        plays += playText(p);
    for (const albw::LayoutPlay& p : n.plays0F8)
        plays += playText(p);
    plays += playText(n.headLineIn) + playText(n.headLineText);
    for (const albw::LayoutPlay& p : n.plays158)
        plays += playText(p);
    out += crcText(plays) + playText(n.headLineText);
    for (const albw::FileSelectList::Line* l : {&n.headLine, &n.fileFull, &n.deleteText})
        out += "/" + h_ops::hx(l->text->lines) + "," + h_ops::hx(l->text->idCount) + "," + h_ops::hx(l->text->m60[0]) + "," +
               h_ops::hx(l->text->m60[1]) + wayBox(l->box);
    if (n.m1C && n.m1C->layout) {
        std::string anims;
        animText(anims, *n.m1C);
        out += "," + h_ops::hx(crc(anims.data(), anims.size()));
    }
    for (uint32_t i = 0; i < 3; ++i)
        out += buttonText(fileButton(i));
    std::string buttons;
    for (uint32_t k = 0; k < 8; ++k)
        buttons += choiceText(choiceAt(k));
    out += crcText(buttons);
    if (const albw::Object70B850* m = albw::Object70B850::sInstance)
        out += ";m" + h_ops::hx(uint32_t(m->m18.ptrNum)) + "," + h_ops::hx(m->mA4) + "," + h_ops::hx(m->mA5) + "," + h_ops::hx(m->top() == &n);
    return out;
}

inline std::string wayPanes() {
    const albw::FileSelectList& n = wayList();
    if (!n.m1C || !n.m1C->layout || !n.m1C->layout->rootPane)
        return "";
    const std::vector<albw::LayoutHolder*> was = anim_ops::gHolders;
    anim_ops::gHolders = {n.m1C};
    const std::string out = anim_ops::state();
    anim_ops::gHolders = was;
    return crcText(out);
}

inline std::u16string wideText(const std::string& hex) {
    std::u16string out;
    for (size_t i = 0; i + 3 < hex.size(); i += 4)
        out += char16_t(std::stoul(hex.substr(i + 2, 2) + hex.substr(i, 2), nullptr, 16));
    return out;
}

// The label taken out of the message file `file`, as its LBL1 section has them.
inline void dropLabel(const std::string& name, const std::string& file, std::string& out) {
    const albw::MsgText* const texts = albw::MsgMgr::sInstance->findTexts(sead::SafeString(file.c_str()));
    const uint8_t* at = texts->data + 0x20;
    while (std::memcmp(at, "LBL1", 4) != 0)
        at += 0x10 + ((albw_ctr::le32(at + 4) + 15) & ~15u);
    for (uint32_t i = 0; i < albw_ctr::le32(at + 0x10); ++i) {
        const uint8_t* q = at + 0x10 + albw_ctr::le32(at + 0x18 + 8 * i);
        for (uint32_t k = albw_ctr::le32(at + 0x14 + 8 * i); k; --k, q += 5 + q[0])
            if (name == std::string(reinterpret_cast<const char*>(q + 1), q[0])) {
                const_cast<uint8_t*>(q)[1] = 'X';
                out += ";out";
            }
    }
}

inline void wayLose(uint32_t k) {
    albw::FileSelectList& n = wayList();
    const auto window = [&] { return n.m1C->findPane(sead::SafeString("W_HeadLine_00")); };
    switch (k) {
    case 0: albw::Object70B850::sInstance = nullptr; break;
    case 1: n.headLine.box = nullptr; break;
    case 2: n.fileFull.box = nullptr; break;
    case 3: n.deleteText.box = nullptr; break;
    case 4: FileSelectScreens::sInstance->guide = nullptr; break;
    case 5: albw::MsgMgr::sInstance = nullptr; break;
    case 6: n.m1C->layout->rootPane = nullptr; break;
    case 0xF: n.m1C->layout->rootPane = window(); break;
    case 7: n.m1C->layout = nullptr; break;
    case 8: n.m1C = nullptr; break;
    case 0xC: n.back = nullptr; break;
    case 0xD: n.choices[5] = nullptr; break;
    case 0x10: n.start = nullptr; break;
    case 0x11: n.files[0] = nullptr; break;
    case 0x12: n.files[0]->contents = nullptr; break;
    case 0xE:
        gKept = &n;
        FileSelectScreens::sInstance = nullptr;
        break;
    case 9: albw::sound::SoundSystem::sInstance->machine2 = nullptr; break;
    default:
        window()->name[0] = 'X';
        if (k == 0xB)
            std::strcpy(n.m1C->findPane(sead::SafeString("T_FileFull_00"))->name, "W_HeadLine_00");
    }
}

inline UiNode* wayNode(uint32_t k) { return k == 0x9F ? nullptr : k == 8 ? static_cast<UiNode*>(&wayList()) : &choiceAt(k); }

// One of startup_file_way.py's CALLED.
inline void wayCall(uint32_t k, std::string& out) {
    albw::FileSelectList& n = wayList();
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    if (k == 0)
        return n.watchButtons();
    FileSelectScreens& f = *screens;
    const auto got = [&](uint32_t v) { out += ";" + h_ops::hx(v); };
    switch (k) {
    case 1: n.pressButton(); break;
    case 2: n.leaveButtons(); break;
    case 3: n.stopWaiting(); break;
    case 4: f.showFileSelect(); break;
    case 5: f.showFrame(); break;
    case 6: f.leaveFrame(); break;
    case 7: f.showGuide(); break;
    case 8: f.dismissGuide(); break;
    case 9: got(f.guideGone()); break;
    case 0xA: got(f.guideShown()); break;
    case 0xB: got(uint32_t(f.takenFile())); break;
    default: got(uint32_t(f.chosenFile())); break;
    }
}

template <class X>
bool wayOp(const std::string& verb, const std::vector<std::string>& w, X x, albw::TaskFileSelect* task, std::string& out) {
    using List = albw::FileSelectList;
    if (verb == "wreal") {
        albw::gFileSelectParts.fileSelect = gFileSelect;
        return true;
    }
    if (verb == "wunanswer") {
        switch (x(0)) {
        case 1: albw::gFileNameParts.showName = gNameStops.showName; break;
        case 2: albw::gFileNameParts.showNewFile = gNameStops.showNewFile; break;
        default: albw::gFileNameParts.askName = gNameStops.askName; break;
        }
        return true;
    }
    if (verb == "wcalc" || verb == "wsteps") {
        for (uint32_t i = 0; i < x(0); ++i) {
            if (verb == "wcalc")
                task->calcScene();
            albw::Object70B800::sInstance->stepNodes();
            out += wayText() + wayPanes();
            const std::string log = out;
            out.clear();
            const std::string whole = line();
            out = log + crcText(whole);
        }
        return true;
    }
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    static std::string label;
    albw::Object70B850* const menus = albw::Object70B850::sInstance;
    const auto playOf = [&](uint32_t i) {
        albw::LayoutPlay p;
        p.index = int16_t(i);
        p.layout = i >= 0x10000 ? nullptr : wayList().m1C;
        return p;
    };
    const auto wide = [&](size_t i) { return i < w.size() ? wideText(w[i]) : std::u16string(); };
    const auto saveOf = [&](uint32_t i) -> albw::SaveSlot& { return albw::SaveData::sInstance->files.slots[i]; };
    const auto names = [&](uint32_t i) { out += ";" + hexBytes(saveOf(i).bytes() + 0xD5E, 0x20); };
    bool shown = true;
    if (verb == "wpad") {
        albw::GameInput::sInstance->wrapper(wayList().m70)->base.padTrig = x(0);
        shown = false;
    } else if (verb == "wcall") {
        wayCall(x(0), out);
    } else if (verb == "wslot") {
        x(0) == 0x24 ? wayList().startShown() : x(0) == 0x34 ? wayList().hide() : wayList().shown();
    } else if (verb == "wmove") {
        wayList().moveCursor(int32_t(x(0)));
    } else if (verb == "wpress") {
        wayList().selectButton(int32_t(x(0)), x(1) != 0);
    } else if (verb == "wtyped") {
        albw::GameInput& i = *albw::GameInput::sInstance;
        const bool typed = w.size() > 2;
        const std::u16string text = wide(2);
        if (typed)
            std::memcpy(static_cast<uint8_t*>(i.buffer) + x(0), text.c_str(), 2 * text.size() + 2);
        i.settings.m138[3] = typed ? x(0) : 0xFFFFFFFFu;
        i.m671 = 0;
        i.m672 = 1;
        shown = false;
    } else if (verb == "wkeys") {
        albw::GameInput::sInstance->m671 = uint8_t(x(0));
        albw::GameInput::sInstance->m672 = uint8_t(x(1));
        shown = false;
    } else if (verb == "wmark") {
        albw::SaveData::sInstance->files.markHardMode(x(0));
        out += ";" + h_ops::hx(saveOf(x(0)).bytes()[0xD76]);
        shown = false;
    } else if (verb == "wspeed") {
        if (x(0) < 0x8000)
            wayList().m1C->anims[x(0)].speed = albw_f32_from_bits(x(1));
        out += ";" + h_ops::hx(albw_f32_bits(playOf(x(0)).speed()));
    } else if (verb == "wto") {
        (x(0) ? wayList().headLineState : wayList().screenState).changeState(int8_t(x(1)));
    } else if (verb == "wstate") {
        (x(0) ? wayList().headLineState : wayList().screenState).current = int8_t(x(1));
        shown = false;
    } else if (verb == "wenter" || verb == "wexec") {
        albw::StateMgr<List>& m = x(0) ? wayList().headLineState : wayList().screenState;
        (wayList().*(verb == "wenter" ? m.enter : m.execute)[x(1)])();
    } else if (verb == "wset") {
        List& n = wayList();
        switch (x(0)) {
        case 0xF8: n.m1C->anims[n.plays0F8[0].index].playing = uint8_t(x(1)); break;
        case 0x210: n.m210 = int32_t(x(1)); break;
        case 0x214: n.m214 = int32_t(x(1)); break;
        case 0x218: n.m218 = uint8_t(x(1)); break;
        case 0x224: n.m224 = uint8_t(x(1)); break;
        case 0x230: n.m230 = x(1); break;
        default: n.m234 = uint8_t(x(1)); break;
        }
        shown = false;
    } else if (verb == "wquiet") {
        static albw::StateTimeline quiet;
        (x(0) ? wayList().headLineState : wayList().screenState).timeline = &quiet;
        shown = false;
    } else if (verb == "whead") {
        label = w.size() < 2 ? "" : w[1] == "0" ? "HeadLineText_04" : anim_ops::textOf(w[1]);
        wayList().m1F8 = sead::SafeString(label.c_str());
        shown = false;
    } else if (verb == "wwait") {
        FileSelectButton& b = choiceAt(x(0));
        b.waiting = albw::LayoutPlay();
        b.waiting.index = FileSelectButton::kWait;
        b.waiting.layout = w.size() > 3 && w[3] == "n" ? nullptr : b.m1C;
        b.m1C->anims[FileSelectButton::kWait].playing = uint8_t(x(1));
    } else if (verb == "wleave") {
        (wayList().*wayList().screenState.exit[0])(2);
    } else if (verb == "wplays") {
        FileSelectButton& b = choiceAt(6);
        b.m1C->anims[FileSelectButton::kDecide].playing = uint8_t(x(0));
        shown = false;
    } else if (verb == "wback" || verb == "wnode" || verb == "wfile") {
        const auto put = [&](UiNode& n) { n.state = int8_t(x(1)), n.next = int8_t(x(2)); };
        if (verb == "wnode") {
            put(choiceAt(x(0)));
        } else if (verb == "wfile") {
            put(fileButton(x(0)));
        } else {
            albw::UiNode4B9A10* const all[] = {screens->title, screens->logo, screens->file, screens->guide,
                                               screens->files, screens->frame, screens->backdrop};
            put(*all[x(0)]);
            all[x(0)]->bringBack();
        }
    } else if (verb == "wframe") {
        if (x(0) < 0x8000)
            wayList().m1C->anims[x(0)].frame = albw_f32_from_bits(x(1));
        out += ";" + h_ops::hx(uint32_t(playOf(x(0)).frame()));
    } else if (verb == "wplace") {
        playOf(x(0)).setFrame(int32_t(x(1)));
    } else if (verb == "wmenus") {
        menus->m18.ptrNum = int32_t(x(0));
        for (uint32_t i = 0; i < x(0); ++i)
            menus->m24[i] = static_cast<albw::UiNode4B9A10*>(screens->title);
    } else if (verb == "wpush") {   // only its address is looked at
        menus->push(reinterpret_cast<albw::UiNode4B9A10*>(wayNode(x(0))));
    } else if (verb == "wtop") {
        out += ";" + h_ops::hx(menus->isTop(reinterpret_cast<albw::UiNode4B9A10*>(wayNode(x(0)))));
    } else if (verb == "wtake") {
        menus->mA4 = uint8_t(x(0));
        menus->mA5 = 0;
        menus->takeInput(x(1) != 0);
    } else if (verb == "wlose") {
        wayLose(x(0));
        shown = false;
    } else if (verb == "wlabel") {
        dropLabel(anim_ops::textOf(w.at(1)), w.size() > 2 ? anim_ops::textOf(w[2]) : "Mn_FileSelectB", out);
        shown = false;
    } else if (verb == "wname") {
        const std::u16string text = wide(2);
        albw::SaveData::sInstance->files.setName(x(0), w.size() > 2 ? text.c_str() : nullptr);
        names(x(0));
        shown = false;
    } else if (verb == "wempty") {
        albw::SaveData::sInstance->files.setName(x(0), u"");
        names(x(0));
        shown = false;
    } else if (verb == "wlong") {
        albw::SaveData::sInstance->files.setName(x(0), std::u16string(x(1), u'A').c_str());
        names(x(0));
        shown = false;
    } else if (verb == "wnamed") {
        const std::u16string text = wide(3);
        saveOf(x(0)).setName(w.size() > 3 ? text.c_str() : nullptr, x(1));
        names(x(0));
        shown = false;
    } else if (verb == "wflag") {
        const uint32_t bit = albw::flagBit(uint16_t(x(1)));
        uint8_t& byte = saveOf(x(0)).bytes()[0x40 + (bit >> 3)];
        byte = uint8_t(x(2) ? byte | 1u << (bit & 7) : byte & ~(1u << (bit & 7)));
        shown = false;
    } else if (verb == "wwindow") {
        nw::lyt::Pane& p = *wayList().m1C->findPane(sead::SafeString("W_HeadLine_00"));
        p.size[0] = albw_f32_from_bits(x(0));
        p.size[1] = albw_f32_from_bits(x(1));
        p.basePosition = uint8_t(x(2));
        p.globalAlpha = uint8_t(x(3));
        shown = false;
    } else if (verb == "wdraw") {
        albw::Object70B800& ui = *albw::Object70B800::sInstance;
        if (w.size() > 1 && w[1] == "r") {
            out += gWayDrawn(wayList(), w.size() < 3);
            return true;
        }
        const auto was = ui.matrices.mC0;
        ui.matrices.mC0 = w.size() > 1 && w[1] == "o" ? nullptr : &ui.drawers20;
        wayList().draw(ui.drawers20, ui.matrices);
        ui.matrices.mC0 = was;
        shown = false;
    } else if (verb == "wwhere") {
        const albw::UiNode4B9A10* const n = &wayList();
        void* const* const all = albw::Object70B800::sInstance->mE10.array.ptrs;
        uint32_t i = 0;
        while (static_cast<const albw::UiNode4B9A10*>(all[i]) != n)
            ++i;
        out += ";" + h_ops::hx(i);
        shown = false;
    } else if (verb == "wmusic") {
        out += ";" + h_ops::hx(uint32_t(albw::sound::SoundSystem::sInstance->musicPosition(sead::SafeString(anim_ops::textOf(w.at(1)).c_str()))));
        const albw::sound::MusicMachine2* const m2 = albw::sound::SoundSystem::sInstance->machine2;
        for (int32_t i = 0; m2 && i < int32_t(m2->machines.size()); ++i) {
            const albw::sound::MusicMachine3& m = *m2->machines.at(i);
            out += "," + h_ops::hx(m.handle.sound ? albw::sound::soundLibrary().soundId(*m.handle.sound) : 0) + "/" + h_ops::hx(m.m44[0]) + "/" + h_ops::hx(m.m64[0]);
        }
        shown = false;
    } else {
        return false;
    }
    if (shown)
        out += wayText() + wayPanes();
    return true;
}

}  // namespace title_ops
}  // namespace objtest

#endif
