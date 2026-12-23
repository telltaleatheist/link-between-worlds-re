// Tests of src/platform/settings: the one settings file shared by the input and clock modules. Headless; the only
// file made is a scratch one in the working folder. Prints one line per failed check and a summary line.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/audio/audio_config.h"
#include "../../src/platform/system/console_settings.h"
#include "../../src/platform/system/play_coins.h"
#include "../../src/platform/system/shadow_links.h"
#include "../../src/platform/clock/game_clock.h"
#include "../../src/platform/input/input_config.h"
#include "../../src/platform/settings/settings.h"
#include "../native/quiet_faults.h"

using namespace albw_settings;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

// All problems a settings text gives: syntax, the document's own, then each module's.
static std::vector<std::string> all_problems(const std::string& text, albw_input::InputConfig* in = nullptr,
                                             albw_clock::ClockConfig* clk = nullptr, albw_audio::AudioConfig* aud = nullptr) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p = doc.errors, q;
    for (const std::string& x : document_problems(doc, builtin_sections())) p.push_back(x);
    albw_input::InputConfig i = albw_input::input_config_from_doc(doc, &q);
    for (const std::string& x : q) p.push_back(x);
    albw_clock::ClockConfig c = albw_clock::clock_config_from_doc(doc, &q);
    for (const std::string& x : q) p.push_back(x);
    albw_audio::AudioConfig a = albw_audio::audio_config_from_doc(doc, &q);
    for (const std::string& x : q) p.push_back(x);
    if (aud) *aud = a;
    if (in) *in = i;
    if (clk) *clk = c;
    return p;
}

static bool has(const std::vector<std::string>& v, const char* needle) {
    for (const std::string& s : v) if (s.find(needle) != std::string::npos) return true;
    return false;
}

static void test_default_file_has_every_module() {
    std::vector<Section> secs = builtin_sections();
    std::string text = default_settings_text(secs);
    CHECK(secs.size() == 8, "eight modules contribute today");
    for (const char* t : {"[keyboard]", "[gamepad]", "[clock]", "[video]", "[audio]", "[mods]", "[play_coins]", "[shadow_links]", "[console]"})
        CHECK(text.find(t) != std::string::npos, "the default file holds every module's table");
    CHECK(text.find("# Settings for the game.") == 0, "the file opens with its header comment");
    albw_input::InputConfig in;
    albw_clock::ClockConfig clk;
    std::vector<std::string> p = all_problems(text, &in, &clk);
    CHECK(p.empty(), "the whole default file reads with no problem");
    albw_input::InputConfig d = albw_input::default_config();
    CHECK(in.keyboard == d.keyboard && in.gamepad == d.gamepad && in.deadzone == d.deadzone, "input reads its defaults from it");
    CHECK(clk.stall_cap_ms == 250, "the clock reads its default from it");
    {
        std::vector<std::string> pp;
        albw_system::PlayCoinsConfig pc = albw_system::parse_play_coins_config(text, &pp);
        CHECK(pc.start == 10 && pc.minutes_per_coin == 3 && pc.cap == 300 && pp.empty(), "play coins reads its defaults from it");
    }
    {
        std::vector<std::string> sp;
        albw_system::ShadowLinksConfig sc = albw_system::parse_shadow_links_config(text, &sp);
        CHECK(sc.enabled && sc.minutes_per_arrival == 15 && sc.max_signs == 20 && sp.empty(), "shadow links read their defaults from it: on, 15 minutes, 20 signs");
    }
    {
        std::vector<std::string> cp;
        albw_system::ConsoleSettingsConfig cc = albw_system::parse_console_config(text, &cp);
        CHECK(cc.language == 1 && cc.user_name == "Link" && cc.region == 1 && cc.country == 49 && cc.eula_accepted &&
                  cp.empty(),
              "the console reads its defaults from it: English, Link, the Americas, the United States");
    }
    albw_audio::AudioConfig aud;
    all_problems(text, nullptr, nullptr, &aud);
    CHECK(aud.volume == 100 && !aud.mute && aud.target_ms == 50 && aud.max_ms == 250, "the audio module reads its defaults from it");
    // Each module's own section is in the file as given, in order.
    size_t a = text.find(secs[0].default_text), b = text.find(secs[1].default_text);
    size_t c3 = text.find(secs[2].default_text);
    CHECK(a != std::string::npos && b != std::string::npos && c3 != std::string::npos && a < b && b < c3, "each section appears whole, in order");
    // A new module's section joins the file.
    secs.push_back({"video", {"video"}, "# ---- Video.\n[video]\nfullscreen = false\n"});
    CHECK(default_settings_text(secs).find("[video]\nfullscreen = false") != std::string::npos, "a further module's section is added");
}

static void test_unowned_tables_reported_once() {
    std::vector<std::string> p = all_problems("[extras]\nfoo = 1\nbar = 2\n[extras]\nbaz = 3\n[other]\nx = 1\n");
    int extras = 0, other = 0;
    for (const std::string& s : p) {
        if (s.find("[extras]") != std::string::npos) extras++;
        if (s.find("[other]") != std::string::npos) other++;
    }
    CHECK(extras == 1 && other == 1 && p.size() == 2, "each unowned table is reported once, however many keys or headers");
    p = all_problems("[extras.deeper]\nfoo = 1\n[extras]\nx = 1\n");
    CHECK(p.size() == 1 && has(p, "[extras]"), "a sub-table counts under its first name");
    p = all_problems("loose = 1\n[clock]\nstall_cap_ms = 300\n");
    CHECK(p.size() == 1 && has(p, "loose"), "a key outside any table is reported");
    albw_clock::ClockConfig c;
    p = all_problems("[keyboard]\na = \"Space\"\n[extras]\nfoo = 1\n[clock]\nstall_cap_ms = 300\n", nullptr, &c);
    CHECK(c.stall_cap_ms == 300 && p.size() == 1, "an unowned table does not stop the others reading");
}

static void test_each_module_reads_only_its_own_tables() {
    albw_input::InputConfig in;
    albw_clock::ClockConfig c;
    std::vector<std::string> p = all_problems("[clock]\ndeadzone = 40\nstall_cap_ms = 300\n[gamepad]\nstall_cap_ms = 50\n", &in, &c);
    CHECK(c.stall_cap_ms == 300, "the clock reads its key");
    CHECK(in.deadzone == albw_input::default_config().deadzone, "a gamepad key written in [clock] is not read by input");
    CHECK(has(p, "clock.deadzone") && has(p, "gamepad.stall_cap_ms"), "each stray key is reported by the module whose table it is in");
    CHECK(p.size() == 2, "and only once");
}

static void test_one_bad_value_costs_only_that_key() {
    albw_input::InputConfig in;
    albw_clock::ClockConfig c;
    std::vector<std::string> p = all_problems("[gamepad]\ndeadzone = 250\nouter = 80\n[clock]\nstall_cap_ms = 400\n", &in, &c);
    CHECK(p.size() == 1 && has(p, "gamepad.deadzone"), "one bad value, one problem");
    CHECK(in.deadzone == 15 && in.outer == 80 && c.stall_cap_ms == 400, "the bad key keeps its default; every other key applies");
    p = all_problems("[clock\nstall_cap_ms = 400\n[gamepad]\nouter = 80\n", &in, &c);
    CHECK(!p.empty() && in.outer == 80, "a broken line is reported and the rest of the file reads");
    p = all_problems("", &in, &c);
    CHECK(p.empty() && c.stall_cap_ms == 250 && in.outer == 95, "an empty file gives every module's defaults");
}

static void test_file_made_once_and_never_overwritten() {
    const char* path = "settings_tests_scratch.toml";
    std::remove(path);
    albw_input::TomlDoc doc;
    std::vector<std::string> p{"stale"};
    CHECK(load_settings_file(path, &doc, &p) && p.empty() && doc.values.empty() && doc.tables.empty(),
          "a missing file is an empty document and no problem");
    std::string text = default_settings_text(builtin_sections());
    CHECK(write_default_settings(path, text), "the default file is written when none exists");
    CHECK(load_settings_file(path, &doc, &p) && p.empty() && !doc.values.empty(), "the written file loads with no problem");
    { std::ofstream f(path, std::ios::trunc); f << "[clock]\nstall_cap_ms = 999\n"; }
    CHECK(!write_default_settings(path, text), "an existing file is not overwritten");
    load_settings_file(path, &doc, &p);
    CHECK(albw_clock::clock_config_from_doc(doc, nullptr).stall_cap_ms == 999, "the existing file is untouched");
    { std::ofstream f(path, std::ios::trunc); f << "[clock\n"; }
    CHECK(load_settings_file(path, &doc, &p) && !p.empty(), "syntax errors come back as problems");
    std::remove(path);
}

static void test_non_ascii_folder() {
    const std::string dir = "Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";   // "Zoë-設定": a player's folder with non-ASCII letters
    SDL_RemovePath((dir + "/settings.toml").c_str());
    SDL_RemovePath(dir.c_str());
    CHECK(SDL_CreateDirectory(dir.c_str()), "the non-ASCII folder is made");
    std::string path = dir + "/settings.toml";
    CHECK(write_default_settings(path, default_settings_text(builtin_sections())), "the default file is written in it");
    albw_input::TomlDoc doc;
    std::vector<std::string> p;
    CHECK(load_settings_file(path, &doc, &p) && p.empty() && !doc.values.empty(), "and read back from it");
    CHECK(!write_default_settings(path, "x"), "an existing file there is not overwritten");
    SDL_RemovePath(path.c_str());
    SDL_RemovePath(dir.c_str());
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"default_file_has_every_module", test_default_file_has_every_module},
        {"unowned_tables_reported_once", test_unowned_tables_reported_once},
        {"each_module_reads_only_its_own_tables", test_each_module_reads_only_its_own_tables},
        {"one_bad_value_costs_only_that_key", test_one_bad_value_costs_only_that_key},
        {"file_made_once_and_never_overwritten", test_file_made_once_and_never_overwritten},
        {"non_ascii_folder", test_non_ascii_folder},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("settings_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
