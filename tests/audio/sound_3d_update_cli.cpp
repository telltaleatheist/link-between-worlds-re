// The 3D engines' update of a sound's AmbientParam (src/game/sound/sound_3d.cpp), ours, for test_sound_3d_update.py:
// one case per line on stdin (hex words, in the order the test writes them), the AmbientParam's ten words out. The
// sound system's user parameter comes from the case, through a stand-in library.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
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

namespace snd = albw::sound;

namespace {

uint32_t gUser = 0;

struct Library final : snd::NotPortedLibrary {
    bool hasArchive(const snd::Part10CAAC&) override { return true; }
    uint32_t soundUserParam(const snd::Part10CAAC&, uint32_t) override { return gUser; }
};

float f(uint32_t w) { return albw_f32_from_bits(w); }

struct Reader {
    std::istringstream in;
    explicit Reader(const std::string& s) : in(s) {}
    uint32_t next() {
        uint32_t w = 0;
        in >> std::hex >> w;
        return w;
    }
};

}  // namespace

int main() {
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

    std::string line;
    while (std::getline(std::cin, line)) {
        Reader r(line);
        const uint32_t kind = r.next();     // 0 0x00408C50, 1 0x002569FC, 2 0x00408FD0 with the game's engine, 3 with
                                            // the plain one, 4 0x00408FD0 with no engine
        const uint32_t flags = r.next();
        const uint32_t id = r.next();
        gUser = r.next();
        albw::PlayCamera::sInstance = r.next() ? reinterpret_cast<albw::PlayCamera*>(camera) : nullptr;
        owner.mA2 = uint8_t(r.next());
        snd::Part109D78& game = *owner.part18;
        snd::Angles10C4E4& engine = (kind == 1 || kind == 2) ? static_cast<snd::Angles10C4E4&>(game) : plain;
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
        snd::Part10C51C manager;
        manager.listenerCount = r.next();
        manager.m1C = r.next();
        manager.m20 = f(r.next());
        manager.m24 = f(r.next());
        manager.m28 = int32_t(r.next());
        manager.angles = kind == 4 ? nullptr : &engine;
        const uint32_t n = r.next();
        std::vector<snd::Params10C5EC> listeners(n);
        for (snd::Params10C5EC& l : listeners) {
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
        for (snd::Params10C5EC& l : listeners) {
            last->prev = &l.link;
            l.link.next = last;
            last = &l.link;
        }
        last->prev = &manager.listeners;
        manager.listeners.next = last;
        snd::Sound3DParam arg;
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
        static_assert(sizeof(snd::AmbientParam) == 40, "the AmbientParam is ten words");
        uint32_t o[10];
        for (uint32_t& w : o)
            w = r.next();
        snd::AmbientParam out;
        std::memcpy(&out, o, sizeof o);

        if (kind == 0 || kind == 1)
            engine.updateAmbientParam(manager, arg, id, flags, out);
        else
            manager.updateAmbientParam(arg, id, out);
        std::memcpy(o, &out, sizeof o);
        for (int i = 0; i < 10; ++i)
            std::printf("%08x%c", o[i], i < 9 ? ' ' : '\n');
        std::fflush(stdout);
    }
    return 0;
}
