// Tests of the viewer (src/apps/viewer): every dump here is made up (maker.h), written to a scratch folder, and the program runs headless: no
// window, no sound device (SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy). Each test is run by name: viewer_tests <name>.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "maker.h"
#include "../../src/apps/viewer/viewer.h"
#include "../../src/apps/viewer/viewer_app.h"
#include "../../src/platform/audio/sequencer.h"
#include "../../src/platform/input/hid_pad.h"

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
    CHECK(v.text_for("Gm_AppleB", "", "T_Color_00", &t) && t == "AB", "color tags draw nothing");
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

int main(int argc, char** argv) {
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"vw_pages", test_pages}, {"vw_focus", test_focus}, {"vw_refusals", test_refusals}, {"vw_music", test_music}, {"vw_headless", test_headless}, {"vw_args", test_args}, {"vw_text", test_text}, {"vw_menu", test_menu}, {"vw_sticks", test_sticks}, {"vw_hud", test_hud}};
    if (!SDL_Init(SDL_INIT_AUDIO | SDL_INIT_VIDEO)) { printf("SDL_Init failed\n"); return 1; }
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    SDL_Quit();
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("viewer_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
