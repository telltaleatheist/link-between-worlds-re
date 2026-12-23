// Our side of startup_sound_frame.py's ops: the sound system's work at the start of each sound frame. Included by
// startup_cli.cpp after its test library, whose calls and words it uses (inside that file's own namespace, so it includes nothing itself).
#ifndef ALBW_TESTS_OBJECTS_SOUND_FRAME_OPS_H
#define ALBW_TESTS_OBJECTS_SOUND_FRAME_OPS_H

namespace sound_frame_ops {

namespace snd = albw::sound;

inline float floatOf(uint32_t bits) {
    float v;
    std::memcpy(&v, &bits, 4);
    return v;
}
inline std::string ramp(const snd::Ramp& r) {
    return bitsText(r.value) + "." + bitsText(r.target) + "." + bitsText(r.step) + "." + hex(r.frames);
}

inline std::string state() {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    std::string out = hex(s->m78[11]);
    if (const snd::MusicMachine2* m2 = s->machine2) {
        out += " t" + ramp(m2->root);
        for (int32_t i = 0; i < m2->nodes.size(); ++i)
            out += " " + ramp(*m2->nodes.at(i));
        out += " r";
        for (int32_t i = 0; i < m2->ramps.size() && i < 8; ++i)
            out += (i ? "," : "") + ramp(*m2->ramps.at(i));
        if (m2->player0)
            out += " v" + bitsText(m2->player0->volume);
    }
    if (s->pool48)
        for (int32_t i = 0; i < 4; ++i) {
            const snd::Entry10A4CC* g = s->pool48->entries.at(i);
            out += " g" + hex(uint32_t(i)) + ":";
            for (uint32_t v : {g->m18, g->m1C, g->m20, uint32_t(g->m24), uint32_t(g->m28)})
                out += (v == g->m18 && out.back() == ':' ? "" : ",") + hex(v);
            out += "," + hex(g->m2C) + "," + hex(g->m2E) + "," + hex(g->mA8) + ":";
            for (int k = 0; k < 5; ++k)
                out += (k ? "," : "") + ramp(g->ramps[k]);
        }
    if (s->part34 && s->part34->part18)
        out += " e" + bitsText(s->part34->part18->m1C);
    return out;
}

// The state, and the words and the calls startup_soundcmd.py's after() and scene_after() give while every part is there.
inline std::string after(std::string& blocks) {
    const snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (s->part34 && s->list44 && s->pool48 && s->machine2 && s->machine1)
        blocks = soundCmdAfter() + " " + sceneSoundAfter();
    return state();
}

inline std::string tree(const std::vector<uint32_t>& w) {
    std::vector<std::unique_ptr<snd::Node10B7D8>> nodes;
    for (std::size_t i = 1; i + 2 < w.size(); i += 3) {
        nodes.emplace_back(new snd::Node10B7D8(floatOf(w[i]), uint8_t(w[i + 1])));
        if (w[i + 2] != 0xFFFFFFFFu)
            nodes[w[i + 2]]->addChild(nodes.back().get());
    }
    std::string out;
    for (const auto& n : nodes)
        out += (out.empty() ? "" : " ") + bitsText(n->combined(w[0]));
    for (const auto& n : nodes)
        n->set(1.0f, 2);
    for (int k = 0; k < 3; ++k) {
        nodes[0]->stepAll();
        for (std::size_t i = 0; i < nodes.size(); ++i)
            out += (i ? "," : " ") + ramp(*nodes[i]);
    }
    return out;
}

inline void setEntry(snd::Entry109A64& e, uint32_t off, uint32_t v) {
    switch (off) {
    case 0x34: e.m34 = v; return;
    case 0x38: e.m38 = uint8_t(v); return;
    case 0x3C: e.m3C = int32_t(v); return;
    case 0x40: e.m40 = v; return;
    case 0x44: e.m44 = v; return;
    case 0x48: e.m48 = v; return;
    case 0x4C: e.m4C = v; return;
    case 0x50: e.m50 = v; return;
    case 0x54: e.m54 = int32_t(v); return;
    case 0x58: e.m58 = int32_t(v); return;
    case 0x5C: e.m5C = int32_t(v); return;
    case 0x60: e.m60 = int32_t(v); return;
    case 0x64: e.m64 = v; return;
    case 0x68: e.m68 = v; return;
    case 0x6C: e.m6C = v; return;
    case 0x70: e.m70 = uint8_t(v); return;
    case 0x71: e.m71 = uint8_t(v); return;
    case 0x78: e.m78 = v; return;
    case 0xE0: e.mE0 = int32_t(v); return;
    case 0xE8: e.mE8 = v; return;
    case 0xEC: e.mEC = v; return;
    case 0xF0: e.mF0 = v; return;
    case 0xFC: e.mFC = v; return;
    case 0x100: e.m100 = floatOf(v); return;
    case 0x104: e.m104 = floatOf(v); return;
    case 0x118: e.m118 = floatOf(v); return;
    case 0x134: e.m134 = floatOf(v); return;
    default: break;
    }
    if (off < 0x11C || off > 0x130)
        std::abort();
    e.m11C[(off - 0x11C) / 4] = floatOf(v);
}

inline bool nullOut(const std::string& what, uint32_t n) {
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    if (what == "handle") s->pool3C->entries.at(int32_t(n))->handle = nullptr;
    else if (what == "sound") snd::SoundSystem::sInstance = nullptr;
    else if (what == "map") albw::Object0070C8E0::sInstance = nullptr;
    else if (what == "save") albw::Object0070B728::sInstance = nullptr;
    else if (what == "link14") albw::Object0070FB60::sInstance->m14 = nullptr;
    else if (what == "player0") s->machine2->player0 = nullptr;
    else if (what == "engine") s->part34->part18 = nullptr;
    else if (what == "list34") s->pool48->list34 = nullptr;
    else if (what == "data") s->part24->part140 = nullptr;
    else if (what == "part") s->pool38->entries.at(int32_t(n))->part = nullptr;
    else if (what == "player") s->part24 = nullptr;
    else if (what == "part34") s->part34 = nullptr;
    else if (what == "ring") s->ring40 = nullptr;
    else if (what == "list44") s->list44 = nullptr;
    else if (what == "pool48") s->pool48 = nullptr;
    else if (what == "machine2") s->machine2 = nullptr;
    else if (what == "machine1") s->machine1 = nullptr;
    else return false;
    return true;
}

// False for any other op.
inline bool op(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    static const char* const kOps[] = {"sfent", "sfgrp", "sframp", "sfact", "sfown", "sfjoin", "sfwait", "sfsnd",
                                       "sfview", "sfroom", "sfmeet", "sfput", "sfnull", "sfrun", "sfcall", "sftree", "sfinfo", "sfpos"};
    if (std::find(std::begin(kOps), std::end(kOps), op) == std::end(kOps))
        return false;
    gLibrary.frameInfo = true;
    std::stringstream in(text);
    std::string what, name;
    in >> what;   // the op itself
    if (op == "sfput" || op == "sfnull" || op == "sfcall")
        in >> what;
    if (what == "has")
        in >> name;
    std::vector<uint32_t> w;
    for (std::string v; in >> v;)
        w.push_back(uint32_t(std::stoul(v, nullptr, 16)));
    const std::size_t given = w.size();
    if (op != "sftree" && op != "sfent")
        w.resize(std::max<std::size_t>(given, 7), 0);
    snd::SoundSystem* s = snd::SoundSystem::sInstance;
    auto entry = [&](uint32_t i) { return s->pool3C->entries.at(int32_t(i)); };
    auto group = [&](uint32_t i) { return s->pool48->entries.at(int32_t(i)); };
    if (op == "sfent") {
        for (std::size_t i = 2; i < w.size(); ++i)
            setEntry(*entry(w[0]), w[1] + 4 * uint32_t(i - 2), w[i]);
    } else if (op == "sfgrp") {
        snd::Entry10A4CC* g = group(w[0]);
        const uint32_t v = w[2];
        switch (w[1]) {
        case 0x18: g->m18 = v; break;
        case 0x1C: g->m1C = v; break;
        case 0x20: g->m20 = v; break;
        case 0x24: g->m24 = int32_t(v); break;
        case 0x28: g->m28 = int32_t(v); break;
        case 0x2C: g->m2C = uint16_t(v); break;
        case 0x2E: g->m2E = uint16_t(v); break;
        case 0xA8: g->mA8 = uint8_t(v); break;
        default: std::abort();
        }
    } else if (op == "sframp") {
        group(w[0])->ramps[w[1]].value = floatOf(w[2]);
        group(w[0])->ramps[w[1]].frames = 0;
    } else if (op == "sfact") {
        entry(w[0])->actor = w[1] ? s->ring40 : nullptr;
    } else if (op == "sfown") {
        entry(w[0])->owner = w[1] == 0xFFFFFFFFu ? nullptr : s->pool38->entries.at(int32_t(w[1]));
    } else if (op == "sfjoin") {
        snd::Entry10A4CC* g = group(w[1]);
        g->list08.pushBack(&entry(w[0])->node10);
        if (s->pool48->list24.indexOf(&g->node) < 0) {
            s->pool48->list14.erase(&g->node);
            s->pool48->list24.pushBack(&g->node);
        }
    } else if (op == "sfwait") {
        s->list44->pushBack(&entry(w[0])->node18);
    } else if (op == "sfsnd") {
        snd::LibrarySound& x = *entry(w[0])->handle->sound;
        x.p30 = w[1];
        x.p38 = w[2];
        x.p3C = w[3];
        x.p40 = w[4];
        x.p44 = w[5];
        x.volume = w[6];
    } else if (op == "sfview") {
        alignas(albw::PlayCamera) static uint8_t camera[sizeof(albw::PlayCamera)];   // zeros: only the eye's height is read
        alignas(albw::CameraView) static uint8_t view[sizeof(albw::CameraView)];
        auto* const c = reinterpret_cast<albw::PlayCamera*>(camera);
        c->view = w[0] == 2 ? reinterpret_cast<albw::CameraView*>(view) : nullptr;
        reinterpret_cast<albw::CameraView*>(view)->poseEye[1] = floatOf(w[1]);
        albw::PlayCamera::sInstance = w[0] ? c : nullptr;
    } else if (op == "sfroom") {
        // Zeros read as a stage: only its room's number and the rooms' places are used here.
        alignas(albw::StageObject) static uint8_t zeros[sizeof(albw::StageObject)];
        albw::StageObject* const stage = reinterpret_cast<albw::StageObject*>(zeros);
        albw::Object0070C8E0::sInstance->stage = w[0] == 0xFFFFFFFFu ? nullptr : stage;
        stage->room = int16_t(uint16_t(w[0]));
        if (w[0] == 0x3E || w[0] == 0x3F) {
            albw::Placement& at = stage->rooms[w[0]].entry;
            at.arg3 = uint16_t(w[1]);
            at.arg1 = uint16_t(w[2]);
            at.arg11 = uint16_t(w[3]);
        }
    } else if (op == "sfpos") {
        for (int i = 0; i < 3; ++i)
            s->pool38->entries.at(int32_t(w[0]))->part->part.m68[i] = floatOf(w[1 + i]);
    } else if (op == "sfinfo") {
        gLibrary.info3DRest.ratio = floatOf(w[0]);
        gLibrary.info3DRest.curve = uint8_t(w[1]);
        gLibrary.info3DRest.m09 = uint8_t(w[2]);
    } else if (op == "sfmeet") {
        static TestSave44 other;
        albw::Object0070FB60::sInstance->m14->parts[4] =
            w[0] == 0 ? nullptr : w[0] == 1 ? albw::Object0070B728::sInstance->m44 : static_cast<albw::Object0070B728Part44*>(&other);
    } else if (op == "sfput") {
        if (what == "83") s->m78[11] = uint8_t(w[0]);
        else if (what == "root") s->machine2->root.value = floatOf(w[0]);
        else if (what == "ramps") s->machine2->ramps.ptrNum = int32_t(w[0]);
        else if (what == "tramp") s->machine2->ramps.at(int32_t(w[0]))->value = floatOf(w[1]);
        else if (what == "eramps") entry(w[0])->ramps.ptrNum = int32_t(w[1]);
        else if (what == "waiting") s->list44->count = int32_t(w[0]);
        else if (what == "empty") gLibrary.empty = w[0] != 0;
        else if (what == "plain") gLibrary.plain = w[0] != 0;
        else if (what == "player") {
            static snd::SoundPlayer player;
            player.volume = 1.0f;
            s->machine2->player0 = &player;
        } else if (what == "heard") s->part34->mA2 = uint8_t(w[0]);
        else if (what == "groups") s->pool48->list24.count = int32_t(w[0]);
        else if (what == "sounds") group(w[0])->list08.count = int32_t(w[1]);
        else if (what == "node") {
            snd::Node10B7D8* n = s->machine2->nodes.at(int32_t(w[0]));
            n->step = floatOf(0x3D800000);
            n->frames = 2;
            n->onDone = entry(w[1])->ramps.at(int32_t(w[2]))->onDone;
        } else if (what == "logger") {
            static albw::StateTimeline quiet;
            s->machine1->state.timeline = &quiet;
        } else if (what == "virtual") {
            struct Noted : snd::MusicMachine1 {
                void note() { gCalls.push_back("vh:"); }
            };
            s->machine1->state.execute[1] = static_cast<void (snd::MusicMachine1::*)()>(&Noted::note);
        } else std::abort();
    } else if (op == "sfnull") {
        if (!nullOut(what, w[0]))
            std::abort();
    } else if (op == "sfrun") {
        answer = w[0] ? "" : after(blocks);
        for (uint32_t i = 0; i < w[0]; ++i) {
            snd::SoundSystem::sInstance->startFrame();
            answer += (i ? " / " : "") + after(blocks);
        }
    } else if (op == "sftree") {
        answer = tree(w);
    } else {
        answer = "-";
        if (what == "share") group(w[0])->shareVolume();
        else if (what == "waiting") group(w[0])->startWaiting();
        else if (what == "one") group(w[0])->playAsOne();
        else if (what == "step") group(w[0])->step();
        else if (what == "reset") group(w[0])->reset();
        else if (what == "ready") answer = hex(entry(w[0])->startIfReady() ? 1 : 0);
        else if (what == "start") answer = hex(entry(w[0])->start() ? 1 : 0);
        else if (what == "in") entry(w[0])->startIn(w[1]);
        else if (what == "scale") entry(w[0])->scaleStart(floatOf(w[1]));
        else if (what == "volume") entry(w[0])->scaleVolume(floatOf(w[1]));
        else if (what == "span") entry(w[0])->set120(floatOf(w[1]), int32_t(w[2]));
        else if (what == "aim") group(w[0])->ramps[0].setBySteps(floatOf(w[1]), floatOf(w[2]));
        else if (what == "engine") s->part34->stepEngine();
        else if (what == "has") answer = hex(s->hasItem(sead::SafeString(musicName(name).c_str())) ? 1 : 0);
        else if (what == "ambient") {
            snd::AmbientParam a;
            std::memset(static_cast<void*>(&a), 0, sizeof a);
            s->ambientFor(w[0], *s->pool38->entries.at(int32_t(w[1])), a);
            static_assert(sizeof a == 0x28, "the original's size");
            const uint8_t* bytes = reinterpret_cast<const uint8_t*>(&a);
            answer.clear();
            for (std::size_t i = 0; i < sizeof a; ++i) {
                char two[3];
                std::snprintf(two, sizeof two, "%02x", bytes[i]);
                answer += two;
            }
        } else std::abort();
        answer += " " + after(blocks);
    }
    return true;
}

}  // namespace sound_frame_ops

#endif
