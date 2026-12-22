// The 3D actor's start (0x00408628) and the start's priority with its ambient part, ours, for test_sound_3d.py: one
// case per line on stdin, one line out, in the form the test prints for the original. The engine at the manager's +0x18
// is the game's own (0x002569FC), with an owner, one listener and the game's view as the case has them; it records what
// it was given before it runs. The library is a stand-in, answering the archive's reads from the case and recording the
// set-up; the priority is GameSoundLibrary::startPriority, the code the library runs.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/app/app_framework.h"
#include "game/common/play_camera.h"
#include "game/sdk/ctr_host.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"
#include "platform/audio/game_sound_library.h"
#include "game_tables_env.h"

namespace snd = albw::sound;

namespace {

struct Case {
    uint32_t hold, base, id, m81, m54, mgr, engine, player, found, flags, ratio, curve, m09, user, view, a2, own, mm1c,
        near, unit, after, before, m64;
    uint32_t pos[6];
    uint32_t lpos[3];
};

std::string hex(const void* p, size_t n) {
    std::string s;
    char b[3];
    for (size_t i = 0; i < n; ++i) {
        std::snprintf(b, sizeof b, "%02x", static_cast<const uint8_t*>(p)[i]);
        s += b;
    }
    return s;
}

template <class T>
void put(std::vector<uint8_t>& v, T x) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(&x);
    v.insert(v.end(), p, p + sizeof x);
}

// The 3D parameters as the 3DS lays them out, without the two bytes 0x004088D0 leaves as the stack had them.
std::string argBytes(const snd::Sound3DParam& a) {
    std::vector<uint8_t> v;
    for (float f : a.position) put(v, f);
    for (float f : a.step) put(v, f);
    put(v, a.flags);
    put(v, a.m1C);
    put(v, a.userParam);
    put(v, a.ratio);
    put(v, a.curve);
    put(v, a.m29);
    return hex(v.data(), v.size());
}

std::string paramBytes(const snd::AmbientParam& a) {
    std::vector<uint8_t> v;
    put(v, a.volume);
    put(v, a.pitch);
    put(v, a.pan);
    put(v, a.span);
    put(v, a.send);
    put(v, a.m14);
    put(v, a.filter);
    put(v, a.filterKind);
    put(v, a.priority);
    put(v, a.updated);
    return hex(v.data(), v.size());
}

struct Engine final : snd::Part109D78 {
    Engine(snd::Part1064F8* owner, float* at80) : Part109D78(owner, at80) {}
    bool seen = false;
    uint32_t flags = 0, id = 0;
    const snd::Part10C51C* manager = nullptr;
    const snd::Sound3DParam* arg = nullptr;
    snd::AmbientParam init;
    void updateAmbientParam(const snd::Part10C51C& m, const snd::Sound3DParam& a, uint32_t i, uint32_t f,
                            snd::AmbientParam& out) override {
        seen = true;
        manager = &m;
        arg = &a;
        id = i;
        flags = f;
        init = out;
        Part109D78::updateAmbientParam(m, a, i, f, out);
    }
};

uint64_t gSoundBox[2];
snd::LibrarySound* const kSound = reinterpret_cast<snd::LibrarySound*>(&gSoundBox);   // never read through

struct Library final : snd::NotPortedLibrary {
    const Case* c = nullptr;
    bool reached = false, sent = false;
    uint8_t sentByte = 0;
    const snd::LibrarySound* sentTo = nullptr;
    snd::AmbientInfo ambient;
    bool hadAmbient = false;
    std::string arg;
    int32_t heldBase = 0, ambientPriority = 0, priority = 0;

    uint8_t setupSound(snd::Part10C428&, snd::SoundHandle& handle, uint32_t id, const snd::AmbientInfo* a, bool hold,
                       const snd::SoundStartInfo*) override {
        reached = true;
        hadAmbient = a != nullptr;
        if (a) {
            ambient = *a;
            arg = argBytes(*a->arg);
        }
        priority = albw_audio::GameSoundLibrary::startPriority(int32_t(c->base), hold, a, id, &heldBase,
                                                               &ambientPriority);
        if (c->after)
            handle.sound = kSound;
        return 0;
    }
    bool sound3DInfo(snd::Part10B64C&, uint32_t, snd::Sound3DInfo* out) override {
        if (!c->found)
            return false;
        out->flags = c->flags;
        std::memcpy(&out->ratio, &c->ratio, 4);
        out->curve = uint8_t(c->curve);
        out->m09 = uint8_t(c->m09);
        return true;
    }
    uint32_t soundUserParamOf(snd::Part10B64C&, uint32_t) override { return c->user; }
    // The engine's user parameter, through the sound system (0x00588174).
    bool hasArchive(const snd::Part10CAAC&) override { return true; }
    uint32_t soundUserParam(const snd::Part10CAAC&, uint32_t) override { return c->user; }
    void soundCommand0A(snd::LibrarySound& s, uint8_t v) override {
        sent = true;
        sentTo = &s;
        sentByte = v;
    }
};

}  // namespace

int main() {
    // main's start-up on the SDK's stand-in host: the archive player's constructor allocates from the current heap.
    if (!albw_test::loadGameTablesFromEnv()) {
        std::printf("ALBW_CODE_BIN must name the player's code.bin\n");
        return 2;
    }
    albw::sdk::installHost(albw::sdk::kStandIns);
    albw::runStartUp();
    if (!snd::SoundSystem::sInstance)
        snd::SoundSystem::createInstance(nullptr);
    snd::SoundSystem* system = snd::SoundSystem::sInstance;
    if (!system || !system->part24 || !system->part34) {
        std::printf("no sound system\n");
        return 2;
    }
    snd::Part10CAAC data;
    system->part24->part140 = &data;
    snd::Part1064F8& owner = *system->part34;
    alignas(albw::PlayCamera) static unsigned char camera[sizeof(albw::PlayCamera)];   // only whether there is one is read
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        Case c{};
        uint32_t* w = &c.hold;
        for (int i = 0; i < 23; ++i) in >> std::hex >> w[i];
        for (uint32_t& p : c.pos) in >> std::hex >> p;
        for (uint32_t& p : c.lpos) in >> std::hex >> p;

        Library lib;
        lib.c = &c;
        snd::setSoundLibrary(&lib);
        albw::PlayCamera::sInstance = c.view ? reinterpret_cast<albw::PlayCamera*>(camera) : nullptr;
        owner.mA2 = uint8_t(c.a2);
        owner.m5C[9] = 0.0f;
        owner.m5C[10] = -1.0f;
        owner.m5C[11] = 0.0f;
        Engine engine(&owner, &owner.m5C[9]);
        engine.m1C = 0.0f;
        engine.m20 = 0.25f;
        engine.m24 = 0.25f;
        engine.m48 = uint8_t(c.own);
        snd::Params10C5EC listener;
        for (int i = 0; i < 12; ++i)
            listener.m00[i] = (i % 5 == 0) ? 1.0f : 0.0f;
        for (int i = 0; i < 3; ++i)
            std::memcpy(&listener.m00[12 + i], &c.lpos[i], 4);
        for (int i = 15; i < 18; ++i)
            listener.m00[i] = 0.0f;
        listener.m48 = 6.0f;
        std::memcpy(&listener.m4C, &c.near, 4);
        std::memcpy(&listener.m50, &c.unit, 4);
        snd::Part10C51C manager;
        manager.listenerCount = 1;
        manager.listeners.prev = manager.listeners.next = &listener.link;
        listener.link.prev = listener.link.next = &manager.listeners;
        manager.m1C = c.mm1c;
        manager.angles = c.engine ? &engine : nullptr;
        snd::Part10B64C player(0);
        snd::Part10C484 actor;
        actor.m81 = uint8_t(c.m81);
        actor.m54 = uint8_t(c.m54);
        actor.manager = c.mgr ? &manager : nullptr;
        actor.player = c.player ? &player : nullptr;
        actor.m64 = c.m64;
        std::memcpy(actor.m68, c.pos, sizeof c.pos);
        snd::SoundHandle handle;
        handle.sound = c.before ? kSound : nullptr;
        const uint8_t r = actor.setupSound(lib, handle, c.id, nullptr, c.hold != 0);
        std::printf("r=%x", r);
        if (lib.reached) {
            std::printf(" amb=%d", lib.hadAmbient ? 1 : 0);
            if (lib.hadAmbient) {
                const snd::AmbientInfo& a = lib.ambient;
                std::printf(" m=%s a=%s al=%s sz=%x arg=%s", a.manager == &manager ? "M" : a.manager ? "?" : "0",
                            a.actor == &actor ? "A" : "?",
                            a.allocator == &manager ? "M4" : a.allocator ? "?" : "0", a.argSize, lib.arg.c_str());
            }
            std::printf(" eng=%d", engine.seen ? 1 : 0);
            if (engine.seen)
                std::printf(" ef=%x eid=%x emgr=%s earg=%s init=%s", engine.flags, engine.id,
                            engine.manager == &manager ? "M" : "?", engine.arg == lib.ambient.arg ? "same" : "other",
                            paramBytes(engine.init).c_str());
            std::printf(" hb=%x am=%x pr=%x", uint32_t(lib.heldBase), uint32_t(lib.ambientPriority),
                        uint32_t(lib.priority));
        }
        if (lib.sent)
            std::printf(" c0a=%s:%x", lib.sentTo == kSound ? "S" : "?", lib.sentByte);
        std::printf("\n");
    }
    return 0;
}
