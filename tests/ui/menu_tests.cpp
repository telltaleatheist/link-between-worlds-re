// Tests of the one-screen menu's model (src/platform/ui/menu) and of shared/menu.toml, which the program ships. No game file is read.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "../../src/platform/ui/menu.h"
#include "../native/quiet_faults.h"

using namespace albw_ui;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static const char* kText =
    "# a comment\n[menu]\nslide_frames = 4\n"
    "[page.b]\nlayout = \"Lay_B\"\nlabel = \"k.b\"\n"
    "[page.a]\nlayout = \"Lay_A\"\nlabel = \"k.a\"\n"
    "[page.c]\nlayout = \"Lay_C\"\nlabel = \"k.c\"\n";

static MenuState make(const char* text = kText) {
    MenuConfig c;
    parse_menu(text, &c);
    return MenuState(c);
}

static void test_menu_order() {
    MenuConfig c;
    parse_menu(kText, &c);
    CHECK(c.errors.empty() && c.slide_frames == 4, "a good file has no errors and its slide length");
    CHECK(c.pages.size() == 3 && c.pages[0].id == "b" && c.pages[1].id == "a" && c.pages[2].id == "c", "the pages are in file order, not name order");
    CHECK(c.pages[0].layout == "Lay_B" && c.pages[0].label == "k.b", "a page's layout and label");
    MenuConfig d;
    parse_menu("", &d);
    CHECK(d.pages.empty() && d.slide_frames == 8 && d.errors.empty(), "an empty file holds no page and the default slide of 8 steps");
    MenuConfig e;
    parse_menu("[menu]\nslide_frames = 99\n[page.x]\nlayout = \"L\"\n[page.y]\nlabel = \"k\"\n[page.z]\nlayout = \"L\"\nlabel = \"k\"\n", &e);
    CHECK(e.pages.size() == 1 && e.pages[0].id == "z", "a page missing its layout or its label is left out");
    CHECK(e.errors.size() == 3 && e.slide_frames == 8, "each problem is reported, and a slide length out of range keeps the default");
}

static void test_menu_turn() {
    MenuState m = make();
    CHECK(!m.is_open() && m.page() == 0, "the menu starts closed on the first page");
    CHECK(!m.turn(1) && m.page() == 0, "turning while closed does nothing");
    m.toggle();
    CHECK(m.is_open(), "toggle opens");
    CHECK(m.turn(1) && m.page() == 1, "R goes to the next page");
    CHECK(m.turn(1) && m.turn(1) && m.page() == 0, "R wraps from the last page to the first");
    CHECK(m.turn(-1) && m.page() == 2, "L wraps from the first page to the last");
    CHECK(!m.turn(0), "no direction, no turn");
    MenuState one = make("[page.a]\nlayout = \"L\"\nlabel = \"k\"\n");
    one.toggle();
    CHECK(!one.turn(1) && one.page() == 0 && !one.sliding(), "a menu of one page has nothing to turn to");
}

static void test_menu_open() {
    MenuState m = make();
    m.toggle();
    m.turn(1);
    m.close();
    CHECK(!m.is_open() && m.page() == 1 && !m.sliding(), "close keeps the page and ends any slide");
    m.toggle();
    CHECK(m.is_open() && m.page() == 1, "it opens again on the page it was left on");
    m.toggle();
    CHECK(!m.is_open(), "toggle closes");
    MenuState empty = make("");
    empty.toggle();
    CHECK(!empty.is_open(), "a menu with no page never opens");
}

static void test_menu_slide() {
    MenuState m = make();
    m.toggle();
    CHECK(!m.sliding() && m.slide_progress() == 1.0f, "no slide before any turn");
    m.turn(1);
    CHECK(m.sliding() && m.slide_dir() == 1 && m.slide_progress() == 0.0f, "R starts a slide from the right at progress 0");
    int frames = 0;
    while (m.sliding() && frames < 100) { m.step(); frames++; }
    CHECK(frames == 4, "the slide lasts exactly slide_frames steps");
    CHECK(m.slide_progress() == 1.0f, "and ends at progress 1");
    m.turn(-1);
    CHECK(m.slide_dir() == -1, "L slides the other way");
    m.step(); m.step();
    CHECK(m.slide_progress() == 0.5f, "halfway through four steps is progress one half");
    MenuState none = make("[menu]\nslide_frames = 0\n[page.a]\nlayout = \"L\"\nlabel = \"k\"\n[page.b]\nlayout = \"L\"\nlabel = \"k\"\n");
    none.toggle();
    none.turn(1);
    CHECK(!none.sliding() && none.page() == 1, "slide_frames = 0 turns the page at once");
}

static void test_menu_scale() {
    CHECK(largest_scale(320, 240, 400, 240) == 1, "a 320 x 240 page in 400 x 240 fits once");
    CHECK(largest_scale(320, 240, 960, 720) == 3, "in 960 x 720 it fits three times");
    CHECK(largest_scale(320, 240, 1000, 480) == 2, "the smaller side decides");
    CHECK(largest_scale(320, 240, 100, 100) == 1, "never less than 1");
    CHECK(largest_scale(0, 0, 100, 100) == 1, "an empty picture is 1");
}

static void test_menu_skip() {
    MenuConfig c;
    parse_menu("[menu]\nskip_page = \"Cm_SkipB\"\nskip_button = \"start\"\n", &c);
    CHECK(c.errors.empty() && c.skip_page == "Cm_SkipB" && c.skip_button == "start", "the skip page and button are read");
    MenuConfig none;
    parse_menu("[menu]\nslide_frames = 8\n", &none);
    CHECK(none.skip_page.empty() && none.errors.empty(), "no skip_page: the prompt is off, no error");
    MenuConfig bad;
    parse_menu("[menu]\nskip_page = \"Cm_SkipB\"\nskip_button = \"turbo\"\n", &bad);
    CHECK(bad.errors.size() == 1 && bad.skip_page.empty(), "a button that is none of the 3DS's turns the prompt off and says so");
    CHECK(button_label("x") == "X" && button_label("start") == "Start" && button_label("select") == "Select", "button labels as the prompt shows them");
    CHECK(button_label("").empty() && button_label("X").empty() && button_label("zl").empty(), "an empty, a capital or an unlisted name has no label");
    int x = 0, y = 0;
    corner_origin(320, 240, 60, 20, 8, &x, &y);
    CHECK(x == 252 && y == 212, "a 60 x 20 label sits 8 pixels in from the bottom right of a 320 x 240 page");
    corner_origin(400, 260, 100, 16, 0, &x, &y);
    CHECK(x == 300 && y == 244, "with no margin it touches the corner");
}

static void test_menu_shipped() {
    std::ifstream f("shared/menu.toml");
    CHECK(f.good(), "shared/menu.toml is readable from the repository folder");
    std::stringstream ss;
    ss << f.rdbuf();
    MenuConfig c;
    parse_menu(ss.str(), &c);
    for (const std::string& e : c.errors) printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, e.c_str());
    g_failed += (int)c.errors.size();
    CHECK(c.pages.size() >= 3, "the shipped menu holds the map, items and gear");
    CHECK(c.pages.size() >= 3 && c.pages[0].layout == "Gm_FieldMap" && c.pages[1].layout == "Gm_MainSystemItemB", "the map comes first, then the items");
    CHECK(c.slide_frames >= 0 && c.slide_frames <= kMenuMaxSlideFrames, "its slide length is in range");
    CHECK(c.skip_page == "Cm_SkipB" && !button_label(c.skip_button).empty(), "the skip page is the game's Cm_SkipB with a real 3DS button");
    std::ifstream sf("shared/strings.csv");
    std::stringstream ssf;
    ssf << sf.rdbuf();
    const std::string strings = ssf.str();
    bool all = true;
    for (const MenuPage& p : c.pages) all = all && strings.find("\n" + p.label + ",") != std::string::npos;
    CHECK(all, "every page's label is a row of strings.csv");
    CHECK(strings.find("\nmenu.skip,") != std::string::npos, "the skip prompt's text is a row of strings.csv");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {{"menu_order", test_menu_order}, {"menu_turn", test_menu_turn}, {"menu_open", test_menu_open},
                              {"menu_slide", test_menu_slide}, {"menu_scale", test_menu_scale}, {"menu_skip", test_menu_skip}, {"menu_shipped", test_menu_shipped}};
    bool any = false;
    for (const T& t : tests) {
        bool want = argc <= 1;
        for (int i = 1; i < argc; i++) if (!strcmp(argv[i], t.name)) want = true;
        if (!want) continue;
        any = true;
        t.fn();
    }
    if (!any) { printf("no such test\n"); return 2; }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
