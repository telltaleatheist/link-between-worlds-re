// Tests of the game's sound library on the PC (src/platform/audio/game_sound_library) on the player's own sound archive:
// the dump's Jack.bcsar (ALBW_DUMP, read only; nothing from it is kept or printed but what tests/differential/
// test_game_sound_library.py compares) and the game's tables (ALBW_CODE_BIN). Each answer the sound start-up asks for
// (docs/sound.md, "The library on the PC") is checked against the archive itself. Main's start-up runs first, on the
// SDK's stand-in host, so the game's objects the library is handed are made in the game's heaps.
//
//   game_sound_library_tests <test>...   the named tests (all with none); `FAILED file:line: what` for each failure
//   game_sound_library_tests info         the archive's info block body, in hex
//   game_sound_library_tests sounds       ids from stdin (hex, one a line): "<player id> <user parameter>" for each
//   game_sound_library_tests kind2        an open from memory, which stops the program (exit 90)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "../../src/game/app/app_framework.h"
#include "../../src/game/sdk/ctr_host.h"
#include "../../src/game/sead/exp_heap.h"
#include "../../src/game/sound/sound_effects.h"
#include "../../src/game/sound/sound_parts.h"
#include "../../src/platform/audio/game_sound_library.h"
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
        o.lib.loadData(o.data, group);
        CHECK(o.lib.soundHeap()->loaded() == std::vector<uint32_t>{group} && o.lib.refusedLoads().empty(),
              "GROUP_STATIC loaded");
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
        CHECK(o.lib.saveHeapState(player) == 1, "and the first level is 1 again");
    }
    // no room, and items the archive does not have
    {
        Opened o;
        snd::Part10B64C player(0);
        o.lib.makeSoundHeap(player, uint32_t(bytes) - 1, nullptr);
        o.lib.loadData(o.data, group);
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
        missing.lib.loadData(missing.data, group);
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
    CHECK(o.lib.appendDspReverb(0, reverb, &r), "the reverb taken on bus A");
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
    CHECK(!o.lib.systemStarted() && o.started == 0, "not started before");
    o.lib.startSystem(params, nullptr, GameSoundLibrary::kWorkSize);
    CHECK(o.lib.systemStarted() && o.started == 1, "the sound system's start starts the device");
    CHECK(o.lib.sndOutputMode() == 1, "nn::snd's output mode: stereo");
    o.lib.setOutputMode(1);
    CHECK(o.lib.outputMode() == 1, "and nw::snd's set from it");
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
        std::printf("%x %x\n", o.lib.soundPlayerId(o.data, id), o.lib.soundUserParam(o.data, id));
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
        {"gamesound_system", test_gamesound_system},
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
