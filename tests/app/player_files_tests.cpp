// Tests of what the program keeps for the player (src/app/player_files): which folder is used, what is made in it, and
// what the game's three services answer over an empty folder, one with good files and one with damaged ones. The
// scratch folder comes from ALBW_WRITE_DIR (the program refuses to run without one); each test works under it.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "../../src/app/player_files.h"
#include "../../src/game/sdk/cec.h"
#include "../../src/game/sdk/game_coin_library.h"
#include "../../src/game/sdk/save_fs.h"
#include "../native/quiet_faults.h"

namespace fs = std::filesystem;
using albw_app::FolderProblem;
using albw_app::PlayerFiles;
typedef std::map<std::string, std::string> Files;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                           \
    do {                                                            \
        g_checks++;                                                 \
        if (!(cond)) {                                              \
            g_failed++;                                             \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); \
        }                                                           \
    } while (0)

static std::string g_root;

static std::string path(const char* name) { return g_root + "/" + name; }

// Every file under `dir`, by its path from there.
static Files files_in(const std::string& dir) {
    Files out;
    if (!fs::exists(dir)) return out;
    for (const auto& e : fs::recursive_directory_iterator(dir))
        if (e.is_regular_file()) {
            std::ifstream f(e.path(), std::ios::binary);
            out[fs::relative(e.path(), dir).generic_string()] = std::string(std::istreambuf_iterator<char>(f), {});
        }
    return out;
}

static void put(const std::string& file, const std::string& bytes) {
    fs::create_directories(fs::path(file).parent_path());
    std::ofstream(file, std::ios::binary) << bytes;
}

static std::string crc(const std::string& s) {
    const uint32_t c = albw_fs::save_crc32(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    std::string out;
    for (int i = 0; i < 4; i++) out.push_back(char(c >> (8 * i)));
    return out;
}

static std::string common_file() {
    std::string s(0x1FC, '\0');
    s[0] = 4;
    return s + crc(s);
}
static std::string slot_file(char mark) {
    std::string s(0xDFC, '\0');
    s[0] = mark;
    s += crc(s);
    return s + std::string(0x1604 - 0xE00, '\0');
}

static bool choose(std::vector<const char*> args, const char* env, albw_fs::Folders* f, FolderProblem* p) {
    args.insert(args.begin(), "game");
    return albw_app::choose_folders(int(args.size()), args.data(), env, f, p);
}

static bool open(PlayerFiles* p, const std::string& root, FolderProblem* problem) {
    albw_fs::Folders f;
    return choose({"--write-dir", root.c_str()}, nullptr, &f, problem) &&
           p->open(f, albw_system::PlayCoinsConfig(), problem);
}

static void test_folders() {
    albw_fs::Folders f;
    FolderProblem p;
    const std::string arg = path("arg"), env = path("env");
    CHECK(choose({"--write-dir", arg.c_str()}, env.c_str(), &f, &p), "a folder on the command line is taken");
    CHECK(f.root == arg && f.settings_file == arg + "/settings.toml" && f.saves == arg + "/saves",
          "the command line wins for the saves and the settings file");
    CHECK(!fs::exists(env), "the other folder is not made");
    CHECK(choose({}, env.c_str(), &f, &p) && f.root == env, "the environment's folder is next");
    fs::remove_all(env);
    for (const char* a : {"--write-dir", "--write-dir="}) {
        CHECK(!choose({a}, env.c_str(), &f, &p) && p.key == "startup.no_folder_named", "an empty --write-dir is refused");
        CHECK(!fs::exists(env), "and nothing is made anywhere");
    }
    CHECK(!choose({}, nullptr, &f, &p) && p.key == "startup.folder_not_made", "no folder, the player's own forbidden");

    put(path("file"), "x");
    const std::string under = path("file") + "/sub";
    CHECK(!choose({"--write-dir", under.c_str()}, nullptr, &f, &p) && p.key == "startup.folder_not_made" && p.folder == under,
          "a folder that can't be made is a problem that names it");
#ifndef _WIN32
    for (const char* sub : {"/saves", "/saves/data"}) {
        const std::string root = path("refuses");
        fs::remove_all(root);
        fs::create_directories(root + "/saves/data");
        fs::permissions(root + sub, fs::perms(0555));
        PlayerFiles files;
        CHECK(!open(&files, root, &p) && p.key == "startup.folder_read_only" && p.folder == root + sub,
              "a folder that refuses writes is a problem that names it");
        fs::permissions(root + sub, fs::perms(0755));
        CHECK(files_in(root).empty(), "and nothing is left in it");
    }
#endif
}

static void test_empty() {
    const std::string root = path("empty");
    FolderProblem p;
    {
        PlayerFiles files;
        CHECK(open(&files, root, &p), "an empty folder opens");
        const Files made = files_in(root);
        CHECK(made.size() == 1 && made.count("saves/PlayCoins.bin"), "only the new player's coins are written at once");
        files.install();
        uint16_t coins = 0;
        albw::gameCoinLibrary().open();
        CHECK(albw::gameCoinLibrary().read(&coins) == 0 && coins == 10, "the game reads a new player's 10 coins");
        CHECK(albw::saveFileSystem().mount("data:") == 0, "the game's save data mounts");
        uint32_t handle = 0;
        CHECK(albw::saveFileSystem().openFile(&handle, u"data:/SaveCommon.bin", 1) == albw::fs_result::kNotFound,
              "with no save in it");
        CHECK(albw::saveFileSystem().createFile(u"data:/SaveCommon.bin", 0x200) == 0 &&
                  albw::saveFileSystem().commit("data:") == 0,
              "and takes one");
        uint32_t sent = 1;
        CHECK(albw::cecService().open(albw_system::kGameBox, albw_system::kGameBoxKey, &sent) == 0 && sent == 0,
              "the mailbox opens");
        albw::cecService().close();
        CHECK(albw::gameCoinLibrary().spend(&coins, 3) == 0 && coins == 7, "coins are spent");
        const uint64_t coin = files.coins().steps_per_coin();
        files.advance_to(coin + 100);
        CHECK(files.coins().coins() == 8, "a coin is earned from the clock's first step on");
        files.advance_to(coin + 150);
        CHECK(files.flush(), "a normal exit writes what is in memory");
    }
    const Files kept = files_in(root);
    CHECK(kept.size() == 3 && kept.count("saves/PlayCoins.bin") && kept.count("saves/PlayCoins.bin.bak") &&
              kept.count("saves/data/SaveCommon.bin"),
          "the files are the ones docs/saves.md lists");
    PlayerFiles again;
    CHECK(open(&again, root, &p) && again.coins().coins() == 8 && again.coins().remainder_steps() == 150,
          "the next run has the coins and the time toward the next one");
}

static void write_saves(const std::string& root) {
    const std::string data = root + "/saves/data/";
    put(data + "SaveCommon.bin", common_file());
    for (int i = 0; i < 3; i++)
        put(data + "Save_" + std::to_string(i) + ".bin", slot_file(char('a' + i)));
}

static std::string read_slot(const char16_t* name) {
    albw::FsFile file{};
    if (albw::saveFileSystem().openFile(&file.handle, name, 1) != 0) return "";
    std::string s(0x1604, '\0');
    int32_t done = 0;
    albw::saveFileSystem().read(&file, &done, &s[0], uint32_t(s.size()));
    albw::saveFileSystem().close(file.handle);
    s.resize(size_t(done));
    return s;
}

static void test_good() {
    const std::string root = path("good");
    FolderProblem p;
    write_saves(root);
    {
        PlayerFiles first;
        CHECK(open(&first, root, &p), "a folder with saves opens");
        first.advance_to(first.coins().steps_per_coin() * 5);
        albw_system::ShadowLinkFields link;
        link.name = u"Someone";
        CHECK(first.box().add_shadow_link(link) == albw_system::AddStatus::Ok, "a Shadow Link arrives");
        CHECK(first.flush(), "and is kept");
    }
    const Files before = files_in(root);
    PlayerFiles files;
    CHECK(open(&files, root, &p) && files_in(root) == before, "opening good files changes none of them");
    CHECK(files.coins().coins() == 15 && files.box().count() == 1, "the coins and the mailbox are read");
    files.install();
    albw::saveFileSystem().mount("data:");
    CHECK(read_slot(u"data:/Save_1.bin") == slot_file('b'), "the game reads its save");
    CHECK(files_in(root) == before, "and reading changes nothing");
}

static void test_damaged() {
    const std::string root = path("damaged"), saves = root + "/saves/";
    FolderProblem p;
    write_saves(root);
    std::string torn = slot_file('n');
    torn[100] = 'x';
    put(saves + "data/Save_0.bin", torn);
    put(saves + "data/Save_0.bin.bak", slot_file('o'));
    put(saves + "PlayCoins.bin", "torn");
    put(saves + "StreetPass.bin", "torn too");
    PlayerFiles files;
    CHECK(open(&files, root, &p), "damaged files don't keep the game from starting");
    CHECK(files.coins().coins() == 10 && files.box().count() == 0, "coins and mailbox start again");
    Files now = files_in(root);
    CHECK(now["saves/PlayCoins.bin.bad1"] == "torn" && now["saves/StreetPass.bin.bad1"] == "torn too",
          "and the damaged files are kept");
    CHECK(now["saves/data/Save_0.bin"] == torn, "the game's save is left for the game's own read");
    files.install();
    albw::saveFileSystem().mount("data:");
    CHECK(read_slot(u"data:/Save_0.bin") == slot_file('o'), "which gets the previous save");
    now = files_in(root);
    CHECK(now["saves/data/Save_0.bin.bad1"] == torn, "with the damaged one kept");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    const char* env = getenv("ALBW_WRITE_DIR");
    if (!env || !*env) {
        printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n");
        return 2;
    }
    g_root = env;
    struct T {
        const char* name;
        void (*fn)();
    };
    static const T tests[] = {{"folders", test_folders}, {"empty", test_empty}, {"good", test_good}, {"damaged", test_damaged}};
    for (const T& t : tests)
        if (argc < 2 || !strcmp(argv[1], t.name)) t.fn();
    printf("player_files_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
