// Our side of startup_world_sound.py's ops: what the world tells the sound. Included by startup_cli.cpp after
// sound_end_ops.h (inside that file's own namespace, so it includes nothing itself).
#ifndef ALBW_TESTS_OBJECTS_WORLD_SOUND_OPS_H
#define ALBW_TESTS_OBJECTS_WORLD_SOUND_OPS_H

namespace world_sound_ops {

namespace snd = albw::sound;
using sound_frame_ops::floatOf;

inline std::string bytesText(std::initializer_list<uint8_t> bytes) {
    std::string out;
    for (uint8_t b : bytes) {
        char two[3];
        std::snprintf(two, sizeof two, "%02x", b);
        out += two;
    }
    return out;
}

inline std::string rampText(const snd::Ramp& r) {
    return bitsText(r.value) + "," + bitsText(r.target) + "," + bitsText(r.step) + "," + hex(r.frames);
}

template <class Ramps>
std::string rampsText(const Ramps& ramps) {
    std::string out;
    for (int32_t i = 0; i < ramps.ptrNum; ++i)
        out += (i ? ";" : "") + rampText(*ramps.at(i));
    return out;
}

inline std::string roomText(const albw::Room& r) {
    const uint16_t half = uint16_t(r.m08);
    return bytesText({uint8_t(r.kind)}) + "." + hex(uint32_t(r.number)) + "." + bytesText({uint8_t(half), uint8_t(half >> 8), r.m0A});
}

inline std::string state() {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (!s)
        return "-";
    std::string out = "s";
    out += s->player ? "1" : "0";
    out += s->shadowLink ? ",1" : ",0";
    for (uint32_t v : s->m60)
        out += "," + hex(v);
    out += ":";
    for (uint8_t b : s->m78)
        out += bytesText({b});
    if (const snd::MusicMachine1* m = s->machine1)
        out += " r" + roomText(m->room24) + "," + roomText(m->room30) + "," + hex(m->m3C) + "," + hex(m->m40);
    if (const snd::Ring106FC4* r = s->ring40)
        out += " g" + bytesText({r->m84, r->m85, r->m86});
    if (s->pool38) {
        out += " o";
        for (int32_t i = 0; i < s->pool38->entries.size(); ++i) {
            const snd::Entry109994* e = s->pool38->entries.at(i);
            out += bytesText({e->m49, e->m4A, e->m4B});
        }
    }
    if (s->part24)
        out += " v" + rampsText(s->part24->volumes);
    if (const snd::Part1064F8* p = s->part34) {
        out += " t" + bytesText({p->mA0, p->mA1, p->mA2}) + "," + bitsText(p->m90[2]) + "," + bitsText(p->m90[3]);
        if (p->part18)
            out += " a" + bitsText(p->part18->m1C) + "," + bytesText({p->part18->m48});
        if (const snd::Params10C5EC* q = p->params) {
            out += " p";
            for (int i = 0; i < 18; ++i)
                out += (i ? "," : "") + bitsText(q->m00[i]);
            out += "," + bitsText(q->m48) + "," + bitsText(q->m4C) + "," + bitsText(q->m50) + "," + hex(q->m54) + "," + bitsText(q->m58) +
                   "," + bitsText(q->m5C) + "," + bytesText({q->m60});
        }
    }
    if (const snd::MusicMachine2* m = s->machine2) {
        if (const snd::SoundPlayer* p = m->player0)
            out += " y" + bitsText(p->m40) + "," + hex(uint32_t(p->m44)) + "," + bitsText(p->m48) + "," + bitsText(p->m4C) + "," +
                   bitsText(p->m50[0]) + "," + bitsText(p->m50[1]);
        out += " m" + rampsText(m->ramps);
        out += " q" + rampsText(m->nodes);
    }
    return out;
}

inline std::string after(std::string& blocks) {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (s && s->part24 && s->part34 && s->pool38 && s->pool3C && s->ring40 && s->machine2 && s->machine1)
        blocks = soundCmdAfter() + " " + sceneSoundAfter();
    return state();
}

inline void put(const std::string& what, const std::vector<uint32_t>& w) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (what == "link") {
        static objtest::MadeMachine part14;
        part14.renew().mBC[4] = uint8_t(w[0]);
        albw::Object0070FB60::sInstance->m14 = &part14.get();
    } else if (what == "rows") {
        static std::vector<albw::MapRow> rows;
        rows.assign(w.size() - 1, albw::MapRow());
        for (std::size_t i = 0; i < rows.size(); ++i)
            rows[i].group = w[i + 1];
        albw::MapKind& kind = const_cast<albw::Object0070C8E0*>(albw::Object0070C8E0::sInstance)->kinds[w[0]];
        kind.m00 = int32_t(rows.size());
        kind.count = uint32_t(rows.size());
        kind.rows = rows.data();
    } else if (what == "load") {
        gLibrary.loads = w[0] != 0;
    } else if (what == "loaded") {
        gLibrary.loadedAlready = w[0] != 0;
    } else if (what == "level") {
        gLibrary.level = int32_t(w[0]);
    } else if (what == "mramps") {
        s->machine2->ramps.ptrNum = int32_t(w[0]);
    } else if (what == "mnodes") {
        s->machine2->nodes.ptrNum = int32_t(w[0]);
    } else if (what == "mnode") {
        s->machine2->nodes.at(int32_t(w[0]))->value = floatOf(w[1]);
    } else if (what == "mramp") {
        s->machine2->ramps.at(int32_t(w[0]))->value = floatOf(w[1]);
    } else if (what == "vramps") {
        s->part24->volumes.ptrNum = int32_t(w[0]);
    } else if (what == "players") {
        s->part24->playerCount = w[0];
    } else if (what == "params") {
        snd::Params10C5EC& p = *s->part34->params;
        for (float& v : p.m00)
            v = floatOf(w[0]);
        p.m48 = p.m4C = p.m50 = p.m58 = p.m5C = floatOf(w[0]);
        p.m54 = w[0];
        p.m60 = 0;
    } else if (what == "far") {
        s->part34->m90[2] = s->part34->m90[3] = floatOf(w[0]);
    } else if (what == "player") {
        snd::SoundPlayer& p = *s->machine2->player0;
        p.m40 = p.m48 = p.m4C = p.m50[0] = p.m50[1] = floatOf(w[0]);
        p.m44 = int32_t(w[0]);
    } else if (what == "ring") {
        s->ring40->m84 = uint8_t(w[0]);
        s->ring40->m85 = uint8_t(w[1]);
        s->ring40->m86 = uint8_t(w[2]);
    } else if (what == "bits") {
        s->machine1->m58[0] = w[0];
        s->machine1->m58[1] = w[1];
    } else if (what == "from") {
        s->machine1->room30.kind = int8_t(w[0]);
    } else if (what == "world") {
        albw::Object00709DF8::sInstance->next.number = int32_t(w[0]);
    } else if (what == "virtual") {
        struct Noted : snd::MusicMachine2 {
            void note() { gCalls.push_back("vh:"); }
        };
        s->machine2->state.execute[1] = static_cast<void (snd::MusicMachine2::*)()>(&Noted::note);
    } else if (what == "logger") {
        static albw::StateTimeline quiet;
        s->machine2->state.timeline = &quiet;
    } else {
        std::abort();
    }
}

inline void null(const std::string& what) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (what == "system") snd::SoundSystem::sInstance = nullptr;
    else if (what == "engine") albw::EngineSingleton::sInstance = nullptr;
    else if (what == "link") albw::Object0070FB60::sInstance = nullptr;
    else if (what == "map") albw::Object0070C8E0::sInstance = nullptr;
    else if (what == "part24") s->part24 = nullptr;
    else if (what == "part34") s->part34 = nullptr;
    else if (what == "pool38") s->pool38 = nullptr;
    else if (what == "pool3c") s->pool3C = nullptr;
    else if (what == "ring") s->ring40 = nullptr;
    else if (what == "machine2") s->machine2 = nullptr;
    else if (what == "machine1") s->machine1 = nullptr;
    else std::abort();
}

// False for any other op.
inline bool op(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    if (op != "swcall" && op != "swput" && op != "swnull")
        return false;
    gLibrary.frameInfo = true;
    std::stringstream in(text);
    std::string what, name;
    in >> what >> what;   // the op itself first
    if (op == "swcall" && (what == "load" || what == "named"))
        in >> name;
    std::vector<uint32_t> w;
    bool next = false;
    for (std::string v; in >> v;) {
        if (v == "next")
            next = true;
        else
            w.push_back(uint32_t(std::stoul(v, nullptr, 16)));
    }
    if (op == "swput") {
        put(what, w);
        return true;
    }
    w.resize(std::max<std::size_t>(w.size(), 6), 0);
    if (op == "swnull") {
        null(what);
        return true;
    }
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    albw::Room room{int8_t(uint8_t(w[0])), int32_t(w[1]), int16_t(uint16_t(w[2])), 1};
    if (next)
        room = albw::Object00709DF8::sInstance->next;
    answer = "-";
    if (what == "kindmade") snd::SoundSystem::kindMade(s, room);
    else if (what == "kindenter") snd::SoundSystem::kindEntered(s);
    else if (what == "kinddrop") snd::SoundSystem::kindDropped(s);
    else if (what == "stagemade") snd::SoundSystem::stageMade(s, room);
    else if (what == "stageenter") snd::SoundSystem::stageEntered(s);
    else if (what == "frame") snd::SoundSystem::worldFrame(s);
    else if (what == "room") snd::SoundSystem::roomAsked(s, room);
    else if (what == "place") snd::SoundSystem::placeAsked(s, room);
    else if (what == "left") snd::SoundSystem::stageLeft(s);
    else if (what == "goeson") answer = hex(s->machine1->musicGoesOn(room) ? 1 : 0);
    else if (what == "load") {
        const std::string full = musicName(name);
        answer = hex(snd::MusicMachine1::loadGroup(sead::SafeString(full.c_str()), int32_t(w[0])) ? 1 : 0);
    } else if (what == "named") {
        const std::string full = musicName(name);
        answer = hex(s->loadNamed(sead::SafeString(full.c_str())) ? 1 : 0);
    } else if (what == "keep") s->keepHeapLevel(int32_t(w[0]));
    else if (what == "plays") answer = hex(s->riddleSoundPlays() ? 1 : 0);
    else if (what == "pool") s->pool3C->stopForPlace(int32_t(w[0]));
    else if (what == "stopplace") s->machine2->stopForPlace(int32_t(w[0]));
    else if (what == "resume") s->machine2->resume65All(int32_t(w[0]));
    else if (what == "kind8") s->machine2->playKind8();
    else if (what == "clear") s->machine2->clearPlayer0();
    else if (what == "music") s->startPlaceMusic(w[0] != 0);
    else if (what == "walked") snd::SoundSystem::walkedOver(s);
    else if (what == "scrolled") s->pool3C->stopForScroll(int32_t(w[0]));
    else if (what == "scrolls") albw::player::gameHost().call2DEFCC(s);
    else if (what == "allows") albw::player::gameHost().call4EA118(s);
    else if (what == "warp") albw::player::gameHost().call2964B8(s->machine2, w[0]);
    else if (what == "halt") albw::player::gameHost().call296098(s->machine2);
    else std::abort();
    answer += " " + after(blocks);
    return true;
}

}  // namespace world_sound_ops

#endif
