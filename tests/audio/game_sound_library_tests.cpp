// Tests of the game's sound library on the PC (src/platform/audio/game_sound_library) on the player's own sound archive:
// the dump's Jack.bcsar (ALBW_DUMP, read only; nothing from it is kept or printed but what tests/differential/
// test_game_sound_library.py compares) and the game's tables (ALBW_CODE_BIN). Each answer the sound start-up asks for
// (docs/sound.md, "The library on the PC") is checked against the archive itself. Main's start-up runs first, on the
// SDK's stand-in host, so the game's objects the library is handed are made in the game's heaps.
//
//   game_sound_library_tests <test>...   the named tests (all with none); `FAILED file:line: what` for each failure
//   game_sound_library_tests info         the archive's info block body, in hex
//   game_sound_library_tests sounds       ids from stdin (hex, one a line): "<player id> <user parameter>" for each
//   game_sound_library_tests settings     sounds and their sound players' settings from stdin (playerSettings below)
//   game_sound_library_tests kind2        an open from memory, which stops the program (exit 90)
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "../../src/crt/arm_float.h"
#include "../../src/game/app/app_framework.h"
#include "../../src/game/sdk/ctr_host.h"
#include "../../src/game/sead/exp_heap.h"
#include "../../src/game/sound/sound_effects.h"
#include "../../src/game/sound/sound_parts.h"
#include "../../src/platform/audio/game_sound_library.h"
#include "../../src/platform/audio/ctr_wave.h"
#include "../../src/platform/audio/mixer/mixer.h"
#include "../../src/platform/fs/romfs.h"
#include "../native/quiet_faults.h"
#include "../objects/game_tables_env.h"

using namespace albw_audio;
namespace snd = albw::sound;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static const char kPath[] = "rom:/World/Sound/Jack.bcsar";   // the path the game opens (0x00109790)
static albw_fs::RomFs g_rom;
static int g_reads = 0;

// The program's reader (src/app/main.cpp): a "rom:" path from the dump's RomFS.
static bool readGameFile(const std::string& path, std::vector<uint8_t>* out) {
    ++g_reads;
    if (path.compare(0, 4, "rom:") != 0)
        return false;
    auto file = g_rom.open_file(path.substr(4));
    if (!file)
        return false;
    out->resize(size_t(file->size()));
    return file->read_at(0, out->data(), out->size()) == out->size();
}

// The archive opened as the game opens it: kind 1, the holder's path.
struct Opened {
    snd::Part10CAAC data;
    snd::Archive1097A4 holder;
    mixer::Mixer mix;
    int started = 0;
    GameSoundLibrary lib;
    explicit Opened(const char* path = kPath) : lib(readGameFile, &mix, [this] { ++started; }) {
        holder.path.str = path;
        holder.kind = 1;
        lib.openArchive(data, 1, holder, nullptr);
    }
};

// A second reading of the archive, by the reader alone, to check the library's answers against.
static std::vector<uint8_t> g_bytes;
static Csar g_csar;

static void test_gamesound_open() {
    Opened o;
    CHECK(o.lib.open() && o.lib.openError().empty(), "the game's path opens the dump's archive");
    CHECK(o.lib.hasArchive(o.data) && o.lib.archiveAvailable(o.data), "0x0057F260 and 0x00569658 answer an archive");
    const uint32_t group = o.lib.itemId(o.data, "GROUP_STATIC");
    CHECK(group == g_csar.find("GROUP_STATIC"), "GROUP_STATIC's id is the reader's");
    CHECK(item_type(group) == kItemGroup && item_index(group) < g_csar.groups().size(), "and a group of the archive's");
    CHECK(o.lib.itemId(o.data, "GROUP_STATIC_") == 0xFFFFFFFFu, "a name not there has none");
    CHECK(o.lib.itemId(o.data, nullptr) == 0xFFFFFFFFu, "nor does no name");
    CHECK(o.lib.archive().sounds().size() == g_csar.sounds().size() && !g_csar.sounds().empty(),
          "the same sounds as the reader");

    Opened missing("rom:/World/Sound/Nothing.bcsar");
    CHECK(!missing.lib.open() && !missing.lib.openError().empty(), "a path not in the dump: not open, and said why");
    CHECK(!missing.lib.hasArchive(missing.data) && !missing.lib.archiveAvailable(missing.data), "no archive answered");
    Opened other("rom:/World/Sound/../Sound/Jack.bcsar");
    CHECK(!other.lib.open(), "a path the RomFS does not hold as given is not opened");
    Opened host("/World/Sound/Jack.bcsar");
    CHECK(!host.lib.open(), "a path without the rom: archive is not the game's");

    // An archive that is not one: the dump's code.bin is not, so a reader handing it back is refused
    snd::Part10CAAC data;
    snd::Archive1097A4 holder;
    holder.path.str = kPath;
    GameSoundLibrary bad([](const std::string&, std::vector<uint8_t>* out) { out->assign(0x40, 0x5A); return true; },
                         nullptr, nullptr);
    bad.openArchive(data, 3, holder, nullptr);
    CHECK(!bad.open() && !bad.hasArchive(data), "bytes that are not an archive: not open");
    GameSoundLibrary good(readGameFile, nullptr, nullptr);
    good.openArchive(data, 3, holder, nullptr);
    CHECK(good.open(), "kind 3 opens by the path as kind 1 does");
    // the same library opened again: a failed open leaves none, a good one after it leaves no error
    snd::Archive1097A4 none;
    none.path.str = "rom:/none";
    good.openArchive(data, 1, none, nullptr);
    CHECK(!good.open() && !good.hasArchive(data) && !good.openError().empty(), "opened again on a missing path: none");
    good.openArchive(data, 1, holder, nullptr);
    CHECK(good.open() && good.openError().empty(), "and again on the game's: open, the error gone");
}

static void test_gamesound_players() {
    Opened o;
    snd::Part10B64C player(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(player, setup);
    CHECK(g_csar.player_count() > 0 && player.playerCount == g_csar.player_count(), "a sound player for each of the archive's");
    CHECK(player.players != nullptr, "and the table of them (+0x20)");
    bool ones = true;
    for (uint32_t i = 0; i < player.playerCount; ++i)
        ones = ones && player.players[i].volume == 1.0f;
    CHECK(ones, "each at volume 1.0");
    setup.archive = false;
    o.lib.setUpPlayer(player, setup);
    CHECK(player.playerCount == 0 && player.players == nullptr, "with no archive given: none");
    Opened missing("rom:/none");
    setup.archive = true;
    missing.lib.setUpPlayer(player, setup);
    CHECK(player.playerCount == 0 && player.players == nullptr, "with no archive open: none");
}

// The group's size in the heap: its file inside the archive.
static uint64_t groupBytes(uint32_t id) {
    const uint32_t file = g_csar.groups()[item_index(id)].file_id;
    return file < g_csar.files().size() && g_csar.files()[file].kind == CsarFile::Internal ? g_csar.files()[file].size : 0;
}

static void test_gamesound_heap() {
    const uint32_t group = g_csar.find("GROUP_STATIC");
    const uint64_t bytes = groupBytes(group);
    CHECK(bytes > 0, "GROUP_STATIC is a file inside the archive");
    // the prepare's order (0x004EC564): the group loaded, then the heap's level kept
    {
        Opened o;
        snd::Part10B64C player(0);
        o.lib.makeSoundHeap(player, uint32_t(bytes) + 0x10000, nullptr);
        CHECK(player.soundHeap == o.lib.soundHeap(), "the heap kept at the player's +0x144");
        CHECK(!o.lib.dataLoaded(o.data, "GROUP_STATIC"), "a group is not there before it is loaded");
        CHECK(o.lib.loadData(o.data, group), "loading it is answered with true");
        CHECK(o.lib.soundHeap()->loaded() == std::vector<uint32_t>{group} && o.lib.refusedLoads().empty(),
              "GROUP_STATIC loaded");
        CHECK(o.lib.dataLoaded(o.data, "GROUP_STATIC") && !o.lib.dataLoaded(o.data, "GROUP_NONE"),
              "and it is there by its name, a name the archive lacks is not");
        CHECK(o.lib.soundHeap()->used() == bytes, "taking its file's bytes");
        CHECK(o.lib.saveHeapState(player) == 1, "the first level kept is 1 (two sections, less one)");
        // later loads and levels, as 0x004EADBC, 0x004EAC54 and 0x004EB9F4 use them (docs/sound.md)
        const uint32_t bank = (uint32_t(kItemBank) << 24) | 0;
        o.lib.loadData(o.data, bank);
        CHECK(o.lib.saveHeapState(player) == 2, "a second level: 2");
        CHECK(o.lib.soundHeap()->loaded().size() == 2, "the bank loaded after the first level");
        o.lib.loadHeapState(player, 1);
        CHECK(o.lib.soundHeap()->loaded() == std::vector<uint32_t>{group}, "back to level 1: the bank dropped, the group kept");
        CHECK(o.lib.saveHeapState(player) == 2, "and the next level is 2 again");
        o.lib.loadHeapState(player, 2);
        CHECK(o.lib.saveHeapState(player) == 3, "back to the level just kept: the next is one more");
        o.lib.loadHeapState(player, 0);
        CHECK(o.lib.soundHeap()->loaded().empty() && o.lib.soundHeap()->used() == 0, "level 0 empties the heap");
        CHECK(!o.lib.dataLoaded(o.data, "GROUP_STATIC"), "and the group is no longer there by its name");
        CHECK(o.lib.saveHeapState(player) == 1, "and the first level is 1 again");
    }
    // no room, and items the archive does not have
    {
        Opened o;
        snd::Part10B64C player(0);
        o.lib.makeSoundHeap(player, uint32_t(bytes) - 1, nullptr);
        CHECK(!o.lib.loadData(o.data, group), "a load that does not fit is answered with false");
        CHECK(o.lib.soundHeap()->loaded().empty() && o.lib.refusedLoads() == std::vector<uint32_t>{group},
              "a group bigger than the heap is not loaded");
        CHECK(o.lib.saveHeapState(player) == 1, "and the level is still kept");
        o.lib.loadData(o.data, (uint32_t(kItemGroup) << 24) | uint32_t(g_csar.groups().size()));
        o.lib.loadData(o.data, 0x07000000);
        o.lib.loadData(o.data, 0xFFFFFFFF);
        CHECK(o.lib.refusedLoads().size() == 4, "a group past the table, another type and no id are refused");
    }
    {
        Opened o;
        snd::Part10B64C player(0);
        o.lib.makeSoundHeap(player, uint32_t(bytes), nullptr);
        o.lib.loadData(o.data, group);
        CHECK(o.lib.saveHeapState(player) == -1, "a heap the group fills has no room for a level: -1");
    }
    // the size the game passes, 0 (seen on the emulator reference at 0x00495760): all the game's heap can give
    {
        Opened o;
        snd::Part10B64C player(0);
        sead::Heap* root = sead::HeapMgr::sRootHeaps.items[0];
        sead::Heap* audio = sead::ExpHeap::create(0x200000, "test sound heap", root, 1, false);
        CHECK(audio != nullptr, "a game heap for the sound heap");
        if (audio) {
            o.lib.makeSoundHeap(player, 0, audio);
            const uint32_t size = o.lib.soundHeap() ? o.lib.soundHeap()->size() : 0;
            CHECK(size > 0x200000 - 0x200 && size < 0x200000, "a size of 0 takes nearly all of the game's heap");
            CHECK(audio->getMaxAllocatableSize(0x20) < 0x100, "and the game's heap is left with almost nothing");
            o.lib.loadData(o.data, group);
            CHECK(o.lib.refusedLoads().empty() == (bytes <= size) && o.lib.saveHeapState(player) == 1,
                  "GROUP_STATIC loads into it when it fits, and the first level is 1");
            o.lib.makeSoundHeap(player, 0, audio);   // a full game heap: no room for the heap object
            CHECK(player.soundHeap == nullptr && o.lib.soundHeap() == nullptr,
                  "with no room for the heap object, none is made");
            audio->destroy();
        }
    }
    {
        Opened missing("rom:/none");
        snd::Part10B64C player(0);
        missing.lib.makeSoundHeap(player, 0x100000, nullptr);
        CHECK(!missing.lib.loadData(missing.data, group) && !missing.lib.dataLoaded(missing.data, "GROUP_STATIC"),
              "with no archive open a load is answered with false, and nothing is there");
        CHECK(missing.lib.soundHeap()->loaded().empty() && missing.lib.refusedLoads().size() == 1,
              "with no archive open nothing loads");
    }
}

static void test_gamesound_effects() {
    Opened o;
    // the prepare's reverb and delay (0x0025B1B4, docs/sound.md)
    snd::DspReverbParameter r;
    r.earlyMs = 5;
    r.fusedMs = 1200;
    r.preDelayMs = 15;
    r.coloration = 0.5f;
    r.damping = 0.75f;
    r.earlyGain = 0.8f;
    r.fusedGain = 0.9f;
    r.highPass = 0;
    snd::DspDelayParameter d;
    d.delayMs = 260;
    d.feedback = 0.6f;
    d.damping = 0.6f;
    d.surround = 1;
    snd::DspReverb reverb;
    snd::DspDelay delay;
    CHECK(!o.mix.aux_active(0) && !o.mix.aux_active(1), "no effect on either bus before");
    CHECK(o.lib.effectBusFree(0) && o.lib.effectBusFree(1), "both aux buses free before any effect");
    CHECK(o.lib.appendDspReverb(0, reverb, &r), "the reverb taken on bus A");
    CHECK(!o.lib.effectBusFree(0) && o.lib.effectBusFree(1), "bus A no longer free, bus B still");
    o.lib.clearEffect(0, 0);
    CHECK(o.lib.effectBusFree(0), "bus A free once its effect is cleared");
    CHECK(o.lib.appendDspReverb(0, reverb, &r), "and taken again");
    CHECK(o.lib.appendDspDelay(1, delay, &d), "the delay taken on bus B");
    CHECK(o.mix.aux_active(0) && o.mix.aux_active(1), "both buses then run an effect");
    CHECK(!o.lib.appendDspReverb(2, reverb, &r) && !o.lib.appendDspDelay(-1, delay, &d), "no bus but A and B");
    CHECK(!o.lib.appendDspReverb(0, reverb, nullptr), "no parameters given or kept: refused");
    reverb.param = &r;
    CHECK(o.lib.appendDspReverb(1, reverb, nullptr), "the effect's own parameters when none are given");
    snd::DspDelayParameter bad = d;
    bad.feedback = 1.5f;
    CHECK(!o.lib.appendDspDelay(1, delay, &bad), "parameters the SDK refuses are refused");
    r.filterSizes = nullptr;
    CHECK(o.lib.appendDspReverb(0, reverb, &r), "no filter sizes: the SDK's defaults");
    GameSoundLibrary alone(readGameFile, nullptr, nullptr);
    CHECK(alone.appendDspDelay(0, delay, &d) && !alone.appendDspDelay(0, delay, &bad), "with no mixer, the same answers");
    CHECK(!alone.appendDspReverb(2, reverb, &r) && !alone.appendDspDelay(2, delay, &d) &&
              !alone.appendDspReverb(-1, reverb, &r), "and no bus but A and B, the library's own check");
    o.lib.setMasterVolume(0.25f);
    CHECK(o.mix.master_volume() == 0.25f, "the master volume handed to the mixer");
}

static void test_gamesound_system() {
    Opened o;
    snd::SystemParams params;
    CHECK(o.lib.systemWorkSize(params) == GameSoundLibrary::kWorkSize, "the work asked for is the library's own size");
    CHECK(o.lib.userWorkSize(params) == GameSoundLibrary::kWorkSize, "the user work asked for (0x0040854C) is the same size");
    CHECK(!o.lib.systemStarted() && o.started == 0, "not started before");
    o.lib.startSystem(params, nullptr, GameSoundLibrary::kWorkSize);
    CHECK(o.lib.systemStarted() && o.started == 1, "the sound system's start starts the device");
    CHECK(o.lib.sndOutputMode() == 1, "nn::snd's output mode: stereo");
    o.lib.setOutputMode(1);
    CHECK(o.lib.outputMode() == 1, "and nw::snd's set from it");
    CHECK(o.lib.player()->global_variable(0) == 1, "and every sequence's shared variable 0");
    CHECK(o.lib.player()->global_variable(1) == -1, "a variable nothing has written is -1");
    o.lib.writeGlobalVariable(1, 0x18005);
    CHECK(o.lib.player()->global_variable(1) == int16_t(0x8005), "0x004102BC: the low 16 bits");
    o.lib.writeGlobalVariable(16, 7);
    o.lib.writeGlobalVariable(-1, 7);
    CHECK(o.lib.player()->global_variable(15) == -1, "outside 0 to 15 nothing is written");
    o.lib.openArchive(o.data, 1, o.holder, nullptr);
    CHECK(o.lib.player()->global_variable(1) == int16_t(0x8005), "what was written is the new player's too");
    snd::Part10B64C player(0);
    CHECK(o.lib.playerMemSize(player, true) == GameSoundLibrary::kWorkSize &&
              o.lib.streamBufferSize(player, true, 0) == GameSoundLibrary::kWorkSize &&
              o.lib.userAreaSize(player, true, 0x20) == GameSoundLibrary::kWorkSize,
          "the archive player's memory: the library's own size");
    snd::Part10C51C manager;
    CHECK(o.lib.sound3DWorkSize(manager) == GameSoundLibrary::kWorkSize, "the 3D manager's work: the library's own size");
    CHECK(o.lib.startSound3D(manager, nullptr, GameSoundLibrary::kWorkSize), "the 3D manager started with the archive");
    Opened missing("rom:/none");
    CHECK(!missing.lib.startSound3D(manager, nullptr, 0), "and refused without one");
}

// The sound tables from the player's code.bin (ALBW_CODE_BIN), which every sound the player starts needs.
static bool useTables(GameSoundLibrary& lib) {
    const char* path = std::getenv("ALBW_CODE_BIN");
    FILE* file = path ? std::fopen(path, "rb") : nullptr;
    if (!file)
        return false;
    std::vector<uint8_t> code(8u << 20);
    code.resize(std::fread(code.data(), 1, code.size(), file));
    std::fclose(file);
    return lib.setSequenceTablesFromCode(code.data(), code.size());
}

// One logic step as the program makes it (src/app/main.cpp): the library's update, then the DSP frames a 60 Hz step owes
// at 32,728 Hz (3 or 4, counted from the steps taken). The largest sample the frames held.
static int g_step = 0;
static int stepPeak(GameSoundLibrary& lib) {
    lib.update();
    const int64_t before = int64_t(g_step) * 32728 / (60 * kFrameSamples), after = int64_t(g_step + 1) * 32728 / (60 * kFrameSamples);
    ++g_step;
    int peak = 0;
    int16_t lr[2 * kFrameSamples];
    for (int64_t i = before; i < after; ++i) {
        lib.mixFrame(lr);
        for (int16_t x : lr)
            peak = std::max(peak, std::abs(int(x)));
    }
    return peak;
}

// A sound of the archive's of `kind`: a stream with two or three tracks (so a mask can name one it does not have) and a
// looping file, or a wave that does not loop
// and lasts under a second. 0xFFFFFFFF when none.
static uint32_t pickSound(SoundKind kind) {
    for (size_t i = 0; i < g_csar.sounds().size(); ++i) {
        const CsarSound& s = g_csar.sounds()[i];
        if (s.kind != kind || s.volume == 0)
            continue;
        if (kind == SoundKind::Stream) {
            std::vector<uint8_t> bytes;
            WaveInfo w;
            if (s.tracks.size() >= 2 && s.tracks.size() <= 3 && s.file_id < g_csar.files().size() &&
                readGameFile(std::string("rom:/World/Sound/") + g_csar.files()[s.file_id].path, &bytes) &&
                cstm_read(bytes.data(), bytes.size(), &w) == WaveStatus::Ok && w.loop)
                return (uint32_t(kItemSound) << 24) | uint32_t(i);
            continue;
        }
        CsarWaveRef r;
        CsarFileView v;
        WaveInfo w;
        if (g_csar.resolve_wave(s, &r) && g_csar.wave_view(r, &v) && cwav_read(v.data, v.size, &w) == WaveStatus::Ok &&
            !w.loop && w.sample_rate > 0 && w.sample_count > w.sample_rate / 10 && w.sample_count < w.sample_rate &&
            w.encoding == WaveEncoding::DspAdpcm)
            return (uint32_t(kItemSound) << 24) | uint32_t(i);
    }
    return 0xFFFFFFFFu;
}

// An actor set up as the game sets up its own (0x00407880 into 0x0040789C), asking `lib` for its actor players' limits.
static void setUpActor(snd::Part10C428& actor, GameSoundLibrary& lib, snd::Part10B64C& archivePlayer) {
    snd::setSoundLibrary(&lib);
    actor.initialize(&archivePlayer);
    snd::setSoundLibrary(nullptr);
}

// A 3D sound each frame (docs/sound.md, "A 3D sound each frame"): started through a 3D actor, the sound keeps the
// ambient information; each update the actor's place goes to its copy of the 3D parameters, the manager's engine (the
// plain one, 0x00408C50, over one listener) fills its AmbientParam, and command 8 carries it to the voices. A wave of
// the archive's with 3D information for the volume and the pan, looping when one does.
// `steps` logic steps as stepPeak makes them; the largest left and right samples apart.
static void sidePeaks(GameSoundLibrary& lib, int steps, int* left, int* right) {
    *left = *right = 0;
    for (int s = 0; s < steps; ++s) {
        lib.update();
        const int64_t before = int64_t(g_step) * 32728 / (60 * kFrameSamples);
        const int64_t after = int64_t(g_step + 1) * 32728 / (60 * kFrameSamples);
        ++g_step;
        int16_t lr[2 * kFrameSamples];
        for (int64_t i = before; i < after; ++i) {
            lib.mixFrame(lr);
            for (int k = 0; k < kFrameSamples; ++k) {
                *left = std::max(*left, std::abs(int(lr[2 * k])));
                *right = std::max(*right, std::abs(int(lr[2 * k + 1])));
            }
        }
    }
}
static void test_gamesound_3d() {
    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    uint32_t id = 0xFFFFFFFFu;
    bool looped = false;
    for (size_t i = 0; i < g_csar.sounds().size() && !looped; ++i) {
        const CsarSound& s = g_csar.sounds()[i];
        const uint32_t item = (uint32_t(kItemSound) << 24) | uint32_t(i);
        snd::Sound3DInfo info;
        CsarWaveRef r;
        CsarFileView v;
        WaveInfo w;
        if (s.kind != SoundKind::Wave || s.volume == 0 || !o.lib.sound3DInfo(archivePlayer, item, &info) ||
            (info.flags & 5u) != 5u || !g_csar.resolve_wave(s, &r) || !g_csar.wave_view(r, &v) ||
            cwav_read(v.data, v.size, &w) != WaveStatus::Ok || w.encoding != WaveEncoding::DspAdpcm ||
            w.sample_count < w.sample_rate / 2)
            continue;
        if (id == 0xFFFFFFFFu || w.loop)
            id = item;
        looped = w.loop;
    }
    CHECK(id != 0xFFFFFFFFu, "the archive has a wave with 3D information for the volume and the pan");
    const SoundPlayer* p = o.lib.player();
    if (id == 0xFFFFFFFFu || !p)
        return;

    snd::Part10C51C manager;   // the plain engine (gAngles0079D15C)
    snd::Params10C5EC listener;
    const float identity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    std::copy(identity, identity + 12, listener.m00);
    listener.m48 = 6.0f;
    manager.listeners.prev = manager.listeners.next = &listener.link;
    listener.link.prev = listener.link.next = &manager.listeners;
    manager.listenerCount = 1;
    snd::Part10C484 actor;
    snd::setSoundLibrary(&o.lib);
    actor.setUp3D(&archivePlayer, &manager);
    snd::setSoundLibrary(nullptr);
    const float near[3] = {0.5f, 0.0f, 0.0f};
    actor.setPosition(near);
    snd::SoundHandle h;
    CHECK(o.lib.startSound(actor, h, id, nullptr) == 0 && h.attached(), "the 3D sound starts");
    if (!h.attached())
        return;
    const SoundRef ref = o.lib.playerSound(*h.sound);

    // What the engine gives for the actor's place now, from the values the sound starts with (the plain engine sets
    // each value from nothing, so this is what the sound's own update gets).
    auto expected = [&]() {
        snd::Sound3DInfo info;
        o.lib.sound3DInfo(archivePlayer, id, &info);
        snd::Sound3DParam arg;
        for (int i = 0; i < 3; ++i) {
            arg.position[i] = actor.m68[i];
            arg.step[i] = actor.m68[3 + i];
        }
        arg.m1C = actor.m64;
        arg.flags = info.flags;
        arg.ratio = info.ratio;
        arg.m29 = info.m09;
        arg.curve = info.curve == 2 ? 2 : 1;
        arg.userParam = o.lib.soundUserParamOf(archivePlayer, id);
        snd::AmbientParam a = snd::SoundAmbient3D::initialParam();
        manager.updateAmbientParam(arg, id, a);
        return a;
    };
    stepPeak(o.lib);
    const SoundParams* sp = p->params(ref);
    snd::AmbientParam a = expected();
    CHECK(sp && sp->ambient.volume == a.volume && sp->ambient.pan == a.pan && a.volume == 1.0f,
          "near the listener: the engine's volume (1) and pan reach the sound");
    CHECK(p->loudness(ref) == a.volume, "and its loudness");
    CHECK(o.lib.soundPart30(*h.sound, 0x00) == a.volume && o.lib.soundPart30(*h.sound, 0x08) == a.pan,
          "the game reads them back at the sound's +0x30 and +0x38");
    int nearL, nearR;
    sidePeaks(o.lib, 6, &nearL, &nearR);
    const int nearPeak = std::max(nearL, nearR);
    const float far[3] = {-9.0f, 0.0f, 3.0f};
    actor.setPosition(far);
    stepPeak(o.lib);
    a = expected();
    CHECK(sp && sp->ambient.volume == a.volume && a.volume < 1.0f && sp->ambient.pan == a.pan && a.pan != 0.0f,
          "the actor moved away to one side: a lower volume and a pan, the engine's for its new place");
    CHECK(p->loudness(ref) == a.volume, "the loudness follows");
    int farL, farR;
    sidePeaks(o.lib, 6, &farL, &farR);
    CHECK(std::max(farL, farR) < nearPeak, "and the sound is quieter");
    CHECK((a.pan < 0.0f ? farL > 2 * farR : farR > 2 * farL) && std::abs(nearL - nearR) * 4 < nearPeak,
          "and heard on the pan's side, where near the listener both sides were alike");
    actor.m48 = 0.5f;
    stepPeak(o.lib);
    CHECK(sp && sp->ambient.actor_volume == 0.5f && p->loudness(ref) == 0.5f * a.volume,
          "the actor's own volume (+0x48) multiplies the loudness after the engine's");
    actor.m48 = 1.0f;

    snd::Part10C428 plain;
    setUpActor(plain, o.lib, archivePlayer);
    snd::SoundHandle h2;
    CHECK(o.lib.startSound(plain, h2, id, nullptr) == 0 && h2.attached(), "the same sound through a plain actor");
    if (!h2.attached())
        return;
    stepPeak(o.lib);
    const SoundParams* sp2 = p->params(o.lib.playerSound(*h2.sound));
    CHECK(sp2 && sp2->ambient.volume == 1.0f && sp2->ambient.pan == 0.0f && sp2->ambient.filter_kind == -1 &&
              p->loudness(o.lib.playerSound(*h2.sound)) == 1.0f,
          "has no 3D part: its ambient values change nothing");
}

// nw::snd's start, stop, fades and stream track volumes (docs/sound.md, "The library on the PC") through the player, on
// the dump's own sounds: the handles, the ramps' values, the frames a fade-out takes, and the mixed samples.
// The teardown's calls: the archive player's stop (0x0048ED90) and the bus part's (0x0048CEC0, through 0x0048F094).
static void test_gamesound_finish() {
    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    CHECK(!o.lib.playerAvailable(archivePlayer), "before the set-up, nw::snd's archive player holds no archive");
    snd::PlayerSetup setup{};
    o.lib.setUpPlayer(archivePlayer, setup);
    CHECK(!o.lib.playerAvailable(archivePlayer), "set up with no archive: none");
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    CHECK(o.lib.playerAvailable(archivePlayer), "set up with the archive: available");
    snd::Part10C428 actor;
    setUpActor(actor, o.lib, archivePlayer);
    const uint32_t wave = pickSound(SoundKind::Wave), stream = pickSound(SoundKind::Stream);
    CHECK(wave != 0xFFFFFFFFu && stream != 0xFFFFFFFFu, "the archive has a short wave and a looping stream");
    if (wave == 0xFFFFFFFFu || stream == 0xFFFFFFFFu)
        return;
    // the stop's order: every sound player's sounds stopped at once, then nw::snd's archive player finished twice
    snd::SoundHandle a, b;
    CHECK(o.lib.startSound(actor, a, wave, nullptr) == 0 && o.lib.startSound(actor, b, stream, nullptr) == 0 &&
              o.lib.soundsHeld() == 2, "two sounds playing");
    for (uint32_t i = 0; i < archivePlayer.playerCount; ++i)
        o.lib.stopAllSounds(archivePlayer.players[(i + 0x04000000u) & 0x00FFFFFFu], 0);
    CHECK(!a.attached() && !b.attached() && o.lib.soundsHeld() == 0 && o.lib.player()->sounds() == 0,
          "every player's sounds stopped at once");
    o.lib.finishPlayer(archivePlayer);
    CHECK(archivePlayer.playerCount == 0 && archivePlayer.players == nullptr && !o.lib.playerAvailable(archivePlayer),
          "finished: no players and no archive");
    o.lib.finishPlayer(archivePlayer);
    CHECK(archivePlayer.playerCount == 0 && archivePlayer.players == nullptr, "a second finish finds nothing");
    // what still plays when the archive player finishes is stopped by it
    o.lib.setUpPlayer(archivePlayer, setup);
    CHECK(o.lib.startSound(actor, a, stream, nullptr) == 0 && a.attached(), "a stream started again");
    o.lib.finishPlayer(archivePlayer);
    CHECK(!a.attached() && o.lib.soundsHeld() == 0 && o.lib.player()->sounds() == 0, "the finish stops it");

    // the sound heap given back to the game's heap it was made in, memory and object
    sead::Heap* root = sead::HeapMgr::sRootHeaps.items[0];
    sead::Heap* audio = sead::ExpHeap::create(0x100000, "test sound heap", root, 1, false);
    CHECK(audio != nullptr, "a game heap for the sound heap");
    if (audio) {
        const uint32_t free0 = audio->getFreeSize();
        o.lib.makeSoundHeap(archivePlayer, 0x1000, audio);
        CHECK(archivePlayer.soundHeap != nullptr && audio->getFreeSize() < free0 - 0x1000, "made in the game's heap");
        o.lib.releaseSoundHeap(archivePlayer);
        CHECK(audio->getFreeSize() == free0 && o.lib.soundHeap() == nullptr, "given back whole");
        o.lib.makeSoundHeap(archivePlayer, 0, audio);
        CHECK(audio->getMaxAllocatableSize(0x20) < 0x100, "a size of 0: the game's heap taken");
        o.lib.releaseSoundHeap(archivePlayer);
        CHECK(audio->getFreeSize() == free0, "and given back whole");
        audio->destroy();
    }

    // a bus's effect taken off at once
    snd::DspDelayParameter d;
    d.delayMs = 260;
    d.feedback = 0.6f;
    d.damping = 0.6f;
    d.surround = 1;
    snd::DspDelay delay;
    CHECK(o.lib.appendDspDelay(0, delay, &d) && o.lib.appendDspDelay(1, delay, &d), "a delay on both buses");
    o.lib.clearEffect(1, 0);
    CHECK(o.mix.aux_active(0) && !o.mix.aux_active(1), "bus B's cleared, bus A's kept");
    o.lib.clearEffect(2, 0);
    CHECK(o.mix.aux_active(0), "no bus but A and B: nothing");
    o.lib.clearEffect(0, 0);
    CHECK(!o.mix.aux_active(0), "bus A's cleared");
}

static void test_gamesound_play() {
    // nw::snd's MoveValue (0x00111EA8): a straight line, the target once the frames are reached
    Ramp r;
    CHECK(r.value() == 1.0f, "a ramp starts at 1");
    r.move(0.5f, 10);
    for (int i = 0; i < 5; ++i)
        r.step();
    CHECK(r.value() == (0.5f - 1.0f) * 5.0f / 10.0f + 1.0f, "halfway: origin + (target - origin) * count / frames");
    for (int i = 0; i < 20; ++i)
        r.step();
    CHECK(r.count == 10 && r.value() == 0.5f, "and it stops at the target");

    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    snd::Part10C428 actor;
    setUpActor(actor, o.lib, archivePlayer);
    const uint32_t stream = pickSound(SoundKind::Stream), wave = pickSound(SoundKind::Wave);
    CHECK(stream != 0xFFFFFFFFu && wave != 0xFFFFFFFFu, "the archive has a looping stream of tracks and a short wave");
    if (stream == 0xFFFFFFFFu || wave == 0xFFFFFFFFu)
        return;
    const SoundPlayer* p = o.lib.player();
    CHECK(p != nullptr, "the archive player's sounds play through a player of our own");
    if (!p)
        return;

    // a stream started through a handle plays, and its volume moves as the ramp does
    snd::SoundHandle h;
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0 && h.attached(), "a stream starts, its handle holding it");
    CHECK(o.lib.soundId(*h.sound) == stream && o.lib.soundsHeld() == 1 && p->sounds() == 1, "the sound's id; one held");
    int peak = 0;
    for (int i = 0; i < 60; ++i)
        peak = std::max(peak, stepPeak(o.lib));
    CHECK(peak > 64, "a second of it is heard in the mixed samples");
    snd::LibrarySound* first = h.sound;
    const SoundRef ref = o.lib.playerSound(*first);
    o.lib.setVolume(*first, 0.5f, 10);
    for (int i = 0; i < 5; ++i)
        stepPeak(o.lib);
    // the sound's player is the archive's first or another: its volume is 1 until the game sets it
    CHECK(p->loudness(ref) == (0.5f - 1.0f) * 5.0f / 10.0f + 1.0f, "five frames into a ten-frame move to 0.5");
    for (int i = 0; i < 5; ++i)
        stepPeak(o.lib);
    CHECK(p->loudness(ref) == 0.5f, "there after ten");
    o.lib.setVolume(*first, -1.0f, 0);
    stepPeak(o.lib);
    CHECK(p->loudness(ref) == 0.0f, "below 0 is 0");
    int quiet = 0;
    for (int i = 0; i < 3; ++i)
        quiet = std::max(quiet, stepPeak(o.lib));
    CHECK(quiet == 0, "and silent in the mixed samples");
    o.lib.setVolume(*first, 1.0f, 0);

    // the stream's tracks: only those it has move, each on its own ramp
    snd::StreamSoundHandle sh;
    o.lib.attachStream(sh, h);
    CHECK(sh.sound == first, "a stream handle holds the stream");
    snd::StreamSoundHandle sh2;
    o.lib.attachStream(sh2, h);
    CHECK(sh2.sound == first && sh.sound == nullptr, "a second stream handle takes it: the first lets go");
    o.lib.detachStream(sh2);
    CHECK(sh2.sound == nullptr, "let go (0x00409B8C)");
    o.lib.attachStream(sh, h);
    snd::SoundHandle notStream;
    snd::StreamSoundHandle sw;
    CHECK(o.lib.startSound(actor, notStream, wave, nullptr) == 0, "a wave beside it");
    o.lib.attachStream(sw, notStream);
    CHECK(sw.sound == nullptr, "a wave is no stream: the stream handle holds none");
    o.lib.stopSound(*notStream.sound, 0);
    const uint32_t tracks = p->track_mask(ref);
    const size_t n = std::min<size_t>(4, g_csar.sounds()[item_index(stream)].tracks.size());
    CHECK(tracks == (1u << n) - 1u, "its tracks as a mask, from its entry in the archive");
    o.lib.setTrackVolume(*sh.sound, ~tracks, 0.0f, 0);   // track 3 at least, which it does not have
    stepPeak(o.lib);
    bool none = true;
    for (int t = 0; t < 4; ++t)
        none = none && p->track_volume(ref, t) == 1.0f;
    CHECK(none, "a mask of tracks it does not have moves none");
    o.lib.setTrackVolume(*sh.sound, 2, 0.25f, 4);
    for (int i = 0; i < 2; ++i)
        stepPeak(o.lib);
    CHECK(p->track_volume(ref, 1) == (0.25f - 1.0f) * 2.0f / 4.0f + 1.0f && p->track_volume(ref, 0) == 1.0f,
          "track 1 halfway to 0.25, track 0 left alone");
    o.lib.setTrackVolume(*sh.sound, tracks, 0.0f, 0);
    stepPeak(o.lib);
    quiet = 0;
    for (int i = 0; i < 3; ++i)
        quiet = std::max(quiet, stepPeak(o.lib));
    CHECK(quiet == 0, "every track at 0: silent");
    o.lib.setTrackVolume(*sh.sound, tracks, 1.0f, 0);
    peak = 0;
    for (int i = 0; i < 10; ++i)
        peak = std::max(peak, stepPeak(o.lib));
    CHECK(peak > 64, "back to 1: heard again");

    // a stop with a fade: the sound ends on the update its fade reaches 0, and both handles let go then
    o.lib.stopSound(*first, 30);
    for (int i = 0; i < 29; ++i)
        stepPeak(o.lib);
    CHECK(h.sound == first && sh.sound == first && p->loudness(ref) > 0.0f, "held for 29 frames of a 30-frame fade");
    stepPeak(o.lib);
    CHECK(!h.attached() && sh.sound == nullptr && o.lib.soundsHeld() == 0 && p->sounds() == 0, "let go on the 30th");
    CHECK(stepPeak(o.lib) == 0, "and nothing is heard after");

    // a stop partway through a fade: its frames are the new frames times where the fade is (0x001110EC)
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0, "started again");
    o.lib.stopSound(*h.sound, 20);
    for (int i = 0; i < 10; ++i)
        stepPeak(o.lib);
    o.lib.stopSound(*h.sound, 20);   // the fade at 0.5: 10 more frames
    for (int i = 0; i < 9; ++i)
        stepPeak(o.lib);
    CHECK(h.attached(), "held 9 frames into the second stop");
    stepPeak(o.lib);
    CHECK(!h.attached(), "and let go on the 10th");

    // a stop with no fade, and a prepared sound never started, end at once
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0, "started a third time");
    o.lib.stopSound(*h.sound, 0);
    CHECK(!h.attached() && o.lib.soundsHeld() == 0 && p->sounds() == 0, "a stop with no fade lets go at once");
    CHECK(o.lib.prepareSound(actor, h, wave, nullptr) == 0 && h.attached() && p->sounds() == 0,
          "a prepared sound is held but not playing");
    o.lib.stopSound(*h.sound, 30);
    CHECK(!h.attached() && o.lib.soundsHeld() == 0, "stopped before its start: let go at once (0x001110D8)");

    // a wave that does not loop ends on its own, and its handle lets go
    CHECK(o.lib.startSound(actor, h, wave, nullptr) == 0 && h.attached(), "a short wave starts");
    int steps = 0;
    while (h.attached() && steps < 120) {
        stepPeak(o.lib);
        ++steps;
    }
    CHECK(!h.attached() && steps > 3 && steps < 70, "it ends by itself within its second, its handle let go");

    // a held sound: kept while the game holds it each frame, ended two updates after it stops (0x0040DBD8)
    CHECK(o.lib.holdSound(&actor, h, stream) == 0 && h.attached(), "a hold starts the sound");
    for (int i = 0; i < 10; ++i) {
        stepPeak(o.lib);
        o.lib.holdSound(&actor, h, stream);
    }
    CHECK(h.attached() && o.lib.soundsHeld() == 1, "held while the game holds it, the same sound");
    stepPeak(o.lib);
    CHECK(h.attached(), "one update after the last hold: still there (its count run down to 0)");
    stepPeak(o.lib);
    CHECK(!h.attached() && o.lib.soundsHeld() == 0, "the next: let go");

    // the player's sounds stopped together (0x00407AB8), through the sound player its entry names
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0, "started once more");
    const uint32_t onPlayer = item_index(g_csar.sounds()[item_index(stream)].player_id);
    CHECK(onPlayer < archivePlayer.playerCount, "on one of the archive's players");
    if (onPlayer < archivePlayer.playerCount) {
        archivePlayer.players[onPlayer].setVolume(0.5f);
        stepPeak(o.lib);
        CHECK(p->loudness(o.lib.playerSound(*h.sound)) == 0.5f, "the sound player's volume is in its loudness");
        // the player's sounds paused together and let go of (0x00407AF4)
        albw::sound::SoundPlayer &own = archivePlayer.players[onPlayer],
                                 &other = archivePlayer.players[(onPlayer + 1) % archivePlayer.playerCount];
        const auto heard = [&] {
            int most = 0;
            for (int i = 0; i < 10; ++i)
                most = std::max(most, stepPeak(o.lib));
            return most;
        };
        o.lib.pauseAllSounds(other, true, 0);
        CHECK(archivePlayer.playerCount == 1 || heard() > 0, "another player's pause leaves it heard");
        o.lib.pauseAllSounds(own, true, 0);
        stepPeak(o.lib);
        CHECK(heard() == 0 && h.attached(), "its own player's pause silences it, still held");
        o.lib.pauseAllSounds(own, false, 0);
        CHECK(heard() > 0, "and let go of, it is heard again");
        o.lib.stopAllSounds(archivePlayer.players[(onPlayer + 1) % archivePlayer.playerCount], 0);
        CHECK(archivePlayer.playerCount == 1 || h.attached(), "another player's stop leaves it");
        o.lib.stopAllSounds(archivePlayer.players[onPlayer], 0);
        CHECK(!h.attached(), "its own player's stop ends it");
    }

    // refusals: not a sound, and no mixer to play through
    CHECK(o.lib.startSound(actor, h, stream & 0xFFFFFF, nullptr) == 3 && !h.attached(),
          "an id that is not a sound: 3 (0x0040B1A4)");
    snd::Part10CAAC data;
    snd::Archive1097A4 holder;
    holder.path.str = kPath;
    GameSoundLibrary silent(readGameFile, nullptr, nullptr);
    silent.openArchive(data, 1, holder, nullptr);
    CHECK(silent.open() && silent.player() == nullptr && silent.startSound(actor, h, stream, nullptr) == 0xB && !h.attached(),
          "no mixer: the archive opens, a start is refused with 0xB (0x0040A9CC)");
    // a start past the stream's end: refused by the player, so the sound ends at the next update
    snd::SoundStartInfo past;
    past.m00 = 1;
    past.m04 = 2;
    past.m08 = 0x7FFFFFFF;
    CHECK(o.lib.startSound(actor, h, stream, &past) == 0 && h.attached(), "a start offset in samples is taken");
    stepPeak(o.lib);
    CHECK(!h.attached(), "past the end it plays nothing and lets go at the update");
}

// The left and right peaks of one game frame's mixed samples, as stepPeak mixes them.
static void stepPeakLR(GameSoundLibrary& lib, int* left, int* right) {
    lib.update();
    const int64_t before = int64_t(g_step) * 32728 / (60 * kFrameSamples), after = int64_t(g_step + 1) * 32728 / (60 * kFrameSamples);
    ++g_step;
    *left = *right = 0;
    int16_t lr[2 * kFrameSamples];
    for (int64_t i = before; i < after; ++i) {
        lib.mixFrame(lr);
        for (int k = 0; k < kFrameSamples; ++k) {
            *left = std::max(*left, std::abs(int(lr[2 * k])));
            *right = std::max(*right, std::abs(int(lr[2 * k + 1])));
        }
    }
}

static int peakOver(GameSoundLibrary& lib, int frames) {
    int peak = 0;
    for (int i = 0; i < frames; ++i)
        peak = std::max(peak, stepPeak(lib));
    return peak;
}

// The rest of the sound handle's calls (ALBW-196): the pause, the sound's own parameters, a stream's tracks' pans, what a
// stream says about itself and where it is, and the archive's labels and second user parameter.
static void test_gamesound_handle() {
    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    snd::Part10C428 actor;
    setUpActor(actor, o.lib, archivePlayer);
    const uint32_t stream = pickSound(SoundKind::Stream);
    CHECK(stream != 0xFFFFFFFFu, "the archive has a looping stream of tracks");
    const SoundPlayer* p = o.lib.player();
    if (stream == 0xFFFFFFFFu || !p)
        return;
    std::vector<uint8_t> file;
    WaveInfo w;
    const CsarSound& cs = g_csar.sounds()[item_index(stream)];
    CHECK(readGameFile(std::string("rom:/World/Sound/") + g_csar.files()[cs.file_id].path, &file) &&
              cstm_read(file.data(), file.size(), &w) == WaveStatus::Ok,
          "its file read again here");

    // 0x0040DA3C: the pause fades to 0 over its frames, then the voices pause; the resume fades back in
    snd::SoundHandle h;
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0 && h.attached(), "the stream starts");
    CHECK(peakOver(o.lib, 10) > 64, "and is heard");
    const SoundRef ref = o.lib.playerSound(*h.sound);
    CHECK(o.lib.pauseFramesLeft(*h.sound) == 0, "no fade to a pause: no frames of one left");
    o.lib.pauseSound(*h.sound, true, 10);
    CHECK(p->pause_state(ref) == 1 && o.lib.soundPaused(*h.sound), "a pause: fading to it (state 1)");
    CHECK(o.lib.pauseFramesLeft(*h.sound) == 10, "with ten frames of the fade left");
    for (int i = 0; i < 5; ++i)
        stepPeak(o.lib);
    CHECK(p->loudness(ref) == (0.0f - 1.0f) * 5.0f / 10.0f + 1.0f && p->pause_state(ref) == 1,
          "five frames into the ten: the loudness halfway down");
    CHECK(o.lib.pauseFramesLeft(*h.sound) == 5, "and five left");
    o.lib.setVolume(*h.sound, 0.5f, 4);   // set while pausing: its ramp waits
    for (int i = 0; i < 4; ++i)
        stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 1, "nine frames in: still fading");
    stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 2 && p->loudness(ref) == 0.0f, "the tenth: paused (state 2), at 0");
    CHECK(o.lib.pauseFramesLeft(*h.sound) == 0, "none left");
    const int32_t at = o.lib.streamPosition(*h.sound);
    CHECK(peakOver(o.lib, 5) == 0 && o.lib.streamPosition(*h.sound) == at, "paused: silent, and the stream holds its place");
    o.lib.pauseSound(*h.sound, true, 10);
    CHECK(p->pause_state(ref) == 2 && o.lib.soundPaused(*h.sound), "a pause while paused does nothing");
    o.lib.pauseSound(*h.sound, false, 8);
    CHECK(p->pause_state(ref) == 3 && !o.lib.soundPaused(*h.sound), "the resume: fading back (state 3)");
    CHECK(o.lib.pauseFramesLeft(*h.sound) == 8, "its own eight left");
    for (int i = 0; i < 4; ++i)
        stepPeak(o.lib);
    // over 8 frames from 0; the volume's own ramp steps again beside it: 4 of its 4 frames
    CHECK(p->loudness(ref) == ((1.0f - 0.0f) * 4.0f / 8.0f + 0.0f) * 0.5f, "four frames into eight, the volume ramp done");
    CHECK(o.lib.streamPosition(*h.sound) > at, "the stream goes on from where it was");
    for (int i = 0; i < 4; ++i)
        stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 0 && p->loudness(ref) == 0.5f, "the eighth: playing (state 0)");
    o.lib.pauseSound(*h.sound, false, 8);
    CHECK(p->pause_state(ref) == 0 && !o.lib.soundPaused(*h.sound), "a resume while playing does nothing");
    o.lib.setVolume(*h.sound, 1.0f, 0);
    stepPeak(o.lib);
    // a resume partway through the fade: its frames are the frames given times what is left to fade in, at least 1
    o.lib.pauseSound(*h.sound, true, 10);
    for (int i = 0; i < 3; ++i)
        stepPeak(o.lib);
    const float partway = p->loudness(ref);
    o.lib.pauseSound(*h.sound, false, 10);
    const int32_t back = std::max<int32_t>(1, int32_t((1.0f - partway) * 10.0f));
    for (int i = 0; i < back - 1; ++i)
        stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 3, "the resume's frames are (1 - where it is) times 10, truncated: one short");
    stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 0 && p->loudness(ref) == 1.0f, "and playing at the last");
    // a pause with no frames: 1 frame
    o.lib.pauseSound(*h.sound, true, 0);
    CHECK(p->loudness(ref) == 1.0f, "a pause over 0 frames takes 1: still at 1 before the update");
    stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 2, "and paused after it");
    o.lib.pauseSound(*h.sound, false, 0);
    stepPeak(o.lib);
    CHECK(p->pause_state(ref) == 0, "and so does a resume");

    // a stop's fade waits out a pause
    o.lib.stopSound(*h.sound, 4);
    o.lib.pauseSound(*h.sound, true, 1);
    for (int i = 0; i < 10; ++i)
        stepPeak(o.lib);
    CHECK(h.attached(), "stopped and then paused: still held after 10 frames");
    o.lib.pauseSound(*h.sound, false, 1);
    for (int i = 0; i < 4; ++i)
        stepPeak(o.lib);
    CHECK(!h.attached(), "resumed: the fade runs its 4 frames and the sound ends");

    // a held sound's count runs out while paused, but it ends only once it plays again (0x0040DC1C)
    CHECK(o.lib.holdSound(&actor, h, stream) == 0 && h.attached(), "a hold starts it");
    stepPeak(o.lib);
    o.lib.holdSound(&actor, h, stream);
    o.lib.pauseSound(*h.sound, true, 1);
    for (int i = 0; i < 6; ++i)
        stepPeak(o.lib);
    CHECK(h.attached(), "no longer held but paused: kept");
    o.lib.pauseSound(*h.sound, false, 1);
    stepPeak(o.lib);
    CHECK(!h.attached(), "resumed: let go at the next update, its count long at 0");

    // the sound's own parameters, set before and after its start
    CHECK(o.lib.prepareSound(actor, h, stream, nullptr) == 0, "prepared");
    o.lib.setSoundD8(*h.sound, -1.0f);
    o.lib.setSoundDC(*h.sound, 0, 0.25f);
    o.lib.setSoundDC(*h.sound, 1, 0.5f);
    o.lib.setSoundE4(*h.sound, 0.75f);
    o.lib.soundCommand0B(*h.sound, 1);
    o.lib.startPrepared(*h.sound);
    const SoundRef r2 = o.lib.playerSound(*h.sound);
    const SoundParams* sp = p->params(r2);
    CHECK(sp && sp->main_send == -1.0f && sp->fx_send[0] == 0.25f && sp->fx_send[1] == 0.5f && sp->surround_pan == 0.75f &&
              sp->track_byte == 1 && sp->lowpass == 0.0f,
          "what was set on the prepared sound is the started sound's");
    CHECK(peakOver(o.lib, 5) == 0, "the main send taken down by 1: nothing on the main bus");
    o.lib.setSoundD8(*h.sound, 0.0f);
    const int open = peakOver(o.lib, 20);
    CHECK(open > 64, "back to 0: heard");
    o.lib.setSoundD0(*h.sound, -1.0f);
    CHECK(p->params(r2)->lowpass == -1.0f, "the lowpass kept");
    const int low = peakOver(o.lib, 20);
    CHECK(low > 0 && low * 10 < open * 9, "the lowpass taken down by 1: the one-pole filter at its lowest, quieter");
    o.lib.setSoundD0(*h.sound, 0.0f);
    CHECK(peakOver(o.lib, 20) * 4 > open * 3, "back to 0: as loud as before");
    CHECK(o.lib.soundPart30(*h.sound, 8) == 0.0f && o.lib.soundPart30(*h.sound, 0xC) == 0.0f &&
              o.lib.soundPart30(*h.sound, 0) == 1.0f && o.lib.soundPart30(*h.sound, 4) == 1.0f,
          "the ambient parameters as 0x0040D440 sets them: volume and pitch 1, pan and surround pan 0");

    // 0x2C and 0x2D: a pan and surround pan for the tracks in the mask, as far as the stream has tracks
    snd::StreamSoundHandle sh;
    o.lib.attachStream(sh, h);
    const uint32_t tracks = p->track_mask(r2);
    o.lib.streamTrack2C(*sh.sound, 0xF, -1.0f);
    o.lib.streamTrack2D(*sh.sound, 2, 0.5f);
    bool set = true;
    for (int t = 0; t < 4; ++t)
        set = set && p->track_pan(r2, t) == ((tracks >> t & 1) ? -1.0f : 0.0f) &&
              p->track_span(r2, t) == (t == 1 ? 0.5f : 0.0f);
    CHECK(set, "each track the mask and the stream have takes it; the others none");
    int l = 0, rr = 0, lmax = 0, rmax = 0;
    for (int i = 0; i < 20; ++i) {
        stepPeakLR(o.lib, &l, &rr);
        lmax = std::max(lmax, l);
        rmax = std::max(rmax, rr);
    }
    // a stereo track's right channel, moved left by 1, sits in the middle: the right is quieter, not silent
    CHECK(lmax > 64 && rmax * 4 < lmax * 3, "every track panned left by 1: the right far quieter than the left");
    o.lib.streamTrack2C(*sh.sound, 0xF, 1.0f);
    lmax = rmax = 0;
    for (int i = 0; i < 20; ++i) {
        stepPeakLR(o.lib, &l, &rr);
        lmax = std::max(lmax, l);
        rmax = std::max(rmax, rr);
    }
    CHECK(rmax > 64 && lmax * 4 < rmax * 3, "and right by 1: the left far quieter");

    // 0x0056A1A4: what the stream says about itself, its file's
    snd::StreamInfo info;
    CHECK(o.lib.readStreamInfo(sh, info) && info.loop == 1 && info.m04 == w.sample_rate && info.m08 == w.loop_start &&
              info.m0C == w.sample_count,
          "the stream's loop, rate, loop start and end, from its file");
    snd::StreamSoundHandle empty;
    CHECK(!o.lib.readStreamInfo(empty, info), "an empty stream handle: none");
    o.lib.detachStream(sh);
    o.lib.stopSound(*h.sound, 0);

    // the details wait six of the library's updates after the prepare, as the 3DS's header did on the emulator
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0, "started again");
    o.lib.attachStream(sh, h);
    bool waits = true;
    for (int i = 0; i < 6; ++i) {
        waits = waits && !o.lib.readStreamInfo(sh, info);
        o.lib.update();
    }
    CHECK(waits, "none before the sixth update");
    CHECK(o.lib.readStreamInfo(sh, info) && info.loop == 1 && info.m04 == w.sample_rate, "after the sixth: the details");
    o.lib.detachStream(sh);
    o.lib.stopSound(*h.sound, 0);

    // 0x0056A1C0: where the stream is, in samples, from its start offset on
    snd::SoundStartInfo from;
    from.m00 = 1;
    from.m04 = 2;
    from.m08 = int32_t(w.sample_rate);
    CHECK(o.lib.startSound(actor, h, stream, &from) == 0, "started a second into it");
    for (int i = 0; i < 30; ++i)
        stepPeak(o.lib);
    const int32_t pos = o.lib.streamPosition(*h.sound), want = int32_t(w.sample_rate + w.sample_rate / 2);
    CHECK(pos > want - int32_t(w.sample_rate / 15) && pos < want + int32_t(w.sample_rate / 15),
          "half a second later: a second and a half in, within two frames");
    o.lib.stopSound(*h.sound, 0);

    // 0x0056CAD4 and 0x005699DC: the archive's labels, and the second user parameter
    const uint32_t group = g_csar.find("GROUP_STATIC");
    CHECK(o.lib.itemLabel(o.data, group) && std::string(o.lib.itemLabel(o.data, group)) == "GROUP_STATIC",
          "a group's label");
    CHECK(o.lib.itemLabel(o.data, stream) && std::string(o.lib.itemLabel(o.data, stream)) == g_csar.sound_name(item_index(stream)),
          "a sound's label, its name");
    CHECK(o.lib.itemLabel(o.data, 0xFFFFFFFFu) == nullptr && o.lib.itemLabel(o.data, 0x01FFFFFFu) == nullptr,
          "no label for no id, or a sound past the table");
}

// The updates until `h`'s sound ends by itself, `most` at most.
static int updatesUntilEnd(GameSoundLibrary& lib, const snd::SoundHandle& h, int most) {
    int n = 0;
    while (h.attached() && n < most) {
        stepPeak(lib);
        ++n;
    }
    return n;
}

// What the sound's work at the start of a frame asks for: where the volume is, the sound's own pan and pitch, and a
// sequence's tempo.
static void test_gamesound_frame() {
    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    snd::Part10C428 actor;
    setUpActor(actor, o.lib, archivePlayer);
    const uint32_t stream = pickSound(SoundKind::Stream), wave = pickSound(SoundKind::Wave);
    const SoundPlayer* p = o.lib.player();
    CHECK(stream != 0xFFFFFFFFu && wave != 0xFFFFFFFFu && p, "a looping stream, a short wave and the player");
    if (stream == 0xFFFFFFFFu || wave == 0xFFFFFFFFu || !p)
        return;

    // 0x0056A138: where the volume's ramp is, on a sound playing
    snd::SoundHandle h;
    CHECK(o.lib.startSound(actor, h, stream, nullptr) == 0 && h.attached(), "the stream starts");
    CHECK(o.lib.soundVolume(*h.sound) == 1.0f, "at volume 1");
    o.lib.setVolume(*h.sound, 0.5f, 10);
    CHECK(o.lib.soundVolume(*h.sound) == 1.0f, "a move given: still at 1");
    for (int i = 0; i < 5; ++i)
        stepPeak(o.lib);
    CHECK(o.lib.soundVolume(*h.sound) == 0.75f, "halfway through the move");
    for (int i = 0; i < 5; ++i)
        stepPeak(o.lib);
    CHECK(o.lib.soundVolume(*h.sound) == 0.5f, "and there");
    o.lib.setVolume(*h.sound, 1.0f, 0);

    // 0x0040DB44 and 0x0040E1A8: the pan and the pitch
    int left = 0, right = 0;
    o.lib.setSoundC8(*h.sound, -1.0f);
    CHECK(p->params(o.lib.playerSound(*h.sound))->pan == -1.0f, "the pan handed on");
    sidePeaks(o.lib, 2, &left, &right);
    sidePeaks(o.lib, 20, &left, &right);
    CHECK(left > 64 && right * 4 < left * 3, "panned left: the right quieter");
    o.lib.setSoundC8(*h.sound, 1.0f);
    sidePeaks(o.lib, 2, &left, &right);
    sidePeaks(o.lib, 20, &left, &right);
    CHECK(right > 64 && left * 4 < right * 3, "and right: the left quieter");
    o.lib.stopSound(*h.sound, 0);
    CHECK(o.lib.startSound(actor, h, wave, nullptr) == 0, "a wave");
    const int whole = updatesUntilEnd(o.lib, h, 120);
    CHECK(o.lib.startSound(actor, h, wave, nullptr) == 0, "again");
    o.lib.setSoundCC(*h.sound, 0.5f);
    const int half = updatesUntilEnd(o.lib, h, 240);
    CHECK(whole > 6 && half > 2 * whole - 6 && half < 2 * whole + 3, "at half its pitch it lasts twice as long");

    // set on a sound only prepared: kept, and the volume's move begins with the sound
    CHECK(o.lib.prepareSound(actor, h, stream, nullptr) == 0, "prepared");
    CHECK(o.lib.soundVolume(*h.sound) == 1.0f, "a prepared sound's volume is 1");
    o.lib.setVolume(*h.sound, 0.0f, 0);
    CHECK(o.lib.soundVolume(*h.sound) == 0.0f, "one set on it is kept");
    o.lib.setVolume(*h.sound, 0.5f, 4);
    o.lib.setSoundC8(*h.sound, 0.25f);
    o.lib.setSoundCC(*h.sound, 2.0f);
    o.lib.setSequenceTempo(*h.sound, 2.0f);   // no sequence yet: nothing
    o.lib.update();
    CHECK(o.lib.soundVolume(*h.sound) == 0.0f, "its move waits for the start");
    o.lib.startPrepared(*h.sound);
    const SoundRef ref = o.lib.playerSound(*h.sound);
    CHECK(p->params(ref)->pan == 0.25f && p->params(ref)->pitch == 2.0f, "its pan and pitch are the started sound's");
    stepPeak(o.lib);
    stepPeak(o.lib);
    CHECK(o.lib.soundVolume(*h.sound) == 0.25f, "two of its four frames after the start");
    o.lib.setSequenceTempo(*h.sound, 2.0f);   // a stream has none: nothing
    stepPeak(o.lib);
    stepPeak(o.lib);
    CHECK(h.attached() && o.lib.soundVolume(*h.sound) == 0.5f, "and there at the fourth");
    o.lib.setVolume(*h.sound, -1.0f, 0);
    CHECK(o.lib.soundVolume(*h.sound) == 0.0f, "below 0 is 0");
    o.lib.stopSound(*h.sound, 0);
    CHECK(o.lib.prepareSound(actor, h, stream, nullptr) == 0, "prepared again");
    o.lib.setVolume(*h.sound, -1.0f, 0);
    CHECK(o.lib.soundVolume(*h.sound) == 0.0f, "below 0 is 0 before the start too");
    o.lib.stopSound(*h.sound, 0);

    // 0x00410260: a sequence that ends by itself in half a second to two ends sooner at four times the tempo
    bool found = false;
    for (size_t i = 0; i < g_csar.sounds().size() && !found; ++i) {
        const CsarSound& s = g_csar.sounds()[i];
        const uint32_t id = (uint32_t(kItemSound) << 24) | uint32_t(i);
        if (s.kind != SoundKind::Sequence || s.volume == 0 || o.lib.startSound(actor, h, id, nullptr) != 0)
            continue;
        const int once = updatesUntilEnd(o.lib, h, 120);
        if (h.attached())
            o.lib.stopSound(*h.sound, 0);
        if (once < 30 || once >= 120)
            continue;
        if (o.lib.startSound(actor, h, id, nullptr) != 0)
            continue;
        o.lib.setSequenceTempo(*h.sound, 1.0f);
        const int same = updatesUntilEnd(o.lib, h, 120);
        if (same < once - 1 || same > once + 1 || o.lib.startSound(actor, h, id, nullptr) != 0)
            continue;   // one with a part drawn at random
        o.lib.setSequenceTempo(*h.sound, 0.0f);
        const int stopped = updatesUntilEnd(o.lib, h, 120);
        if (h.attached())
            o.lib.stopSound(*h.sound, 0);
        if (stopped < 120)
            continue;   // its notes end by themselves
        CHECK(o.lib.startSound(actor, h, id, nullptr) == 0, "the sequence again");
        o.lib.setSequenceTempo(*h.sound, 4.0f);
        const int fast = updatesUntilEnd(o.lib, h, 120);
        CHECK(fast < once, "at four times the tempo it ends sooner, at none it never does");
        found = true;
    }
    CHECK(found, "the archive has such a sequence");
}

static int dumpInfo() {
    auto u16 = [&](size_t at) { return uint32_t(g_bytes[at] | g_bytes[at + 1] << 8); };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    for (uint32_t i = 0, n = u16(0x10); i < n; ++i) {   // the header's block table from 0x14: {type, pad, offset, size}
        const size_t ref = 0x14 + 0xC * i;
        if (u16(ref) != 0x2001)
            continue;
        const size_t at = u32(ref + 4), size = u32(ref + 8);
        if (at + size > g_bytes.size() || size < 8)
            return 1;
        for (size_t k = at + 8; k < at + size; ++k)
            std::printf("%02x", g_bytes[k]);
        std::printf("\n");
        return 0;
    }
    return 1;
}

static int answerSounds() {
    Opened o;
    if (!o.lib.open())
        return 1;
    std::string line;
    while (std::getline(std::cin, line)) {
        const uint32_t id = uint32_t(std::strtoul(line.c_str(), nullptr, 16));
        const bool sound = item_type(id) == kItemSound && item_index(id) < g_csar.sounds().size();
        std::printf("%x %x %x %x\n", o.lib.soundPlayerId(o.data, id), o.lib.soundUserParam(o.data, id),
                    o.lib.soundUserWord(o.data, id), sound ? unsigned(g_csar.sounds()[item_index(id)].track_byte) : 0u);
    }
    return 0;
}

// Each id from stdin: whether sound3DInfo found 3D information, the four values (the float as its bits), and
// soundUserParamOf's answer.
static int answer3DInfo() {
    Opened o;
    if (!o.lib.open())
        return 1;
    snd::Part10B64C player(0);
    std::string line;
    while (std::getline(std::cin, line)) {
        const uint32_t id = uint32_t(std::strtoul(line.c_str(), nullptr, 16));
        snd::Sound3DInfo i;
        const bool found = o.lib.sound3DInfo(player, id, &i);
        uint32_t ratio;
        std::memcpy(&ratio, &i.ratio, 4);
        std::printf("%x %x %x %x %x %x\n", found ? 1u : 0u, i.flags, ratio, unsigned(i.curve), unsigned(i.m09),
                    o.lib.soundUserParamOf(player, id));
    }
    return 0;
}

// A prepare through the start info: sound player `player`, priority `priority`, actor player `actorPlayer`.
static uint8_t prepareOn(GameSoundLibrary& lib, snd::Part10C428& actor, snd::SoundHandle& h, uint32_t id,
                         uint32_t player, uint32_t priority, uint32_t actorPlayer) {
    snd::SoundStartInfo info;
    info.m00 = 2 | 4 | 8;
    info.m0C[0] = player;
    info.m0C[1] = priority;
    info.m0C[2] = actorPlayer;
    return lib.prepareSound(actor, h, id, &info);
}

// The start's answers and who gives way (docs/sound.md, "Priority and the limits"), on the dump's own players: the
// actor's set-up (0x00407880 into 0x0040789C), an actor not set up (0x10), an actor player past the four (0xE), a full
// sound player (1, or the lowest giving way), a full actor player, a full pool (0xD, or the lowest stopped), a priority
// past a byte that the check and the add read differently (0xFF), and a held sound of priority 0. Then the lists put in
// order each frame: a stream kept lower than it was checked, and a 3D sound gone far, give way.
static void test_gamesound_limits() {
    Opened o;
    CHECK(useTables(o.lib), "the sound tables from code.bin");
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    const uint32_t wave = pickSound(SoundKind::Wave), stream = pickSound(SoundKind::Stream);
    CHECK(wave != 0xFFFFFFFFu && stream != 0xFFFFFFFFu, "the archive has a short wave and a looping stream");
    CHECK(o.lib.playerSlots(6) && o.lib.playerSlots(6)->playable == 1 && o.lib.playerSlots(11) &&
              o.lib.playerSlots(11)->playable == 16 && !o.lib.playerSlots(12),
          "the dump's players: player 6 plays one sound, player 11 sixteen, and there are twelve");
    CHECK(o.lib.pool(SoundKind::Sequence).size == 48 && o.lib.pool(SoundKind::Stream).size == 4 &&
              o.lib.pool(SoundKind::Wave).size == 32,
          "the pools: 48 sequences, 4 streams, 32 waves");
    if (wave == 0xFFFFFFFFu || stream == 0xFFFFFFFFu || !o.lib.playerSlots(11))
        return;

    snd::Part10C428 bare;
    snd::SoundHandle h0;
    CHECK(o.lib.prepareSound(bare, h0, wave, nullptr) == 0x10 && !h0.attached(), "through an actor not set up: 0x10");
    snd::Part10C428 actor;
    setUpActor(actor, o.lib, archivePlayer);
    CHECK(actor.m54 == 1 && actor.m55 == 0 && actor.archive == &archivePlayer && actor.parts[0].m0C == 0x7FFFFFFFu &&
              actor.parts[1].m0C == 1 && actor.parts[2].m0C == 1 && actor.parts[3].m0C == 1,
          "the actor set up: its archive player, actor player 0 with no limit to speak of, 1 to 3 with one sound");
    snd::Part10C428 again;
    setUpActor(again, o.lib, archivePlayer);
    again.parts[1].m0C = 5;
    setUpActor(again, o.lib, archivePlayer);
    CHECK(again.parts[1].m0C == 5, "set up twice: the second does nothing");
    // a sound of priority 0 held: one less, stored as a byte, is 255, so it sits at 127 (docs/discoveries.md)
    uint32_t zero = 0xFFFFFFFFu;
    for (size_t i = 0; i < g_csar.sounds().size() && zero == 0xFFFFFFFFu; ++i)
        if (g_csar.sounds()[i].player_priority == 0 && g_csar.sounds()[i].actor_player == 0)
            zero = (uint32_t(kItemSound) << 24) | uint32_t(i);
    snd::SoundHandle z, y;
    CHECK(zero != 0xFFFFFFFFu, "the archive has a sound of priority 0");
    if (zero != 0xFFFFFFFFu) {
        CHECK(o.lib.prepareSound(actor, y, zero, nullptr) == 0 && o.lib.heldPriority(y) == 0, "started: priority 0");
        CHECK(o.lib.holdSound(&actor, z, zero) == 0 && o.lib.heldPriority(z) == 127, "held: priority 127");
        o.lib.setActorPlayerLimit(actor.parts[0], 0);
        o.lib.setActorPlayerLimit(actor.parts[0], 0x7FFFFFFF);
        CHECK(!y.attached() && !z.attached() && o.lib.soundsHeld() == 0, "both let go with actor player 0's limit cut");
    }
    CHECK(prepareOn(o.lib, actor, h0, wave, 11, 64, 0) == 0 && h0.attached(), "a start");
    CHECK(o.lib.prepareSound(bare, h0, wave, nullptr) == 0x10 && h0.attached(),
          "through an actor not set up the handle keeps its sound");
    snd::SoundHandle h1;
    CHECK(prepareOn(o.lib, actor, h1, wave, 11, 64, 4) == 0xE && !h1.attached(), "actor player 4: 0xE");

    // the sound player that plays one sound: a lower one refused, an equal one takes its place
    snd::SoundHandle a, b, c;
    CHECK(prepareOn(o.lib, actor, a, wave, 6, 64, 0) == 0, "player 6's sound");
    CHECK(prepareOn(o.lib, actor, b, wave, 6, 63, 0) == 1 && a.attached() && !b.attached(), "a lower one: 1");
    CHECK(prepareOn(o.lib, actor, c, wave, 6, 64, 0) == 0 && !a.attached() && c.attached(),
          "an equal one: the first gives way");
    CHECK(o.lib.playerSlots(6)->sounds.size() == 1, "player 6 holds one");
    // a priority past a byte: the check reads 127, the sound keeps 0x3F, the add refuses it
    const size_t held = o.lib.soundsHeld();
    snd::SoundHandle d;
    CHECK(prepareOn(o.lib, actor, d, wave, 6, 0x13F, 0) == 0xFF && !d.attached() && c.attached() &&
              o.lib.soundsHeld() == held,
          "priority 0x13F against 64: 0xFF, and the sound let go");

    // actor player 1 holds one sound
    snd::SoundHandle e, f, g;
    CHECK(prepareOn(o.lib, actor, e, wave, 11, 50, 1) == 0 && actor.parts[1].m00 == 1, "actor player 1's sound");
    CHECK(prepareOn(o.lib, actor, f, wave, 11, 49, 1) == 1 && e.attached(), "a lower one: 1");
    CHECK(prepareOn(o.lib, actor, g, wave, 11, 50, 1) == 0 && !e.attached() && g.attached() &&
              actor.parts[1].m00 == 1,
          "an equal one: the first gives way");
    o.lib.setActorPlayerLimit(actor.parts[1], 0);
    CHECK(!g.attached() && actor.parts[1].m00 == 0, "its limit cut to 0: its sound shut down");
    o.lib.setActorPlayerLimit(actor.parts[1], 1);

    // the stream pool of four
    snd::SoundHandle s[6];
    bool all = true;
    for (int i = 0; i < 4; ++i)
        all = all && prepareOn(o.lib, actor, s[i], stream, 11, 64, 0) == 0;
    CHECK(all && o.lib.pool(SoundKind::Stream).byPriority.size() == 4, "four streams");
    CHECK(prepareOn(o.lib, actor, s[4], stream, 11, 63, 0) == 0xD && !s[4].attached(), "a fifth, lower: 0xD");
    CHECK(prepareOn(o.lib, actor, s[5], stream, 11, 64, 0) == 0 && !s[0].attached() && s[1].attached() &&
              s[5].attached() && o.lib.pool(SoundKind::Stream).byPriority.size() == 4,
          "a fifth, equal: the first stopped");

    // a priority past a byte: checked as 127, kept as 0x1E, so the pool has it last until the frame puts it first
    snd::SoundHandle low, next;
    CHECK(prepareOn(o.lib, actor, low, stream, 11, 0x11E, 0) == 0 && low.attached() && !s[1].attached() &&
              o.lib.heldPriority(low) == 0x1E && o.lib.pool(SoundKind::Stream).byPriority.back() == low.sound,
          "a stream of priority 0x11E: 127 at the start, 30 after, last in the pool");
    o.lib.update();
    CHECK(o.lib.pool(SoundKind::Stream).byPriority.front() == low.sound, "a frame later it is the pool's lowest");
    CHECK(prepareOn(o.lib, actor, next, stream, 11, 64, 0) == 0 && !low.attached() && s[2].attached() && next.attached(),
          "and gives way to the next one");

    // two 3D sounds on a sound player of two: the second goes far away, so it, not the first started, gives way
    uint32_t around = 0xFFFFFFFFu, two = 0;
    snd::Sound3DInfo info;
    for (size_t i = 0; i < g_csar.sounds().size() && around == 0xFFFFFFFFu; ++i) {
        const uint32_t item = (uint32_t(kItemSound) << 24) | uint32_t(i);
        CsarWaveRef r;
        CsarFileView v;
        WaveInfo w;
        if (g_csar.sounds()[i].kind == SoundKind::Wave && o.lib.sound3DInfo(archivePlayer, item, &info) &&
            (info.flags & 2u) && g_csar.resolve_wave(g_csar.sounds()[i], &r) && g_csar.wave_view(r, &v) &&
            cwav_read(v.data, v.size, &w) == WaveStatus::Ok && w.encoding == WaveEncoding::DspAdpcm &&
            w.sample_count >= w.sample_rate / 2)
            around = item;
    }
    while (o.lib.playerSlots(two) && o.lib.playerSlots(two)->playable != 2)
        ++two;
    CHECK(around != 0xFFFFFFFFu && o.lib.playerSlots(two), "a wave whose priority follows its distance, a player of two");
    if (around == 0xFFFFFFFFu || !o.lib.playerSlots(two))
        return;
    snd::Part10C51C manager;
    snd::Params10C5EC listener;
    const float identity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    std::copy(identity, identity + 12, listener.m00);
    listener.m48 = 6.0f;
    manager.listeners.prev = manager.listeners.next = &listener.link;
    listener.link.prev = listener.link.next = &manager.listeners;
    manager.listenerCount = 1;
    manager.m1C = 32;
    snd::Part10C484 at[3];
    snd::SoundHandle on[3];
    const float near[3] = {0.5f, 0.0f, 0.0f}, far[3] = {-9.0f, 0.0f, 3.0f};
    snd::setSoundLibrary(&o.lib);
    for (snd::Part10C484& a3 : at) {
        a3.setUp3D(&archivePlayer, &manager);
        a3.setPosition(near);
    }
    snd::setSoundLibrary(nullptr);
    auto begin = [&](int i) {
        const uint8_t r = prepareOn(o.lib, at[i], on[i], around, two, 64, 0);
        if (r == 0)
            o.lib.startPrepared(*on[i].sound);
        return r;
    };
    CHECK(begin(0) == 0 && begin(1) == 0 && o.lib.heldPriority(on[0]) == o.lib.heldPriority(on[1]), "two near ones, alike");
    o.lib.update();
    CHECK(o.lib.playerSlots(two)->byPriority.front() == on[0].sound, "in the order they started");
    at[1].setPosition(far);
    o.lib.update();
    CHECK(o.lib.heldPriority(on[1]) < o.lib.heldPriority(on[0]) &&
              o.lib.playerSlots(two)->byPriority.front() == on[1].sound &&
              o.lib.playerSlots(two)->sounds.front() == on[0].sound,
          "the second far away: the lowest, though the last started");
    CHECK(begin(2) == 0 && on[0].attached() && !on[1].attached() && on[2].attached(), "a third: the far one gives way");
}

// What the limits read from the archive (docs/sound.md, "Priority and the limits"), for gamesound_limit_info: each sound's
// priority and actor player ("S"), each player's playable count and heap size ("P"), the archive player info ("I").
static int answerLimitInfo() {
    for (size_t i = 0; i < g_csar.sounds().size(); ++i)
        std::printf("S %zx %x %x\n", i, unsigned(g_csar.sounds()[i].player_priority),
                    unsigned(g_csar.sounds()[i].actor_player));
    for (size_t i = 0; i < g_csar.players().size(); ++i)
        std::printf("P %zx %x %x\n", i, g_csar.players()[i].playable, g_csar.players()[i].heap_size);
    const CsarPlayerInfo* info = g_csar.player_info();
    if (!info)
        return 1;
    std::printf("I");
    for (uint16_t v : info->values)
        std::printf(" %x", unsigned(v));
    std::printf("\n");
    return 0;
}

// Sounds started through the library and its sound players changed by lines on stdin, for test_game_sound_library.py's
// gamesound_player_settings: numbers in hex, floats as their bits. Nothing is mixed.
//   s <kind 1 stream, 2 wave> <player, or ffffffff for its own>   a sound started; answers its player, its volume byte, its
//                              send bytes, and for each voice its track's ten bytes and its place on the track
//   p <player> <volume> <+40> <+44> <+48> <+4C> <+50> <+54>       a sound player's settings
//   o <sound> <+C8> <+D0> <+D8> <+DC> <+E0> <+E4>                 a sound's own
//   v <sound> <volume> <frames>, x <sound> <frames>               its volume moved; its stop
//   q <player>                                                    every sound on a sound player stopped at once
//   u                          the library's update; answers, for each sound, '-' once it has ended, else each voice's
//                              volume, twelve gains and two filters as the mixer has them
static int playerSettings() {
    albw_float_mode_set();
    Opened o;
    if (!o.lib.open() || !useTables(o.lib))
        return 1;
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    struct Held {
        snd::Part10C428 actor;
        snd::SoundHandle handle;
        std::vector<int> voices;
    };
    std::vector<std::unique_ptr<Held>> held;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string what;
        in >> what;
        auto word = [&] {
            uint32_t w = 0;
            in >> std::hex >> w;
            return w;
        };
        auto number = [&] {
            const uint32_t w = word();
            float v;
            std::memcpy(&v, &w, 4);
            return v;
        };
        if (what == "s") {
            const uint32_t kind = word(), player = word();
            const uint32_t id = pickSound(kind == 1 ? SoundKind::Stream : SoundKind::Wave);
            if (id == 0xFFFFFFFFu)
                return 1;
            const CsarSound& entry = g_csar.sounds()[item_index(id)];
            bool before[mixer::kVoices];
            for (int v = 0; v < mixer::kVoices; ++v)
                before[v] = o.mix.allocated(v);
            held.emplace_back(new Held());
            Held& h = *held.back();
            setUpActor(h.actor, o.lib, archivePlayer);
            snd::SoundStartInfo info;
            if (player != 0xFFFFFFFFu) {
                info.m00 = 2;
                info.m0C[0] = 0x04000000u | player;
            }
            if (o.lib.startSound(h.actor, h.handle, id, &info) != 0)
                return 1;
            for (int v = 0; v < mixer::kVoices; ++v)
                if (o.mix.allocated(v) && !before[v])
                    h.voices.push_back(v);
            std::printf("%x %x", player != 0xFFFFFFFFu ? player : item_index(entry.player_id), unsigned(entry.volume));
            if (kind == 1) {
                std::printf(" %x %x %x", unsigned(entry.send_main), unsigned(entry.send_a), unsigned(entry.send_b));
                for (size_t c = 0; c < h.voices.size(); ++c)
                    for (const CsarStreamTrack& t : entry.tracks)
                        for (size_t q = 0; q < t.channels.size(); ++q)
                            if (t.channels[q] == c)
                                std::printf(" %x %x %x %x %x %x %x %x %x %x %x", unsigned(t.channels.size()), unsigned(t.volume),
                                            unsigned(t.pan), unsigned(t.span), unsigned(t.send_main), unsigned(t.send_a),
                                            unsigned(t.send_b), unsigned(t.lowpass_freq), unsigned(t.biquad_type),
                                            unsigned(t.biquad_value), unsigned(q));
            } else {
                std::printf(" 7f 0 0");
                for (size_t c = 0; c < h.voices.size(); ++c)
                    std::printf(" %x 7f 40 0 7f 0 0 40 0 0 %x", unsigned(h.voices.size()), unsigned(c));
            }
            std::printf("\n");
        } else if (what == "p") {
            snd::SoundPlayer& p = archivePlayer.players[word()];
            p.setVolume(number());
            p.m40 = number();
            const int32_t kind = int32_t(word());
            p.set44(kind, number());
            p.m4C = number();
            p.set50(0, number());
            p.set50(1, number());
        } else if (what == "o") {
            snd::LibrarySound& s = *held[word()]->handle.sound;
            o.lib.setSoundC8(s, number());
            o.lib.setSoundD0(s, number());
            o.lib.setSoundD8(s, number());
            o.lib.setSoundDC(s, 0, number());
            o.lib.setSoundDC(s, 1, number());
            o.lib.setSoundE4(s, number());
        } else if (what == "v") {
            snd::LibrarySound& s = *held[word()]->handle.sound;
            const float to = number();
            o.lib.setVolume(s, to, int32_t(word()));
        } else if (what == "x") {
            snd::LibrarySound& s = *held[word()]->handle.sound;
            o.lib.stopSound(s, int32_t(word()));
        } else if (what == "q") {
            o.lib.stopAllSounds(archivePlayer.players[word()], 0);
        } else if (what == "u") {
            o.lib.update();
            for (const auto& h : held) {
                if (!h->handle.attached()) {
                    std::printf("- ");
                    continue;
                }
                for (int v : h->voices) {
                    const mixer::Mixer::VoiceState m = o.mix.voice_state(v);
                    auto bits = [](float x) {
                        uint32_t w;
                        std::memcpy(&w, &x, 4);
                        return w;
                    };
                    std::printf("%x,", bits(m.volume));
                    for (float g : m.gains)
                        std::printf("%x,", bits(g));
                    std::printf("%d,%x,%x,%d", m.mono, m.mono ? m.mono_b0 & 0xFFFF : 0, m.mono ? m.mono_a1 & 0xFFFF : 0, m.biquad);
                    for (int16_t q : m.bq)
                        std::printf(",%x", m.biquad ? q & 0xFFFF : 0);
                    std::printf(";");
                }
                std::printf(" ");
            }
            std::printf("\n");
        }
    }
    return 0;
}

// A 3D engine whose every sound takes one ambient priority: made up, so that stops() has a priority to add.
struct FixedPriority : snd::Angles10C4E4 {
    explicit FixedPriority(int32_t p) : value(p) {}
    void updateAmbientParam(const snd::Part10C51C&, const snd::Sound3DParam&, uint32_t, uint32_t,
                            snd::AmbientParam& out) override {
        out.priority = value;
    }
    int32_t value;
};

// Sounds started, stopped, paused and held through the library by lines on stdin, for test_game_sound_library.py's
// gamesound_limits, which does the same with nw::snd's own code. A sound is named by its place among the starts.
//   s <kind 0 sequence, 1 stream, 2 wave> <player> <priority> <ambient 0 none, 1 +20, 2 -20>   prepared and started
//   q <the same>                 prepared only
//   x <sound> <frames>           its stop
//   a <sound> <1 pause, 0 resume> <frames>
//   h <sound> <count>            its auto-stop count
//   u                            the library's update
//   n                            every sound stopped at once
// After each line: a start's answer; the sounds that have ended; players 1, 6 and 11 (their sounds, then by priority);
// the sequence, stream and wave pools; and each live sound's priority, pause state and whether its voices are paused.
static int stops() {
    albw_float_mode_set();
    Opened o;
    if (!o.lib.open() || !useTables(o.lib))
        return 1;
    snd::Part10B64C archivePlayer(0);
    snd::PlayerSetup setup{};
    setup.archive = true;
    o.lib.setUpPlayer(archivePlayer, setup);
    snd::Part10C428 plain;
    setUpActor(plain, o.lib, archivePlayer);
    FixedPriority up(20), down(-20);
    snd::Part10C51C managers[2];
    snd::Part10C484 threeD[2];
    managers[0].angles = &up;
    managers[1].angles = &down;
    snd::setSoundLibrary(&o.lib);
    for (int i = 0; i < 2; ++i)
        threeD[i].setUp3D(&archivePlayer, &managers[i]);
    snd::setSoundLibrary(nullptr);
    struct Held {
        snd::SoundHandle handle;
        snd::LibrarySound* sound = nullptr;
        std::vector<int> voices;
        bool live = false;
    };
    std::vector<std::unique_ptr<Held>> held;
    auto id = [&](const snd::LibrarySound* s) {
        for (size_t i = 0; i < held.size(); ++i)
            if (held[i]->live && held[i]->sound == s)
                return int(i);
        return -1;
    };
    auto list = [&](const std::vector<snd::LibrarySound*>& v) {
        for (const snd::LibrarySound* s : v)
            std::printf(" %d", id(s));
    };
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string what;
        long a = 0, b = 0, c = 0, d = 0;
        in >> what >> a >> b >> c >> d;
        int answer = -1;
        if (what == "s" || what == "q") {
            uint32_t sound = a ? pickSound(a == 1 ? SoundKind::Stream : SoundKind::Wave) : 0xFFFFFFFFu;
            for (size_t i = 0; !a && i < g_csar.sounds().size() && sound == 0xFFFFFFFFu; ++i)
                if (g_csar.sounds()[i].kind == SoundKind::Sequence && g_csar.sounds()[i].volume != 0)
                    sound = (uint32_t(kItemSound) << 24) | uint32_t(i);
            if (sound == 0xFFFFFFFFu)
                return 1;
            bool before[mixer::kVoices];
            for (int v = 0; v < mixer::kVoices; ++v)
                before[v] = o.mix.allocated(v);
            held.emplace_back(new Held());
            Held& h = *held.back();
            snd::Part10C428& actor = d == 0 ? plain : static_cast<snd::Part10C428&>(threeD[d - 1]);
            answer = prepareOn(o.lib, actor, h.handle, sound, uint32_t(b), uint32_t(c), 0);
            if (answer == 0) {
                h.sound = h.handle.sound;
                h.live = true;
                if (what == "s")
                    o.lib.startPrepared(*h.sound);
                for (int v = 0; v < mixer::kVoices; ++v)
                    if (o.mix.allocated(v) && !before[v])
                        h.voices.push_back(v);
            }
        } else if (what == "u") {
            o.lib.update();
        } else if (what == "n") {
            for (const auto& h : held)
                if (h->live && h->handle.attached())
                    o.lib.stopSound(*h->sound, 0);
        } else if (held.at(size_t(a))->live) {
            snd::LibrarySound& s = *held[size_t(a)]->sound;
            if (what == "x")
                o.lib.stopSound(s, int32_t(b));
            else if (what == "a")
                o.lib.pauseSound(s, b != 0, int32_t(c));
            else if (what == "h")
                o.lib.setAutoStop(s, int32_t(b));
        }
        if (answer >= 0)
            std::printf("r %d ", answer);
        std::printf("x");
        for (size_t i = 0; i < held.size(); ++i)
            if (held[i]->live && !held[i]->handle.attached()) {
                held[i]->live = false;
                std::printf(" %zu", i);
            }
        for (uint32_t p : {1u, 6u, 11u}) {
            std::printf(" | %u:", p);
            list(o.lib.playerSlots(p)->sounds);
            std::printf(" ;");
            list(o.lib.playerSlots(p)->byPriority);
        }
        for (SoundKind k : {SoundKind::Sequence, SoundKind::Stream, SoundKind::Wave}) {
            std::printf(" | pool");
            list(o.lib.pool(k).byPriority);
        }
        std::printf(" |");
        for (size_t i = 0; i < held.size(); ++i) {
            Held& h = *held[i];
            if (!h.live)
                continue;
            const SoundRef ref = o.lib.playerSound(*h.sound);
            bool paused = !h.voices.empty();
            for (int v : h.voices)
                paused = paused && o.mix.state(v) == mixer::State::Pause;
            std::printf(" %zu:%d:%u:%d", i, o.lib.heldPriority(h.handle),
                        unsigned(ref ? o.lib.player()->pause_state(ref) : 0), int(paused));
        }
        std::printf("\n");
    }
    return 0;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const char* dump = std::getenv("ALBW_DUMP");
    if (!dump || !*dump || !g_rom.open(dump)) {
        std::printf("ALBW_DUMP must name the player's dump\n");
        return 2;
    }
    if (!albw_test::loadGameTablesFromEnv()) {
        std::printf("ALBW_CODE_BIN must name the player's code.bin\n");
        return 2;
    }
    if (!readGameFile(kPath, &g_bytes) || g_csar.parse(g_bytes.data(), g_bytes.size()) != CsarStatus::Ok) {
        std::printf("the dump's sound archive did not read\n");
        return 2;
    }
    // main's start-up, as the program runs it (on the SDK's stand-in host): the root heaps and the thread manager the
    // archive player's constructor allocates in (its data manager, from the current heap)
    albw::sdk::installHost(albw::sdk::kStandIns);
    albw::runStartUp();
    if (argc > 1 && !std::strcmp(argv[1], "info"))
        return dumpInfo();
    if (argc > 1 && !std::strcmp(argv[1], "sounds"))
        return answerSounds();
    if (argc > 1 && !std::strcmp(argv[1], "limitinfo"))
        return answerLimitInfo();
    if (argc > 1 && !std::strcmp(argv[1], "3dinfo"))
        return answer3DInfo();
    if (argc > 1 && !std::strcmp(argv[1], "settings"))
        return playerSettings();
    if (argc > 1 && !std::strcmp(argv[1], "stops"))
        return stops();
    if (argc > 1 && !std::strcmp(argv[1], "kind2")) {
        snd::Part10CAAC data;
        snd::Archive1097A4 holder;
        GameSoundLibrary lib(readGameFile, nullptr, nullptr);
        lib.openArchive(data, 2, holder, nullptr);
        return 0;
    }
    struct T {
        const char* name;
        void (*fn)();
    };
    static const T tests[] = {
        {"gamesound_open", test_gamesound_open},       {"gamesound_players", test_gamesound_players},
        {"gamesound_heap", test_gamesound_heap},       {"gamesound_effects", test_gamesound_effects},
        {"gamesound_system", test_gamesound_system},   {"gamesound_play", test_gamesound_play},
        {"gamesound_finish", test_gamesound_finish},      {"gamesound_handle", test_gamesound_handle},
        {"gamesound_frame", test_gamesound_frame},     {"gamesound_limits", test_gamesound_limits},   {"gamesound_3d", test_gamesound_3d},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++)
            want = want || !std::strcmp(argv[i], t.name);
        if (!want)
            continue;
        std::printf("test %s\n", t.name);
        t.fn();
    }
    std::printf("game_sound_library_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
