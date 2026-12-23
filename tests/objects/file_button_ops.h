// Our side of startup_file_button.py's verbs of 'rtitle': the list's three file buttons and the frame at work.
#ifndef ALBW_TESTS_OBJECTS_FILE_BUTTON_OPS_H
#define ALBW_TESTS_OBJECTS_FILE_BUTTON_OPS_H

#include <string>

#include "file_button_image.h"
#include "game/app/save_data.h"
#include "game/common/file_select.h"
#include "game/common/file_select_list.h"
#include "layout_anim_ops.h"

namespace objtest {
namespace title_ops {

using albw::FileButton;
using albw::FileSelectScreens;
using albw::UiNode;

void log(uint32_t at, std::initializer_list<uint32_t> args);
uint32_t crc(const void* p, size_t n);

inline FileButton& fileButton(uint32_t i) { return *FileSelectScreens::sInstance->files->files[i]; }
inline bool gLifts = false;   // the finger is off the button once its file is shown ('flift')
inline albw::FileButtonParts gStops = albw::gFileButtonParts;   // as they are with nothing answered

inline uint32_t place(const albw::FileStateNode* n) {
    for (uint32_t i = 0; i < 3; ++i)
        if (fileButton(i).contents == n)
            return i;
    return 9;
}

inline void answerButtons() {
    albw::gFileButtonParts.showFile = [](FileSelectScreens* s, uint8_t file) {
        log(0x0045E4AC, {s == FileSelectScreens::sInstance, file});
        if (gLifts)
            fileButton(file).input->flags &= uint16_t(~8u);
    };
    albw::gFileButtonParts.fileGone = [](FileSelectScreens* s) { log(0x0045E5C4, {s == FileSelectScreens::sInstance}); };
    albw::gFileButtonParts.readFile = [](albw::FileStateNode* n, uint8_t file) { log(0x0047F9CC, {place(n), file}); };
}

struct ButtonExits : FileButton {
    void exit(int32_t next) { log(4, {uint8_t(next)}); }
};

inline void words(std::string& out, std::initializer_list<uint32_t> v) {
    for (uint32_t w : v)
        out += "," + h_ops::hx(w);
}

inline std::string playText(const albw::LayoutPlay& p) {
    return "/" + h_ops::hx(uint16_t(p.mode)) + "," + h_ops::hx(uint16_t(p.index)) + "," + h_ops::hx(albw_f32_bits(p.from)) + "," +
           h_ops::hx(h_ops::p3(p.layout));
}

inline void animText(std::string& out, const albw::LayoutHolder& h) {
    for (uint32_t i = 0; i < h.animCount; ++i)
        words(out, {albw_f32_bits(h.anims[i].frame), albw_f32_bits(h.anims[i].speed), h.anims[i].started, h.anims[i].playing});
}

// Where a button stands, short: its machine and plays, then the CRC of where its animations and its file's are.
inline std::string buttonText(const FileButton& b) {
    std::string out = ";b";
    words(out, {b.fileState.count, uint8_t(b.fileState.current), uint8_t(b.fileState.previous), uint8_t(b.state), uint8_t(b.next), b.m18,
                b.copied, b.contents->hardModeShown, b.contents->m18});
    out += playText(b.anim) + playText(b.contents->hardMode) + playText(b.contents->inOut);
    std::string anims;
    animText(anims, *b.m1C);
    animText(anims, *b.contents->m1C);
    return out + "," + h_ops::hx(crc(anims.data(), anims.size()));
}

// The layouts of a button, of what it shows and of the frame, every pane of them.
inline std::string layoutsText(const FileButton& b) {
    const std::vector<albw::LayoutHolder*> was = anim_ops::gHolders;
    anim_ops::gHolders = {b.m1C, b.contents->m1C, FileSelectScreens::sInstance->frame->m1C};
    const std::string out = anim_ops::state();
    anim_ops::gHolders = was;
    return out;
}

inline std::string crcText(const std::string& s) { return ";" + h_ops::hx(crc(s.data(), s.size())); }

// One frame of a button in place: its state's, then its animations and its file's.
inline void stepButton(FileButton& b) {
    b.step();
    b.update();
    b.contents->update();
}

inline bool moving(const FileButton& b) { return b.anim.playing() || b.contents->inOut.playing() || b.contents->hardMode.playing(); }

inline void inPlace(FileButton& b) { b.state = b.next = UiNode::kShown; }

// Stepped until its animations have ended, 10 frames at least (a state waits for its eighth) and 200 at most.
inline void runOut(FileButton& b, std::string& out) {
    for (int n = 0; n < 200 && (n < 10 || moving(b)); ++n) {
        stepButton(b);
        out += buttonText(b);
    }
}

// The frame from each state it can be in to each it can be told, stepped until it has come to rest.
inline void walkFrame(std::string& out) {
    albw::SelectFrameNode& f = *FileSelectScreens::sInstance->frame;
    for (int8_t from = 0; from < 5; ++from)
        for (int8_t to = 0; to < 5; ++to) {
            f.state = from;
            f.next = to;
            for (int n = 0; n < 60 && (n < 3 || f.in.playing() || f.out.playing()); ++n) {
                f.step();
                f.update();
                std::string anims;
                animText(anims, *f.m1C);
                out += ";f";
                words(out, {uint8_t(f.before), uint8_t(f.state), uint8_t(f.next), f.m18, crc(anims.data(), anims.size())});
            }
            out += crcText(anim_ops::state());
        }
}

template <class X>
bool buttonOp(const std::string& verb, const std::vector<std::string>& w, X x, std::string& out) {
    static albw::StateTimeline told, quiet;
    FileSelectScreens* const screens = FileSelectScreens::sInstance;
    const uint32_t i = x(0);
    if (verb == "unanswer") {
        if (i == 0) albw::gFileButtonParts.showFile = gStops.showFile;
        if (i == 1) albw::gFileButtonParts.fileGone = gStops.fileGone;
        if (i == 2) albw::gFileButtonParts.readFile = gStops.readFile;
    } else if (verb == "fto") {
        fileButton(i).fileState.changeState(int8_t(x(1)));
        out += buttonText(fileButton(i));
    } else if (verb == "fchange") {
        const std::string how = w.size() > 4 ? w[4] : "";
        const auto has = [&](char c) { return how.find(c) != std::string::npos; };
        albw::StateMgr<FileButton>& m = fileButton(i).fileState;
        const int8_t a = int8_t(x(1)), b = int8_t(x(2));
        const auto enter = m.enter[b];
        m.current = a;
        m.timeline = has('l') ? &told : nullptr;
        if (has('n'))
            m.enter[b] = nullptr;
        if (has('x'))
            m.exit[a] = static_cast<albw::StateMgr<FileButton>::ExitFunc>(&ButtonExits::exit);
        m.changeState(b);
        m.enter[b] = enter;
        if (has('x'))
            m.exit[a] = nullptr;
        out += buttonText(fileButton(i));
    } else if (verb == "fin") {
        FileButton& b = fileButton(i);
        if (x(1) == 0xFFFFFFFF)
            b.input = nullptr;
        else
            b.input->flags = uint16_t(x(1)), b.input->m08 = x(2);
    } else if (verb == "fcall") {
        FileButton& b = fileButton(i);
        switch (x(1)) {
        case 0x14: b.startIn(); break;
        case 0x24: b.startShown(); break;
        case 0x28: b.shown(); break;
        case 0x34: b.hide(); break;
        }
        out += buttonText(b) + crcText(layoutsText(b));
    } else if (verb == "fexec") {
        FileButton& b = fileButton(i);
        b.fileState.current = int8_t(x(2));
        (b.*b.fileState.execute[x(1)])();
        out += buttonText(b) + crcText(layoutsText(b));
    } else if (verb == "flift") {
        gLifts = i != 0;
    } else if (verb == "fquiet") {
        fileButton(i).fileState.timeline = &quiet;
    } else if (verb == "fhard") {   // the hard mode's mark in file i's save
        albw::SaveData::sInstance->files.slots[i].bytes()[0xD76] = uint8_t(x(1));
    } else if (verb == "fsteps") {
        FileButton& b = fileButton(i);
        inPlace(b);
        for (uint32_t n = 0; n < x(1); ++n) {
            stepButton(b);
            out += buttonText(b);
        }
        out += layoutsText(b);
    } else if (verb == "fwalk") {   // from a state to every state, each until its animation ends
        FileButton& b = fileButton(i);
        inPlace(b);
        for (int8_t to = 0; to < FileButton::kStates; ++to) {
            b.fileState.changeState(int8_t(x(1)));
            for (uint32_t n = 0; n < x(2); ++n)
                stepButton(b);
            out += buttonText(b);
            b.fileState.changeState(to);
            out += buttonText(b);
            runOut(b, out);
            out += crcText(layoutsText(b));
        }
    } else if (verb == "fpane") {   // where the pane the frame goes around is, and how large
        nw::lyt::Pane& p = *fileButton(i).m1C->findPane(sead::SafeString("N_SelectFrame_00"));
        p.mtx[3] = albw_f32_from_bits(x(1));
        p.mtx[7] = albw_f32_from_bits(x(2));
        p.size[0] = albw_f32_from_bits(x(3));
        p.size[1] = albw_f32_from_bits(x(4));
    } else if (verb == "fmove") {
        albw::SelectFrameNode::moveTo(screens, i < 3 ? fileButton(i).m1C->findPane(sead::SafeString("N_SelectFrame_00")) : nullptr);
        out += layoutsText(fileButton(0));
    } else if (verb == "noframe") {
        screens->frame = nullptr;
    } else if (verb == "fother") {   // the buttons' own list of others: n in it, whether they are in, and whether under the list
        FileButton& b = fileButton(i);
        b.others.ptrNum = int32_t(x(1));
        b.othersIn = uint8_t(x(2));
        b.m10 = x(3) ? static_cast<albw::UiNode4B9A10*>(screens->files) : nullptr;
        b.addOther(b.contents);
        words(out, {uint32_t(b.others.ptrNum), x(1) < 0x20 ? uint32_t(b.others.ptrs[x(1)] == b.contents) : 2u,
                    b.contents->m10 == screens->files, uint32_t(screens->files->m48.count)});
    } else if (verb == "gwalk") {
        walkFrame(out);
    } else {
        return false;
    }
    return true;
}

}  // namespace title_ops
}  // namespace objtest

#endif
