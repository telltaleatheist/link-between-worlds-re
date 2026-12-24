// Our side of startup_placed_sound.py's ops: a placed actor's sounds by name. Included by startup_cli.cpp after
// world_sound_ops.h (inside that file's own namespace, so it includes nothing itself).
#ifndef ALBW_TESTS_OBJECTS_PLACED_SOUND_OPS_H
#define ALBW_TESTS_OBJECTS_PLACED_SOUND_OPS_H

namespace placed_sound_ops {

namespace snd = albw::sound;

// A name as startup_placed_sound.py reads it: '*n' is n letters 'a'.
inline std::string textOf(const std::string& spec) {
    if (spec[0] == '*')
        return std::string(std::strtoul(spec.c_str() + 1, nullptr, 16), 'a');
    return musicName(spec);
}

inline bool op(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    if (op != "pskind" && op != "psup" && op != "pspoke" && op != "pscall")
        return false;
    std::stringstream in(text);
    std::string skip, what;
    in >> skip;
    auto number = [&] {
        unsigned long v = 0;
        in >> std::hex >> v;
        return uint32_t(v);
    };
    auto word = [&] {
        std::string w;
        in >> w;
        return textOf(w);
    };
    answer = "-";
    snd::SoundSystem* sys = snd::SoundSystem::sInstance;
    auto actor = [&] { return static_cast<albw::Actor006F64F4*>(gActors[number()].get()); };
    if (op == "pskind") {
        albw::Actor006F64F4* a = actor();
        a->m390[2] = uint8_t(number());
        a->m390[3] = uint8_t(number());
        return true;
    }
    if (op == "psup") {
        const uint32_t id = number();
        gLibrary.userParams[id] = number();
        return true;
    }
    if (op == "pspoke") {
        in >> what;
        const uint32_t i = number(), v = number();
        if (what == "actor") {
            gActors[i]->list3F8.count = int32_t(v);
            return true;
        }
        snd::Entry109994* o = sys->pool38->entries.at(int32_t(i));
        if (what == "count") {
            o->list28.count = int32_t(v);
        } else {
            static snd::Part109994* kept = nullptr;
            if (v == 0)
                kept = o->part;
            o->part = v ? kept : nullptr;
        }
        return true;
    }
    in >> what;
    snd::Part10A464* const rec = &sys->machine1->part78;
    auto record = [&] { return number() ? rec : nullptr; };
    auto object = [&] { return sys->pool38->entries.at(int32_t(number())); };
    auto entry = [&] { return sys->pool3C->entries.at(int32_t(number())); };
    auto holder = [&](uint32_t h) -> snd::SoundHandle* {
        if (h == 0)
            return nullptr;
        return h == 1 ? &sys->machine2->machines.at(0)->handle : &sys->pool3C->entries.at(0)->handle20;
    };
    auto slot = [&](snd::Entry109A64* e) { return slotText(slotOf(sys->pool3C->entries, e)); };
    if (what == "play") {
        albw::Actor006F64F4* a = actor();
        const std::string name = word();
        answer = hex(a->playSound(sead::SafeString(name.c_str()), record()) ? 1 : 0);
    } else if (what == "playf") {
        albw::Actor006F64F4* a = actor();
        const std::string name = word();
        answer = hex(a->playFollowingSound(sead::SafeString(name.c_str()), record()) ? 1 : 0);
    } else if (what == "at") {
        albw::Actor006F64F4* a = actor();
        const std::string name = word();
        float place[3];
        for (float& v : place)
            v = albw_f32_from_bits(number());
        answer = hex(a->playSoundAt(sead::SafeString(name.c_str()), place, record()) ? 1 : 0);
    } else if (what == "step") {
        std::string who;
        in >> who;
        const std::string name = word();
        snd::Part10A464* const kept = record();
        const float rate = albw_f32_from_bits(number());
        albw::GameInput* const was = albw::GameInput::sInstance;
        static auto* const input = static_cast<albw::GameInput*>(std::calloc(1, sizeof(albw::GameInput)));
        albw::GameInput::sInstance = input;
        uint32_t (&state)[4] = input->random.state;
        for (uint32_t& v : state)
            v = number();
        sys->shadowLink = who == "n" ? nullptr : static_cast<albw::Actor006F64F4*>(gActors.at(std::stoul(who, nullptr, 16)).get());
        answer = hex(snd::startStep(*sys, sead::SafeString(name.c_str()), kept, true, rate) ? 1 : 0) + ":";
        sys->shadowLink = nullptr;
        albw::GameInput::sInstance = was;
        for (int i = 0; i < 4; ++i)
            answer += (i ? "," : "") + hex(state[i]);
    } else if (what == "pitch") {
        rec->setPitch(albw_f32_from_bits(number()));
    } else if (what == "player") {
        rec->setPlayer(number());
    } else if (what == "ready") {
        albw::Actor006F64F4* a = actor();
        const std::string name = word();
        static sead::FixedSafeString<64> small;
        static sead::FixedSafeString<0x50000> large;
        char* chars = small.buffer;
        std::size_t size = 64;
        if (name.size() >= 64) {
            chars = large.buffer;
            size = sizeof large.buffer;
        }
        std::memset(chars, 0xCC, size);
        std::memcpy(chars, name.c_str(), name.size() + 1);
        sead::BufferedSafeString buffered =
            name.size() >= 64 ? sead::BufferedSafeString(large) : sead::BufferedSafeString(small);
        buffered.size = name.size() >= 64 ? int32_t(name.size() + 1) : 64;
        bool renamed = false;
        const bool may = a->readySound(buffered, renamed);
        answer = hex(may ? 1 : 0) + ":" + hex(renamed ? 1 : 0) + ":";
        for (int i = 0; i < 64; ++i) {
            char two[3];
            std::snprintf(two, sizeof two, "%02x", uint8_t(chars[i]));
            answer += two;
        }
    } else if (what == "follow") {
        albw::Actor006F64F4* a = actor();
        const std::string name = word(), other = word();
        const bool also = number() != 0;
        answer = hex(a->startFollowingSound(sead::SafeString(name.c_str()), sead::SafeString(other.c_str()), also,
                                            record()) ? 1 : 0);
    } else if (what == "start") {
        snd::Entry109994* o = object();
        const std::string name = word();
        answer = slot(o->startNamed(sead::SafeString(name.c_str())));
    } else if (what == "startat") {
        snd::Entry109994* o = object();
        const std::string name = word();
        snd::SoundHandle* const h = holder(number());
        const bool wants = number() != 0;
        int32_t out = -1;
        snd::Entry109A64* const e = o->startNamed(sead::SafeString(name.c_str()), h, wants ? &out : nullptr);
        answer = slot(e) + ":" + hex(uint32_t(out));
    } else if (what == "plays") {
        snd::Entry109994* o = object();
        const std::string name = word();
        answer = hex(o->playsNamed(sead::SafeString(name.c_str())) ? 1 : 0);
    } else if (what == "stop") {
        snd::Entry109994* o = object();
        const uint32_t id = number();
        o->stopSound(id, int32_t(number()));
    } else if (what == "param") {
        const std::string name = word();
        answer = hex(sys->userParamOf(sead::SafeString(name.c_str())));
    } else if (what == "has") {
        const std::string name = word();
        answer = hex(sys->userParamHasNamed(sead::SafeString(name.c_str()), number()) ? 1 : 0);
    } else if (what == "begin") {
        snd::Entry109A64* e = entry();
        const std::string name = word();
        answer = hex(e->beginNamed(sys->ring40, sead::SafeString(name.c_str())) ? 1 : 0);
    } else if (what == "beginat") {
        snd::Entry109A64* e = entry();
        const std::string name = word();
        answer = hex(e->beginNamed(sys->ring40, sead::SafeString(name.c_str()), holder(1)) ? 1 : 0);
    } else {
        std::abort();
    }
    answer += " H=";
    bool first = true;
    for (const std::unique_ptr<albw::Actor>& a : gActors) {
        if (!a)
            continue;
        const auto* placed = static_cast<const albw::Actor006F64F4*>(a.get());
        answer += (first ? "" : ",") + slotText(slotOf(sys->pool38->entries, placed->sound3F0));
        first = false;
    }
    blocks = soundCmdAfter();
    return true;
}

}  // namespace placed_sound_ops

#endif
