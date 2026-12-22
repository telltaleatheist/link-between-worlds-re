// Our side of startup_sound_end.py's ops: the sound system's work at the end of each sound frame. Included by
// startup_cli.cpp after sound_frame_ops.h (inside that file's own namespace, so it includes nothing itself).
#ifndef ALBW_TESTS_OBJECTS_SOUND_END_OPS_H
#define ALBW_TESTS_OBJECTS_SOUND_END_OPS_H

namespace sound_end_ops {

namespace snd = albw::sound;
using sound_frame_ops::floatOf;

inline std::string state() {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    std::string out = hex(s->m78[5]) + " n", free;
    auto counted = [&](const sead::ListImpl& l) { out += (out.back() == 'n' ? "" : ",") + hex(uint32_t(l.count)); };
    if (s->machine2)
        for (const sead::OffsetList& l : s->machine2->lists)
            counted(l);
    if (s->ring40)
        counted(s->ring40->list58);
    auto ends = [&](const std::vector<std::string>& names) {
        free += " f";
        const std::size_t n = names.size();
        std::vector<std::string> shown(names.begin(), names.begin() + std::min<std::size_t>(n, 2));
        shown.insert(shown.end(), names.end() - std::min<std::size_t>(n, 3), names.end());
        for (std::size_t i = 0; i < shown.size(); ++i)
            free += (i ? "," : "") + shown[i];
    };
    if (s->pool3C) {
        counted(s->pool3C->list14);
        counted(s->pool3C->list24);
        std::vector<std::string> names;
        for (sead::ListNode* n = s->pool3C->list14.front(); n != s->pool3C->list14.end(); n = n->next)
            names.push_back(slotText(slotOf(s->pool3C->entries, snd::Entry109A64::entryOf(n))));
        ends(names);
    }
    if (s->pool38) {
        counted(s->pool38->list14);
        counted(s->pool38->list24);
        std::vector<std::string> names;
        for (sead::ListNode* n = s->pool38->list14.front(); n != s->pool38->list14.end(); n = n->next)
            names.push_back(slotText(slotOf(s->pool38->entries, snd::Entry109994::objectOf(n))));
        ends(names);
    }
    out += free;
    if (const snd::Ring106FC4* r = s->ring40)
        out += " r" + hex(r->m68[0]) + "," + hex(r->m68[1]) + "," + hex(r->m68[2]) + "," + hex(r->m68[3]) + "," +
               hex(uint32_t(r->m78)) + "," + hex(r->m80);
    if (s->pool38)
        for (int32_t i = 0; i < 4; ++i) {
            const snd::Entry109994* o = s->pool38->entries.at(i);
            out += " o" + bitsText(o->m40) + "," + bitsText(o->m44) + "," + hex(uint32_t(o->list28.count));
        }
    if (s->pool3C)
        for (int32_t i = 0; i < 12; ++i) {
            const snd::Entry109A64* e = s->pool3C->entries.at(i);
            out += " e" + hex(uint32_t(e->mE0)) + "," + hex(uint32_t(e->mE4));
            for (uint32_t v : {e->mE8, e->mF0, e->mF4, e->mF8, e->mFC})
                out += "," + hex(v);
            out += "," + bitsText(e->m100) + "," + bitsText(e->m104) + ",";
            for (uint8_t b : {e->m108, e->m109, e->m10A, e->m10B, e->m10C, e->m10D, e->m10E, e->m10F, e->m110, e->m111}) {
                char two[3];
                std::snprintf(two, sizeof two, "%02x", b);
                out += two;
            }
        }
    return out;
}

inline std::string after(std::string& blocks) {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (s->part34 && s->pool38 && s->pool3C && s->ring40 && s->list44 && s->pool48 && s->machine2 && s->machine1)
        blocks = soundCmdAfter() + " " + sceneSoundAfter();
    return state();
}

inline void put(const std::string& what, const std::vector<uint32_t>& w) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    auto entry = [&](uint32_t i) { return s->pool3C->entries.at(int32_t(i)); };
    auto machine = [&](uint32_t i) { return s->machine2->machines.at(int32_t(i)); };
    if (what == "ring") {
        snd::Ring106FC4* r = s->ring40;
        if (w[0] == 0x78) r->m78 = int32_t(w[1]);
        else if (w[0] == 0x80) r->m80 = w[1];
        else r->m68[(w[0] - 0x68) / 4] = w[1];
    } else if (what == "stop") {
        entry(w[0])->mF4 = w[1];
        entry(w[0])->mF8 = w[2];
    } else if (what == "aim") {
        s->setPoolRamp74(floatOf(w[0]), int32_t(w[1]));
    } else if (what == "ramp") {
        snd::Ramp* r = entry(w[0])->ramps.at(int32_t(w[1]));
        r->value = floatOf(w[2]);
        r->target = floatOf(w[3]);
        r->step = floatOf(w[4]);
        r->frames = w[5];
    } else if (what == "fade") {
        gLibrary.pauseFades[machine(w[0])->handle.sound] = {int32_t(w[1]), int32_t(w[2])};
    } else if (what == "logger") {
        static albw::StateTimeline quiet;
        machine(w[0])->state.timeline = &quiet;
    } else if (what == "eramps") {
        entry(w[0])->ramps.ptrNum = int32_t(w[1]);
    } else if (what == "own") {
        snd::Entry109994* o = s->pool38->entries.at(int32_t(w[1]));
        entry(w[0])->owner = o;
        o->list28.pushBack(&entry(w[0])->node00);
    } else if (what == "rcount") {
        s->ring40->list58.count = int32_t(w[0]);
    } else if (what == "ocount") {
        s->pool38->list24.count = int32_t(w[0]);
    } else if (what == "virtual") {
        struct Noted : snd::MusicMachine3 {
            void note() { gCalls.push_back("vz:"); }
        };
        snd::MusicMachine3* m = machine(w[0]);
        m->state.execute[m->state.current] = static_cast<void (snd::MusicMachine3::*)()>(&Noted::note);
    } else {
        std::abort();
    }
}

// False for any other op.
inline bool op(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    if (op != "szrun" && op != "szcall" && op != "szput" && op != "sznull")
        return false;
    gLibrary.frameInfo = true;
    std::stringstream in(text);
    std::string what;
    in >> what;   // the op itself
    if (op != "szrun")
        in >> what;
    std::vector<uint32_t> w;
    for (std::string v; in >> v;)
        w.push_back(uint32_t(std::stoul(v, nullptr, 16)));
    w.resize(std::max<std::size_t>(w.size(), 6), 0);
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    auto machine = [&](uint32_t i) { return s->machine2->machines.at(int32_t(i)); };
    if (op == "szput") {
        put(what, w);
    } else if (op == "sznull") {
        if (what == "pool3c") s->pool3C = nullptr;
        else if (what == "pool38") s->pool38 = nullptr;
        else s->pool3C->entries.at(int32_t(w[0]))->handle = nullptr;
    } else if (op == "szrun") {
        answer = w[0] ? "" : after(blocks);
        for (uint32_t i = 0; i < w[0]; ++i) {
            snd::SoundSystem::sInstance->endFrame();
            answer += (i ? " / " : "") + after(blocks);
        }
    } else {
        answer = "-";
        if (what == "music") s->machine2->step();
        else if (what == "entries") s->pool3C->calc();
        else if (what == "objects") s->pool38->calc();
        else if (what == "ring") s->ring40->calc();
        else if (what == "step") s->pool3C->entries.at(int32_t(w[0]))->step();
        else if (what == "object") s->pool38->entries.at(int32_t(w[0]))->calc();
        else if (what == "dark") answer = hex(s->darkFieldWaits() ? 1 : 0);
        else if (what == "held") answer = hex(s->musicHeld() ? 1 : 0);
        else if (what == "wait") answer = hex(machine(w[0])->stepWait() ? 1 : 0);
        else if (what == "next") machine(w[0])->startNext(s->machine2->part64);
        else if (what == "calc") machine(w[0])->calc();
        else if (what == "send128") s->pool38->hook34.call002974F0(floatOf(w[0]));
        else if (what == "send130") s->pool38->hook48.call002975CC(floatOf(w[0]));
        else std::abort();
        answer += " " + after(blocks);
    }
    return true;
}

}  // namespace sound_end_ops

#endif
