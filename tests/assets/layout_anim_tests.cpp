// Tests of the runtime layout animations (src/platform/assets/layout_anim) and of page_targets (src/platform/ui/page_targets).
// Animation files are built here by hand; every expected value is worked out by hand from the cubic Hermite basis
//   h0 = 2t^3 - 3t^2 + 1, h1 = -2t^3 + 3t^2, h2 = t^3 - 2t^2 + t, h3 = t^3 - t^2, value = h0*v0 + h1*v1 + dt*(h2*s0 + h3*s1)
// with t = (frame - f0)/dt, the form the game's code at 0x003FF720 computes. Pixels, y down; the layout's y is up.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/ui/page_targets.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;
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
static bool near(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e; }

typedef std::vector<uint8_t> B;
static void p8(B& b, unsigned v) { b.push_back((uint8_t)v); }
static void p16(B& b, unsigned v) { p8(b, v & 255); p8(b, v >> 8); }
static void p32(B& b, uint32_t v) { p16(b, v & 0xFFFF); p16(b, v >> 16); }
static void pf(B& b, float f) { uint32_t v; memcpy(&v, &f, 4); p32(b, v); }
static void pname(B& b, const char* s, size_t n) { for (size_t i = 0; i < n; i++) p8(b, i < strlen(s) ? (unsigned char)s[i] : 0); }

struct Key { float frame, value, slope; };
struct CurveSpec { int type; int target; std::vector<Key> keys; };
struct TagSpec { const char* id; std::vector<CurveSpec> curves; };
struct TargetSpec { const char* name; bool material; std::vector<TagSpec> tags; };

// A FLAN file: pat1 (name, no groups) and pai1 with the targets.
static B build_anim(unsigned frame_size, unsigned flags, const std::vector<TargetSpec>& targets) {
    B pai;
    p32(pai, 0x31696170);                       // "pai1" (the block header is rewritten below)
    p32(pai, 0);
    p16(pai, frame_size);
    p16(pai, flags);
    p16(pai, 0);                                // no texture files
    p16(pai, (unsigned)targets.size());
    p32(pai, 20);                               // the target table follows the header
    size_t table = pai.size();
    for (size_t i = 0; i < targets.size(); i++) p32(pai, 0);
    for (size_t i = 0; i < targets.size(); i++) {
        const TargetSpec& t = targets[i];
        size_t at = pai.size();
        pai[table + 4 * i] = (uint8_t)at; pai[table + 4 * i + 1] = (uint8_t)(at >> 8); pai[table + 4 * i + 2] = (uint8_t)(at >> 16);
        pname(pai, t.name, 28);
        p8(pai, (unsigned)t.tags.size());
        p8(pai, t.material ? 1 : 0);
        p16(pai, 0);
        size_t tagtab = pai.size();
        for (size_t k = 0; k < t.tags.size(); k++) p32(pai, 0);
        for (size_t k = 0; k < t.tags.size(); k++) {
            const TagSpec& tg = t.tags[k];
            size_t tat = pai.size();
            uint32_t rel = (uint32_t)(tat - at);
            memcpy(&pai[tagtab + 4 * k], &rel, 4);
            for (int c = 0; c < 4; c++) p8(pai, (unsigned char)tg.id[c]);
            p8(pai, (unsigned)tg.curves.size());
            p8(pai, 0); p16(pai, 0);
            size_t enttab = pai.size();
            for (size_t j = 0; j < tg.curves.size(); j++) p32(pai, 0);
            for (size_t j = 0; j < tg.curves.size(); j++) {
                const CurveSpec& cv = tg.curves[j];
                size_t eat = pai.size();
                uint32_t erel = (uint32_t)(eat - tat);
                memcpy(&pai[enttab + 4 * j], &erel, 4);
                p8(pai, 0); p8(pai, (unsigned)cv.target); p8(pai, (unsigned)cv.type); p8(pai, 0);
                p16(pai, (unsigned)cv.keys.size()); p16(pai, 0);
                p32(pai, 12);
                for (const Key& ky : cv.keys) {
                    pf(pai, ky.frame);
                    if (cv.type == 2) { pf(pai, ky.value); pf(pai, ky.slope); }
                    else { p16(pai, (unsigned)ky.value); p16(pai, 0); }
                }
            }
        }
    }
    while (pai.size() % 4) p8(pai, 0);
    uint32_t sz = (uint32_t)pai.size();
    memcpy(&pai[4], &sz, 4);
    B pat;
    p32(pat, 0x31746170);                       // "pat1"
    p32(pat, 0);
    p16(pat, 0); p16(pat, 0);
    p32(pat, 24);                               // the name
    p32(pat, 0);                                // groups
    p16(pat, 0); p16(pat, frame_size);
    pname(pat, "Test", 4); p8(pat, 0);
    while (pat.size() % 4) p8(pat, 0);
    uint32_t psz = (uint32_t)pat.size();
    memcpy(&pat[4], &psz, 4);
    B f;
    p32(f, 0x4E414C46);                         // "FLAN"
    p16(f, 0xFEFF);
    p16(f, 0x14);
    p32(f, 0x03000000);
    p32(f, 0);
    p16(f, 2); p16(f, 0);
    f.insert(f.end(), pat.begin(), pat.end());
    f.insert(f.end(), pai.begin(), pai.end());
    uint32_t total = (uint32_t)f.size();
    memcpy(&f[12], &total, 4);
    return f;
}

static AnimCurve curve(CurveType t, std::vector<Key> k) {
    AnimCurve c;
    c.type = t;
    for (const Key& x : k) { AnimKey a; a.frame = x.frame; a.value = x.value; a.slope = x.slope; c.keys.push_back(a); }
    return c;
}

// Hermite: between the keys (0, 0, 0) and (10, 100, 0), at 5: t = .5, h0 = h1 = .5, slopes 0: 50. At 2: t = .2, h1 = -2(.008) + 3(.04) = .104:
// 10.4. With slopes: keys (0, 0, 10) and (10, 0, 0): at 5, h2 = .125 - .5 + .5 = .125, dt = 10: 10 * 10 * .125 = 12.5.
// Chord slope (the file's "linear"): (0, -162, -2.3) to (20, -208, -2.3) at 10: -185 + 20*(.125*-2.3 + -.125*-2.3) = -185; at 5 (t = .25):
// h0 = .84375, h1 = .15625: -136.6875 - 32.5 = -169.1875; h2 = .140625, h3 = -.046875: 20 * -2.3 * .09375 = -4.3125; total -173.5 = -162 - 2.3 * 5.
static void test_ar_curves() {
    AnimCurve h = curve(CurveType::Hermite, {{0, 0, 0}, {10, 100, 0}});
    CHECK(near(curve_value(h, 5), 50), "the midpoint of a flat-sloped Hermite");
    CHECK(near(curve_value(h, 2), 10.4f), "t = .2: 2(.008) is .016, 3(.04) is .12: h1 = .104");
    CHECK(near(curve_value(h, 0), 0) && near(curve_value(h, 10), 100), "at the keys");
    CHECK(near(curve_value(h, -7), 0) && near(curve_value(h, 99), 100), "held before the first key and after the last");
    AnimCurve s = curve(CurveType::Hermite, {{0, 0, 10}, {10, 0, 0}});
    CHECK(near(curve_value(s, 5), 12.5f), "a start slope lifts the midpoint by 10 * 10 * .125");
    AnimCurve e = curve(CurveType::Hermite, {{0, 0, 0}, {10, 0, 10}});
    CHECK(near(curve_value(e, 5), -12.5f), "an end slope lowers it by 10 * 10 * .125 (h3 = -.125)");
    AnimCurve ln = curve(CurveType::Hermite, {{0, -162, -2.3f}, {20, -208, -2.3f}});
    CHECK(near(curve_value(ln, 10), -185, 1e-3f), "the chord slope makes it a straight line: the middle");
    CHECK(near(curve_value(ln, 5), -173.5f, 1e-3f), "and a quarter along: -162 - 2.3 * 5");
    // three keys: the second gap is searched
    AnimCurve m = curve(CurveType::Hermite, {{0, 0, 0}, {10, 100, 0}, {30, 0, 0}});
    CHECK(near(curve_value(m, 20), 50), "the second gap's midpoint (t = .5 over 20 frames)");
    CHECK(near(curve_value(m, 10), 100), "on the middle key");
    // within 0.001 of a key the key's value
    CHECK(near(curve_value(h, 9.9995f), 100, 1e-6f) && near(curve_value(h, 0.0005f), 0, 1e-6f), "within .001 of a key: the key's value exactly");
    // two keys at one frame: a jump, the later one's value from there on, the earlier one's before
    AnimCurve j = curve(CurveType::Hermite, {{0, 0, 0}, {10, 5, 0}, {10, 50, 0}, {20, 50, 0}});
    CHECK(near(curve_value(j, 10), 50) && near(curve_value(j, 15), 50), "at a jump's frame and after it: the later value");
    CHECK(near(curve_value(j, 9.9995f), 50), "within .001 below the jump the later value too");
    CHECK(curve_value(j, 5) > 0.0f && curve_value(j, 5) < 5.0f, "before the jump it eases toward the earlier key");
    CHECK(curve_value(curve(CurveType::Hermite, {{4, 7, 1}}), 100) == 7 && curve_value(curve(CurveType::Hermite, {{4, 7, 1}}), -3) == 7, "one key: its value everywhere");
    CHECK(curve_value(curve(CurveType::Hermite, {}), 3) == 0, "no keys: 0");
    // step: keys 0:1, 5:0, 10:1
    AnimCurve st = curve(CurveType::Step, {{0, 1, 0}, {5, 0, 0}, {10, 1, 0}});
    CHECK(curve_value(st, -3) == 1 && curve_value(st, 0) == 1 && curve_value(st, 4.9f) == 1, "a step holds the earlier key's value");
    CHECK(curve_value(st, 5) == 0 && curve_value(st, 7) == 0 && curve_value(st, 9.9f) == 0, "and changes at the next key");
    CHECK(curve_value(st, 4.9995f) == 0, "within .001 below the next key it has changed");
    CHECK(curve_value(st, 10) == 1 && curve_value(st, 50) == 1, "the last key's value from its frame on");
    CHECK(curve_value(curve(CurveType::Step, {{3, 4, 0}}), 0) == 4, "one step key");
}

static void test_ar_frame() {
    Anim a;
    a.frame_size = 20;
    CHECK(anim_frame(a, -5) == 0 && anim_frame(a, 7) == 7 && anim_frame(a, 20) == 20 && anim_frame(a, 1000) == 20, "an animation that does not loop is held at its ends");
    a.loops = true;
    CHECK(near(anim_frame(a, 7), 7) && near(anim_frame(a, 20), 0) && near(anim_frame(a, 45), 5) && near(anim_frame(a, -3), 17), "a looping one wraps: 45 is 5, -3 is 17, 20 is 0");
    a.frame_size = 0;
    CHECK(anim_frame(a, 9) == 0, "a looping animation of no length stays at 0");
    a.loops = false;
    CHECK(anim_frame(a, 9) == 0, "and so does a held one");
    a.frame_size = 20;
    CHECK(anim_frame(a, NAN) == 0, "not a number is frame 0");
}

static B slide_file(unsigned flags = 0) {
    // N_Slide slides from x = -300 to 0 over 20 frames (a straight line, slope -(-300)/20 = 15 per frame); B_Btn blinks on at frame 10
    return build_anim(20, flags, {
        {"N_Slide", false, {{"FLPA", {{2, 0, {{0, -300, 15}, {20, 0, 15}}}}}}},
        {"B_Btn", false, {{"FLVI", {{1, 0, {{0, 0, 0}, {10, 1, 0}}}}}}},
        {"M_Mat", true, {{"FLMC", {{2, 0, {{0, 0, 0}, {20, 255, 0}}}}}}},
        {"N_Missing", false, {{"FLPA", {{2, 1, {{0, 5, 0}}}}}}},
    });
}

static void test_ar_parse() {
    B f = slide_file(1);
    Anim a;
    CHECK(anim_parse(f.data(), f.size(), &a) == AnimStatus::Ok, "a built animation parses");
    CHECK(a.name == "Test" && a.frame_size == 20 && a.loops && a.targets.size() == 4, "name, frame size, loop flag and four targets");
    CHECK(a.targets[0].name == "N_Slide" && !a.targets[0].material && a.targets[2].material, "target names and kinds");
    CHECK(a.targets[0].tags.size() == 1 && std::string(a.targets[0].tags[0].id) == "FLPA", "the tag id");
    const AnimCurve& c = a.targets[0].tags[0].curves[0];
    CHECK(c.target == 0 && c.type == CurveType::Hermite && c.keys.size() == 2 && c.keys[0].value == -300 && c.keys[0].slope == 15 && c.keys[1].frame == 20, "the curve: target, type, keys");
    CHECK(a.targets[1].tags[0].curves[0].type == CurveType::Step && a.targets[1].tags[0].curves[0].keys[1].value == 1, "a step curve's u16 values");
    B g = slide_file(0);
    CHECK(anim_parse(g.data(), g.size(), &a) == AnimStatus::Ok && !a.loops, "the loop flag is bit 0");
}

// A page: RootPane (320x240), N_Slide (translate x, y up) holding B_Btn (a 40x20 bounding box, centered); N_Missing is not in the page.
static Layout make_page() {
    Layout l;
    l.name = "Page";
    l.width = 320; l.height = 240;
    auto add = [&](const char* name, PaneKind k, int parent, float tx, float ty, float w, float h) {
        LayoutPane p;
        p.name = name; p.kind = k; p.parent = parent;
        p.translate[0] = tx; p.translate[1] = ty; p.size[0] = w; p.size[1] = h;
        l.panes.push_back(p);
        int idx = (int)l.panes.size() - 1;
        if (parent >= 0) l.panes[(size_t)parent].children.push_back(idx);
        return idx;
    };
    add("RootPane", PaneKind::Pane, -1, 0, 0, 320, 240);
    int n = add("N_Slide", PaneKind::Pane, 0, -300, 0, 0, 0);
    add("B_Btn", PaneKind::Bounding, n, 0, 0, 40, 20);
    add("B_Fixed", PaneKind::Bounding, 0, 100, 50, 30, 30);
    return l;
}
static const Layout* no_parts(const std::string&) { return nullptr; }

// Base: N_Slide at x = -300 puts B_Btn's center at 160 - 300 = -140: the box x -160..-120, y 110..130 (center y 120). At frame 20 the
// line has reached 0: x 140..180. At frame 10 (the middle of a straight line) -150: center 10, x -10..30. The button's visibility key
// turns it on at frame 10, so it is hidden before. B_Fixed: center (160 + 100, 120 - 50) = (260, 70): x 245..275, y 55..85.
static void test_ar_apply() {
    B f = slide_file();
    Anim a;
    CHECK(anim_parse(f.data(), f.size(), &a) == AnimStatus::Ok, "parse");
    Layout page = make_page();
    ApplyReport rep;
    apply_anim(&page, a, 20, &rep);
    CHECK(rep.panes_posed == 2 && rep.unmatched == 1 && rep.skipped_tags == 0 && rep.unmatched_materials == 1, "two panes posed, one name not in the page, the material target names no material of the page");
    CHECK(near(page.panes[1].translate[0], 0), "the slide lands at 0");
    CHECK(page.panes[2].visible, "the button is on at frame 20");
    std::vector<PageTarget> t;
    std::vector<const Anim*> as = {&a};
    CHECK(page_targets(make_page(), {}, 0, no_parts, &t) == LayoutStatus::Ok && t.size() == 2, "two bounding panes in the base state");
    CHECK(t[0].name == "N_Slide/B_Btn" || t[0].name == "B_Btn", "named");
    CHECK(near(t[0].nav.x0, -160) && near(t[0].nav.x1, -120) && near(t[0].nav.y0, 110) && near(t[0].nav.y1, 130), "base: off the left edge");
    CHECK(near(t[1].nav.x0, 245) && near(t[1].nav.x1, 275) && near(t[1].nav.y0, 55) && near(t[1].nav.y1, 85) && t[1].nav.enabled, "the fixed button");
    CHECK(page_targets(make_page(), as, 20, no_parts, &t) == LayoutStatus::Ok, "posed at the end");
    CHECK(near(t[0].nav.x0, 140) && near(t[0].nav.x1, 180) && near(t[0].nav.y0, 110) && near(t[0].nav.y1, 130) && t[0].nav.enabled, "landed: x 140..180");
    CHECK(near(t[1].nav.x0, 245), "the fixed button did not move");
    page_targets(make_page(), as, 10, no_parts, &t);
    CHECK(near(t[0].nav.x0, -10) && near(t[0].nav.x1, 30) && t[0].nav.enabled, "in the middle: -150 puts it at x -10..30, and the step has turned it on");
    page_targets(make_page(), as, 9, no_parts, &t);
    CHECK(!t[0].nav.enabled && t[1].nav.enabled, "before the step the button is hidden, the other is not");
    page_targets(make_page(), as, 500, no_parts, &t);
    CHECK(near(t[0].nav.x0, 140), "a frame past the end is held at the end");
    B g = slide_file(1);
    Anim lp;
    anim_parse(g.data(), g.size(), &lp);
    std::vector<const Anim*> ls = {&lp};
    page_targets(make_page(), ls, 30, no_parts, &t);
    CHECK(near(t[0].nav.x0, -10) && t[0].nav.enabled, "a looping animation at 30 is at 10");
    page_targets(make_page(), ls, 20, no_parts, &t);
    CHECK(near(t[0].nav.x0, -160) && !t[0].nav.enabled, "and at 20 it is back at the start");
    // alpha: a vertex-color target 16 of 0 hides a pane; the page's own copy is untouched
    B al = build_anim(10, 0, {{"B_Fixed", false, {{"FLVC", {{2, 16, {{0, 255, 0}, {10, 0, 0}}}}}}}});
    Anim aa;
    CHECK(anim_parse(al.data(), al.size(), &aa) == AnimStatus::Ok, "alpha animation parses");
    std::vector<const Anim*> aas = {&aa};
    page_targets(make_page(), aas, 5, no_parts, &t);
    CHECK(t[1].nav.enabled, "half alpha is still shown (127.5 rounds to 128)");
    page_targets(make_page(), aas, 10, no_parts, &t);
    CHECK(!t[1].nav.enabled, "alpha 0 is hidden");
    // every pane-transform target lands in its own field: 3-5 rotate, 6-7 scale, 8-9 size, 0-2 translate (single keys hold their value)
    B tf = build_anim(10, 0, {{"B_Fixed", false, {{"FLPA", {{2, 0, {{0, 11, 0}}}, {2, 1, {{0, 12, 0}}}, {2, 2, {{0, 13, 0}}}, {2, 3, {{0, 21, 0}}},
                                                           {2, 4, {{0, 22, 0}}}, {2, 5, {{0, 23, 0}}}, {2, 6, {{0, 2, 0}}}, {2, 7, {{0, 3, 0}}},
                                                           {2, 8, {{0, 60, 0}}}, {2, 9, {{0, 10, 0}}}}}}}});
    Anim ta;
    CHECK(anim_parse(tf.data(), tf.size(), &ta) == AnimStatus::Ok, "transform animation parses");
    Layout tp = make_page();
    apply_anim(&tp, ta, 3);
    const LayoutPane& bf = tp.panes[3];
    CHECK(bf.translate[0] == 11 && bf.translate[1] == 12 && bf.translate[2] == 13, "translate x y z");
    CHECK(bf.rotate[0] == 21 && bf.rotate[1] == 22 && bf.rotate[2] == 23, "rotate x y z");
    CHECK(bf.scale[0] == 2 && bf.scale[1] == 3, "scale x y");
    CHECK(bf.size[0] == 60 && bf.size[1] == 10, "size width height");
    Layout base = make_page();
    page_targets(base, as, 20, no_parts, &t);
    CHECK(near(base.panes[1].translate[0], -300), "page_targets works on a copy");
    // alpha inherited from a parent
    Layout in = make_page();
    in.panes[1].alpha_inherited = false;
    in.panes[2].alpha_inherited = true;
    B pa = build_anim(10, 0, {{"N_Slide", false, {{"FLVC", {{2, 16, {{0, 0, 0}}}}}}}});
    Anim pan;
    anim_parse(pa.data(), pa.size(), &pan);
    std::vector<const Anim*> pas = {&pan};
    page_targets(in, pas, 0, no_parts, &t);
    CHECK(!t[0].nav.enabled, "a child that inherits alpha is hidden with its parent");
    in.panes[2].alpha_inherited = false;
    page_targets(in, pas, 0, no_parts, &t);
    CHECK(t[0].nav.enabled, "one that does not stays shown");
}

static void test_ar_open() {
    std::vector<std::string> n = {"Gm_FieldMap_InBtnScope", "Gm_FieldMap_OutBtnScope", "Gm_FieldMap_SetMap", "Gm_MainSystemBaseB_In", "Gm_MainSystemBaseB_In2Btn",
                                  "Gm_MainSystemItemB_InOut", "Gm_MainSystemItemB_InOutSlide", "Gm_MainSystemItemB_InBtn", "Gm_FieldMap_Index", "Gm_FieldMapX_InA"};
    std::vector<size_t> r = open_animation_indexes("Gm_FieldMap", n);
    CHECK(r.size() == 1 && r[0] == 0, "the field map: InBtnScope only (not Out, not Index, not another page whose name starts the same)");
    r = open_animation_indexes("Gm_MainSystemBaseB", n);
    CHECK(r.size() == 2 && r[0] == 3 && r[1] == 4, "In and In2Btn");
    r = open_animation_indexes("Gm_MainSystemItemB", n);
    CHECK(r.size() == 1 && r[0] == 7, "InBtn, not the InOut pair");
    CHECK(open_animation_indexes("Nothing", n).empty(), "a page with none");
}

static void test_ar_hostile() {
    B f = slide_file(1);
    Anim a;
    CHECK(anim_parse(f.data(), f.size(), &a) == AnimStatus::Ok, "the file itself is good");
    bool all = true;
    for (size_t n = 0; n < f.size(); n++) {
        Anim x;
        B cut(f.begin(), f.begin() + (long)n);
        if (anim_parse(cut.data(), cut.size(), &x) == AnimStatus::Ok || !x.targets.empty()) all = false;
    }
    CHECK(all, "every truncation is refused and leaves nothing");
    CHECK(anim_parse(nullptr, 0, &a) == AnimStatus::TooShort, "null");
    B m = f; m[0] = 'X';
    CHECK(anim_parse(m.data(), m.size(), &a) == AnimStatus::BadMagic, "bad magic");
    m = f; m[4] = 0xFE; m[5] = 0xFF;
    CHECK(anim_parse(m.data(), m.size(), &a) == AnimStatus::BadByteOrder, "big-endian mark");
    m = f; m[12] ^= 1;
    CHECK(anim_parse(m.data(), m.size(), &a) == AnimStatus::BadSize, "size field lies");
    // flip each byte after the header to 0xFF and to 0: never a crash, and anything accepted stays inside its caps
    bool sane = true;
    for (size_t i = 0x14; i < f.size(); i++)
        for (int v : {0x00, 0xFF, 0x7F, 0x80}) {
            m = f; m[i] = (uint8_t)v;
            Anim x;
            AnimStatus s = anim_parse(m.data(), m.size(), &x);
            if (s != AnimStatus::Ok && (!x.targets.empty() || !x.textures.empty())) sane = false;
            if (s == AnimStatus::Ok) {
                Layout page = make_page();
                apply_anim(&page, x, 7);
                for (const AnimTarget& t : x.targets)
                    for (const AnimTag& tg : t.tags)
                        for (const AnimCurve& c : tg.curves) (void)curve_value(c, 3.0f);
            }
        }
    CHECK(sane, "a changed byte never crashes, and a refusal leaves nothing behind");
    // a curve type that does not exist
    B bad = build_anim(20, 0, {{"N_Slide", false, {{"FLPA", {{2, 0, {{0, 0, 0}}}}}}}});
    // the curve type byte is the third byte of the entry: find the entry by its key count 1 after "type 2"
    bool found = false;
    for (size_t i = 0x14; i + 4 < bad.size(); i++)
        if (bad[i] == 0 && bad[i + 1] == 0 && bad[i + 2] == 2 && bad[i + 3] == 0 && bad[i + 4] == 1) { bad[i + 2] = 3; found = true; break; }
    CHECK(found && anim_parse(bad.data(), bad.size(), &a) == AnimStatus::BadCurve, "an unknown curve type is refused");
    // not-a-number values
    B nn = build_anim(20, 0, {{"N_Slide", false, {{"FLPA", {{2, 0, {{0, NAN, 0}, {1, 1, 0}}}}}}}});
    CHECK(anim_parse(nn.data(), nn.size(), &a) == AnimStatus::BadCurve, "a NaN value is refused");
    B inf = build_anim(20, 0, {{"N_Slide", false, {{"FLPA", {{2, 0, {{0, 0, 0}, {INFINITY, 1, 0}}}}}}}});
    CHECK(anim_parse(inf.data(), inf.size(), &a) == AnimStatus::BadCurve, "an infinite frame is refused");
    // a key list that claims more keys than the block holds
    B big = build_anim(20, 0, {{"N_Slide", false, {{"FLPA", {{2, 0, {{0, 0, 0}, {1, 1, 0}}}}}}}});
    for (size_t i = 0x14; i + 6 < big.size(); i++)
        if (big[i] == 0 && big[i + 1] == 0 && big[i + 2] == 2 && big[i + 3] == 0 && big[i + 4] == 2) { big[i + 4] = 0xFF; big[i + 5] = 0xFF; break; }
    CHECK(anim_parse(big.data(), big.size(), &a) == AnimStatus::BadCurve, "a key count past the block is refused");
    // curves that are out of order or odd still evaluate without crashing
    AnimCurve rev = curve(CurveType::Hermite, {{10, 1, 0}, {0, 2, 0}, {5, 3, 0}});
    float v = curve_value(rev, 4);
    CHECK(std::isfinite(v), "keys out of order give a number");
    AnimCurve same = curve(CurveType::Hermite, {{5, 1, 0}, {5, 2, 0}, {5, 3, 0}});
    CHECK(std::isfinite(curve_value(same, 5)) && std::isfinite(curve_value(same, 4)) && std::isfinite(curve_value(same, 6)), "keys all at one frame give numbers");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); } tests[] = {
        {"ar_curves", test_ar_curves}, {"ar_frame", test_ar_frame}, {"ar_parse", test_ar_parse},
        {"ar_apply", test_ar_apply},   {"ar_open", test_ar_open},   {"ar_hostile", test_ar_hostile},
    };
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    printf("layout_anim_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
