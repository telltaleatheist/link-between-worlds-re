// Our side of startup_file_info.py's verbs of 'rtitle': the file select's top screen at work, and it written in the 3DS layout.
#ifndef ALBW_TESTS_OBJECTS_FILE_INFO_OPS_H
#define ALBW_TESTS_OBJECTS_FILE_INFO_OPS_H

#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "file_button_ops.h"
#include "game/app/save_data.h"
#include "game/common/file_select_info.h"
#include "game/common/message_window.h"
#include "game/graphics/text_writer.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "layout_build_image.h"
#include "message_window_image.h"
#include "platform/ctr/le_bytes.h"

namespace objtest {
namespace file_info_image {

using sound_image::PmfName;
using I = albw::FileSelectInfo;

#define ALBW_NAMED(name, entryAt, frameAt) {&I::enter##name, entryAt}, {&I::execute##name, frameAt},
const PmfName<void (I::*)()> kHandlers[] = {ALBW_FILE_INFO_STATES(ALBW_NAMED) ALBW_FILE_INFO_IN_OUT_STATES(ALBW_NAMED)
                                                ALBW_FILE_INFO_TELOP_STATES(ALBW_NAMED)};
#undef ALBW_NAMED
const PmfName<void (I::*)(int32_t)> kExits[] = {{nullptr, 0}};

inline void info(BlockImage& img, const I& n) {
    const BlockImage::Writer w = img.block(&n);
    game_ui_image::node4B9A10(img, w, n, 0x006F20C0, 0x006F2114);
    sound_image::stateMgr(img, w.sub(0x74), n.fileState, kHandlers, kExits);
    sound_image::stateMgr(img, w.sub(0x98), n.inOutState, kHandlers, kExits);
    sound_image::stateMgr(img, w.sub(0xBC), n.telopState, kHandlers, kExits);
    const albw::LayoutPlay* const plays[] = {&n.inOut,      &n.sword,     &n.clothes,       &n.shield,
                                             &n.changeFile, &n.savePoint, &n.attentionBase, &n.attentionText};
    for (uint32_t i = 0; i < 8; ++i)
        game_ui_image::layoutPlay(w.sub(0xE0 + 0xC * i), *plays[i]);
    w.ptr(0x140, n.text);
    w.ptr(0x144, n.number);
    w.ptr(0x148, n.rupees);
    w.ptr(0x14C, n.placeName);
    w.ptr(0x150, n.scrolled);
    w.ptr(0x154, n.attention);
    w.ptr(0x158, n.secondText);
    w.ptr(0x15C, n.secondMark);
    w.f32(0x160, n.scroll);
    w.f32(0x164, n.textWidth);
    w.u8(0x168, n.file);
    if (n.text)
        message_window_image::messageText(img, *n.text);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
}

}  // namespace file_info_image

namespace title_ops {

using albw::FileSelectInfo;

inline void answerInfo() {
    albw::MessageText::sWrite = [](albw::MessageText& w) {
        const albw::FoundMessage& f = w.found;
        const uint32_t number = w.m60[0], index = uint32_t(f.index);
        log(0x001788EC, {&w == FileSelectScreens::sInstance->file->text, number, index, uint32_t(f.length),
                         crc(f.text, 2 * size_t(f.length / 2))});
        const std::string text = std::to_string(number) + ":" + h_ops::hx(index & 0xFF);
        for (size_t i = 0; i < text.size(); ++i)
            w.buffer[i] = uint8_t(text[i]);
        w.buffer[text.size()] = 0;
        w.text = w.buffer;
        w.m20 = uint16_t(2 * text.size());
        w.lines = 7;
        w.idCount = 5;
    };
}
inline void (*gWriteStop)(albw::MessageText&) = albw::MessageText::sWrite;   // as it is with nothing answered

struct InfoExits : FileSelectInfo {
    void exit(int32_t next) { log(4, {0, uint8_t(next)}); }
};

inline std::string hexOf(const void* p, size_t n) {
    static const char kDigits[] = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        const uint8_t b = static_cast<const uint8_t*>(p)[i];
        out += kDigits[b >> 4];
        out += kDigits[b & 15];
    }
    return out;
}

inline std::string boxText(const nw::lyt::GameTextBox* b) {
    if (!b)
        return "/-";
    return "/" + h_ops::hx(b->flags) + "," + h_ops::hx(b->bits) + "," + h_ops::hx(albw_f32_bits(b->fontSize[0])) + "," +
           h_ops::hx(b->textLength) + "," + h_ops::hx(b->dispBuffer ? b->dispBuffer->drawn : 2) + "," +
           (b->text ? hexOf(b->text, 2 * size_t(b->textLength) + 2) : "");
}

inline std::string infoText(const FileSelectInfo* n) {
    if (!n)
        return ";i-";
    std::string out = ";i";
    for (const albw::StateMgr<FileSelectInfo>* m : {&n->fileState, &n->inOutState, &n->telopState})
        words(out, {m->count, uint8_t(m->current), uint8_t(m->previous)});
    words(out, {uint8_t(n->before), uint8_t(n->state), uint8_t(n->next), n->m18, n->file, albw_f32_bits(n->scroll),
                albw_f32_bits(n->textWidth), n->m1C->flags});
    out += playText(n->inOut) + playText(n->changeFile) + playText(n->attentionBase) + playText(n->attentionText);
    for (const nw::lyt::Pane* p : {static_cast<const nw::lyt::Pane*>(n->scrolled), static_cast<const nw::lyt::Pane*>(n->secondText),
                                   static_cast<const nw::lyt::Pane*>(n->secondMark)}) {
        if (p)
            words(out, {albw_f32_bits(p->translate[0]), albw_f32_bits(p->translate[1]), albw_f32_bits(p->translate[2]), p->flags});
        else
            out += ",-";
    }
    if (n->text)
        out += "/" + h_ops::hx(n->text->lines) + "," + h_ops::hx(n->text->idCount) + "," + h_ops::hx(n->text->m60[0]);
    out += boxText(n->number) + boxText(n->rupees) + boxText(n->placeName);
    std::string anims;
    animText(anims, *n->m1C);
    return out + "," + h_ops::hx(crc(anims.data(), anims.size()));
}

inline std::string infoPanes(const FileSelectInfo& n) {
    const std::vector<albw::LayoutHolder*> was = anim_ops::gHolders;
    anim_ops::gHolders = {n.m1C};
    const std::string out = anim_ops::state();
    anim_ops::gHolders = was;
    return crcText(out);
}

inline void stepInfo(FileSelectInfo& n) {
    n.step();
    n.update();
}

inline bool infoMoving(const FileSelectInfo& n) {
    return n.inOut.playing() || n.changeFile.playing() || n.attentionBase.playing() || n.attentionText.playing();
}

inline albw::StateMgr<FileSelectInfo>& infoMachine(FileSelectInfo& n, uint32_t m) {
    return m == 0 ? n.fileState : m == 1 ? n.inOutState : n.telopState;
}

inline std::u16string wideOf(const std::string& hex) {
    std::u16string out;
    for (size_t i = 0; i + 3 < hex.size(); i += 4)
        out += char16_t(std::stoul(hex.substr(i + 2, 2) + hex.substr(i, 2), nullptr, 16));
    return out;
}

// Each label of the message file loaded as `name`, and where it is, as its LBL1 section has them.
inline std::vector<std::pair<std::string, const uint8_t*>> labelsOf(const std::string& name) {
    const albw::MsgText* const texts = albw::MsgMgr::sInstance->findTexts(sead::SafeString(name.c_str()));
    std::vector<std::pair<std::string, const uint8_t*>> out;
    if (!texts)
        return out;
    const uint8_t* at = texts->data + 0x20;
    while (std::memcmp(at, "LBL1", 4) != 0)
        at += 0x10 + ((albw_ctr::le32(at + 4) + 15) & ~15u);
    for (uint32_t i = 0; i < albw_ctr::le32(at + 0x10); ++i) {
        const uint8_t* q = at + 0x10 + albw_ctr::le32(at + 0x18 + 8 * i);
        for (uint32_t k = albw_ctr::le32(at + 0x14 + 8 * i); k; --k, q += 5 + q[0])
            out.emplace_back(std::string(reinterpret_cast<const char*>(q + 1), q[0]), q + 1);
    }
    return out;
}

inline std::string rectText(const nw::font::Rect& r) {
    std::string out = ";r";
    for (float f : {r.left, r.top, r.right, r.bottom})
        words(out, {f != f ? 0x7FC00000u : albw_f32_bits(f)});
    return out;
}

template <class X>
bool infoOp(const std::string& verb, const std::vector<std::string>& w, X x, std::string& out) {
    static albw::StateTimeline told, quiet;
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    FileSelectInfo* const n = screens ? screens->file : nullptr;
    const auto wide = [&](size_t i) { return i < w.size() ? wideOf(w[i]) : std::u16string(); };
    const auto units = [](const std::u16string& s) { return reinterpret_cast<const uint16_t*>(s.c_str()); };
    bool shown = true;
    if (verb == "iunanswer") {
        albw::MessageText::sWrite = gWriteStop;
        shown = false;
    } else if (verb == "ishow") {
        FileSelectInfo::showFile(screens, uint8_t(x(0)));
    } else if (verb == "igone") {
        FileSelectInfo::fileGone(screens);
    } else if (verb == "ifill") {
        n->file = uint8_t(x(0));
        n->fill();
    } else if (verb == "ito") {
        infoMachine(*n, x(0)).changeState(int8_t(x(1)));
    } else if (verb == "ichange") {
        const std::string how = w.size() > 4 ? w[4] : "";
        const auto has = [&](char c) { return how.find(c) != std::string::npos; };
        albw::StateMgr<FileSelectInfo>& m = infoMachine(*n, x(0));
        const int8_t a = int8_t(x(1)), b = int8_t(x(2));
        const auto enter = m.enter[b];
        m.current = a;
        m.timeline = has('l') ? &told : nullptr;
        if (has('n'))
            m.enter[b] = nullptr;
        if (has('x'))
            m.exit[a] = static_cast<albw::StateMgr<FileSelectInfo>::ExitFunc>(&InfoExits::exit);
        m.changeState(b);
        m.enter[b] = enter;
        if (has('x'))
            m.exit[a] = nullptr;
    } else if (verb == "iexec") {
        albw::StateMgr<FileSelectInfo>& m = infoMachine(*n, x(0));
        m.count = x(2);
        (n->*m.execute[x(1)])();
    } else if (verb == "icall") {
        switch (x(0)) {
        case 0x14: n->startIn(); break;
        case 0x24: n->startShown(); break;
        case 0x28: n->shown(); break;
        case 0x34: n->hide(); break;
        }
    } else if (verb == "iplace") {
        n->state = int8_t(x(0));
        n->next = int8_t(x(1));
    } else if (verb == "isteps") {
        for (uint32_t i = 0; i < x(0); ++i) {
            stepInfo(*n);
            out += infoText(n);
        }
    } else if (verb == "iwalk") {
        albw::StateMgr<FileSelectInfo>& m = infoMachine(*n, x(0));
        n->state = n->next = UiNode::kShown;
        for (int8_t to = 0; to < int8_t(m.stateCount); ++to) {
            m.changeState(int8_t(x(1)));
            for (uint32_t i = 0; i < x(2); ++i)
                stepInfo(*n);
            out += infoText(n);
            m.changeState(to);
            for (int i = 0; i < 200 && (i < 6 || infoMoving(*n)); ++i) {
                stepInfo(*n);
                out += infoText(n);
            }
            out += infoPanes(*n);
        }
    } else if (verb == "iscroll") {
        n->scroll = albw_f32_from_bits(x(0));
        n->textWidth = albw_f32_from_bits(x(1));
    } else if (verb == "iquiet") {
        for (uint32_t m = 0; m < 3; ++m)
            infoMachine(*n, m).timeline = &quiet;
    } else if (verb == "ilose") {
        shown = false;
        switch (x(0)) {
        case 0: screens->file = nullptr; break;
        case 1: n->text = nullptr; break;
        case 2: n->number = nullptr; break;
        case 3: n->rupees = nullptr; break;
        case 4: n->placeName = nullptr; break;
        case 5: n->attention = nullptr; break;
        case 6: n->scrolled = nullptr; break;
        case 7: n->secondText = nullptr; break;
        case 8: n->secondMark = nullptr; break;
        case 9: albw::MsgMgr::sInstance = nullptr; break;
        case 0xA: n->placeName->dispBuffer = nullptr; break;
        case 0xB: n->m1C->findPane(sead::SafeString("P_Sword_00"))->name[0] = 'X'; break;
        case 0xC: n->m1C->findPane(sead::SafeString("P_Shield_00"))->name[0] = 'X'; break;
        }
    } else if (verb == "irect") {
        shown = false;
        nw::lyt::GameTextBox& b = *n->attention;
        std::u16string text = wide(5);
        const auto bits = b.bits, position = b.textPosition, origin = b.basePosition;
        const float size[2] = {b.size[0], b.size[1]};
        uint16_t* const was = b.text;
        const uint16_t length = b.textLength;
        const auto* const font = b.font;
        auto* const tags = b.tagProcessor;
        b.bits = uint8_t(x(0));
        b.textPosition = x(1) & 0xF;
        b.basePosition = x(1) >> 4 & 0xF;
        b.size[0] = albw_f32_from_bits(x(2));
        b.size[1] = albw_f32_from_bits(x(3));
        b.text = reinterpret_cast<uint16_t*>(text.data());
        b.textLength = uint16_t(text.size());
        if (x(1) & 0x100)
            b.font = nullptr;
        if (x(1) & 0x200)
            b.tagProcessor = nullptr;
        out += rectText(b.textRect());
        b.bits = bits, b.textPosition = position, b.basePosition = origin, b.size[0] = size[0], b.size[1] = size[1];
        b.text = was, b.textLength = length, b.font = font, b.tagProcessor = tags;
    } else if (verb == "iset") {
        nw::lyt::GameTextBox* const boxes[] = {n->number, n->rupees, n->placeName};
        nw::lyt::TextBox& b = *boxes[x(0) - 2];
        const std::u16string text = wide(5);
        boxes[x(0) - 2]->tags.m34 = uint8_t(x(3));
        if (b.dispBuffer)
            b.dispBuffer->drawn = 1;
        const uint16_t got = b.setString(units(text), uint16_t(x(1)), uint16_t(x(2)), units(text) + text.size() + 1);
        out += ";" + h_ops::hx(got);
    } else if (verb == "iplain") {
        shown = false;
        const uint32_t room = x(0);
        const std::u16string text = wide(2);
        uint8_t buffer[0x80];
        std::memset(buffer, 0xA5, sizeof buffer);
        albw::FoundMessage f;
        if (w.size() > 2) {
            f.text = units(text);
            f.textEnd = f.text + text.size() + 1;
        }
        const int32_t got = f.copyPlain(room == 0xFFFFFFFF ? nullptr : reinterpret_cast<uint16_t*>(buffer), room < 0x80 ? int32_t(room) : 0);
        out += ";" + h_ops::hx(uint32_t(got)) + "," + hexOf(buffer, sizeof buffer);
    } else if (verb == "iplaces") {
        const std::string name = anim_ops::textOf(w[2]);
        const auto labels = labelsOf(name);
        out += ";" + h_ops::hx(uint32_t(labels.size()));
        n->file = uint8_t(x(0));
        for (const auto& label : labels) {
            const std::string path = name + "/" + label.first;
            std::memcpy(albw::SaveData::sInstance->files.slots[n->file].bytes() + 0xC, path.c_str(), path.size() + 1);
            n->fill();
            out += boxText(n->placeName);
        }
    } else if (verb == "inolabel") {
        shown = false;
        for (const auto& label : labelsOf(anim_ops::textOf(w[1])))
            if (label.first == anim_ops::textOf(w[2])) {
                *const_cast<uint8_t*>(label.second) = 'X';
                out += ";out";
            }
    } else if (verb == "ipath") {
        shown = false;
        const std::string path = w.size() > 1 ? anim_ops::textOf(w[1]) : "";
        albw::FoundMessage f;
        const bool got = albw::MsgMgr::findByPath(albw::MsgMgr::sInstance, &f, sead::SafeString(path.c_str()));
        out += ";" + h_ops::hx(got) + "," + h_ops::hx(f.file ? h_ops::p3(f.file) : 0) + "," + h_ops::hx(uint32_t(f.length)) + "," +
               h_ops::hx(uint32_t(f.index)) + "," + h_ops::hx(f.text ? crc(f.text, size_t(f.length)) : 0);
    } else if (verb == "ilong") {
        shown = false;
        constexpr int32_t kLong = 0x40010;
        const char how = w[1][0];
        if (how == 'p' || how == 's') {
            const std::string path = (how == 's' ? "LocationName/" : "") + std::string(kLong, 'x');
            albw::FoundMessage f;
            const bool got = albw::MsgMgr::findByPath(albw::MsgMgr::sInstance, &f, sead::SafeString(path.c_str()));
            out += ";" + h_ops::hx(got) + "," + h_ops::hx(f.text != nullptr);
        } else {
            const std::u16string text(size_t(how == 'e' ? kLong : kLong + 0x10), u'A');
            std::vector<uint8_t> buffer(2 * kLong + 0x10, 0xA5);
            albw::FoundMessage f;
            f.text = units(text);
            f.textEnd = f.text + text.size() + 1;
            const int32_t got = f.copyPlain(reinterpret_cast<uint16_t*>(buffer.data()), kLong);
            out += ";" + h_ops::hx(uint32_t(got)) + "," + h_ops::hx(crc(buffer.data(), buffer.size()));
        }
    } else if (verb == "isetup") {
        shown = false;
        albw::StateMgr<FileSelectInfo>& m = infoMachine(*n, x(0));
        const uint8_t k = uint8_t(x(1));
        m.owner = n;
        m.allocTables(k, nullptr, nullptr, 0x0066D94C, k & 1 ? 0x0066D98C : 0x0066D9B0);
        m.allocNames(k);
        uint32_t handlers = 0;
        for (uint32_t i = 0; i < k; ++i)
            handlers += (m.enter[i] != nullptr) + (m.execute[i] != nullptr) + (m.exit[i] != nullptr);
        out += ";" + h_ops::hx(m.stateCount) + "," + h_ops::hx(m.owner == n) + "," + h_ops::hx(uint32_t(m.nameNum)) + "," +
               h_ops::hx(uint32_t(8 * (m.execute - m.enter))) + "," + h_ops::hx(handlers) + "," + h_ops::hx(m.names != nullptr) + "," +
               h_ops::hx(m.enter != nullptr) + "," + h_ops::hx(m.exit != nullptr);
    } else if (verb == "ihold" || verb == "imove") {
        albw::LayoutPlay p;
        p.index = int16_t(x(0));
        p.layout = x(0) >= 0x10000 ? nullptr : n->m1C;
        if (verb == "ihold")
            p.holdAt(albw_f32_from_bits(x(1)));
        else
            p.setFrame(int32_t(x(1)));
    } else {
        return false;
    }
    if (shown) {
        const FileSelectInfo* const now = screens ? screens->file : nullptr;
        out += infoText(now);
        if (now && verb != "isteps" && verb != "iwalk")
            out += infoPanes(*now);
    }
    return true;
}

}  // namespace title_ops
}  // namespace objtest

#endif
