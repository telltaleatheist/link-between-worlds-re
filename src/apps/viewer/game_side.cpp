// The game's own code in the viewer (game_side.h).
#include "game_side.h"

#include <memory>
#include <vector>

#include <SDL3/SDL.h>

#include "../../platform/audio/game_sound_library.h"
#include "../../platform/clock/game_clock.h"
#include "../../platform/ctr/ctr_host.h"
#include "../../platform/fs/rom_host.h"
#include "../../platform/fs/romfs.h"
#include "game/app/app_framework.h"
#include "game/common/game_tables.h"
#include "game/common/world_objects.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"
#include "game/sdk/rom_fs.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_system.h"

namespace albw_viewer {

namespace {

struct GameSide {
    std::string dump;
    bool ok = false;
    std::string why;
    albw_fs::RomFs romfs;
    albw_fs::RomHost rom;
    std::unique_ptr<albw_audio::GameSoundLibrary> sound;
    std::unique_ptr<albw_clock::GameClock> clock;
    albw::StartUp made;
    albw::Object0070C8E0 mapdata;
    albw::Object0070B728 save;   // a new file's flags: all clear (docs/viewer.md)
};

GameSide* side() {
    static GameSide* s = new GameSide();   // never destroyed: the game's objects point into it to the end
    return s;
}

bool run(GameSide& g, std::string* why) {
    if (!albw::gameTablesLoaded()) { *why = "code.bin's tables are not loaded"; return false; }
    if (!g.romfs.open(g.dump)) { *why = "the dump's files: " + g.romfs.error(); return false; }
    if (!g.rom.open(g.dump, why)) return false;
    albw::setRomFileSystem(&g.rom);
    // The game's sound library over the dump's archive, with no mixer and no audio device: the game's side only
    // chooses; the viewer's own player plays.
    GameSide* gp = &g;
    g.sound.reset(new albw_audio::GameSoundLibrary(
        [gp](const std::string& path, std::vector<uint8_t>* out) {
            const std::string::size_type colon = path.find(':');
            if (colon == std::string::npos || path.compare(0, colon, "rom") != 0) return false;
            auto file = gp->romfs.open_file(path.substr(colon + 1));
            if (!file) return false;
            out->resize(size_t(file->size()));
            return file->read_at(0, out->data(), out->size()) == out->size();
        },
        nullptr, {}));
    albw::sound::setSoundLibrary(g.sound.get());
    g.clock.reset(new albw_clock::GameClock(albw_clock::ClockConfig(), albw_ctr::startUpTickOrigin(SDL_GetTicksNS())));
    albw_ctr::installHost(g.clock.get());

    // main's start-up (0x00100F68 to the framework's run): the heaps, the resource root and the sound system.
    g.made = albw::runStartUp();
    sead::Heap* root = sead::HeapMgr::sRootHeaps.count > 0 ? sead::HeapMgr::sRootHeaps.items[0] : nullptr;
    albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
    if (!g.made.framework || !root || !sys) { *why = "the game's start-up made no framework or sound system"; return false; }

    // The audio task's prepare (0x004A081C) in the task's own heap: 6 MB (0x00588054) made as the task manager makes
    // a task's heap (0x0049CEC8: an ExpHeap "TaskHeap", from the bottom), here in the first root heap; its parameter
    // the sound system's Links109758, as the root task's prepare presets it (0x004ECB20).
    sead::Heap* audio = sead::ExpHeap::create(0x600000, "TaskHeap", root, 1, false);
    if (!audio) { *why = "no room for the audio task's heap"; return false; }
    {
        sead::ScopedCurrentHeapSetter current(audio);
        albw::sound::AudioMgr::prepareTask(sys->links);
    }

    // Mapdata.byaml read into the game's Mapdata object (0x004AB7F0), with the first root heap current.
    {
        sead::ScopedCurrentHeapSetter current(root);
        g.mapdata.readMapdata();
    }
    albw::Object0070C8E0::sInstance = &g.mapdata;
    albw::Object0070B728::sInstance = &g.save;
    return true;
}

}  // namespace

bool start_game_side(const std::string& dump, std::string* why) {
    GameSide& g = *side();
    if (!g.dump.empty()) {
        if (g.dump != dump) { *why = "the game's side runs over another dump in this process"; return false; }
        *why = g.why;
        return g.ok;
    }
    g.dump = dump;
    g.ok = run(g, &g.why);
    *why = g.why;
    return g.ok;
}

bool game_room(const std::string& stage, albw::Room* out) {
    const albw::Object0070C8E0* map = albw::Object0070C8E0::sInstance;
    if (!map) return false;
    for (int32_t kind = 0; kind < 0x40; kind++) {
        const albw::MapKind& k = map->kinds[kind];
        for (uint32_t i = 0; k.rows && i < k.count; i++)
            if (stage == k.rows[i].name.cstr()) {
                out->kind = int8_t(kind);
                out->number = int32_t(i);
                out->m08 = 0;
                return true;
            }
    }
    return false;
}

std::string game_room_music(const albw::Room& room) {
    sead::FixedSafeString<64> name;   // the buffer 0x004EC4FC gives it (0x00689024)
    sead::BufferedSafeString buffered(name);
    if (!albw::sound::chooseRoomMusic(&buffered, room, 1)) return std::string();
    return name.cstr();
}

}  // namespace albw_viewer
