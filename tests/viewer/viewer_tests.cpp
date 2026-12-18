// Tests of the viewer (src/apps/viewer): every dump here is made up (maker.h), written to a scratch folder, and the program runs headless: no
// window, no sound device (SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy). Each test is run by name: viewer_tests <name>.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <string>

#include "maker.h"
#include "../objects/game_tables_env.h"
#include "../../src/apps/viewer/map_load.h"
#include "../../src/apps/viewer/room_music.h"
#include "../../src/apps/viewer/viewer.h"
#include "../../src/apps/viewer/viewer_app.h"
#include "../../src/platform/assets/byaml.h"
#include "../../src/platform/assets/stage.h"
#include "../../src/platform/audio/sequencer.h"
#include "../../src/platform/input/hid_pad.h"
#include "../../src/platform/input/toml_lite.h"
#include "../../src/platform/settings/settings.h"
#include "../native/quiet_faults.h"

using namespace albw_viewer;
using albw_input::PadState;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static const char* kScratch = "viewer_tests_scratch";

static std::string dump_path(const char* name) {
    SDL_CreateDirectory(kScratch);
    return std::string(kScratch) + "/" + name;
}

// A dump with a page archive of the given page names (each a 320 x 240 layout), and the made-up sounds when `with_sound`.
static std::string make_world(const char* name, std::vector<std::string> pages, bool with_sound) {
    std::vector<std::pair<std::string, Blob>> arc, files;
    for (const std::string& p : pages) arc.push_back({"blyt/" + p + ".bflyt", make_page(p)});
    files.push_back({"Archive/Lyt_Test.arc", make_sarc(arc)});
    if (with_sound) {
        Blob csar, stream;
        make_sound(&csar, &stream);
        files.push_back({"World/Sound/Jack.bcsar", csar});
        files.push_back({"World/Sound/stream/test.bcstm", stream});
    }
    const std::string path = dump_path(name);
    CHECK(write_dump(path, files), "the made-up dump is written");
    return path;
}

// A dump with the message map and one language folder: LanguageBoot.szs holds Gm_AppleB's messages; the other set's file is absent.
static PadState press(uint32_t bits);
static std::string make_text_world(const char* name, bool with_text) {
    std::vector<std::pair<std::string, Blob>> files;
    files.push_back({"Archive/Lyt_Test.arc", make_sarc({{"blyt/Gm_AppleB.bflyt", make_page("Gm_AppleB")}, {"blyt/Gm_ZooB.bflyt", make_page("Gm_ZooB")}})});
    files.push_back({"World/Byaml/Message.byaml", make_message_map()});
    if (with_text) files.push_back({"US_English/LanguageBoot.szs", make_sarc({{"US_English/Gm_AppleB.msbt", make_msbt()}})});
    if (with_text) files.push_back({"US/RegionBoot.szs", make_sarc({{"World/Message/CTRJack.msbp", make_msbp()}})});
    else files.push_back({"US_English/other.bin", Blob{1}});
    const std::string path = dump_path(name);
    CHECK(write_dump(path, files), "the made-up dump is written");
    return path;
}

static void test_text() {
    const std::string path = make_text_world("text.3ds", true);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the dump with messages opens");
    CHECK(v.language_folder() == "US_English", "the language folder is the English one");
    CHECK(v.page_name() == "Gm_AppleB", "the page is Gm_AppleB");
    std::string t;
    CHECK(v.text_for("Gm_AppleB", "", "T_Title_00", &t) && t == "Hello", "a label is found in the page's message file");
    CHECK(v.text_for("Gm_AppleB", "L_Btn_00", "T_Name_00", &t) && t == "Part text", "a box in a part is found by the part's name and its label");
    CHECK(v.text_for("Gm_AppleB", "L_Other_00", "T_Name_00", &t) && t == "Plain name", "without a match with the part's name the plain label is tried");
    CHECK(v.text_for("Gm_AppleB", "", "T_Value_00", &t) && t == "User {1.3}", "a value tag is a marker");
    v.text_counts();
    CHECK(v.text_for("Gm_AppleB", "", "T_Color_00", &t) && t == "A\xF4\x8F\x80\x89" "B\xF4\x8F\x84\x80", "color tags become color marks");
    CHECK(v.text_counts().colored == 1, "a colored message is counted");
    CHECK(v.message_colors().size() == 3 && v.message_colors()[1].r == 11 && v.message_colors()[1].g == 22 && v.message_colors()[1].b == 33 && v.message_colors()[1].a == 44,
          "the color list is read from the project file in the boot archive");
    CHECK(!v.text_for("Gm_AppleB", "", "T_Nothing_00", &t), "an unknown label is not found");
    CHECK(v.text_for("Gm_Missing", "", "T_Title_00", &t) && t == "Hello", "a part's layout with no file of its own falls back to the page's");
    v.text_counts();
    CHECK(v.text_for("Gm_AppleB", "", "T_Value_00", &t) && v.text_counts().with_marker == 1 && v.text_counts().only_marker == 0, "a marker beside text is counted");
    v.step(press(albw_input::kR));
    CHECK(v.page_name() == "Gm_ZooB" && !v.text_for("Gm_ZooB", "", "T_Title_00", &t), "a set whose file is not in the dump gives no text, without failing");
    {
        Viewer w;
        w.set_language("French");
        CHECK(w.open(path, "", "", &why) && w.language_folder() == "US_English", "a language the dump lacks falls back to English");
    }
    Viewer none;
    CHECK(none.open(make_text_world("nomsg.3ds", false), "", "", &why), "a dump without the message files still opens");
    CHECK(!none.text_for("Gm_AppleB", "", "T_Title_00", &t), "and gives no text");
}

static PadState press(uint32_t bits) {
    PadState p;
    p.held = p.pressed = bits;
    return p;
}
static void steps(Viewer& v, int n) { for (int i = 0; i < n; i++) v.step(PadState()); }

static void test_pages() {
    const std::string path = make_world("pages.3ds", {"Gm_ZooB", "Gm_AppleB"}, true);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    CHECK(v.page_count() == 2, "both pages found");
    CHECK(v.page_name() == "Gm_AppleB" && v.page_index() == 0, "pages are in name order, the first shown");
    CHECK(v.target_count() == 3, "the page's three touch targets are found");
    v.step(press(albw_input::kR));
    CHECK(v.page_name() == "Gm_ZooB" && v.page_index() == 1, "R pages forward");
    v.step(press(albw_input::kR));
    CHECK(v.page_name() == "Gm_AppleB", "R wraps from the last page to the first");
    v.step(press(albw_input::kL));
    CHECK(v.page_name() == "Gm_ZooB", "L wraps from the first page to the last");
    v.step(press(albw_input::kL));
    CHECK(v.page_name() == "Gm_AppleB", "L pages back");
    CHECK(v.steps() == 4, "every step counted");
}

static void test_focus() {
    const std::string path = make_world("focus.3ds", {"Gm_OneB"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    const std::string start = v.focus_name();
    CHECK(!start.empty() && v.focus() >= 0, "a target has the highlight at the start");
    CHECK(v.shown_name().empty(), "no name is shown until A is pressed");
    v.step(press(albw_input::kA));
    CHECK(v.shown_name() == start, "A shows the highlighted button's name");
    // A and B sit side by side: the d-pad moves between them and back
    const std::string other = start == "B_A_00" ? "B_B_00" : "B_A_00";
    const uint32_t toward = start == "B_A_00" ? albw_input::kDpadRight : albw_input::kDpadLeft;
    const uint32_t back = start == "B_A_00" ? albw_input::kDpadLeft : albw_input::kDpadRight;
    CHECK(start == "B_A_00" || start == "B_B_00" || start == "B_C_00", "the highlight starts on one of the page's targets");
    if (start == "B_C_00") return;
    v.step(press(toward));
    CHECK(v.focus_name() == other, "the d-pad moves the highlight to the neighbor on that side");
    v.step(press(toward));
    CHECK(v.focus_name() == other, "nothing further that way: the highlight stays");
    v.step(press(back));
    CHECK(v.focus_name() == start, "and back");
    // the highlight shows in the picture: its yellow frame is drawn, the page's own pixels are the plain background
    const albw_ui::RasterImage& img = v.image();
    int yellow = 0;
    for (uint32_t y = 0; y < img.height; y++)
        for (uint32_t x = 0; x < img.width; x++) { const uint8_t* p = img.at(x, y); if (p[0] == 255 && p[1] == 220 && p[2] == 0) yellow++; }
    CHECK(img.width == kScreenWidth && img.height == kScreenHeight, "the picture is the touch screen's size");
    CHECK(yellow > 100, "the highlight is drawn");
    // a page change clears the shown name; Start replays (a page without an animation just holds)
    v.step(press(albw_input::kR));
    CHECK(v.shown_name().empty(), "a new page starts with no name shown");
    v.step(press(albw_input::kStart));
    CHECK(!v.animation_playing(), "a page with no open animation has nothing to replay");
}

static void test_menu() {
    const std::string path = make_world("menu.3ds", {"Gm_ZooB", "Gm_AppleB"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    const char* toml = "[menu]\nslide_frames = 3\n[page.zoo]\nlayout = \"Gm_ZooB\"\nlabel = \"menu.page.map\"\n"
                       "[page.nope]\nlayout = \"Gm_NoSuchB\"\nlabel = \"menu.page.items\"\n[page.apple]\nlayout = \"Gm_AppleB\"\nlabel = \"menu.page.gear\"\n";
    CHECK(!v.menu_mode(), "no menu until asked for");
    CHECK(v.set_menu(toml, &why) && v.menu_mode(), "the menu takes the pages the dump has");
    bool noted = false;
    for (const std::string& n : v.notes()) noted = noted || (n.find("Gm_NoSuchB") != std::string::npos);
    CHECK(noted, "the page the dump lacks is left out with a note naming its layout");
    CHECK(!v.menu_open() && v.view_width() == kMenuWidth && v.view_height() == kMenuHeight, "it starts closed, in the menu's picture size");
    CHECK(v.image().width == (uint32_t)kMenuWidth && v.image().height == (uint32_t)kMenuHeight, "the picture is the menu's size");
    v.step(press(albw_input::kR));
    CHECK(v.menu_page() == 0 && v.page_name() == "Gm_ZooB", "L and R do nothing while the menu is closed");
    v.step(press(albw_input::kSelect));
    CHECK(v.menu_open(), "Select opens the menu");
    v.step(press(albw_input::kR));
    CHECK(v.menu_page() == 1 && v.page_name() == "Gm_AppleB" && v.menu_sliding(), "R turns to the next page and a slide starts");
    steps(v, 2);
    CHECK(v.menu_sliding(), "the slide is still going two steps later");
    steps(v, 1);
    CHECK(!v.menu_sliding(), "the slide ends after the three steps menu.toml gives");
    v.step(press(albw_input::kR));
    CHECK(v.menu_page() == 0 && v.page_name() == "Gm_ZooB", "R wraps from the last page to the first");
    v.step(press(albw_input::kL));
    CHECK(v.menu_page() == 1 && v.page_name() == "Gm_AppleB", "L wraps from the first page to the last");
    steps(v, 5);
    // focus stays on the page's own targets: pushing the d-pad every way never leaves them
    const uint32_t dirs[] = {albw_input::kDpadUp, albw_input::kDpadDown, albw_input::kDpadLeft, albw_input::kDpadRight};
    bool inside = v.focus() >= 0 && v.focus() < (int)v.target_count();
    for (int i = 0; i < 12; i++) {
        v.step(press(dirs[i % 4]));
        inside = inside && v.focus() >= 0 && v.focus() < (int)v.target_count();
    }
    CHECK(inside, "the d-pad keeps the highlight on a target of the page");
    v.step(press(albw_input::kA));
    CHECK(!v.shown_name().empty(), "A shows the highlighted target's name");
    v.step(press(albw_input::kB));
    CHECK(!v.menu_open(), "B closes the menu");
    v.step(press(albw_input::kSelect));
    CHECK(v.menu_open() && v.menu_page() == 1, "Select opens it again on the page it was left on");
    v.step(press(albw_input::kSelect));
    CHECK(!v.menu_open(), "Select closes it");
    Viewer w;
    CHECK(w.open(path, "", "", &why), "a second viewer opens");
    CHECK(!w.set_menu("[page.x]\nlayout = \"Gm_NoSuchB\"\nlabel = \"k\"\n", &why) && !why.empty(), "a menu with no page the dump has is refused in words");
}

static PadState stick(int rx, int lx, int ly) {
    PadState p;
    p.rstick_x = (int16_t)rx;
    p.lstick_x = (int16_t)lx;
    p.lstick_y = (int16_t)ly;
    return p;
}

static void test_sticks() {
    const std::string path = make_world("sticks.3ds", {"Gm_ZooB", "Gm_AppleB", "Gm_OneB"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    const char* toml = "[menu]\nslide_frames = 0\nskip_page = \"Gm_OneB\"\nskip_button = \"y\"\n[page.a]\nlayout = \"Gm_AppleB\"\nlabel = \"menu.page.map\"\n"
                       "[page.b]\nlayout = \"Gm_ZooB\"\nlabel = \"menu.page.items\"\n[page.c]\nlayout = \"Gm_OneB\"\nlabel = \"menu.page.gear\"\n";
    CHECK(v.set_menu(toml, &why), "the menu opens a three-page list");
    v.set_stick_repeat(50, 4, 2);
    v.step(stick(32767, 0, 0));
    CHECK(v.menu_page() == 0, "a push on the right stick does nothing while the menu is closed");
    v.step(PadState());
    v.step(press(albw_input::kSelect));
    CHECK(v.menu_open(), "Select opens it");
    v.step(stick(32767, 0, 0));
    CHECK(v.menu_page() == 1, "the right stick pushed right turns to the next page");
    int turns = 0;
    for (int i = 0; i < 3; i++) { const int before = v.menu_page(); v.step(stick(32767, 0, 0)); turns += v.menu_page() != before; }
    CHECK(turns == 0, "held, it waits out the delay (4 steps) before turning again");
    v.step(stick(32767, 0, 0));
    CHECK(v.menu_page() == 2, "the held stick repeats after the delay");
    v.step(stick(32767, 0, 0));
    CHECK(v.menu_page() == 2, "and not again at once");
    v.step(stick(32767, 0, 0));
    CHECK(v.menu_page() == 0, "but every interval (2 steps), wrapping at the end");
    v.step(PadState());
    v.step(stick(-32767, 0, 0));
    CHECK(v.menu_page() == 2, "pushed left it turns back, wrapping at the start");
    v.step(stick(10000, 0, 0));
    v.step(stick(10000, 0, 0));
    CHECK(v.menu_page() == 2, "a push short of the threshold does not turn");
    // the left stick moves the highlight like the d-pad: Gm_OneB has B_A_00, B_B_00 side by side
    v.step(PadState());
    const std::string start = v.focus_name();
    const bool a_first = start == "B_A_00";
    v.step(stick(0, a_first ? 32767 : -32767, 0));
    CHECK(v.focus_name() == (a_first ? "B_B_00" : "B_A_00"), "the left stick moves the highlight to the neighbor on that side");
    for (int i = 0; i < 10; i++) v.step(stick(0, a_first ? 32767 : -32767, 0));
    CHECK(v.focus() >= 0 && v.focus() < (int)v.target_count(), "held, the highlight stays on a target of the page");
    // the skip prompt page: its button, pressed, shows the page's first target's name; the same press does nothing elsewhere
    v.step(PadState());
    CHECK(v.page_name() == "Gm_OneB", "the page is the skip page");
    v.step(press(albw_input::kY));
    CHECK(!v.shown_name().empty(), "the skip button shows the page's button's name");
    v.step(PadState());
    v.step(press(albw_input::kSelect));
    v.step(press(albw_input::kSelect));
    v.step(press(albw_input::kR));
    CHECK(v.page_name() == "Gm_AppleB" && v.shown_name().empty(), "a page change clears the name");
    v.step(press(albw_input::kY));
    CHECK(v.shown_name().empty(), "off the skip page the skip button shows nothing");
}

static void test_refusals() {
    std::string why;
    {
        Viewer v;
        CHECK(!v.open(dump_path("missing.3ds"), "", "", &why) && !why.empty(), "a missing dump is refused with a message");
        CHECK(why.find("could not be read") != std::string::npos, "the message says the dump could not be read");
    }
    {
        Blob junk(5000, 0x5A);
        std::string p = dump_path("junk.3ds");
        SDL_IOStream* f = SDL_IOFromFile(p.c_str(), "wb");
        SDL_WriteIO(f, junk.data(), junk.size());
        SDL_CloseIO(f);
        Viewer v;
        CHECK(!v.open(p, "", "", &why) && !why.empty(), "a damaged dump is refused with a message");
    }
    {
        const std::string p = dump_path("noarc.3ds");
        CHECK(write_dump(p, {{"World/other.bin", Blob{1, 2, 3}}}), "dump written");
        Viewer v;
        CHECK(!v.open(p, "", "", &why) && !why.empty(), "a dump with no page archive is refused");
    }
    {
        const std::string p = dump_path("badlayout.3ds");
        Blob bad = make_page("Gm_BadB");
        bad.resize(bad.size() / 2);
        CHECK(write_dump(p, {{"Archive/Lyt_Test.arc", make_sarc({{"blyt/Gm_BadB.bflyt", bad}})}}), "dump written");
        Viewer v;
        CHECK(!v.open(p, "", "", &why), "a dump whose only layout is damaged has no pages and is refused");
    }
    {
        const std::string p = dump_path("onebad.3ds");
        Blob bad = make_page("Gm_BadB");
        bad.resize(bad.size() / 2);
        CHECK(write_dump(p, {{"Archive/Lyt_Test.arc", make_sarc({{"blyt/Gm_BadB.bflyt", bad}, {"blyt/Gm_GoodB.bflyt", make_page("Gm_GoodB")}})}}), "dump written");
        Viewer v;
        CHECK(v.open(p, "", "", &why) && v.page_count() == 1 && !v.notes().empty(), "one damaged layout is skipped with a note, the rest is shown");
    }
}

static void test_music() {
    const std::string path = make_world("music.3ds", {"Gm_OneB"}, true);
    {
        Viewer v;   // no code.bin: no sound tables, so no music, said plainly
        std::string why;
        CHECK(v.open(path, "", "", &why), "opens without code.bin");
        CHECK(!v.music_ready() && v.stream_count() == 1 && v.sequence_count() == 1, "the sounds are listed but cannot play");
        v.step(press(albw_input::kY));
        CHECK(v.music_name().empty() && !v.notice().empty(), "Y says there is no music instead of playing a stand-in");
        steps(v, 10);
        CHECK(v.audio_peak() == 0, "nothing is heard");
    }
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "opens");
    v.use_sequence_tables(albw_audio::SeqTables::defaults());
    CHECK(v.music_ready(), "with tables the music is ready");
    v.step(press(albw_input::kY));
    CHECK(v.music_name() == "SE_STREAM", "Y plays the stream");
    steps(v, 30);
    CHECK(v.audio_frames() >= 31 * 3, "audio frames are made every step at the game's cadence (about 3.4 a step)");
    CHECK(v.audio_frames() <= 31 * 4, "and no more than that");
    CHECK(v.audio_peak() >= 4000, "the stream is heard");
    CHECK(v.voices_playing() >= 1, "the stream's voices are playing");
    steps(v, 120);
    CHECK(v.voices_playing() >= 1, "the loop keeps playing past its first pass");
    v.step(press(albw_input::kX));
    CHECK(v.music_name() == "SE_SEQ", "X plays a sequence sound");
    v.step(press(albw_input::kY));
    CHECK(v.music_name() == "SE_STREAM", "Y starts the streams over from the first (there is one)");
}

static bool exists(const std::string& p) { SDL_PathInfo i; return SDL_GetPathInfo(p.c_str(), &i); }

static void test_headless() {
    const std::string dump = make_world("head.3ds", {"Gm_ZooB", "Gm_AppleB"}, true);
    const std::string script = dump_path("head.script");
    {
        const char* text = "# page, highlight, name\n2 R\n6 A\n9 shot\n";
        SDL_IOStream* f = SDL_IOFromFile(script.c_str(), "wb");
        SDL_WriteIO(f, text, strlen(text));
        SDL_CloseIO(f);
    }
    const std::string png = dump_path("head_png");
    const std::string wd = dump_path("head_wd");
    const char* argv[] = {"viewer", "--headless", "--frames", "40", "--script", script.c_str(), "--dump-png", png.c_str(), "--write-dir", wd.c_str(), "--dump", dump.c_str()};
    Args a = parse_args((int)(sizeof argv / sizeof *argv), argv);
    CHECK(a.error.empty() && a.headless && a.frames == 40 && a.dump == dump && a.png_dir == png, "the command line is read");
    HeadlessResult r;
    std::string why;
    CHECK(run_headless(a, &r, &why) == 0, "the headless run succeeds");
    CHECK(r.game_float_mode, "the game loop ran in the 3DS's float mode (denormals flushed)");
    CHECK(r.frames == 40, "it ran the frames asked for");
    CHECK(r.steps == 40, "the 1/60 clock gave one step a frame");
    CHECK(r.pages == 2 && r.page == 1 && r.page_name == "Gm_ZooB", "the scripted R changed the page");
    CHECK(r.shown_name == r.focus_name && !r.shown_name.empty(), "the scripted A showed the highlighted name");
    CHECK(r.audio_frames >= 40 * 3, "audio frames were made");
    CHECK(r.pictures == 2 && exists(png + "/frame_00009.png") && exists(png + "/frame_00039.png"), "a picture for the shot and one for the last frame");
    CHECK(!exists(png + "/frame_00010.png"), "and none for the others");
    // a bad script and a missing dump are plain failures
    std::string bad = dump_path("bad.script");
    {
        const char* text = "3 JUMP\n";
        SDL_IOStream* f = SDL_IOFromFile(bad.c_str(), "wb");
        SDL_WriteIO(f, text, strlen(text));
        SDL_CloseIO(f);
    }
    Args b = a;
    b.script = bad;
    HeadlessResult r2;
    CHECK(run_headless(b, &r2, &why) != 0 && why.find("JUMP") != std::string::npos, "a script naming no button is refused");
    b = a;
    b.dump = dump_path("nothing.3ds");
    CHECK(run_headless(b, &r2, &why) != 0 && !why.empty(), "a missing dump ends the run with a message");
    b = a;
    b.dump.clear();
    CHECK(run_headless(b, &r2, &why) != 0 && why.find("--dump") != std::string::npos, "no dump at all says how to give one");
}

static void test_args() {
    const char* argv[] = {"viewer", "some.3ds", "--frames=7", "--code-bin", "c.bin"};
    Args a = parse_args(5, argv);
    CHECK(a.error.empty() && a.dump == "some.3ds" && a.frames == 7 && a.code_bin == "c.bin" && !a.headless, "a bare path is the dump, both option forms work");
    const char* bad1[] = {"viewer", "--frames", "ten"};
    CHECK(!parse_args(3, bad1).error.empty(), "a bad number is refused");
    const char* bad2[] = {"viewer", "--bogus"};
    CHECK(!parse_args(2, bad2).error.empty(), "an unknown option is refused");
    const char* bad3[] = {"viewer", "--dump"};
    CHECK(!parse_args(2, bad3).error.empty(), "an option with no value is refused");
    std::vector<ScriptEvent> ev;
    std::string why;
    CHECK(parse_script("# c\n\n3 R # now\n5 shot\n", &ev, &why) && ev.size() == 2 && ev[0].frame == 3 && ev[1].action == "shot", "the script format is read");
    CHECK(!parse_script("x R\n", &ev, &why), "a line without a frame is refused");
}

static void test_hud() {
    const std::string path = make_world("hud.3ds", {"Gm_ZooB", "Gm_AppleB"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    CHECK(!v.hud_mode(), "no HUD until asked for");
    v.set_hud("[hud]\nunder_menu = \"dim\"\n");
    CHECK(v.hud_mode() && v.view_width() == kHudViewWidth && v.view_height() == kHudViewHeight, "the HUD view is the top screen's size");
    CHECK(v.image().width == (uint32_t)kHudViewWidth && v.image().height == (uint32_t)kHudViewHeight, "the picture is the HUD view's size");
    bool noted = false;
    for (const std::string& n : v.notes()) noted = noted || (n.find("Gm_HeartInactive") != std::string::npos);
    CHECK(noted, "art the dump lacks is left out with a note naming it, not a failure");
    albw_ui::HudState& s = v.hud_state();
    const int q0 = s.quarters, h0 = s.max_hearts;
    v.step(press(albw_input::kDpadUp));
    CHECK(s.quarters == q0 + 1, "up adds a quarter heart");
    v.step(press(albw_input::kDpadDown)); v.step(press(albw_input::kDpadDown));
    CHECK(s.quarters == q0 - 1, "down takes one off");
    for (int i = 0; i < 100; i++) v.step(press(albw_input::kDpadDown));
    CHECK(s.quarters == 0, "life stops at 0");
    v.step(press(albw_input::kDpadRight));
    CHECK(s.max_hearts == h0 + 1, "right adds a heart container");
    for (int i = 0; i < 30; i++) v.step(press(albw_input::kDpadRight));
    CHECK(s.max_hearts == albw_ui::kHudMaxHearts, "hearts stop at 20");
    for (int i = 0; i < 30; i++) v.step(press(albw_input::kDpadLeft));
    CHECK(s.max_hearts == 1, "and at 1");
    const int r0 = s.rupees;
    v.step(press(albw_input::kA));
    CHECK(s.rupees == r0 + 1, "A adds a rupee");
    v.step(press(albw_input::kR));
    CHECK(s.rupees == r0 + 101, "R adds a hundred");
    for (int i = 0; i < 120; i++) v.step(press(albw_input::kR));
    CHECK(s.rupees == albw_ui::kHudRupeeCap, "rupees stop at the cap");
    for (int i = 0; i < 120; i++) v.step(press(albw_input::kL));
    CHECK(s.rupees >= 0 && s.rupees < 100, "and L takes hundreds off, to 0 at most");
    v.step(press(albw_input::kX));
    CHECK(s.energy == s.energy_max - s.energy_max / 10, "X lowers the gauge a tenth");
    for (int i = 0; i < 20; i++) v.step(press(albw_input::kX));
    CHECK(s.energy == 0, "the gauge stops at empty");
    CHECK(!s.gauge_large, "the small gauge to start with");
    v.step(press(albw_input::kStart));
    CHECK(s.gauge_large, "Start switches to the large gauge");
    const int x0 = s.x_item;
    v.step(stick(0, 32767, 0));
    CHECK(s.x_item == x0 + 1, "the left stick pushed right moves the X item on");
    // with the menu: the same keys change the values while it is closed and the pages while it is open
    const char* toml = "[menu]\nslide_frames = 0\n[page.zoo]\nlayout = \"Gm_ZooB\"\nlabel = \"menu.page.map\"\n[page.apple]\nlayout = \"Gm_AppleB\"\nlabel = \"menu.page.gear\"\n";
    CHECK(v.set_menu(toml, &why), "the menu is added under the HUD");
    CHECK(v.view_width() == kMenuWidth && v.image().height == (uint32_t)kMenuHeight, "with the menu the picture is the menu's");
    const int q1 = s.quarters;
    v.step(press(albw_input::kDpadUp));
    CHECK(s.quarters == q1 + 1, "closed, the menu leaves the keys to the HUD");
    v.step(press(albw_input::kSelect));
    v.step(press(albw_input::kDpadUp));
    CHECK(v.menu_open() && s.quarters == q1 + 1, "open, the same key no longer changes the HUD's values");
}

// ---- the room behind the HUD (docs/scene.md) -----------------------------------------------------------------------------------------

static albw_assets::Stage scene_stage() {
    const Blob b = make_scene_stage();
    albw_assets::ByamlNode root;
    albw_assets::Stage st;
    std::string err;
    CHECK(albw_assets::byaml_parse(b.data(), b.size(), &root, &err) && albw_assets::stage_from_byaml(root, &st, &err), "(setup) the made-up stage reads");
    return st;
}

static void test_scene_choose() {
    const albw_assets::Stage st = scene_stage();
    std::vector<std::string> asked;
    const albw_gfx::cpu::SceneChoice c = albw_gfx::cpu::choose_room_models(st, [&](const std::string& n) { asked.push_back(n); return n == "room_floor"; });
    CHECK(c.models.size() == 3, "the three actors whose model the archive holds are chosen (two objects and the System part)");
    CHECK(c.models.size() == 3 && c.models[0].name == "room_floor" && c.models[0].scale[0] == 2 && c.models[0].position[0] == 100 && c.models[0].position[2] == 0, "the first keeps its scale and translation");
    CHECK(c.models.size() == 3 && c.models[1].rotation[1] == 0.5f && c.models[1].position[2] == -30, "the second keeps its rotation and translation, in the stage's order");
    CHECK(c.models.size() == 3 && c.models[2].position[0] == 5 && c.models[2].scale[0] == 1, "the System part comes last");
    CHECK(c.skipped_unnamed == 2, "the actor named Invalid and the one with no name are counted as unnamed");
    CHECK(c.skipped_no_model == 1 && c.skipped_names.size() == 1 && c.skipped_names[0] == "gone_model", "a name the archive holds no model for is counted and named once");
    bool bad = false;
    for (const std::string& n : asked) bad = bad || n.empty() || n == "Invalid";
    CHECK(asked.size() == 4 && !bad, "the archive is asked only about real names");
}

static void test_scene_cache() {
    albw_gfx::cpu::SceneCache cache;
    int calls = 0;
    auto make = [&](uint8_t shade, bool ok) {
        return [&calls, shade, ok](albw_gfx::cpu::SceneResult* r) {
            calls++;
            r->width = 2; r->height = 1; r->rgba.assign(8, shade);
            return ok;
        };
    };
    const albw_gfx::cpu::SceneResult* a = cache.get("one", make(10, true));
    CHECK(a && calls == 1 && a->rgba[0] == 10, "the first request draws");
    const albw_gfx::cpu::SceneResult* b = cache.get("one", make(99, true));
    CHECK(b == a && calls == 1 && b->rgba[0] == 10, "the same key reuses the picture and draws nothing");
    const albw_gfx::cpu::SceneResult* c = cache.get("two", make(20, true));
    CHECK(c && calls == 2 && c->rgba[0] == 20 && cache.renders() == 2, "another key (another size or room) draws again");
    CHECK(cache.get("bad", make(30, false)) == nullptr && calls == 3, "a draw that fails gives nothing");
    CHECK(cache.get("bad", make(30, true)) == nullptr && calls == 3, "and is not tried again for the same key");
    cache.clear();
    CHECK(cache.get("bad", make(40, true)) != nullptr && calls == 4, "clearing lets the same key draw again");
}

static std::shared_ptr<const std::vector<uint8_t>> room_file(const char* name = "room_floor") {
    return std::make_shared<const std::vector<uint8_t>>(make_room_model(name));
}

static void test_scene_geometry() {
    using namespace albw_gfx::cpu;
    SceneModel m;
    m.label = "room";
    m.file = room_file();
    float lo[3], hi[3];
    CHECK(scene_model_bounds(m, lo, hi) && lo[0] == 0 && lo[1] == 2 && lo[2] == 0 && hi[0] == 10 && hi[1] == 6 && hi[2] == 10, "the box of the made-up model is 10 by 4 by 10, from height 2");
    float y = 0;
    CHECK(scene_floor_height({m}, 5, 5, &y) && y == 2, "the floor is the lowest surface that faces up: the shelf above it and the ceiling do not count");
    CHECK(!scene_floor_height({m}, 20, 5, &y) && !scene_floor_height({m}, 5, -1, &y), "outside the square there is no floor");
    SceneModel moved = m;
    moved.scale[0] = moved.scale[1] = moved.scale[2] = 2;
    moved.position[0] = 100;
    CHECK(scene_model_bounds(moved, lo, hi) && lo[0] == 100 && hi[0] == 120 && lo[1] == 4 && hi[1] == 12 && hi[2] == 20, "scale and translation place the model");
    CHECK(scene_floor_height({moved}, 110, 10, &y) && y == 4 && !scene_floor_height({moved}, 5, 5, &y), "the floor moves with it");
    SceneModel turned = m;
    turned.rotation[1] = 3.14159265f;
    CHECK(scene_model_bounds(turned, lo, hi) && lo[0] > -10.001f && lo[0] < -9.999f && hi[0] > -0.001f && hi[0] < 0.001f && lo[2] > -10.001f && hi[2] < 0.001f && lo[1] == 2, "a half turn about the vertical axis puts the square on the other side of the origin");
    SceneModel low = m;
    low.position[1] = -1;
    CHECK(scene_floor_height({m, low}, 5, 5, &y) && y == 1, "over several models the floor is the lowest one");
    SceneModel bad;
    bad.file = std::make_shared<const std::vector<uint8_t>>(std::vector<uint8_t>{1, 2, 3});
    CHECK(!scene_model_bounds(bad, lo, hi) && !scene_floor_height({bad}, 0, 0, &y), "a file that is not a model has no box and no floor");
}

static void test_scene_render_falls_back() {
    using namespace albw_gfx::cpu;
    SceneModel m;
    m.label = "room";
    m.file = room_file();
    SceneAssets assets;
    SceneResult r;
    SceneCamera cam;
    CHECK(!render_scene({m}, assets, cam, &r), "a model that cannot be drawn (no material, no shader) draws nothing");
    CHECK(r.width == 400 && r.height == 240 && r.rgba.size() == 400 * 240 * 4 && r.meshes_drawn == 0, "the picture is still 400 by 240, empty");
    CHECK(r.rgba[0] == 40 && r.rgba[1] == 52 && r.rgba[2] == 72 && r.rgba[3] == 255, "and holds the clear color");
    CHECK(!r.notes.empty(), "the reason is in the notes");
    SceneModel nofile;
    nofile.label = "nothing";
    CHECK(!render_scene({nofile}, assets, cam, &r) && !r.notes.empty(), "a model with no file is noted, not drawn");
}

static bool has_note(const std::vector<std::string>& notes, const char* part) {
    for (const std::string& n : notes)
        if (n.find(part) != std::string::npos) return true;
    return false;
}

static void test_scene_loader() {
    std::map<std::string, Blob> files;
    files["World/Byaml/MadeUp_stage.byaml"] = make_scene_stage();
    files["Archive/MadeUp.szs"] = make_sarc({{"World/MapActor/room_floor.bch", make_room_model()}});
    SceneLoader loader([&](const std::string& p, std::vector<uint8_t>* out) {
        auto it = files.find(p);
        if (it == files.end()) return false;
        *out = it->second;
        return true;
    });
    albw_gfx::cpu::SceneResult r;
    SceneReport rep;
    CHECK(!loader.render("MadeUp", 0, &r, &rep), "the made-up room cannot be drawn without the game's shaders");
    CHECK(rep.placed_actors == 3 && rep.models_drawn == 3, "the three placed actors each hand their model over");
    CHECK(rep.skipped_unnamed == 2 && rep.skipped_no_model == 1 && rep.skipped_names.size() == 1 && rep.skipped_names[0] == "gone_model", "the skipped actors are counted and named");
    CHECK(rep.room_name == "room_floor" && !rep.link_drawn, "the camera is on a placed model and Link is left out when his model is missing");
    CHECK(has_note(rep.notes, "Link's model was not found"), "the missing Link is noted");
    CHECK(has_note(rep.notes, "vertex shader") || has_note(rep.notes, "material"), "so is the reason nothing drew");
    CHECK(!loader.render("MadeUp", 99, &r, &rep) && rep.room_name == "room_floor" && rep.placed_actors == 3, "a room number past the last is held to the last");
    CHECK(!loader.render("Nowhere", 0, &r, &rep) && has_note(rep.notes, "no stage file"), "a stage the copy lacks is noted");
    files["World/Byaml/Nowhere_stage.byaml"] = make_scene_stage();
    CHECK(!loader.render("Nowhere", 0, &r, &rep) && has_note(rep.notes, "archive"), "a stage with no archive is noted");
    // no actor names a model the archive holds: the stand-in is the archive's room-named model, at the origin, said so
    files["Archive/Nowhere.szs"] = make_sarc({{"World/MapActor/idr_made.bch", make_room_model("idr_made")}, {"World/MapActor/prop_small.bch", make_room_model("prop_small")}});
    CHECK(!loader.render("Nowhere", 0, &r, &rep) && rep.placed_actors == 1 && rep.room_name == "idr_made", "with no named model the room-named one of the archive stands in");
    CHECK(has_note(rep.notes, "stands in"), "and the note says so");
    files["Archive/Nowhere.szs"] = make_sarc({{"World/MapActor/prop_small.bch", make_room_model("prop_small")}});
    CHECK(!loader.render("Nowhere", 0, &r, &rep) && rep.placed_actors == 0 && has_note(rep.notes, "no static room model"), "with nothing that looks like a room there is nothing to draw, and it is noted");
}

static void test_scene_viewer() {
    const std::string path = make_world("scene.3ds", {"Gm_ZooB", "Gm_AppleB"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    v.set_hud("");
    // a room that cannot be drawn (the dump has no stage): the stand-in view and a note
    CHECK(!v.set_scene("Nope", 0) && !v.scene_ready(), "a stage the dump lacks is not drawn");
    CHECK(has_note(v.notes(), "scene: ") && has_note(v.notes(), "stand-in"), "and the terminal's notes say so");
    CHECK(v.image().rgba[(200 * kHudViewWidth + 200) * 4] == 0x1E, "the stand-in color is shown instead");
    // a room drawn by a stand-in renderer: drawn once, shown under the HUD and the menu
    int draws = 0;
    v.use_scene_renderer([&](const std::string& stage, int room, albw_gfx::cpu::SceneResult* r, SceneReport* rep) {
        draws++;
        CHECK(stage == "Room" && (room == 3 || room == 4), "the renderer is asked for the stage and room given");
        r->width = 400; r->height = 240;
        r->rgba.assign(400 * 240 * 4, 0);
        for (size_t i = 0; i < r->rgba.size(); i += 4) { r->rgba[i] = 200; r->rgba[i + 1] = 10; r->rgba[i + 2] = 10; r->rgba[i + 3] = 255; }
        rep->room_name = "made_up";
        return true;
    });
    CHECK(v.set_scene("Room", 3) && v.scene_ready() && draws == 1, "the room is drawn when the scene opens");
    const int renders0 = v.scene_renders();
    auto px = [&](int x, int y) { const uint8_t* p = &v.image().rgba[((size_t)y * kHudViewWidth + (size_t)x) * 4]; return (p[0] << 16) | (p[1] << 8) | p[2]; };
    CHECK(px(200, 200) == ((200 << 16) | (10 << 8) | 10), "the room's picture is under the HUD, where the HUD draws nothing");
    for (int i = 0; i < 5; i++) { v.step(press(albw_input::kDpadUp)); (void)v.image(); }
    CHECK(draws == 1 && v.scene_renders() == renders0, "frames and key presses do not draw it again");
    CHECK(v.scene_report().room_name == "made_up", "the report is kept");
    const char* toml = "[menu]\nslide_frames = 0\n[page.zoo]\nlayout = \"Gm_ZooB\"\nlabel = \"menu.page.map\"\n[page.apple]\nlayout = \"Gm_AppleB\"\nlabel = \"menu.page.gear\"\n";
    CHECK(v.set_menu(toml, &why), "the menu is added");
    CHECK(draws == 1, "adding the menu does not draw it again");
    auto mpx = [&](int x, int y) { const uint8_t* p = &v.image().rgba[((size_t)y * kMenuWidth + (size_t)x) * 4]; return (p[0] << 16) | (p[1] << 8) | p[2]; };
    CHECK(mpx(200, kMenuHeader + 200) == ((200 << 16) | (10 << 8) | 10), "closed, the menu shows the room whole under its header");
    v.step(press(albw_input::kSelect));
    CHECK(v.menu_open(), "(setup) the menu opens");
    CHECK(mpx(10, kMenuHeader + 120) == ((89 << 16) | (26 << 8) | 34), "open, the room beside the page is dimmed toward the stand-in color");
    CHECK(draws == 1, "the room is still the one picture");
    // another stage draws again
    CHECK(v.set_scene("Room", 4) && draws == 2 && v.scene_renders() == renders0 + 1, "a new scene draws once more");
}


// ---- the map page (docs/map.md) ----

static std::function<bool(const std::string&, std::vector<uint8_t>*)> made_up_map_files() {
    std::map<std::string, Blob> f;
    f["World/Byaml/FieldLight_course.byaml"] = make_map_course();
    f["World/Byaml/StageA_stage.byaml"] = make_map_stage_a();
    f["World/Byaml/StageB_stage.byaml"] = make_map_stage_b();
    return [f](const std::string& path, std::vector<uint8_t>* out) {
        auto it = f.find(path);
        if (it == f.end()) return false;
        *out = it->second;
        return true;
    };
}

static void test_map_model() {
    using namespace albw_ui;
    float tx = 0, ty = 0;
    map_texture_offset(10, -20, &tx, &ty);
    CHECK(tx == 19.0625f && ty == -38.125f, "a world position is 1.90625 texture pixels a unit, as the game's marker code has it");
    MapView v;
    CHECK(v.zoom_count() == 3 && v.zoom_level() == 0 && v.scale() == 184.0f / 512.0f, "the whole world is the box over the texture: 184 / 512");
    CHECK(v.pan_limit() == 0, "the whole world has nowhere to pan");
    v.pan_by(50, 50);
    CHECK(v.pan_x() == 0 && v.pan_y() == 0, "a pan on the whole-world view changes nothing");
    v.zoom_in();
    CHECK(v.zoom_level() == 1 && v.scale() == 2 * 184.0f / 512.0f && v.pan_limit() == 128, "200% halves the view: the pan may reach 128 texture pixels");
    v.zoom_in();
    v.zoom_in();
    CHECK(v.zoom_level() == 2 && v.pan_limit() == 192, "zoom stops at the last level; 400% may pan 192");
    v.pan_by(500, -500);
    CHECK(v.pan_x() == 192 && v.pan_y() == -192, "the pan stops at the limit each way");
    v.pan_by(-100, 100);
    CHECK(v.pan_x() == 92 && v.pan_y() == -92, "and moves back from it");
    v.zoom_out();
    CHECK(v.zoom_level() == 1 && v.pan_x() == 92 && v.pan_y() == -92, "zooming out keeps a pan that still fits");
    v.zoom_out();
    v.zoom_out();
    CHECK(v.zoom_level() == 0 && v.pan_x() == 0 && v.pan_y() == 0, "the whole world is centered again");
    float sx = 0, sy = 0;
    v.to_screen(0, 0, 145, 104, &sx, &sy);
    CHECK(sx == 145 && sy == 104, "the world's origin is the box's center");
    v.to_screen(10, 20, 145, 104, &sx, &sy);
    CHECK(std::abs(sx - (145 + 19.0625f * 0.359375f)) < 1e-4f && std::abs(sy - (104 + 38.125f * 0.359375f)) < 1e-4f, "x goes right and z goes down on the screen");
    v.zoom_in();
    v.zoom_in();
    v.center_on(50, 0);
    v.to_screen(50, 0, 145, 104, &sx, &sy);
    CHECK(std::abs(sx - 145) < 1e-3f && std::abs(sy - 104) < 1e-3f, "centering on a place puts it at the box's center");
    v.center_on(300, 0);
    CHECK(v.pan_x() == 192, "a place beyond the limit is centered as far as the view may go");
    v.switch_world();
    CHECK(v.world() == MapWorld::Lorule && v.pan_x() == 0, "the world switch goes to Lorule and re-centers");
    v.switch_world();
    CHECK(v.world() == MapWorld::Hyrule, "and back to Hyrule");
    CHECK(!v.maiamai_on(), "the Maiamai are off until asked for");
    v.toggle_maiamai();
    CHECK(v.maiamai_on(), "the toggle turns them on");

    MapConfig c;
    parse_map_config("", &c);
    CHECK(c.errors.empty() && c.zoom_percent == std::vector<int>({100, 200, 400}) && c.maiamai_button == "y" && c.zoom_in_button == "zr", "no file keeps the defaults");
    parse_map_config("[map]\nzoom_percent = [\"150\", \"300\", \"800\"]\npan_speed = 10\nmaiamai_button = \"b\"\nworld_button = \"\"\nbell_button = \"start\"\nunknown_key = 1\n", &c);
    CHECK(c.errors.empty() && c.zoom_percent == std::vector<int>({100, 150, 300, 800}) && c.pan_speed == 10 && c.maiamai_button == "b" && c.world_button.empty() &&
              c.bell_button == "start",
          "a file's levels follow the whole-world level, and its buttons and speed are taken; an unknown key is ignored");
    parse_map_config("[map]\nzoom_percent = [\"300\", \"200\"]\npan_speed = 0\nmaiamai_button = \"q\"\n", &c);
    CHECK(c.errors.size() == 3 && c.zoom_percent == std::vector<int>({100, 200, 400}) && c.pan_speed == 6 && c.maiamai_button == "y", "a level list that falls, a speed of 0 and a button that is not one are refused and keep the defaults");
    parse_map_config("[map]\nzoom_percent = [\"50\"]\n", &c);
    CHECK(c.errors.size() == 1 && c.zoom_percent.size() == 3, "a level under 100 is refused");
    parse_map_config("[map]\nzoom_percent = \"200\"\n", &c);
    CHECK(c.errors.size() == 1, "a level that is not a list is refused");
    MapConfig one;
    one.zoom_percent = {100};
    MapView w(one);
    w.zoom_in();
    CHECK(w.zoom_level() == 0, "a config with the whole world only does not zoom");
}

static void test_map_loader() {
    MapWorldData d;
    load_map_world(made_up_map_files(), albw_ui::MapWorld::Hyrule, &d);
    CHECK(d.stages_listed == 3 && d.stages_read == 2 && d.total == 3 && d.markers.size() == 3, "two stages read of three listed; three Maiamai placed of the three the course has");
    CHECK(d.markers.size() == 3 && d.markers[0].number == 1 && d.markers[1].number == 2 && d.markers[2].number == 3, "they come in number order, as the data numbers them");
    CHECK(d.markers.size() == 3 && d.markers[0].x == -26 && d.markers[0].z == 11 && d.markers[1].x == 11 && d.markers[1].z == 22 && d.markers[2].x == 13 && d.markers[2].z == 16,
          "each is its stage's origin plus its place in the stage");
    CHECK(!d.markers[0].rescued && !d.markers[1].rescued && !d.markers[2].rescued, "none shows as rescued: the save link does not exist yet");
    bool missing = false, no_art = false;
    for (const std::string& n : d.notes) {
        missing = missing || n.find("StageMissing") != std::string::npos;
        no_art = no_art || n.find("without it") != std::string::npos;
    }
    CHECK(missing && no_art && d.art.rgba.empty(), "the unreadable stage and the missing picture are said in notes, and the picture is left empty");
    MapWorldData dark;
    load_map_world(made_up_map_files(), albw_ui::MapWorld::Lorule, &dark);
    CHECK(dark.markers.empty() && dark.total == 0 && !dark.notes.empty(), "a world whose course file is missing has no markers and says so");
    MapWorldData none;
    load_map_world([](const std::string&, std::vector<uint8_t>*) { return false; }, albw_ui::MapWorld::Hyrule, &none);
    CHECK(none.markers.empty() && none.notes.size() == 2, "a copy with no map files gives two notes and nothing else");
    // a stage list that is not the shape the game's is refused
    albw_assets::ByamlNode bad;
    std::vector<albw_assets::CourseStage> cs;
    std::string err;
    CHECK(!albw_assets::course_stages_from_byaml(bad, &cs, &err) && cs.empty(), "a course whose root is not a hash is refused");
}

static void test_map_viewer() {
    const std::string path = make_world("map.3ds", {"Gm_FieldMap"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    CHECK(v.set_menu("[page.map]\nlayout = \"Gm_FieldMap\"\nlabel = \"menu.page.map\"\n[map]\nzoom_percent = [\"200\", \"400\"]\npan_speed = 8\n", &why), "the menu takes the map page");
    v.use_map_reader(made_up_map_files());
    CHECK(v.map_view() && !v.map_view()->maiamai_on(), "the map has its view, markers off");
    v.step(press(albw_input::kSelect));
    v.image();
    CHECK(v.map_markers_drawn() == 0, "no marker is drawn while they are off");
    v.step(press(albw_input::kY));
    v.image();
    CHECK(v.map_view()->maiamai_on() && v.map_markers_drawn() == 3, "Y turns the markers on: three are drawn");
    // the buttons under the map are targets the d-pad reaches
    bool reached[4] = {false, false, false, false};
    for (int i = 0; i < 40; i++) {
        const std::string n = v.focus_name();
        if (n == "Our_Maiamai") reached[0] = true;
        if (n == "Our_World") reached[1] = true;
        if (n == "Our_Zoom") reached[2] = true;
        if (n == "Our_Bell") reached[3] = true;
        v.step(press(i < 20 ? albw_input::kDpadDown : albw_input::kDpadRight));
        v.step(PadState());
    }
    CHECK(reached[0] || reached[1] || reached[2] || reached[3], "the d-pad reaches our buttons");
    // each button by its name: put the focus on it, press A
    auto focus_on = [&](const char* name) {
        const uint32_t seq[3] = {albw_input::kDpadDown, albw_input::kDpadLeft, albw_input::kDpadRight};   // to the row, to its left end, then along it
        for (int k = 0; k < 3; k++)
            for (int i = 0; i < 8; i++) {
                if (k == 2 && v.focus_name() == name) break;
                v.step(press(seq[k]));
                v.step(PadState());
            }
        return v.focus_name() == name;
    };
    CHECK(focus_on("Our_World"), "the world button can be focused");
    v.step(press(albw_input::kA));
    CHECK(v.map_view()->world() == albw_ui::MapWorld::Lorule, "A on it switches to Lorule");
    v.image();
    CHECK(v.map_markers_drawn() == 0, "Lorule has no markers in the made-up files");
    v.step(press(albw_input::kX));
    CHECK(v.map_view()->world() == albw_ui::MapWorld::Hyrule, "the X binding switches back");
    CHECK(focus_on("Our_Zoom"), "the zoom button can be focused");
    v.step(press(albw_input::kA));
    CHECK(v.map_view()->zoom_level() == 1, "A on it zooms in a level");
    v.step(press(albw_input::kA));
    v.step(press(albw_input::kA));
    CHECK(v.map_view()->zoom_level() == 0, "and past the last level it goes back to the whole world");
    CHECK(focus_on("Our_Maiamai"), "the Maiamai button can be focused");
    v.step(press(albw_input::kA));
    CHECK(!v.map_view()->maiamai_on(), "A on it turns the markers off");
    CHECK(focus_on("Our_Bell"), "the bell button can be focused");
    v.step(press(albw_input::kA));
    CHECK(!v.shown_name().empty() && v.shown_name().find("Our_") == std::string::npos && v.shown_name().find("bell") != std::string::npos, "the bell shows its name and does nothing else");
    // zoom with the pad's triggers; the right stick pans only while zoomed in
    v.step(press(albw_input::kZR));
    CHECK(v.map_view()->zoom_level() == 1, "ZR zooms in");
    PadState right;
    right.rstick_x = (int16_t)albw_input::kStickMax;
    for (int i = 0; i < 5; i++) v.step(right);
    CHECK(v.map_view()->pan_x() > 30 && v.map_view()->pan_x() <= 40 && v.map_view()->pan_y() == 0 && v.menu_page() == 0, "the right stick pans five steps of the file's speed, and turns no page");
    PadState small;
    small.rstick_x = 3000;
    const float before = v.map_view()->pan_x();
    v.step(small);
    CHECK(v.map_view()->pan_x() == before, "a push inside the dead zone does not pan");
    for (int i = 0; i < 100; i++) v.step(right);
    CHECK(v.map_view()->pan_x() == v.map_view()->pan_limit(), "the pan stops at the edge of the map");
    v.step(press(albw_input::kZL));
    CHECK(v.map_view()->zoom_level() == 0 && v.map_view()->pan_x() == 0, "ZL zooms out and the whole world is centered");
    v.step(press(albw_input::kB));
    v.step(press(albw_input::kY));
    CHECK(!v.map_view()->maiamai_on(), "with the menu closed Y is not the map's");
}

// ---- the dump alone (docs/code-bin.md) ----

static std::string read_text(const std::string& path) {
    size_t n = 0;
    void* d = SDL_LoadFile(path.c_str(), &n);
    if (!d) return "";
    std::string r((const char*)d, n);
    SDL_free(d);
    return r;
}

static void test_dump_only() {
    // the remembered path: one line changes and every other line stays
    SDL_CreateDirectory("dump_only_scratch");
    const std::string f = "dump_only_scratch/settings.toml";
    const std::string text = "# top comment\n[viewer]\n# the dump\ndump = \"\"\ncode_bin = \"\"\nscale = 0\n[text]\nlanguage = \"auto\"\ndump = \"other table\"\n";
    SDL_SaveFile(f.c_str(), text.data(), text.size());
    CHECK(albw_settings::remember_setting(f, "viewer", "dump", "/games/a \"b\".3ds"), "a setting is remembered");
    std::string got = read_text(f);
    CHECK(got == "# top comment\n[viewer]\n# the dump\ndump = \"/games/a \\\"b\\\".3ds\"\ncode_bin = \"\"\nscale = 0\n[text]\nlanguage = \"auto\"\ndump = \"other table\"\n",
          "only the key's line changes; comments, other keys and the other table's key of the same name stay");
    albw_input::TomlDoc doc;
    std::vector<std::string> problems;
    CHECK(albw_settings::load_settings_file(f, &doc, &problems) && doc.values["viewer.dump"].str == "/games/a \"b\".3ds" && doc.values["text.dump"].str == "other table",
          "the file reads back with the path, quotes and all");
    CHECK(albw_settings::remember_setting(f, "viewer", "dump", "/second.3ds") && read_text(f).find("second") != std::string::npos && read_text(f).find("games") == std::string::npos,
          "remembering again replaces the line");
    const std::string nokey = "[viewer]\nscale = 0\n[text]\nx = 1\n";
    SDL_SaveFile(f.c_str(), nokey.data(), nokey.size());
    CHECK(albw_settings::remember_setting(f, "viewer", "dump", "/d.3ds") && read_text(f) == "[viewer]\ndump = \"/d.3ds\"\nscale = 0\n[text]\nx = 1\n", "a missing key goes in under its table");
    const std::string notable = "[text]\nx = 1\n";
    SDL_SaveFile(f.c_str(), notable.data(), notable.size());
    CHECK(albw_settings::remember_setting(f, "viewer", "dump", "/d.3ds") && read_text(f) == "[text]\nx = 1\n\n[viewer]\ndump = \"/d.3ds\"\n", "a missing table is added at the end");
    const std::string crlf = "[viewer]\r\ndump = \"\"\r\n";
    SDL_SaveFile(f.c_str(), crlf.data(), crlf.size());
    CHECK(albw_settings::remember_setting(f, "viewer", "dump", "/d.3ds") && read_text(f) == "[viewer]\r\ndump = \"/d.3ds\"\r\n", "a file's line endings are kept");
    CHECK(!albw_settings::remember_setting("dump_only_scratch/nothing.toml", "viewer", "dump", "x"), "a file that is not there is refused");

    // a dump with no ExeFS (the made-up image has none): the viewer says the code cannot be read, plainly, and does not count the code as checked
    const std::string path = make_world("dumponly.3ds", {"Gm_OneB"}, true);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "a dump opens with no code.bin given");
    bool said = false;
    for (const std::string& n : v.notes()) said = said || (n.find("code could not be read") != std::string::npos && n.find("No music") != std::string::npos);
    CHECK(said && !v.code_checked() && !v.music_ready(), "a made-up image with no ExeFS says its code cannot be read, in words, and gives no music");
    // an encrypted dump (its RomFS no longer matches the hash in the header) is refused at the door with the kit's words
    {
        size_t n = 0;
        void* raw = SDL_LoadFile(path.c_str(), &n);
        std::vector<uint8_t> bytes((const uint8_t*)raw, (const uint8_t*)raw + n);
        SDL_free(raw);
        bytes[0x1000 + 0x10] ^= 0x5A;
        const std::string enc = dump_path("dumponly_encrypted.3ds");
        SDL_SaveFile(enc.c_str(), bytes.data(), bytes.size());
        Viewer ve;
        std::string why_enc;
        CHECK(!ve.open(enc, "", "", &why_enc) && why_enc.find("GodMode9") != std::string::npos && why_enc.find("encrypted") != std::string::npos, "an encrypted dump is refused with the GodMode9 message");
    }
    // a developer's code.bin is used as it is and is not what gets a dump remembered
    const Blob nothing(64, 0);
    SDL_SaveFile("dump_only_scratch/code.bin", nothing.data(), nothing.size());
    Viewer w;
    CHECK(w.open(path, "dump_only_scratch/code.bin", "", &why) && !w.code_checked(), "an override file is used without a check, so it does not get the dump remembered");
}

// ---- room music (docs/sound.md) ----

// A made-up code.bin: only the places the room music reads (the US build's addresses), with made-up names. Field names are T_F<i> (entry 2 is SE_SEQ), dungeon names T_D<i>
// (entry 3 null), group names empty except group 4 (SE_STREAM, in the made-up sound archive) and group 5 (a null pointer the start-up code does not fill);
// groups 3, 7, 10, 13 and 21 are null as in the file the start-up code works on.
static Blob made_up_code() {
    Blob code(0x713000 - 0x100000, 0);
    uint32_t pool = 0x6F9000;
    auto put_word = [&](uint32_t address, uint32_t v) { for (int i = 0; i < 4; i++) code[address - 0x100000 + (uint32_t)i] = (uint8_t)(v >> (8 * i)); };
    auto put_text = [&](uint32_t address, const std::string& t) { memcpy(&code[address - 0x100000], t.c_str(), t.size() + 1); };
    auto name = [&](const std::string& t) { const uint32_t at = pool; put_text(at, t); pool += (uint32_t)t.size() + 1; return at; };
    const uint32_t empty = 0x6F8404;
    for (int i = 0; i < 27; i++) put_word(0x7121C0 + 4 * (uint32_t)i, name(i == 2 ? std::string("SE_SEQ") : "T_F" + std::to_string(i)));
    for (int i = 0; i < 11; i++) put_word(0x712390 + 4 * (uint32_t)i, i == 3 ? 0 : name("T_D" + std::to_string(i)));
    for (int i = 0; i < 37; i++) {
        uint32_t v = empty;
        if (i == 4) v = name("SE_STREAM");
        else if (i == 3 || i == 5 || i == 7 || i == 10 || i == 13 || i == 21) v = 0;
        put_word(0x7122D4 + 4 * (uint32_t)i, v);
    }
    put_text(0x5385F4, "T_TELEPATHY");
    put_text(0x53860C, "T_EVENT_MEDIUM");
    put_text(0x538940, "T_DEMO%d");
    put_text(0x53894C, "T_RENTAL");
    put_text(0x538960, "T_BARRIER");
    put_text(0x538EF8, "_L%d");
    return code;
}

static RoomMusicTables made_up_tables() {
    const Blob code = made_up_code();
    RoomMusicTables t;
    std::string why;
    CHECK(read_room_music_tables(code.data(), code.size(), &t, &why), "the made-up code's tables are read");
    return t;
}

static RoomMusic choose(const RoomMusicTables& t, int kind, int sub, int group, std::set<int> flags = {}, std::set<std::string> playing = {}) {
    RoomMusicInput in;
    in.room.kind = kind; in.room.sub = sub; in.room.group = group;
    in.flags = flags;
    in.playing = playing;
    return choose_room_music(t, in);
}

static void test_room_music_tables() {
    const Blob code = made_up_code();
    RoomMusicTables t;
    std::string why;
    CHECK(read_room_music_tables(code.data(), code.size(), &t, &why), "the tables are read from the code");
    CHECK(t.field.size() == 27 && t.field[0] == "T_F0" && t.field[26] == "T_F26", "27 field names, in order");
    CHECK(t.dungeon.size() == 11 && t.dungeon[0] == "T_D0" && t.dungeon[10] == "T_D10", "11 dungeon names");
    CHECK(t.group.size() == 37 && t.group[4] == "SE_STREAM" && t.group[0].empty(), "37 group names, an empty one where the code points at the empty string");
    CHECK(t.telepathy == "T_TELEPATHY" && t.demo_format == "T_DEMO%d" && t.level_format == "_L%d", "the names and formats the code holds");
    // what the start-up code at 0x005C1AE4 fills in
    CHECK(t.group[3] == "T_F11" && t.group[7] == "T_F12" && t.group[13] == "T_F12" && t.group[10] == "T_F8" && t.group[21] == "T_F14", "the group entries the start-up code fills come from the field table");
    CHECK(t.dungeon[3] == "T_F9" && !t.dungeon_null[3], "dungeon entry 3 is the field table's ninth");
    CHECK(t.group_null[5] && !t.group_null[3], "an entry that stays null is known as null");
    // refusals
    CHECK(!read_room_music_tables(code.data(), 1000, &t, &why) && !why.empty(), "a code.bin that ends before the tables is refused");
    Blob bad = code;
    bad[0x7121C0 - 0x100000] = 0xFF; bad[0x7121C1 - 0x100000] = 0xFF; bad[0x7121C2 - 0x100000] = 0xFF; bad[0x7121C3 - 0x100000] = 0x7F;
    CHECK(!read_room_music_tables(bad.data(), bad.size(), &t, &why), "a pointer outside code.bin is refused");
    bad = code;
    bad[0x6F9000 - 0x100000] = 0x01;
    CHECK(!read_room_music_tables(bad.data(), bad.size(), &t, &why), "a name with a control byte is refused");
    bad = code;
    bad[0x538940 - 0x100000 + 3] = '%';
    CHECK(!read_room_music_tables(bad.data(), bad.size(), &t, &why), "a format with two numbers is refused");
}

static void test_room_music_choose() {
    const RoomMusicTables t = made_up_tables();
    RoomMusic r = choose(t, 0, 0, 0);
    CHECK(r.status == RoomMusicStatus::Chosen && r.name == "T_F1", "a field on the first visit (no flag set) starts with its intro");
    CHECK(r.consulted == std::vector<int>({0xFB, 0x174, 0x1, 0xA6}), "and the flags it asked about are listed in the order the code asks");
    CHECK(choose(t, 0, 0, 0, {0xA6}).name == "T_F0", "flag A6 set: the plain field music");
    CHECK(choose(t, 0, 0, 0, {1}).name == "SE_SEQ", "flag 1 set and E1 not: the first-time music");
    CHECK(choose(t, 0, 0, 0, {1, 0xE1}).name == "T_F1", "flags 1 and E1 set: back to the intro");
    CHECK(choose(t, 0, 0, 0, {}, {"T_F1"}).name == "T_F1", "the intro already playing stays");
    CHECK(choose(t, 0, 0, 0, {0xFB}).status == RoomMusicStatus::Silent, "flag FB without 136: nothing is chosen");
    CHECK(choose(t, 0, 0, 0, {0xFB, 0x136}).name == "T_F1", "FB and 136: the field again");
    CHECK(choose(t, 0, 0, 0, {0x174, 0x156}).status == RoomMusicStatus::Silent, "174 and 156 without 175, 176 silence the field");
    CHECK(choose(t, 0, 0, 0, {0x174, 0x156}, {"T_TELEPATHY"}).name == "T_F1", "unless the telepathy sound is playing");
    CHECK(choose(t, 0, 0, 0, {0x174, 0x156, 0x175}).name == "T_F1", "or 175 is set");
    // the dark field
    CHECK(choose(t, 1, 0, 0).name == "T_F6", "the dark field starts with its intro");
    CHECK(choose(t, 1, 0, 0, {0x20A}).name == "T_F5", "flag 20A set: the plain dark music");
    CHECK(choose(t, 1, 0, 0, {0x20A}).consulted == std::vector<int>({0x29E, 0x20A}), "asking 29E then 20A");
    CHECK(choose(t, 1, 0, 0, {0x29E}).name == "T_F7", "flag 29E: the final dark music");
    CHECK(choose(t, 1, 0, 0, {}, {"T_F5"}).name == "T_F5", "the dark music already playing stays");
    {
        RoomMusicInput in;
        in.room.kind = 1; in.flags = {0x20A}; in.entry_check = true;
        CHECK(choose_room_music(t, in).name == "T_F6", "the untraced entry check gives the intro");
    }
    // by kind
    CHECK(choose(t, 4, 0, 0).name == "T_F12" && choose(t, 5, 3, 0).name == "T_F12" && choose(t, 22, 0, 0).name == "T_F12" && choose(t, 23, 0, 0).name == "T_F12", "caves: kinds 4, 5, 22, 23");
    CHECK(choose(t, 7, 0, 0).name == "T_F16", "kind 7");
    CHECK(choose(t, 24, 0, 0).name == "T_F20" && choose(t, 26, 0, 0).name == "T_F20", "kinds 24 to 26");
    CHECK(choose(t, 3, 0, 0).status == RoomMusicStatus::Silent && choose(t, 21, 0, 0).status == RoomMusicStatus::Silent && choose(t, 27, 0, 0).status == RoomMusicStatus::Silent,
          "kinds 3, 21 and 27 and up choose nothing");
    CHECK(choose(t, 10, 0, 0).name == "T_D1" && choose(t, 19, 0, 0).name == "T_D10" && choose(t, 13, 0, 0).name == "T_D4", "kinds 10 to 19 take the dungeon entry kind - 9");
    CHECK(choose(t, 9, 1, 0).name == "T_D0", "kind 9 takes the first dungeon entry");
    CHECK(choose(t, 9, 2, 0).name == "T_EVENT_MEDIUM" && choose(t, 9, 2, 0, {0xFA}).name == "T_D0", "kind 9, room 2: the event music until FA is set");
    CHECK(choose(t, 12, 2, 0).name == "T_F9", "kind 12: the dungeon entry the start-up code filled");
    CHECK(choose(t, 12, 5, 0).name == "T_F24" && choose(t, 12, 5, 0, {0x1A4}).status == RoomMusicStatus::Silent, "kind 12, room 5: until 1A4 is set");
    CHECK(choose(t, 8, 3, 0).name == "T_DEMO4" && choose(t, 8, 9, 0).name == "T_DEMO10" && choose(t, 8, 10, 0).status == RoomMusicStatus::Silent, "kind 8 names the demo by its number, to 10");
    CHECK(choose(t, 20, 0, 0).name == "T_F10" && choose(t, 20, 0, 0, {0x2C6, 0x2CA}).name == "T_F10_L3", "kind 20: the last castle's level in the name");
    // by group
    CHECK(choose(t, 0, 0, 4).name == "SE_STREAM", "a group with its own name");
    CHECK(choose(t, 0, 0, 3).name == "T_F11", "a group whose entry the start-up code filled");
    CHECK(choose(t, 0, 0, 1).status == RoomMusicStatus::Silent, "the house, first visit: nothing");
    CHECK(choose(t, 0, 0, 1, {0x104}).name == "T_RENTAL" && choose(t, 0, 0, 1, {7}).name == "SE_SEQ", "the house with 104, or with 7");
    CHECK(choose(t, 0, 0, 1, {0x6E}).status == RoomMusicStatus::Silent && choose(t, 0, 0, 1, {0x6E, 0xD2}).name == "T_F22" && choose(t, 0, 0, 1, {0xD2}).name == "T_F22", "the house with 6E and D2");
    CHECK(choose(t, 0, 0, 10).name == "T_F8" && choose(t, 0, 0, 10, {0x136}).name == "T_F9", "the castle town's group");
    CHECK(choose(t, 0, 0, 13).name == "T_F23" && choose(t, 0, 0, 13, {0x144}).name == "T_F13", "group 13 by flag 144");
    CHECK(choose(t, 0, 0, 5).status == RoomMusicStatus::NullEntry, "an entry that is still null is said to be null, not guessed");
    CHECK(choose(t, 0, 0, 23).status == RoomMusicStatus::Silent && choose(t, 0, 0, 23, {0x2C6, 0x2C8, 0x2CA, 0x2CC}).name == "T_F10_L5", "group 23 needs all four flags");
    CHECK(choose(t, 0, 0, 24).name == "T_F1" && choose(t, 5, 0, 24).name == "T_F6", "group 24 is light or dark by the room's kind");
    CHECK(choose(t, 0, 0, 36).name == "T_F1", "the smith's group is the light field");
    CHECK(choose(t, 0, 0, 30).name == "T_F1" && choose(t, 0, 0, 30, {0xFB}).name == "T_BARRIER", "group 30 and the barrier");
    CHECK(choose(t, 0, 0, 30, {0xFB, 0x134, 0x136}).status == RoomMusicStatus::Silent, "group 30 with FB, 134 and 136: nothing");
    CHECK(choose(t, 0, 0, 27).name == "T_F1" && choose(t, 0, 0, 27, {0x174, 0x156}).status == RoomMusicStatus::Silent, "group 27 is silenced like kind 0");
    CHECK(choose(t, 0, 0, 28).name == "T_F1" && choose(t, 0, 0, 28, {0x69}).name == "T_F21" && choose(t, 0, 0, 28, {0x69, 0x6E}).name == "T_F1", "groups 28 and 29");
    CHECK(choose(t, 0, 0, 31).status == RoomMusicStatus::Silent && choose(t, 0, 0, 31, {0x20A}).name == "T_F5", "group 31 turns dark with 20A");
}

static void test_room_music_rows() {
    albw_assets::ByamlNode root;
    std::string why;
    const Blob good = make_mapdata();
    CHECK(albw_assets::byaml_parse(good.data(), good.size(), &root, &why), "(setup) the made-up Mapdata parses");
    std::vector<SceneRow> rows;
    int skipped = 0;
    CHECK(scene_rows_from_byaml(root, &rows, &skipped, &why) && rows.size() == 6 && skipped == 3, "six rows are read and the three that are not six fields of the right kinds are skipped");
    CHECK(rows[0].name == "RoomA" && rows[0].kind == 0 && rows[0].sub == 0 && rows[0].group == 4 && rows[4].group == 5 && rows[5].sub == 2, "each row's kind, number and group");
    const Blob none = make_mapdata_without_scenes();
    CHECK(albw_assets::byaml_parse(none.data(), none.size(), &root, &why) && !scene_rows_from_byaml(root, &rows, &skipped, &why) && !why.empty() && rows.empty(),
          "a Mapdata without the scene list is refused with a message");
    // the named conditions file
    std::set<int> flags;
    std::vector<std::string> errors;
    parse_room_music_conditions("[condition.a]\nflag = \"0x136\"\nviewer_value = true\n[condition.b]\nflag = \"7\"\nviewer_value = false\n[condition.c]\nflag = \"0x1A4\"\n[other]\nx = 1\n",
                                &flags, &errors);
    CHECK(flags == std::set<int>({0x136}) && errors.empty(), "only the flags marked true are taken; the rest are the first visit");
    parse_room_music_conditions("[condition.a]\nflag = 5\nviewer_value = true\n[condition.b]\nflag = \"0x9\"\nviewer_value = \"yes\"\n[condition.c]\nflag = \"0xZZ\"\n", &flags, &errors);
    CHECK(flags.empty() && errors.size() == 3, "a bad flag or value is said and leaves the default");
}

// A dump with a made-up Mapdata, the made-up sounds, and an empty archive for each room but RoomGone.
static std::string make_room_world(const char* name) {
    Blob csar, stream;
    make_sound(&csar, &stream);
    std::vector<std::pair<std::string, Blob>> arc, files;
    arc.push_back({"blyt/Gm_OneB.bflyt", make_page("Gm_OneB")});
    files.push_back({"Archive/Lyt_Test.arc", make_sarc(arc)});
    files.push_back({"World/Sound/Jack.bcsar", csar});
    files.push_back({"World/Sound/stream/test.bcstm", stream});
    files.push_back({"World/Byaml/Mapdata.byaml", make_mapdata()});
    for (const char* room : {"RoomA", "RoomB", "RoomC", "RoomD", "RoomE"}) files.push_back({std::string("Archive/") + room + ".szs", make_sarc({{"x", Blob(4, 0)}})});
    const std::string path = dump_path(name);
    CHECK(write_dump(path, files), "the made-up dump is written");
    return path;
}

static void room_scene_stub(Viewer& v) {
    v.use_scene_renderer([](const std::string&, int, albw_gfx::cpu::SceneResult* r, SceneReport*) {
        r->width = 400; r->height = 240;
        r->rgba.assign(400 * 240 * 4, 0);
        return true;
    });
}

static void test_room_music_viewer() {
    const std::string path = make_room_world("room_music.3ds");
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    v.set_hud("");
    room_scene_stub(v);
    // nothing is loaded for the room music yet: no tables, so no music and a note that says so
    CHECK(v.set_scene("RoomA", 0) && v.room_music().empty() && has_note(v.notes(), "room music: RoomA") && has_note(v.notes(), "not loaded"), "without the sound tables the room plays nothing and says so");
    v.use_sequence_tables(albw_audio::SeqTables::defaults());
    CHECK(v.set_scene("RoomA", 0) && v.room_music().empty() && has_note(v.notes(), "could not be read from code.bin"), "without the room music names it says so");
    v.use_room_music_tables(made_up_tables());
    // RoomA: kind 0, group 4: the group's own name, a stream in the archive
    CHECK(v.set_scene("RoomA", 0), "the room opens");
    CHECK(v.room_music() == "SE_STREAM" && v.music_name() == "SE_STREAM", "its music is the sound the code chooses");
    steps(v, 30);
    CHECK(v.audio_frames() >= 30 * 3 && v.audio_peak() >= 4000 && v.voices_playing() >= 1, "audio frames are made under the HUD and the stream is heard");
    // Y and X cycle as before (a plain page mode is where they act; the HUD's keys are the HUD's)
    // RoomB: kind 2, group 1: nothing on the first visit, the first-time sequence once flag 7 is set
    const size_t notes_before = v.notes().size();
    CHECK(v.set_scene("RoomB", 0) && v.room_music().empty() && v.notes().size() == notes_before + 1 && has_note(v.notes(), "RoomB: the game chooses no music"), "RoomB: nothing is chosen on the first visit, with a note");
    v.set_music_flags({7});
    CHECK(v.set_scene("RoomB", 0) && v.room_music() == "SE_SEQ" && v.music_name() == "SE_SEQ", "with flag 7 set the room plays the other name, a sequence");
    steps(v, 30);
    CHECK(v.voices_playing() >= 1, "and the sequencer plays it");
    v.set_music_flags({});
    // RoomC: nothing chosen; the music of the last room is stopped by the new room? no: a room with no music leaves what plays alone
    CHECK(v.set_scene("RoomC", 0) && v.room_music().empty() && has_note(v.notes(), "RoomC: the game chooses no music"), "RoomC: kind 3 with no group chooses nothing");
    // RoomD: chosen, but the name is not in the sound archive: nothing is played, never another track
    CHECK(v.set_scene("RoomD", 0) && v.room_music().empty() && has_note(v.notes(), "T_F16 is not in the sound archive"), "RoomD: a name the archive lacks plays nothing");
    // RoomE: a null entry
    CHECK(v.set_scene("RoomE", 0) && v.room_music().empty() && has_note(v.notes(), "has no name for its sound group"), "RoomE: a null table entry plays nothing");
    // a stage that is not in the list
    CHECK(v.set_scene("Nowhere", 0) && v.room_music().empty() && has_note(v.notes(), "not in Mapdata.byaml"), "a stage the list lacks plays nothing");
    // the counts over the scenes that have an archive: A found; B, C silent; D not in the archive; E null; Gone has no archive
    Viewer::RoomMusicCounts c;
    CHECK(v.room_music_counts(&c) && c.scenes == 5 && c.found == 1 && c.no_choice == 2 && c.not_in_archive == 1 && c.null_entry == 1 && c.not_found == 4, "the counts over the five scenes that have an archive");
    CHECK(c.with_conditions == 1, "one of them (RoomB) asks about a flag");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    albw_test::loadGameTablesFromEnv();   // the game's tables the sound's effects read
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"vw_pages", test_pages}, {"vw_focus", test_focus}, {"vw_refusals", test_refusals}, {"vw_music", test_music}, {"vw_headless", test_headless}, {"vw_args", test_args}, {"vw_text", test_text}, {"vw_menu", test_menu}, {"vw_sticks", test_sticks}, {"vw_hud", test_hud}, {"vw_scene_choose", test_scene_choose}, {"vw_scene_cache", test_scene_cache}, {"vw_scene_geometry", test_scene_geometry}, {"vw_scene_fallback", test_scene_render_falls_back}, {"vw_scene_loader", test_scene_loader}, {"vw_scene_viewer", test_scene_viewer}, {"vw_map_model", test_map_model}, {"vw_map_loader", test_map_loader}, {"vw_map_viewer", test_map_viewer}, {"vw_dump_only", test_dump_only}, {"vw_room_music_tables", test_room_music_tables}, {"vw_room_music_choose", test_room_music_choose}, {"vw_room_music_rows", test_room_music_rows}, {"vw_room_music_viewer", test_room_music_viewer}};
    if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO)) { printf("SDL_Init failed\n"); return 1; }
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    SDL_Quit();
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("viewer_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
