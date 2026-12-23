// A 3D sound frame by frame (docs/sound.md, "A 3D sound each frame"), ours, for test_sound_ambient.py: the set-up's
// copy of the 3D parameters (SoundAmbient3D::setInfo), then each frame the listener and the actor moved, the sound's 3D
// update (SoundAmbient3D::update) and its command 8 (albw_audio::sound_command). One line per run or frame on stdin, in
// hex words: a run's line (first word 0) sets up the engine, the manager, its listeners, the actor and the sound, and
// answers nothing; a frame's line (first word 1) answers the sound's 3D part and its command.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "game/app/app_framework.h"
#include "game/common/play_camera.h"
#include "game/sdk/ctr_host.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"
#include "game_tables_env.h"
#include "../native/quiet_faults.h"
#include "platform/audio/sound_ambient.h"
#include "platform/audio/sound_command.h"

namespace snd = albw::sound;

namespace {

uint32_t gUser = 0;

struct Library final : snd::NotPortedLibrary {
    bool hasArchive(const snd::Part10CAAC&) override { return true; }
    uint32_t soundUserParam(const snd::Part10CAAC&, uint32_t) override { return gUser; }
};

float f(uint32_t w) { return albw_f32_from_bits(w); }
uint32_t b(float x) { return albw_f32_bits(x); }

struct Reader {
    std::istringstream in;
    explicit Reader(const std::string& s) : in(s) {}
    uint32_t next() {
        uint32_t w = 0;
        in >> std::hex >> w;
        return w;
    }
};

albw_audio::Ramp ramp(Reader& r) {
    albw_audio::Ramp m;
    m.origin = f(r.next());
    m.target = f(r.next());
    m.frames = int32_t(r.next());
    m.count = int32_t(r.next());
    return m;
}

struct Run {
    snd::Part10C51C manager;
    std::unique_ptr<snd::Params10C5EC[]> listeners;   // not copyable: their ring links
    uint32_t listenerCount = 0;
    snd::Part10C484 actor;
    snd::SoundAmbient3D sound;
    uint32_t id = 0;
    bool soundActor = false;
};

}  // namespace

int main() {
    albw_float_mode_set();   // the 3DS's float mode: flush to zero, default NaN
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (!albw_test::loadGameTablesFromEnv()) {
        std::printf("ALBW_CODE_BIN must name the player's code.bin\n");
        return 2;
    }
    albw::sdk::installHost(albw::sdk::kStandIns);
    albw::runStartUp();
    Library lib;
    snd::setSoundLibrary(&lib);
    if (!snd::SoundSystem::sInstance)
        snd::SoundSystem::createInstance(nullptr);
    snd::SoundSystem* system = snd::SoundSystem::sInstance;
    if (!system || !system->part24 || !system->part34) {
        std::printf("no sound system\n");
        return 2;
    }
    snd::Part10CAAC data;
    system->part24->part140 = &data;
    snd::Part1064F8& owner = *system->part34;   // its +0x18 is the game's engine, bound to it as on the 3DS
    alignas(albw::PlayCamera) static unsigned char camera[sizeof(albw::PlayCamera)];   // only whether there is one is read
    snd::Angles10C4E4 plain;
    std::unique_ptr<Run> run;

    std::string line;
    while (std::getline(std::cin, line)) {
        Reader r(line);
        if (r.next() == 0) {
            run.reset(new Run());
            const uint32_t kind = r.next();   // 0 the plain engine, 1 the game's, 2 none
            albw::PlayCamera::sInstance = r.next() ? reinterpret_cast<albw::PlayCamera*>(camera) : nullptr;
            owner.mA2 = uint8_t(r.next());
            snd::Part109D78& game = *owner.part18;
            snd::Angles10C4E4& engine = kind == 1 ? static_cast<snd::Angles10C4E4&>(game) : plain;
            engine.a04 = f(r.next());
            engine.a08 = f(r.next());
            engine.a0C = f(r.next());
            engine.a10 = f(r.next());
            game.m1C = f(r.next());
            game.m20 = f(r.next());
            game.m24 = f(r.next());
            game.m40 = f(r.next());
            game.m44 = f(r.next());
            game.m48 = uint8_t(r.next());
            for (int i = 9; i < 12; ++i)
                owner.m5C[i] = f(r.next());
            snd::Part10C51C& manager = run->manager;
            manager.listenerCount = r.next();
            manager.m1C = r.next();
            manager.m20 = f(r.next());
            manager.m24 = f(r.next());
            manager.m28 = int32_t(r.next());
            manager.angles = kind == 2 ? nullptr : &engine;
            run->listenerCount = r.next();
            run->listeners.reset(new snd::Params10C5EC[run->listenerCount]);
            for (uint32_t i = 0; i < run->listenerCount; ++i) {
                snd::Params10C5EC& l = run->listeners[i];
                for (float& v : l.m00)
                    v = f(r.next());
                l.m48 = f(r.next());
                l.m4C = f(r.next());
                l.m50 = f(r.next());
                l.m54 = r.next();
                l.m58 = f(r.next());
                l.m5C = f(r.next());
            }
            // The ring by prev, from the manager: the listeners in order, as the test lays them out on both sides.
            snd::Ring* last = &manager.listeners;
            for (uint32_t i = 0; i < run->listenerCount; ++i) {
                snd::Params10C5EC& l = run->listeners[i];
                last->prev = &l.link;
                l.link.next = last;
                last = &l.link;
            }
            last->prev = &manager.listeners;
            manager.listeners.next = last;
            snd::Part10C484& actor = run->actor;
            actor.m64 = r.next();
            for (float& v : actor.m68)
                v = f(r.next());
            actor.m80 = uint8_t(r.next());
            const uint32_t has = r.next();   // bit 0 the manager, bit 1 the actor, bit 2 the allocator
            snd::Sound3DParam arg;
            snd::AmbientInfo info;
            info.manager = (has & 1) ? &manager : nullptr;
            info.actor = (has & 2) ? &actor : nullptr;
            info.allocator = (has & 4) ? &manager : nullptr;
            info.argSize = r.next();
            for (float& v : arg.position)
                v = f(r.next());
            for (float& v : arg.step)
                v = f(r.next());
            arg.flags = r.next();
            arg.m1C = r.next();
            arg.userParam = r.next();
            arg.ratio = f(r.next());
            const uint32_t curve = r.next();
            arg.curve = uint8_t(curve);
            arg.m29 = uint8_t(curve >> 8);
            info.arg = &arg;
            run->id = r.next();
            run->soundActor = r.next() != 0;
            run->sound.setInfo(info);
            continue;
        }
        Run& u = *run;
        if (u.listenerCount)
            for (int i = 12; i < 18; ++i)
                u.listeners[0].m00[i] = f(r.next());
        float p[3];
        for (float& v : p)
            v = f(r.next());
        u.actor.setPosition(p);
        gUser = r.next();
        u.actor.m48 = f(r.next());
        u.actor.m4C = f(r.next());
        u.actor.m50 = f(r.next());
        albw_audio::PlayerSettings player;
        player.volume = f(r.next());
        const albw_audio::Ramp volume = ramp(r), fade = ramp(r), pause = ramp(r);
        albw_audio::SoundParams own;
        own.lowpass = f(r.next());
        own.main_send = f(r.next());
        own.fx_send[0] = f(r.next());
        own.fx_send[1] = f(r.next());
        own.surround_pan = f(r.next());
        own.pan = f(r.next());
        own.pitch = f(r.next());
        player.lowpass = f(r.next());
        player.biquad_kind = int32_t(r.next());
        player.biquad_value = f(r.next());
        player.main_send = f(r.next());
        player.fx_send[0] = f(r.next());
        player.fx_send[1] = f(r.next());
        own.biquad_kind = int32_t(r.next());
        own.biquad_value = f(r.next());

        snd::SoundAmbient3D& s = u.sound;
        s.update(u.id, u.soundActor ? &u.actor : nullptr);
        own.ambient = albw_audio::ambient_of(s);
        const albw_audio::SoundCommand c =
            albw_audio::sound_command(player, volume.value(), fade.value(), pause.value(), own);

        std::vector<uint32_t> out;
        out.push_back((s.manager ? 1u : 0u) | (s.actor ? 2u : 0u) | (s.allocator ? 4u : 0u) | (s.hasArg ? 8u : 0u));
        out.push_back(s.argSize);
        if (s.hasArg) {
            uint32_t w[11];
            static_assert(sizeof(snd::Sound3DParam) == 0x2C, "the 3D parameters are 0x2C bytes");
            std::memcpy(w, &s.arg, sizeof w);
            w[10] &= 0xFFFF;   // the two bytes after +0x29 are padding
            out.insert(out.end(), w, w + 11);
        }
        uint32_t a[10];
        std::memcpy(a, &s.param, sizeof a);
        out.insert(out.end(), a, a + 10);
        for (float v : {s.actorVolume, s.actorPitch, s.actorPan, c.volume, c.pitch, c.pan, c.span, c.lowpass})
            out.push_back(b(v));
        out.push_back(uint32_t(c.biquad_kind));
        for (float v : {c.biquad_value, c.main_send, c.send[0], c.send[1]})
            out.push_back(b(v));
        for (size_t i = 0; i < out.size(); ++i)
            std::printf("%08x%c", out[i], i + 1 < out.size() ? ' ' : '\n');
        std::fflush(stdout);
    }
    return 0;
}
