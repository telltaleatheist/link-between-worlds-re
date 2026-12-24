// Tests of the program's side of the setup (src/app/game_copy, src/app/start_options; docs/setup.md): the command line, which
// dumps are taken and what is said of the others, a dump read where it is, one unpacked from a .zip, the search, and
// --status. Every dump is made here from nothing. Headless; the kit's served setup is run in the program and its lines land
// on stdout. Files are made only in the folder the first argument names.
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/app/game_copy.h"
#include "../../src/app/start_options.h"
#include "../../src/platform/fs/sha1.h"
#include "../native/quiet_faults.h"
#include "rekit/files.h"
#include "rekit/hash.h"
#include "rekit/sdl/setup_serve.h"

#define windows_device_name stand_in_device_name   // the other test programs' own copy, beside the kit's
#include "../fs/kit_names.cpp"
#undef windows_device_name

using namespace albw_app;
namespace fs = std::filesystem;
typedef std::vector<uint8_t> Bytes;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                           \
    do {                                                            \
        g_checks++;                                                 \
        if (!(cond)) {                                              \
            g_failed++;                                             \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); \
        }                                                           \
    } while (0)

static std::string g_dir;
static albw_text::StringTable g_strings;   // keys with their placeholders, so a check names the row it expects

static void put32(Bytes& b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = (uint8_t)(v >> (8 * i)); }
static void put_sha256(Bytes& b, size_t at, size_t from, size_t n) {
    const std::string h = rekit::sha256_hex(&b[from], n);
    for (int i = 0; i < 32; i++) b[at + i] = (uint8_t)std::stoi(h.substr(2 * i, 2), nullptr, 16);
}
static Bytes code_of(uint32_t seed) {
    Bytes c(3000);
    for (uint8_t& v : c) { seed = seed * 1103515245u + 12345u; v = (uint8_t)(seed >> 16); }
    return c;
}
// A bare .cxi holding `code`: its header, exheader and ExeFS with their hashes.
static Bytes cxi(const Bytes& code, const char* product, uint64_t title, bool encrypted = false) {
    const size_t data = (code.size() + 0x1FF) / 0x200 * 0x200;
    Bytes b(0x800 + data, 0);
    memcpy(&b[0x100], "NCCH", 4);
    put32(b, 0x104, (uint32_t)(b.size() / 0x200));
    put32(b, 0x118, (uint32_t)title); put32(b, 0x11C, (uint32_t)(title >> 32));
    memcpy(&b[0x150], product, strlen(product));
    put32(b, 0x180, 0x400);
    put32(b, 0x1A0, 3); put32(b, 0x1A4, (uint32_t)((0x200 + data) / 0x200)); put32(b, 0x1A8, 1);
    b[0x18F] = 4;
    memcpy(&b[0x600], ".code", 5);
    put32(b, 0x60C, (uint32_t)code.size());
    memcpy(&b[0x800], code.data(), code.size());
    put_sha256(b, 0x160, 0x200, 0x400);
    put_sha256(b, 0x1C0, 0x600, 0x200);
    if (encrypted)
        for (size_t i = 0x200; i < 0x800; i++) b[i] ^= 0x5A;
    return b;
}
static const uint64_t kTitle = 0x0004000000012300ull;
static Release made_up() {
    const Bytes c = code_of(1);
    return {c.size(), albw_fs::sha1_hex(c.data(), c.size()), kTitle, "CTR-P-TST"};
}
static Bytes right() { return cxi(code_of(1), "CTR-P-TSTE", kTitle); }

static bool same_file(const std::string& a, const std::string& b) {
    std::error_code ec;
    return fs::equivalent(a, b, ec) && !ec;
}
static std::string write(const std::string& name, const Bytes& b) {
    const fs::path p = fs::path(g_dir) / name;
    fs::create_directories(p.parent_path());
    SDL_SaveFile(p.string().c_str(), b.data(), b.size());
    return p.string();
}
static Bytes read(const fs::path& p) {
    size_t n = 0;
    void* d = SDL_LoadFile(p.string().c_str(), &n);
    Bytes b((uint8_t*)d, (uint8_t*)d + (d ? n : 0));
    SDL_free(d);
    return b;
}
// A .zip holding one stored file.
static Bytes zip(const std::string& name, const Bytes& data) {
    uint32_t crc = 0xFFFFFFFF;
    for (uint8_t v : data) {
        crc ^= v;
        for (int i = 0; i < 8; i++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320u : 0);
    }
    const auto header = [&](size_t size, uint32_t magic, size_t fields) {
        Bytes h(size, 0);
        put32(h, 0, magic);
        h[4] = 20;
        put32(h, fields, ~crc); put32(h, fields + 4, (uint32_t)data.size()); put32(h, fields + 8, (uint32_t)data.size());
        h[fields + 12] = (uint8_t)name.size();
        h.insert(h.end(), name.begin(), name.end());
        return h;
    };
    Bytes b = header(30, 0x04034B50, 14), c = header(46, 0x02014B50, 16), e(22, 0);
    b.insert(b.end(), data.begin(), data.end());
    put32(e, 0, 0x06054B50); e[8] = e[10] = 1;
    put32(e, 12, (uint32_t)c.size()); put32(e, 16, (uint32_t)b.size());
    b.insert(b.end(), c.begin(), c.end());
    b.insert(b.end(), e.begin(), e.end());
    return b;
}
static rekit::sdl::SetupResult ask(const std::string& user, const std::vector<std::string>& words) {
    rekit::sdl::SetupOptions o;
    o.user_folder = user; o.default_out = install_folder(user); o.program_dir = g_dir + "/program"; o.hidden = true;
    o.log = [](const std::string&) {};
    return rekit::sdl::serve_setup(setup_recipe(g_strings, made_up()), o, words);
}

static void test_options() {
    typedef StartOptions O;
    const auto p = [](std::vector<std::string> a) { return parse_start(a); };
    CHECK(p({}).what == O::Play && p({}).unknown.empty(), "nothing: play");
    O o = p({"--windowed", "--window", "1280x720", "--nosound", "--hidden", "--write-dir", "w", "--ready-file", "r", "--picture", "p"});
    CHECK(o.what == O::Play && o.unknown.empty() && o.windowed && o.width == 1280 && o.height == 720 && o.nosound && o.hidden && o.write_dir == "w" &&
              o.ready_file == "r" && o.picture == "p", "every start option a launcher passes");
    CHECK(p({"--hidden-window"}).hidden, "the older name of --hidden");
    CHECK(p({"--status", "--write-dir", "w"}).what == O::Status && p({"--write-dir=w", "--status"}).write_dir == "w", "--status, the folder on either side");
    CHECK(p({"--setup"}).what == O::Setup && p({"--setup", "--windowed"}).windowed && p({"--setup", "--then-play"}).what == O::SetupPlay, "the setup screen");
    o = p({"--write-dir", "w", "--setup", "--look", "a file"});
    CHECK(o.what == O::ServeSetup && o.serve == std::vector<std::string>({"--look", "a file"}), "a served question keeps its words");
    CHECK(p({"--setup", "--later"}).what == O::ServeSetup, "a question from a later launcher is answered, not shown");
    CHECK(p({"--help"}).what == O::Help && p({"--version"}).what == O::Version, "help and version");
    for (std::vector<std::string> bad : std::vector<std::vector<std::string>>{
             {"--nonsense"}, {"--window"}, {"--window", "12x9"}, {"--window", "640x480x2"}, {"--ready-file"}, {"game.3ds"}, {"--status", "x"}, {"--setup", "x"}})
        CHECK(!p(bad).unknown.empty(), bad[0].c_str());
}

static void test_dumps() {
    const auto said = [](const std::string& name, const Bytes& b) {
        std::string why;
        return is_the_game(write(name, b), made_up(), g_strings, &why) ? std::string("yes") : why;
    };
    CHECK(said("right.cxi", right()) == "yes", "the release");
    CHECK(said("europe.cxi", cxi(code_of(2), "CTR-P-TSTP", kTitle + 0x100)) == "setup.other_region Europe", "the game from another region");
    CHECK(said("other.cxi", cxi(code_of(2), "CTR-P-ABCE", 5)) == "setup.other_game CTR-P-ABCE", "another game");
    CHECK(said("changed.cxi", cxi(code_of(2), "CTR-P-TSTE", kTitle)) == "setup.other_version", "the release with another program");
    CHECK(said("encrypted.cxi", cxi(code_of(1), "CTR-P-TSTE", kTitle, true)) == "setup.encrypted", "an encrypted dump");
    Bytes cut = right();
    cut.resize(0x900);
    CHECK(said("cut.cxi", cut) == "setup.damaged" && said("text.3ds", Bytes(2000, 'x')) == "setup.damaged", "cut short, and no dump at all");
}

static void test_kit_names() {
    int devices = 0;
    for (const char* stem : {"CON", "con", "PRN", "AUX", "nul", "CONIN$", "conout$", "CO", "", "CONS", "COM", "COM0", "com9", "COM10", "COMA", "LPT1", "LPT", "COM\xc2\xb9",
                             "LPT\xc2\xb3", "COM\xc2\xb4", "Archive"})
        for (const char* end : {"", " ", ".txt", " .a.b", "x"}) {
            const std::string n = std::string(stem) + end;
            devices += rekit::windows_device_name(n);
            CHECK(rekit::stand_in_device_name(n) == rekit::windows_device_name(n), n.c_str());
        }
    CHECK(devices > 20, "and some of them are devices");
}

static void test_in_place() {
    const std::string user = g_dir + "/user", dump = write("mine/dump.cxi", right());
    CHECK(status_of(user, "", "1").state == rekit::Status::kMissing && find_copy(user, rekit::OwnFileLook::kStart).words.empty(), "nothing is set up");
    const rekit::sdl::SetupResult r = ask(user, {"--look", dump});
    CHECK(r.exit == rekit::kSetupReady && same_file(r.install_dir, dump), "a plain dump is taken where it is");
    const GameCopy c = find_copy(user, rekit::OwnFileLook::kStart);
    CHECK(c.in_place && same_file(c.path, dump) && !fs::exists(install_folder(user)), "it is what a start plays, and nothing is copied");
    rekit::Status s = status_of(user, "", "1.2.3");
    CHECK(s.state == rekit::Status::kReady && s.in_place && s.game == "albw" && s.version == "1.2.3" && s.user == user && s.setup == 1 && s.play == 1, "the status says so");
#if defined(__linux__)
    CHECK(s.needs == std::vector<std::string>({"vulkan"}), "Vulkan is needed on Linux");
#else
    CHECK(s.needs.empty(), "nothing else is needed here");
#endif
    fs::rename(dump, dump + ".away");
    s = status_of(user, "", "1");
    CHECK(s.state == rekit::Status::kMissing && s.notes.size() == 1 && !find_copy(user, rekit::OwnFileLook::kStart).words.empty(), "moved away: missing, and said");
    fs::rename(dump + ".away", dump);
    CHECK(find_copy(user, rekit::OwnFileLook::kStart).in_place, "back in its place it is ready again");
    CHECK(ask(user, {"--look", write("mine/europe.cxi", cxi(code_of(2), "CTR-P-TSTP", 7))}).error == "setup.other_region Europe", "a wrong pick is answered in our words");
    CHECK(find_copy(user, rekit::OwnFileLook::kStart).in_place, "and changes nothing");
    CHECK(status_of(user, dump + ".none", "1").state == rekit::Status::kMissing && status_of(g_dir + "/new", dump, "1").where == dump, "a developer's dump");
}

static void test_zip() {
    const std::string user = g_dir + "/user", good = write("mine/dump.zip", zip("folder/My Game.CXI", right()));
    rekit::sdl::SetupResult r = ask(user, {"--install", good});
    CHECK(r.exit == rekit::kSetupReady && r.install_dir == install_folder(user), "a dump in a .zip is unpacked");
    const GameCopy c = find_copy(user, rekit::OwnFileLook::kStart);
    CHECK(!c.in_place && fs::path(c.path).filename() == "game.cxi" && read(c.path) == right(), "whole, under our own name");
    const rekit::Status s = status_of(user, "", "1");
    CHECK(s.state == rekit::Status::kReady && !s.in_place && s.where == install_folder(user), "the status says it is ours");
    r = ask(user, {"--install", write("mine/other.zip", zip("other.cxi", cxi(code_of(2), "CTR-P-ABCE", 5)))});
    CHECK(r.exit == rekit::kSetupFailed && r.error == "setup.other_game CTR-P-ABCE", "another game in a .zip is named");
    CHECK(ask(user, {"--install", write("mine/empty.zip", zip("read me.txt", Bytes(5, 'x')))}).error.find("No copy of setup.title") == 0,
          "a .zip with no dump in it gets the kit's own words");
    // the look's own unpacked file is what the install reads: the archive can go in between. One not kept is unpacked again.
    {
        rekit::sdl::Game g = setup_recipe(g_strings, made_up());
        const std::string again = write("mine/again.zip", zip("a.cxi", right())), out = g_dir + "/again/install";
        rekit::Found f = rekit::find_source(again, g.rules);
        CHECK(f.unpacked && fs::is_regular_file(f.unpacked->path()), "the look keeps what it unpacked");
        const std::string temporary = f.unpacked ? f.unpacked->path() : "";
        fs::remove(again);
        CHECK(g.install(f, out, "", nullptr).ok && read(out + "/game.cxi") == right(), "installed from the file the look unpacked");
        f = rekit::Found();
        CHECK(!fs::exists(temporary), "which goes with the find");
        g.rules.temp_hold = [] { return false; };
        const rekit::Found not_kept = rekit::find_source(good, g.rules);
        CHECK(!not_kept.unpacked && g.install(not_kept, out + "2", "", nullptr).ok && read(out + "2/game.cxi") == right(), "installed from the archive itself");
    }
    // stopped part way: the copy in use stays, and nothing is left beside it
    const rekit::sdl::Game g = setup_recipe(g_strings, made_up());
    const rekit::Found f = rekit::find_source(good, g.rules);
    const std::string fresh = g_dir + "/fresh/install";
    for (const std::string& out : {install_folder(user), fresh}) {
        const rekit::sdl::InstallResult i = g.install(f, out, "", [](const rekit::sdl::Progress&) { return false; });
        CHECK(i.cancelled && !i.ok && i.summary == "setup.copy_stopped", "a stop is a stop");
    }
    CHECK(read(find_copy(user, rekit::OwnFileLook::kStart).path) == right(), "the copy in use is untouched");
    CHECK(!fs::exists(fresh) && !fs::exists(fresh + ".new") && !fs::exists(rekit::stage_folder(install_folder(user))), "no half copy is left");
    // a plain dump picked after it is the one in use; COPY IT INSTEAD copies a plain one
    const std::string plain = write("mine/dump.cxi", right());
    CHECK(ask(user, {"--look", plain}).exit == rekit::kSetupReady && find_copy(user, rekit::OwnFileLook::kStart).in_place, "a plain dump takes its place");
    CHECK(g.install(rekit::find_source(plain, g.rules), fresh, "", nullptr).ok && read(fresh + "/game.cxi") == right() && read(plain) == right(), "a plain dump copied");
}

static void test_search() {
    const std::string at = "home/Downloads";
    SDL_setenv_unsafe("REKIT_SEARCH_HOME", (g_dir + "/home").c_str(), 1);
    const auto found = [&] { return setup_recipe(g_strings, made_up()).search(); };
    write(at + "/europe.3ds", cxi(code_of(2), "CTR-P-TSTP", 7));
    write(at + "/a/b/deep.cxi", right());
    write(at + "/dump.zip", zip("a.cxi", right()));
    write(at + "/right.bin", right());
    CHECK(found().empty(), "a wrong dump, one too deep, an archive and a file of another kind are passed over");
    const std::string in = write(at + "/a/Dump.CXI", right());
    CHECK(same_file(found(), in), "one folder down in Downloads");
    for (const char* ending : {".3ds", ".cci", ".cia"}) {
        const std::string top = write(at + "/dump" + ending, right());
        CHECK(same_file(found(), top), ending);
        fs::remove(top);
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    g_strings.load_text("key,en\nsetup.other_region,setup.other_region {region}\nsetup.other_game,setup.other_game {game}\n", nullptr);
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"options", test_options}, {"dumps", test_dumps}, {"kit_names", test_kit_names}, {"in_place", test_in_place}, {"zip", test_zip}, {"search", test_search}};
    if (argc < 3) return 2;
    g_dir = argv[2];
    int ran = 0;
    for (const T& t : tests)
        if (strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    printf("setup_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed || !ran ? 1 : 0;
}
