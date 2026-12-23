// Tests of the viewer (src/apps/viewer): every dump here is made up (maker.h), written to a scratch folder, and the program runs headless: no
// window, no sound device (SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy). Each test is run by name: viewer_tests <name>.
#include <SDL3/SDL.h>
#include <algorithm>

#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>

#include "maker.h"
#include "../objects/game_tables_env.h"
#include "../../src/apps/viewer/game_side.h"
#include "../../src/apps/viewer/map_load.h"
#include "../../src/apps/viewer/message_sets.h"
#include "../../src/apps/viewer/stage_places.h"
#include "../../src/apps/viewer/viewer.h"
#include "../../src/apps/viewer/viewer_app.h"
#include "../../src/platform/audio/sequencer.h"
#include "../../src/platform/input/hid_pad.h"
#include "../../src/platform/input/toml_lite.h"
#include "../../src/platform/settings/settings.h"
#include "../../src/game/common/byaml_iter.h"
#include "../../src/game/common/entry_actor.h"
#include "../../src/game/common/room_exit.h"
#include "../../src/game/common/object_0070a500.h"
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

static void test_scene_choose() {
    StagePlaces st;
    std::string why;
    CHECK(read_stage(make_scene_stage(), &st, &why), "(setup) the made-up stage reads");
    std::vector<std::string> asked;
    const albw_gfx::cpu::SceneChoice c = albw_gfx::cpu::choose_room_models(st.placed, [&](const std::string& n) { asked.push_back(n); return n == "room_floor"; });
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

// The ID the game's table (code.bin's) gives the actor, or 0 when there is none.
static int entry_id_of(int32_t actor) {
    if (!albw::gameTablesLoaded()) return 0;
    const albw::GameTables& t = albw::gameTables();
    for (int32_t i = 0; i < albw::kEntryPlaces; i++)
        if (t.entryActors[i] == actor) return t.entryIds[i];
    return 0;
}

// The stage's entries that are the actor, by the game's table.
static std::vector<StageObject> of_actor(const StagePlaces& st, int32_t actor) {
    std::vector<StageObject> out;
    for (const StageObject& o : st.objects)
        if (albw::actorOfEntryId(o.id) == actor) out.push_back(o);
    return out;
}

static std::function<bool(const std::string&, std::vector<uint8_t>*)> made_up_map_files() {
    const int maiamai = entry_id_of(albw::kActorObjKinSta), heart = entry_id_of(albw::kActorMojHeartPiece);
    std::map<std::string, Blob> f;
    f["World/Byaml/StageA_stage.byaml"] = make_map_stage_a(maiamai, heart);
    f["World/Byaml/StageB_stage.byaml"] = make_map_stage_b(maiamai, heart);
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

// A made-up light course: StageA at 10 0 20, StageB at -30 0 5, StageMissing with no stage file, three Maiamai; no dark one.
static bool made_up_course(albw_ui::MapWorld world, albw_viewer::MapCourse* out, std::string* why) {
    if (world != albw_ui::MapWorld::Hyrule) { *why = "made up: none"; return false; }
    out->stages = {{"StageA", {10, 0, 20}}, {"StageB", {-30, 0, 5}}, {"StageMissing", {0, 0, 0}}};
    out->maiamai = 3;
    return true;
}

static void test_map_loader() {
    CHECK(albw::gameTablesLoaded(), "ALBW_CODE_BIN names the player's code.bin: the marks go by the game's own table");
    if (!albw::gameTablesLoaded()) return;
    MapWorldData d;
    load_map_world(made_up_map_files(), made_up_course, albw_ui::MapWorld::Hyrule, &d);
    CHECK(d.stages_listed == 3 && d.stages_read == 2 && d.total == 3 && d.markers.size() == 3, "two stages read of three listed; three Maiamai placed of the three the course has");
    CHECK(d.markers.size() == 3 && d.markers[0].number == 1 && d.markers[1].number == 2 && d.markers[2].number == 3, "they come in number order, as the data numbers them");
    CHECK(d.markers.size() == 3 && d.markers[0].x == -26 && d.markers[0].z == 11 && d.markers[1].x == 11 && d.markers[1].z == 22 && d.markers[2].x == 13 && d.markers[2].z == 16,
          "each is its stage's origin plus its place in the stage");
    CHECK(d.hearts.size() == 2 && d.hearts[0].x == -10 && d.hearts[0].z == -10 && d.hearts[1].x == -22 && d.hearts[1].z == 45,
          "and so are the two heart pieces, apart from them; the one in the System list and the entry with the ID -1 are not marked");
    CHECK(!d.markers[0].rescued && !d.markers[1].rescued && !d.markers[2].rescued, "none shows as rescued: the save link does not exist yet");
    bool missing = false, no_art = false;
    for (const std::string& n : d.notes) {
        missing = missing || n.find("StageMissing") != std::string::npos;
        no_art = no_art || n.find("without it") != std::string::npos;
    }
    CHECK(missing && no_art && d.art.rgba.empty(), "the unreadable stage and the missing picture are said in notes, and the picture is left empty");
    MapWorldData dark;
    load_map_world(made_up_map_files(), made_up_course, albw_ui::MapWorld::Lorule, &dark);
    CHECK(dark.markers.empty() && dark.hearts.empty() && dark.total == 0 && !dark.notes.empty(), "a world whose course file is missing has no markers and says so");
    MapWorldData none;
    load_map_world([](const std::string&, std::vector<uint8_t>*) { return false; }, [](albw_ui::MapWorld, albw_viewer::MapCourse*, std::string*) { return false; }, albw_ui::MapWorld::Hyrule, &none);
    CHECK(none.markers.empty() && none.notes.size() == 2, "a copy with no map files gives two notes and nothing else");
}

// A made-up field at 10 0 -10, its doors, what lies behind them, and the other field's Rupee Rush, which the course lists too.
static std::function<bool(const std::string&, std::vector<uint8_t>*)> made_up_doors() {
    const int maiamai = entry_id_of(albw::kActorObjKinSta), heart = entry_id_of(albw::kActorMojHeartPiece), door = entry_id_of(albw::kActorAreaChangeScene),
              man = entry_id_of(albw::kActorNpcGameGiriGiri), other = entry_id_of(albw::kActorMojHeartPiece + 1);
    std::map<std::string, Blob> f;
    f["World/Byaml/Field_stage.byaml"] = make_map_stage({{heart, 0, 0, 0, -33, 0, 0},      // beside the first door
                                                         {door, 0, 4, 0, -40, 0, 0},
                                                         {door, 1, 4, 0, 0, 0, 0},
                                                         {door, 9, 4, 0, 5, 0, 5},      // by an entrance the cave lacks
                                                         {door, 0, 0, 5, 6, 0, 6},      // to a field the map shows
                                                         {door, 0, 4, -1, 7, 0, 7},     // nowhere
                                                         {door, 0, 4, 7, 8, 0, 8},      // to a room the list lacks
                                                         {door, 0, 4, 1, 9, 0, 9},      // to a room with no file
                                                         {other, 0, 4, 2, 10, 0, 10},   // no door, whatever its numbers say
                                                         {door, 3, 4, 3, 40, 0, 0},
                                                         {man, 0, 0, 0, 0, 0, 40}},
                                                        {});
    f["World/Byaml/Field2_stage.byaml"] = make_map_stage({{maiamai, 9}}, {});   // not in the course: a field no door is followed to
    f["World/Byaml/Cave_stage.byaml"] = make_map_stage({{heart, 0, 0, 0, 1, 5, 0}, {maiamai, 1, 0, 0, 1, 0.4f, 0}, {maiamai, 2, 0, 0, 40, 9, 0}, {heart, 0, 0, 0, 0, 20, 0}},
                                                       {{7, 0, 0, 0, 0, 0, 0}, {7, 1, 0, 0, 50, 10, 0}, {8, 9, 0, 0, 1, 5, 0}});
    f["World/Byaml/NoDoor_stage.byaml"] = make_map_stage({{maiamai, 8}}, {});
    f["World/Byaml/House_stage.byaml"] = make_map_stage({{maiamai, 4}}, {});
    f["World/Byaml/Rush_stage.byaml"] = make_map_stage({{maiamai, 3, 0, 0, 2, 0, 2}}, {{7, 10}});
    return [f](const std::string& path, std::vector<uint8_t>* out) {
        auto it = f.find(path);
        if (it == f.end()) return false;
        *out = it->second;
        return true;
    };
}

static bool made_up_doors_course(albw_ui::MapWorld world, albw_viewer::MapCourse* out, std::string* why) {
    if (world != albw_ui::MapWorld::Hyrule) { *why = "made up: none"; return false; }
    out->stages = {{"Field", {10, 0, -10}}, {"Rush", {90, 0, 90}}};
    out->maiamai = 4;
    out->rooms = {{{0, 3}, "Field"}, {{0, 5}, "Field2"}, {{0, 0x2C}, "Rush"}, {{4, 0}, "Cave"}, {{4, 1}, "Gone"}, {{4, 2}, "NoDoor"}, {{4, 3}, "House"}};
    return true;
}

static void test_map_doors() {
    CHECK(albw::gameTablesLoaded(), "ALBW_CODE_BIN names the player's code.bin: the doors go by the game's own table");
    if (!albw::gameTablesLoaded()) return;
    MapWorldData d;
    load_map_world(made_up_doors(), made_up_doors_course, albw_ui::MapWorld::Hyrule, &d);
    CHECK(d.markers.size() == 4 && d.hearts.size() == 3 && d.stages_listed == 2 && d.stages_read == 1, "four Maiamai and three heart pieces are marked, from the one field the map shows and what lies behind its doors");
    if (d.markers.size() != 4 || d.hearts.size() != 3) return;
    const auto at = [](const albw_ui::MapMarker& m, float x, float z) { return m.behind_door && m.x == x && m.z == z; };
    CHECK(!d.hearts[0].behind_door && d.hearts[0].x == -23 && d.hearts[0].z == -10, "the heart piece in the open is at its own place");
    CHECK(at(d.hearts[1], 10, -10), "one on a ledge is marked at the door that comes in above it, though the other is nearer");
    CHECK(at(d.hearts[2], -30, -10), "one above every way in, at the nearest");
    CHECK(d.markers[0].number == 1 && at(d.markers[0], -30, -10), "one on the floor of a way in, at that door");
    CHECK(d.markers[1].number == 2 && at(d.markers[1], 10, -10), "one far inside, at the door on its side");
    CHECK(d.markers[2].number == 3 && at(d.markers[2], 10, 30), "one in Rupee Rush's own copy of the field, at the man who sends Link there, not where the course puts the copy");
    CHECK(d.markers[3].number == 4 && at(d.markers[3], 50, -10), "one behind a single door whose entrance is missing, at that door");
    bool gone = false, others = false;
    for (const std::string& n : d.notes) {
        gone = gone || n.find("the stage Gone") != std::string::npos;
        others = others || n.find("Field2") != std::string::npos || n.find("NoDoor") != std::string::npos;
    }
    CHECK(gone && !others, "a room that could not be read is said in a note");

    Viewer v;
    std::string why;
    CHECK(v.open(make_world("doors.3ds", {"Gm_FieldMap"}, false), "", "", &why) && v.set_menu("[page.map]\nlayout = \"Gm_FieldMap\"\nlabel = \"menu.page.map\"\n", &why), "the made-up dump opens on the map page");
    v.use_map_reader(made_up_doors(), made_up_doors_course);
    v.step(press(albw_input::kSelect));
    v.step(press(albw_input::kY));
    v.image();
    CHECK(v.map_markers_drawn() == 4 && v.map_hearts_drawn() == 3, "every mark is drawn");
    // the doorway's foot: thirteen pixels of its own color, six below the mark's place
    const auto doorway = [&](const albw_ui::MapMarker& m) {
        float x = 0, y = 0;
        v.map_view()->to_screen(m.x, m.z, 145, 104, &x, &y);
        for (int dx = -6; dx <= 6; dx++) {
            const uint8_t* c = v.page_image().at((uint32_t)(std::lround(x) + dx), (uint32_t)(std::lround(y) + 6));
            if (c[0] != 235 || c[1] != 215 || c[2] != 170) return false;
        }
        return true;
    };
    CHECK(!doorway(d.hearts[0]) && doorway(d.hearts[1]) && doorway(d.hearts[2]) && doorway(d.markers[2]) && doorway(d.markers[3]), "what lies behind a door stands in a doorway, what lies in the open does not");
    float x = 0, y = 0;
    v.map_view()->to_screen(d.hearts[0].x, d.hearts[0].z, 145, 104, &x, &y);
    const uint8_t* c = v.page_image().at((uint32_t)std::lround(x), (uint32_t)std::lround(y));
    CHECK(c[0] == 235 && c[1] == 60 && c[2] == 80, "a doorway beside a mark does not hide it");
}

// The black pixels of the 9 x 9 around a place of the map's box, as text.
static std::string edge_shape(Viewer& v, const albw_ui::MapMarker& m) {
    float x = 0, y = 0;
    v.map_view()->to_screen(m.x, m.z, 145, 104, &x, &y);   // the box's center on the page (docs/map.md)
    const albw_ui::RasterImage& p = v.page_image();
    std::string s;
    for (int dy = -4; dy <= 4; dy++)
        for (int dx = -4; dx <= 4; dx++) {
            const uint8_t* c = p.at((uint32_t)(std::lround(x) + dx), (uint32_t)(std::lround(y) + dy));
            s += c[0] + c[1] + c[2] == 0 ? '#' : ' ';
        }
    return s;
}

static void test_map_viewer() {
    CHECK(albw::gameTablesLoaded(), "ALBW_CODE_BIN names the player's code.bin: the marks go by the game's own table");
    if (!albw::gameTablesLoaded()) return;
    const std::string path = make_world("map.3ds", {"Gm_FieldMap"}, false);
    Viewer v;
    std::string why;
    CHECK(v.open(path, "", "", &why), "the made-up dump opens");
    CHECK(v.set_menu("[page.map]\nlayout = \"Gm_FieldMap\"\nlabel = \"menu.page.map\"\n[map]\nzoom_percent = [\"200\", \"400\"]\npan_speed = 8\n", &why), "the menu takes the map page");
    v.use_map_reader(made_up_map_files(), made_up_course);
    CHECK(v.map_view() && !v.map_view()->maiamai_on(), "the map has its view, markers off");
    v.step(press(albw_input::kSelect));
    v.image();
    CHECK(v.map_markers_drawn() == 0 && v.map_hearts_drawn() == 0, "no marker is drawn while they are off");
    v.step(press(albw_input::kY));
    v.image();
    CHECK(v.map_view()->maiamai_on() && v.map_markers_drawn() == 3 && v.map_hearts_drawn() == 2, "Y turns the markers on: three Maiamai and two heart pieces are drawn");
    const std::string heart = edge_shape(v, v.map_data().hearts[0]), maiamai = edge_shape(v, v.map_data().markers[0]);
    CHECK(heart == edge_shape(v, v.map_data().hearts[1]) && std::count(heart.begin(), heart.end(), '#') > 10 && std::count(maiamai.begin(), maiamai.end(), '#') > 10 && heart != maiamai,
          "a heart piece's mark has a shape of its own, whatever the colors");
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
    CHECK(v.map_markers_drawn() == 0 && v.map_hearts_drawn() == 0, "Lorule has no markers in the made-up files");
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

// ---- the game's own readers over the player's files ----

// Every course of the player's copy as the game reads it (game_course), and the message sets, against the same files walked with the game's BYAML reader.
static void test_game_files() {
    MapCourse c;
    std::string why;
    if (!albw::Object0070C8E0::sInstance) CHECK(!game_course(0, &c, &why) && !why.empty(), "no course is read before the game's side starts");
    const char* dump = std::getenv("ALBW_DUMP");
    CHECK(dump && *dump, "ALBW_DUMP names the player's dump");
    if (!dump || !*dump) return;
    albw_fs::RomFs fs;
    CHECK(start_game_side(dump, &why) && fs.open(dump), "the game's side starts over the dump");
    auto open = [&](const std::string& path, Blob* bytes, albw::ByamlIter* root) {
        auto f = fs.open_file(path);
        if (!f) return false;
        bytes->resize((size_t)f->size());
        if (f->read_at(0, bytes->data(), bytes->size()) != bytes->size()) return false;
        *root = albw::ByamlIter(bytes->data(), uint32_t(bytes->size()));
        return root->root != nullptr;
    };
    CHECK(!game_course(9, &c, &why) && !game_course(-1, &c, &why) && !game_course(0x40, &c, &why), "a dungeon with no object for its room, and a kind outside the 64, are refused");
    albw::Object00709DF8 rooms;
    albw::Object00709DF8::sInstance = &rooms;
    int read = 0, missing = 0, all = 0;
    for (int32_t kind = 0; kind < 0x40; kind++) {
        const std::string file = std::string(albw::lightSettingName(kind).cstr()) + "_course.byaml";
        Blob bytes;
        albw::ByamlIter root, list;
        if (!open("World/Byaml/" + file, &bytes, &root)) {
            CHECK(!game_course(kind, &c, &why) && why.find(file) != std::string::npos, "a course the copy lacks is refused by its file's name");
            missing++;
            continue;
        }
        std::map<std::string, std::vector<float>> want;
        if (root.tryGetIterByKey(&list, "SET"))
            for (int32_t i = 0; i < list.getSize(); i++) {
                albw::ByamlIter e, pos;
                const char* name = nullptr;
                CHECK(list.tryGetIterByIndex(&e, i) && e.tryGetStringByKey(&name, "NME") && e.tryGetIterByKey(&pos, "POS"), "(setup) a stage's name and origin");
                if (!name) continue;
                std::vector<float>& at = want[name];
                at.assign((size_t)pos.getSize(), 0.0f);
                for (size_t k = 0; k < at.size(); k++) CHECK(pos.tryGetFloatByIndex(&at[k], (int32_t)k), "(setup) an origin's number");
            }
        const int maiamai = root.tryGetIterByKey(&list, "KST") ? list.getSize() : 0;
        for (int again = 0; again < 2; again++) {
            CHECK(game_course(kind, &c, &why), "the game reads the course");
            bool same = c.stages.size() == want.size();
            auto w = want.begin();
            for (size_t i = 0; same && i < c.stages.size(); i++, ++w)
                same = c.stages[i].name == w->first && w->second.size() == 3 && c.stages[i].origin[0] == w->second[0] && c.stages[i].origin[1] == w->second[1] &&
                       c.stages[i].origin[2] == w->second[2];
            CHECK(same, (file + ": its stages and origins are the file's, by name; a second ask gives the same").c_str());
            CHECK(c.maiamai == maiamai, (file + ": its Maiamai are the file's").c_str());
        }
        read++;
        all += c.maiamai;
    }
    albw::Object00709DF8::sInstance = nullptr;
    CHECK(read == 26 && missing == 38 && all == 550, "26 courses, 11 of them listing their world's 50 Maiamai");
    // the message sets
    Blob bytes;
    albw::ByamlIter root;
    CHECK(open("World/Byaml/Message.byaml", &bytes, &root), "(setup) Message.byaml reads");
    std::set<std::string> names = {"Boot"};
    for (int32_t kind = 0; kind < 64; kind++) names.insert(albw::lightSettingName(kind).cstr());
    std::map<std::string, std::string> want;
    for (const std::string& name : names) {
        albw::ByamlIter set;
        const char* layout = nullptr;
        if (root.tryGetIterByKey(&set, name.c_str()))
            for (int32_t i = 0; i < set.getSize(); i++)
                if (set.tryGetStringByIndex(&layout, i)) want.insert({layout, name});
    }
    CHECK(want.size() > 100 && read_message_sets(bytes) == want, "each layout's message set is the first of the game's that lists it");
    CHECK(read_message_sets(Blob()).empty() && read_message_sets(Blob(64, 0)).empty(), "a file the reader does not take gives none");
}

// Stage files: what is none is refused with nothing left; every one of the player's copy reads, each world's fifty Maiamai once.
static void test_stage_files() {
    StagePlaces st;
    std::string why;
    CHECK(albw::gameTablesLoaded(), "ALBW_CODE_BIN names the player's code.bin: the Maiamai go by the game's own table");
    if (!albw::gameTablesLoaded()) return;
    CHECK(read_stage(make_map_stage_a(entry_id_of(albw::kActorObjKinSta), entry_id_of(albw::kActorMojHeartPiece)), &st, &why) && st.placed.size() == 6 && st.objects.size() == 5 &&
              st.objects[4].id == -1 && st.placed[1].name == "somewhere" && st.placed[0].name.empty(),
          "a made-up stage's entries, and apart the five of its Objs list");
    const std::vector<StageObject> two = of_actor(st, albw::kActorObjKinSta);
    CHECK(two.size() == 2 && two[1].number == 3 && two[1].position[2] == -4 && of_actor(st, albw::kActorMojHeartPiece).size() == 1, "its two Maiamai and its heart piece are among them");
    for (const Blob& b : make_bad_stages()) {
        why.clear();
        CHECK(!read_stage(b, &st, &why) && !why.empty() && st.placed.empty() && st.objects.empty(), "what is no stage file is refused, says why and leaves nothing");
    }
    const char* dump = std::getenv("ALBW_DUMP");
    albw_fs::RomFs fs;
    CHECK(dump && *dump && fs.open(dump), "ALBW_DUMP names the player's dump");
    if (!fs.is_open()) return;
    int files = 0;
    size_t placed = 0;
    std::map<int, int> numbers;
    fs.for_each_file([&](const std::string& path, uint64_t) {
        const std::string end = "_stage.byaml";
        if (path.size() < end.size() || path.compare(path.size() - end.size(), end.size(), end) != 0) return;
        auto f = fs.open_file(path);
        Blob bytes((size_t)f->size());
        CHECK(f->read_at(0, bytes.data(), bytes.size()) == bytes.size() && read_stage(bytes, &st, &why), "a stage file of the player's copy reads");
        files++;
        placed += st.placed.size();
        for (const StageObject& m : of_actor(st, albw::kActorObjKinSta)) numbers[m.number]++;
    });
    bool twice = numbers.size() == 50;
    for (const auto& n : numbers) twice = twice && n.first >= 1 && n.first <= 50 && n.second == 2;
    CHECK(files == 295 && placed == 16618, "295 stage files, 16,618 entries");
    CHECK(twice, "the Maiamai are numbered 1 to 50, one of each for each world");
}

// The map's marks over the player's files, by the game's own table: counts only (docs/map.md, "The markers").
static void test_map_marks() {
    const char* dump = std::getenv("ALBW_DUMP");
    CHECK(dump && *dump && albw::gameTablesLoaded(), "ALBW_DUMP and ALBW_CODE_BIN name the player's dump and code.bin");
    if (!dump || !*dump || !albw::gameTablesLoaded()) return;
    CHECK(std::string(albw::gameTables().actorNames[albw::kActorObjKinSta]) == "ObjKinSta" && std::string(albw::gameTables().actorNames[albw::kActorMojHeartPiece]) == "MojHeartPiece",
          "the two actors marked are the ones named so");
    albw_fs::RomFs fs;
    std::string why;
    CHECK(start_game_side(dump, &why) && fs.open(dump), "the game's side starts over the dump");
    auto read = [&](const std::string& path, std::vector<uint8_t>* out) {
        auto f = fs.open_file(path);
        if (!f) return false;
        out->resize((size_t)f->size());
        return f->read_at(0, out->data(), out->size()) == out->size();
    };
    auto course = [](albw_ui::MapWorld world, MapCourse* out, std::string* w) { return game_course(world == albw_ui::MapWorld::Lorule ? 1 : 0, out, w); };
    MapWorldData hyrule, lorule;
    load_map_world(read, course, albw_ui::MapWorld::Hyrule, &hyrule);
    load_map_world(read, course, albw_ui::MapWorld::Lorule, &lorule);
    CHECK(hyrule.notes.empty() && lorule.notes.empty(), "every stage of both courses is read");
    CHECK(hyrule.markers.size() == 50 && hyrule.total == 50 && lorule.markers.size() == 50 && lorule.total == 50, "all 50 Maiamai of each world are marked");
    CHECK(hyrule.hearts.size() == 14 && lorule.hearts.size() == 7, "all 21 heart pieces are marked, 14 in Hyrule and 7 in Lorule");
    const auto behind = [](const std::vector<albw_ui::MapMarker>& of) { return std::count_if(of.begin(), of.end(), [](const albw_ui::MapMarker& m) { return m.behind_door; }); };
    CHECK(behind(hyrule.markers) == 3 && behind(lorule.markers) == 1 && behind(hyrule.hearts) == 7 && behind(lorule.hearts) == 1, "of those, 4 Maiamai and 8 heart pieces lie behind a door");
    for (const MapWorldData* w : {&hyrule, &lorule})
        for (size_t i = 0; i < w->markers.size(); i++) CHECK(w->markers[i].number == (int)i + 1, "each number once");
    // every stage of the game's list: nothing is marked twice, and nothing left out
    int stages = 0, maiamai = 0, hearts = 0;
    for (int32_t kind = 0; kind < 0x40; kind++) {
        const albw::MapKind& k = albw::Object0070C8E0::sInstance->kinds[kind];
        for (uint32_t i = 0; k.rows && i < k.count; i++) {
            std::vector<uint8_t> bytes;
            StagePlaces st;
            if (!read(std::string("World/Byaml/") + k.rows[i].name.cstr() + "_stage.byaml", &bytes)) continue;
            CHECK(read_stage(bytes, &st, &why), "the stage file is read");
            stages++;
            maiamai += (int)of_actor(st, albw::kActorObjKinSta).size();
            hearts += (int)of_actor(st, albw::kActorMojHeartPiece).size();
        }
    }
    CHECK(stages == 292 && maiamai == 100 && hearts == 21, "the 292 stage files of the game's list place 100 Maiamai and 21 heart pieces");
}

// ---- room music (docs/viewer.md, "The room's music") ----

static void room_scene_stub(Viewer& v) {
    v.use_scene_renderer([](const std::string&, int, albw_gfx::cpu::SceneResult* r, SceneReport*) {
        r->width = 400; r->height = 240;
        r->rgba.assign(400 * 240 * 4, 0);
        return true;
    });
}

// The room's music is the game's own choice (0x005382AC, run by src/apps/viewer/game_side.cpp over the player's dump: ALBW_DUMP and ALBW_CODE_BIN),
// with a new file's flags; what that choice gives is compared with the original's by startup_room_music.
static void test_room_music() {
    // a made-up dump has no sound tables: nothing plays, the game's side is not started, and a note says so
    {
        Viewer v;
        std::string why;
        CHECK(v.open(make_world("room_music.3ds", {"Gm_ZooB"}, false), "", "", &why), "the made-up dump opens");
        v.set_hud("");
        room_scene_stub(v);
        CHECK(v.set_scene("RoomA", 0) && v.room_music().empty() && has_note(v.notes(), "room music: RoomA") && has_note(v.notes(), "not loaded"),
              "without the sound tables the room plays nothing and says so");
        CHECK(albw::Object0070C8E0::sInstance == nullptr, "and the game's side was not started");
    }
    const char* dump = std::getenv("ALBW_DUMP");
    const char* code = std::getenv("ALBW_CODE_BIN");
    CHECK(dump && *dump && code && *code, "ALBW_DUMP and ALBW_CODE_BIN name the player's dump and code.bin");
    if (!dump || !*dump || !code || !*code) return;
    Viewer v;
    std::string why;
    CHECK(v.open(dump, code, "", &why), "the player's dump opens");
    v.set_hud("");
    room_scene_stub(v);
    CHECK(v.set_scene("Nowhere", 0) && v.room_music().empty() && has_note(v.notes(), "Nowhere: it is not in Mapdata.byaml"), "a stage the game's Mapdata lacks plays nothing and says so");
    CHECK(albw_viewer::start_game_side(dump, &why), "the game's side started over the dump");
    CHECK(!albw_viewer::start_game_side(std::string(dump) + ".other", &why) && why.find("another dump") != std::string::npos, "and is not started again over another one");
    const albw::Object0070B728* save = albw::Object0070B728::sInstance;
    bool clear = save != nullptr;
    for (uint32_t id = 0; save && id < 0x400; id++) clear = clear && !save->flag(id);
    CHECK(clear, "the save object stands with a new file's flags: none set");
    // a few rooms: the viewer plays exactly the name the game's choice gives for the stage's row of the game's Mapdata
    int chosen = 0, silent = 0;
    for (const char* stage : {"FieldLight1", "FieldLight18", "FieldDark1", "DungeonCastle1", "DungeonEast1", "CaveLight1", "IndoorLight1"}) {
        albw::Room room;
        CHECK(albw_viewer::game_room(stage, &room), "the stage has a row in the game's Mapdata");
        const albw::MapKind& k = albw::Object0070C8E0::sInstance->kinds[room.kind];
        CHECK(uint32_t(room.number) < k.count && std::string(k.rows[room.number].name.cstr()) == stage, "the room's kind and number name that row");
        const std::string want = albw_viewer::game_room_music(room);
        CHECK(v.set_scene(stage, 0) && v.room_music() == want, "the viewer starts the game's choice for the room");
        if (want.empty()) {
            silent++;
            CHECK(has_note(v.notes(), (std::string(stage) + ": the game chooses no music").c_str()), "a room the game chooses nothing for says so");
        } else {
            chosen++;
            CHECK(v.music_name() == want, "and plays it");
        }
    }
    CHECK(chosen >= 5 && silent >= 1, "most of the rooms tried choose a name, one chooses none");
    // the counts: every row whose stage has an archive, each choosing a name or none
    Viewer::RoomMusicCounts c;
    CHECK(v.room_music_counts(&c) && c.scenes > 0 && c.found > 0 && c.found + c.no_choice == c.scenes, "the counts over the dump's scenes");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    albw_test::loadGameTablesFromEnv();   // the game's tables the sound's effects read
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"vw_pages", test_pages}, {"vw_focus", test_focus}, {"vw_refusals", test_refusals}, {"vw_music", test_music}, {"vw_headless", test_headless}, {"vw_args", test_args}, {"vw_text", test_text}, {"vw_menu", test_menu}, {"vw_sticks", test_sticks}, {"vw_hud", test_hud}, {"vw_scene_choose", test_scene_choose}, {"vw_scene_cache", test_scene_cache}, {"vw_scene_geometry", test_scene_geometry}, {"vw_scene_fallback", test_scene_render_falls_back}, {"vw_scene_loader", test_scene_loader}, {"vw_scene_viewer", test_scene_viewer}, {"vw_map_model", test_map_model}, {"vw_map_loader", test_map_loader}, {"vw_map_viewer", test_map_viewer}, {"vw_map_doors", test_map_doors}, {"vw_dump_only", test_dump_only}, {"vw_room_music", test_room_music}, {"vw_game_files", test_game_files}, {"vw_stage_files", test_stage_files}, {"vw_map_marks", test_map_marks}};
    if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO)) { printf("SDL_Init failed\n"); return 1; }
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    SDL_Quit();
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("viewer_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
