// Tests of our HUD's model (src/platform/ui/hud) and of shared/hud.toml, which the program ships. No game file is read.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "../../src/platform/ui/hud.h"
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

static void test_hud_toml() {
    HudConfig d;
    parse_hud("", &d);
    CHECK(d.errors.empty() && !d.dim_under_menu && d.dim_percent == 40 && d.leading_zeros, "an empty file gives the defaults and no errors");
    CHECK(d.element(HudElement::Hearts).anchor == "top-left" && d.element(HudElement::XItem).anchor == "top-right", "the default anchors: hearts top left, X top right");
    CHECK(d.element(HudElement::Rupees).y > d.element(HudElement::Hearts).y, "the rupees sit under the hearts by default");
    HudConfig c;
    parse_hud("# c\n[hud]\nunder_menu = \"dim\"\ndim_percent = 25\nleading_zeros = false\n[hearts]\nenabled = false\nx = 10\ny = 20\nscale = 3\n"
              "[gauge]\nanchor = \"bottom-right\"\nfuture_key = 5\n[item.2]\nicon = \"II_Foo.bflim\"\n[item.5]\nicon = \"II_Bar.bflim\"\n", &c);
    CHECK(c.errors.empty(), "a good file with an unknown key has no errors");
    CHECK(c.dim_under_menu && c.dim_percent == 25 && !c.leading_zeros, "the [hud] values");
    const HudElementConfig& h = c.element(HudElement::Hearts);
    CHECK(!h.enabled && h.x == 10 && h.y == 20 && h.scale == 3, "an element's values");
    CHECK(c.element(HudElement::Gauge).anchor == "bottom-right" && c.element(HudElement::Gauge).x == 152, "a key not given keeps its default");
    CHECK(c.icon_for(2) == "II_Foo.bflim" && c.icon_for(5) == "II_Bar.bflim" && c.icon_for(3).empty() && c.icon_for(-1).empty(), "item icons by slot");
    HudConfig b;
    parse_hud("[hud]\nunder_menu = \"fade\"\ndim_percent = 300\n[rupees]\nscale = 0\nanchor = \"middle\"\nx = \"left\"\n[item.30]\nicon = \"X\"\n[item.1]\nicon = \"\"\n", &b);
    CHECK(b.errors.size() == 7, "each of the seven bad values is one error");
    CHECK(!b.dim_under_menu && b.dim_percent == 40 && b.element(HudElement::Rupees).scale == 1 && b.element(HudElement::Rupees).anchor == "top-left", "a bad value keeps its default");
    CHECK(b.items.empty(), "a bad item row is left out");
}

static void test_hud_hearts() {
    std::vector<HeartLook> v = heart_looks(3, 12);
    CHECK(v.size() == 3 && v[0] == HeartLook::Full && v[1] == HeartLook::Full && v[2] == HeartLook::Full, "a new game's three hearts are full");
    v = heart_looks(3, 0);
    CHECK(v[0] == HeartLook::Empty && v[2] == HeartLook::Empty, "no life: every heart is empty");
    v = heart_looks(4, 9);   // two full, one quarter, one empty
    CHECK(v[0] == HeartLook::Full && v[1] == HeartLook::Full && v[2] == HeartLook::Quarter1 && v[3] == HeartLook::Empty, "9 quarters is two hearts and a quarter");
    v = heart_looks(2, 6);
    CHECK(v[0] == HeartLook::Full && v[1] == HeartLook::Quarter2, "6 quarters is a heart and a half");
    v = heart_looks(2, 7);
    CHECK(v[1] == HeartLook::Quarter3, "7 quarters is a heart and three quarters");
    v = heart_looks(2, 8);
    CHECK(v[1] == HeartLook::Full, "8 quarters of 2 hearts is both full");
    CHECK(heart_looks(3, 99)[2] == HeartLook::Full && heart_looks(3, -5)[0] == HeartLook::Empty, "life is held to 0 up to the maximum");
    CHECK(heart_looks(25, 0).size() == (size_t)kHudMaxHearts && heart_looks(-1, 0).empty(), "the hearts are held to 0 to 20");
    int full = 0;
    for (HeartLook l : heart_looks(20, 80)) full += l == HeartLook::Full;
    CHECK(full == 20, "20 hearts at 80 quarters are all full");
}

static void test_hud_rupees() {
    int d[kHudRupeeDigits];
    rupee_digits(1234, d);
    CHECK(d[0] == 4 && d[1] == 3 && d[2] == 2 && d[3] == 1, "1234 is 4, 3, 2, 1 from the ones place");
    rupee_digits(0, d);
    CHECK(d[0] == 0 && d[3] == 0, "0 is four zeros");
    rupee_digits(9999, d);
    CHECK(d[0] == 9 && d[1] == 9 && d[2] == 9 && d[3] == 9, "the cap shows 9999");
    rupee_digits(12345, d);
    CHECK(d[0] == 9 && d[3] == 9, "above the cap is held at 9999");
    rupee_digits(-7, d);
    CHECK(d[0] == 0 && d[1] == 0, "below 0 is held at 0");
    CHECK(rupee_blank_places(0) == 3 && rupee_blank_places(9) == 3 && rupee_blank_places(10) == 2 && rupee_blank_places(99) == 2 &&
              rupee_blank_places(100) == 1 && rupee_blank_places(999) == 1 && rupee_blank_places(1000) == 0 && rupee_blank_places(9999) == 0,
          "blank places at each power of ten");
}

static void test_hud_gauge() {
    CHECK(gauge_fill_permille(100, 100) == 1000 && gauge_fill_permille(0, 100) == 0 && gauge_fill_permille(50, 100) == 500, "full, empty and half");
    CHECK(gauge_fill_permille(1, 3) == 333 && gauge_fill_permille(200, 100) == 1000 && gauge_fill_permille(-5, 100) == 0, "rounding down, and held to the range");
    CHECK(gauge_fill_permille(5, 0) == 0 && gauge_fill_permille(5, -1) == 0, "no maximum: nothing");
    CHECK(gauge_progress_frame(1000, 100) == 0.0f && gauge_progress_frame(0, 100) == 100.0f && gauge_progress_frame(500, 100) == 50.0f, "frame 0 is full, the last frame empty");
    CHECK(gauge_progress_frame(250, 150) == 112.5f, "the frame count scales (the large gauge has 150)");
}

static void test_hud_rects() {
    HudConfig c;
    parse_hud("", &c);
    HudRect h = hud_element_rect(c, HudElement::Hearts, false, 400, 240);
    CHECK(h.x == 4 && h.y == 4 && h.w == 142 && h.h == 30, "hearts at 400 by 240: the corner, the gap and the native size");
    HudRect x = hud_element_rect(c, HudElement::XItem, false, 400, 240);
    CHECK(x.x == 400 - 4 - 72 && x.y == 4 && x.w == 72, "X at the top right edge");
    HudRect x2 = hud_element_rect(c, HudElement::XItem, false, 1920, 1080);
    CHECK(x2.x == 1920 - 4 - 72 && x2.y == 4, "X at 1920 by 1080 follows the right edge");
    HudRect y2 = hud_element_rect(c, HudElement::YItem, false, 1920, 1080);
    CHECK(y2.x == 1920 - 80 - 72 && y2.x < x2.x, "Y sits left of X at both sizes");
    HudConfig s;
    parse_hud("[gauge]\nanchor = \"bottom-left\"\nx = 6\ny = 8\nscale = 2\n[rupees]\nanchor = \"bottom-right\"\nx = 0\ny = 0\n[hearts]\nenabled = false\n", &s);
    HudRect g = hud_element_rect(s, HudElement::Gauge, false, 800, 480);
    CHECK(g.w == 72 && g.h == 192 && g.x == 6 && g.y == 480 - 8 - 192, "a doubled gauge at the bottom left of 800 by 480");
    HudRect gl = hud_element_rect(s, HudElement::Gauge, true, 800, 480);
    CHECK(gl.h == 208 && gl.h > g.h, "the large gauge is taller");
    HudRect r = hud_element_rect(s, HudElement::Rupees, false, 640, 360);
    CHECK(r.x == 640 - r.w && r.y == 360 - r.h, "the counter in the bottom right corner with no gap");
    HudRect off = hud_element_rect(s, HudElement::Hearts, false, 800, 480);
    CHECK(off.w == 0 && off.h == 0, "an element turned off has no rectangle");
}

static void test_hud_shipped() {
    std::ifstream f("shared/hud.toml");
    CHECK(f.good(), "shared/hud.toml is readable from the repository root");
    std::stringstream ss;
    ss << f.rdbuf();
    HudConfig c;
    parse_hud(ss.str(), &c);
    CHECK(c.errors.empty(), "the shipped file has no errors");
    bool all = true;
    for (int i = 0; i < kHudElementCount; i++) all = all && c.elements[i].enabled && c.elements[i].scale == 1;
    CHECK(all, "every element is on at scale 1");
    HudConfig d;
    parse_hud("", &d);
    bool same = true;
    for (int i = 0; i < kHudElementCount; i++)
        same = same && c.elements[i].anchor == d.elements[i].anchor && c.elements[i].x == d.elements[i].x && c.elements[i].y == d.elements[i].y;
    CHECK(same, "the shipped places are the built-in defaults");
    CHECK(!c.dim_under_menu && c.leading_zeros, "the shipped file hides the HUD under the menu and keeps the counter's four places");
    CHECK(c.icon_for(0) == "II_BowA32_00.bflim" && !c.icon_for(9).empty(), "stand-in icons for slots 0 to 9");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {{"hud_toml", test_hud_toml}, {"hud_hearts", test_hud_hearts}, {"hud_rupees", test_hud_rupees},
                              {"hud_gauge", test_hud_gauge}, {"hud_rects", test_hud_rects}, {"hud_shipped", test_hud_shipped}};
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
