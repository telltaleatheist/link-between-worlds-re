// Tests of directional focus navigation (src/platform/ui/focus_nav). Every layout is made by hand and every expected neighbor is
// worked out by hand from the rule in focus_nav.h (comments show the numbers). Pixels, y down.
#include <cstdio>
#include <cstring>
#include <vector>

#include "../../src/platform/ui/focus_nav.h"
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

static NavTarget box(float cx, float cy, float w = 40, float h = 40, bool enabled = true) {
    NavTarget t;
    t.x0 = cx - w / 2; t.x1 = cx + w / 2; t.y0 = cy - h / 2; t.y1 = cy + h / 2;
    t.enabled = enabled;
    return t;
}
static bool is(const NavLinks& l, int u, int d, int le, int r) { return l.up == u && l.down == d && l.left == le && l.right == r; }

// A 5-column, 4-row grid like the Items page: 40x40 cells every 50 pixels, centers (25 + 50c, 25 + 50r), index r*5 + c.
static std::vector<NavTarget> grid5x4() {
    std::vector<NavTarget> v;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 5; c++) v.push_back(box(25 + 50 * c, 25 + 50 * r));
    return v;
}

static void test_fn_grid() {
    std::vector<NavTarget> g = grid5x4();
    std::vector<NavLinks> n = build_navigation(g);
    CHECK(n.size() == 20, "one entry per target");
    // (r1,c2) = index 7: up 2, down 12, left 6, right 8: the cell straight on each side, at distance 50 and minor 0
    CHECK(is(n[7], 2, 12, 6, 8), "an inside cell goes to the cell beside it on each side");
    // the corners have two ways out, the edges three
    CHECK(is(n[0], -1, 5, -1, 1), "top-left corner");
    CHECK(is(n[4], -1, 9, 3, -1), "top-right corner");
    CHECK(is(n[15], 10, -1, -1, 16), "bottom-left corner");
    CHECK(is(n[19], 14, -1, 18, -1), "bottom-right corner");
    CHECK(is(n[2], -1, 7, 1, 3), "top edge");
    // every right is answered by a left, every down by an up
    bool back = true;
    for (int i = 0; i < 20; i++) {
        if (n[(size_t)i].right >= 0 && n[(size_t)n[(size_t)i].right].left != i) back = false;
        if (n[(size_t)i].down >= 0 && n[(size_t)n[(size_t)i].down].up != i) back = false;
    }
    CHECK(back, "a regular grid returns every move");
    // wrap: off the right edge to the left end of the same row, off the bottom to the top of the same column
    NavOptions w;
    w.wrap = true;
    std::vector<NavLinks> nw = build_navigation(g, w);
    CHECK(is(nw[4], 19, 9, 3, 0), "wrap from the top-right corner: up to the bottom of its column, right to the start of its row");
    CHECK(is(nw[7], 2, 12, 6, 8), "wrap changes nothing where there is a neighbor");
    CHECK(is(nw[15], 10, 0, 19, 16), "wrap from the bottom-left corner");
    CHECK(first_target(g) == 0, "the first target is the top-left one");
}

// A row of map buttons at uneven spacing, centers x = 20, 60, 70, 200 on y = 100, plus one lower button at (65, 160).
// From 0: right is 1 (distance 40). From 1: right is 2 (distance 10, nearer than 3 at 140). From 2: right is 3; left is 1.
// Down from 1 (60,100): the lower button (65,160): major 60, minor 5, inside the cone; from 2 (70,100): major 60, minor 5 too: down from
// both is 4. Up from 4 (65,160): candidates 1 (minor 5), 2 (minor 5), 0 (minor 45 > 60*tan60? 45 < 103: inside), 3 (minor 135 > 103: out);
// scores: 1: sqrt(3600+25)=60.2 + 2*5 = 70.2; 2: 60.2 + 10 = 70.2 (same, minor same): tie -> the lower index, 1.
static void test_fn_row() {
    std::vector<NavTarget> t = {box(20, 100, 30, 30), box(60, 100, 30, 30), box(70, 100, 30, 30), box(200, 100, 30, 30), box(65, 160, 30, 30)};
    std::vector<NavLinks> n = build_navigation(t);
    CHECK(n[0].right == 1 && n[0].left == -1, "the end of the row");
    CHECK(n[1].right == 2 && n[1].left == 0, "the next one along, however close");
    CHECK(n[2].right == 3 && n[2].left == 1, "and the gap to a far one is crossed");
    CHECK(n[3].left == 2 && n[3].right == -1, "the far one comes back to the nearest");
    CHECK(n[1].down == 4 && n[2].down == 4, "the lower button is below both close ones");
    CHECK(n[0].down == 4, "from the row's end: major 60, minor 45, inside the 60 degree cone");
    CHECK(n[3].down == -1, "from the far one: minor 135 over major 60 is outside the cone");
    CHECK(n[4].up == 1, "up from the lower button: a tie between 1 and 2 goes to the lower index");
    // the same tie with the targets in the other order goes to the other one: the rule is by index, not by luck
    std::vector<NavTarget> r = {t[0], t[2], t[1], t[3], t[4]};
    std::vector<NavLinks> nr = build_navigation(r);
    CHECK(nr[4].up == 1 && r[1].cx() == 70, "reordered, the lower index is now the one at x = 70");
}

// A gap and a hidden button. Row at y 50: centers x 50, 150, 250 (the middle one hidden); row at y 150 has only x 50 and 250.
static void test_fn_gap_hidden() {
    std::vector<NavTarget> t = {box(50, 50), box(150, 50, 40, 40, false), box(250, 50), box(50, 150), box(250, 150)};
    std::vector<NavLinks> n = build_navigation(t);
    CHECK(is(n[1], -1, -1, -1, -1), "a hidden target has no moves");
    CHECK(n[0].right == 2 && n[2].left == 0, "a hidden target is skipped over: the next one along is reached");
    CHECK(n[0].down == 3 && n[2].down == 4 && n[3].up == 0 && n[4].up == 2, "columns");
    CHECK(n[3].right == 4 && n[4].left == 3, "across the empty cell of the lower row");
    bool linked = false;
    for (const NavLinks& l : n) linked = linked || l.up == 1 || l.down == 1 || l.left == 1 || l.right == 1;
    CHECK(!linked, "nothing leads to the hidden target");
    // a whole empty row between two rows is jumped: rows at y 50 and 250, nothing between
    std::vector<NavTarget> g = {box(50, 50), box(50, 250)};
    std::vector<NavLinks> ng = build_navigation(g);
    CHECK(ng[0].down == 1 && ng[1].up == 0, "a gap of rows is crossed");
    // the start skips a hidden one
    std::vector<NavTarget> s = {box(30, 30, 40, 40, false), box(80, 30), box(30, 90)};
    CHECK(first_target(s) == 1, "the first target skips a hidden one");
    CHECK(first_target({box(1, 1, 2, 2, false)}) == -1 && first_target({}) == -1, "none enabled, none to start on");
}

// The cone and the off-axis penalty, from a target at (100,100).
// Right: A at (200,100): major 100, minor 0: score 100. B at (170,140): major 70, minor 40: sqrt(4900+1600) = 80.6 + 2*40 = 160.6.
// C at (150,105): major 50, minor 5: sqrt(2500+25) = 50.25 + 10 = 60.25. C beats A beats B; without C, A beats the nearer B.
// D at (110,200): major 10, minor 100: 100 > 10*tan(60) = 17.3: outside the cone, never a right neighbor.
// 45 degrees: E at (150,150): major 50, minor 50 <= 86.6: inside; it is the only one: the right neighbor.
static void test_fn_cone_score() {
    std::vector<NavTarget> t = {box(100, 100), box(200, 100), box(170, 140), box(150, 105), box(110, 200)};
    CHECK(build_navigation(t)[0].right == 3, "the nearest and best aligned wins: C");
    std::vector<NavTarget> t2 = {box(100, 100), box(200, 100), box(170, 140), box(110, 200)};
    CHECK(build_navigation(t2)[0].right == 1, "a straight one farther away beats a nearer one off the axis: A over B");
    std::vector<NavTarget> t3 = {box(100, 100), box(110, 200)};
    CHECK(build_navigation(t3)[0].right == -1 && build_navigation(t3)[0].down == 1, "outside the cone is not a sideways neighbor, but is below");
    std::vector<NavTarget> t4 = {box(100, 100), box(150, 150)};
    CHECK(build_navigation(t4)[0].right == 1 && build_navigation(t4)[0].down == 1, "at 45 degrees it is both right and below");
    // a narrower cone refuses it: 30 degrees allows minor <= 50 * 0.577 = 28.9
    NavOptions n30;
    n30.cone_half_angle_degrees = 30;
    CHECK(build_navigation(t4, n30)[0].right == -1 && build_navigation(t4, n30)[0].down == -1, "a 30 degree cone refuses the 45 degree one");
    // with no penalty the nearer B beats A: 80.6 < 100
    NavOptions np;
    np.off_axis_penalty = 0;
    CHECK(build_navigation(t2, np)[0].right == 2, "with no penalty distance alone decides");
    // equal centers are not ahead of one another
    std::vector<NavTarget> same = {box(50, 50), box(50, 50)};
    NavLinks l0 = build_navigation(same)[0];
    CHECK(is(l0, -1, -1, -1, -1), "targets with the same center are not neighbors");
    // the tie between targets above and below the axis goes to the lower index; the 4 directions are independent
    std::vector<NavTarget> tie = {box(100, 100), box(150, 90), box(150, 110)};
    CHECK(build_navigation(tie)[0].right == 1, "a tie on the axis goes to the lower index");
    std::vector<NavTarget> tie2 = {box(100, 100), box(150, 110), box(150, 90)};
    CHECK(build_navigation(tie2)[0].right == 1, "and in the other order, to the lower index again");
}

// Wrap on a row with a hidden end, and on one target.
static void test_fn_wrap() {
    NavOptions w;
    w.wrap = true;
    std::vector<NavTarget> t = {box(50, 50), box(150, 50), box(250, 50, 40, 40, false)};
    std::vector<NavLinks> n = build_navigation(t, w);
    CHECK(n[1].right == 0 && n[0].left == 1, "wrap goes to the far enabled end, not the hidden one");
    CHECK(n[0].up == -1 && n[0].down == -1, "a lone row has nothing above or below, wrap or not");
    std::vector<NavLinks> one = build_navigation({box(10, 10)}, w);
    CHECK(is(one[0], -1, -1, -1, -1), "a single target has nowhere to go");
    CHECK(build_navigation({}, w).empty(), "no targets, no links");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {{"fn_grid", test_fn_grid}, {"fn_row", test_fn_row}, {"fn_gap_hidden", test_fn_gap_hidden},
                              {"fn_cone_score", test_fn_cone_score}, {"fn_wrap", test_fn_wrap}};
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("focus_nav_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
