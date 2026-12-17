// Tests of the runtime layout reader (src/platform/assets/layout). Every file here is built from nothing by the encoder below (no
// game bytes), written from the field list in tools/layout.py and src/platform/assets/layout.h; each rectangle is worked out by hand in
// the comment above it. Pixels: x right, y down, (0,0) the top-left of the layout's screen (320x240 here, so the center is 160,120).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/assets/layout.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;
typedef std::vector<uint8_t> B;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static void put(B& b, uint32_t v, int n) { for (int i = 0; i < n; i++) b.push_back((uint8_t)(v >> (8 * i))); }
static void putf(B& b, float f) { uint32_t v; memcpy(&v, &f, 4); put(b, v, 4); }
static void putn(B& b, const std::string& s, size_t n) { for (size_t i = 0; i < n; i++) b.push_back(i < s.size() ? (uint8_t)s[i] : 0); }
static B blk(const char* magic, const B& body) {
    B b(magic, magic + 4);
    put(b, (uint32_t)(8 + body.size()), 4);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}
static B file(const std::vector<B>& blocks, uint32_t version = 0x03000000, int size_delta = 0, int count_delta = 0) {
    B body;
    for (const B& b : blocks) body.insert(body.end(), b.begin(), b.end());
    B f = {'F', 'L', 'Y', 'T', 0xFF, 0xFE};
    put(f, 0x14, 2);
    put(f, version, 4);
    put(f, (uint32_t)(0x14 + body.size() + size_delta), 4);
    put(f, (uint32_t)(blocks.size() + count_delta), 2);
    put(f, 0, 2);
    f.insert(f.end(), body.begin(), body.end());
    return f;
}

struct P {
    std::string name;
    int origin = 0;
    bool visible = true;
    float t[3] = {0, 0, 0}, r[3] = {0, 0, 0}, s[2] = {1, 1}, size[2] = {0, 0};
};
static B pane_body(const P& p) {
    B b = {(uint8_t)(p.visible ? 1 : 0), (uint8_t)p.origin, 255, 0};
    putn(b, p.name, 24);
    putn(b, "", 8);
    for (float f : p.t) putf(b, f);
    for (float f : p.r) putf(b, f);
    for (float f : p.s) putf(b, f);
    for (float f : p.size) putf(b, f);
    return b;
}
static B pan(const P& p) { return blk("pan1", pane_body(p)); }
static B bnd(const P& p) { return blk("bnd1", pane_body(p)); }
static B pic(const P& p, int mat = 0) {
    B b = pane_body(p);
    for (int i = 0; i < 4; i++) put(b, 0xFFFFFFFF, 4);
    put(b, (uint32_t)mat, 2);
    put(b, 0, 2);
    return blk("pic1", b);
}
struct Prop {
    std::string name;
    int basic_usage = 0;
    float basic[13] = {0};
    bool has_basic = true;
};
static B prt(const P& p, const std::string& layout, float mx, float my, const std::vector<Prop>& props) {
    B b = pane_body(p);
    put(b, (uint32_t)props.size(), 4);
    putf(b, mx);
    putf(b, my);
    size_t info_at = 8 + b.size() + 40 * props.size() + 64;      // offsets are from the block's start, the 8-byte header included
    size_t k = 0;
    for (const Prop& pr : props) {
        putn(b, pr.name, 24);
        b.push_back(0);
        b.push_back((uint8_t)pr.basic_usage);
        b.push_back(0);
        b.push_back(0);
        put(b, 0, 4);
        put(b, 0, 4);
        put(b, pr.has_basic ? (uint32_t)(info_at + 52 * k) : 0, 4);
        if (pr.has_basic) k++;
    }
    putn(b, layout, 64);
    for (const Prop& pr : props)
        if (pr.has_basic) for (float f : pr.basic) putf(b, f);
    return blk("prt1", b);
}
static B lyt1(const std::string& name, float w = 320, float h = 240) {
    B b = {1, 0, 0, 0};
    putf(b, w);
    putf(b, h);
    putf(b, 0);
    putf(b, 0);
    putn(b, name, 20);
    return blk("lyt1", b);
}
static B txl1(const std::vector<std::string>& names) {
    B b;
    put(b, (uint32_t)names.size(), 4);
    B strs;
    size_t at = 4 * names.size();
    for (const std::string& n : names) {
        put(b, (uint32_t)(at + strs.size()), 4);
        strs.insert(strs.end(), n.begin(), n.end());
        strs.push_back(0);
    }
    b.insert(b.end(), strs.begin(), strs.end());
    return blk("txl1", b);
}
static B mat1(const std::vector<std::pair<std::string, std::vector<int>>>& mats) {
    B b;
    put(b, (uint32_t)mats.size(), 2);
    put(b, 0, 2);
    size_t at = 12 + 4 * mats.size();
    B body;
    for (auto& m : mats) {
        put(b, (uint32_t)(at + body.size()), 4);
        putn(body, m.first, 28);
        put(body, 0, 4);
        put(body, 0xFFFFFFFF, 4);
        put(body, (uint32_t)m.second.size(), 4);       // flags: the number of texture maps
        for (int t : m.second) { put(body, (uint32_t)t, 2); put(body, 0, 2); }
    }
    b.insert(b.end(), body.begin(), body.end());
    return blk("mat1", b);
}
static B grp(const std::string& name, const std::vector<std::string>& panes) {
    B b;
    putn(b, name, 24);
    put(b, (uint32_t)panes.size(), 2);
    put(b, 0, 2);
    for (const std::string& p : panes) putn(b, p, 24);
    return blk("grp1", b);
}
static B pas() { return blk("pas1", B()); }
static B pae() { return blk("pae1", B()); }
static P mk(const char* name, float tx, float ty, float w, float h, int origin = 0) {
    P p;
    p.name = name;
    p.t[0] = tx; p.t[1] = ty; p.size[0] = w; p.size[1] = h; p.origin = origin;
    return p;
}
static P root() { return mk("RootPane", 0, 0, 320, 240); }

static Layout parse(const B& f, LayoutStatus* st = nullptr) {
    Layout l;
    LayoutStatus s = layout_parse(f.data(), f.size(), &l);
    if (st) *st = s;
    return l;
}
static const PlacedPane* find(const std::vector<PlacedPane>& v, const char* path) {
    for (const PlacedPane& p : v) if (p.path == path) return &p;
    return nullptr;
}
static bool near_(float a, float b) { return a - b < 0.001f && b - a < 0.001f; }
static bool rect_is(const PlacedPane* p, float x0, float y0, float x1, float y1) {
    return p && near_(p->rect.x0, x0) && near_(p->rect.y0, y0) && near_(p->rect.x1, x1) && near_(p->rect.y1, y1);
}
static LayoutResolver none() { return [](const std::string&) -> const Layout* { return nullptr; }; }

// ---- the tree, and what is read of each pane ----
static void test_lr_tree() {
    P r = root(), a = mk("N_A", 3, 4, 10, 20, 5);
    a.t[2] = 7; a.r[2] = 0; a.visible = false; a.s[0] = 2; a.s[1] = 3;
    P c = mk("P_C", 1, 2, 5, 6);
    B f = file({lyt1("Tree"), txl1({"one.bflim", "two.bflim"}), mat1({{"M0", {0}}, {"M1", {1, 0}}}), pan(r), pas(), pan(a), pas(), pic(c, 1),
                pae(), bnd(mk("B_X", 0, 0, 1, 1)), pae(), grp("G_One", {"N_A", "P_C"}), grp("G_Two", {})});
    LayoutStatus st;
    Layout l = parse(f, &st);
    CHECK(st == LayoutStatus::Ok, "a made-up layout reads");
    CHECK(l.name == "Tree" && l.width == 320 && l.height == 240 && l.version == 0x03000000, "name, size, version");
    CHECK(l.panes.size() == 4 && l.panes[0].name == "RootPane" && l.panes[0].parent == -1, "four panes, the root first");
    CHECK(l.panes[1].name == "N_A" && l.panes[1].parent == 0 && l.panes[2].name == "P_C" && l.panes[2].parent == 1 &&
          l.panes[3].name == "B_X" && l.panes[3].parent == 0, "parents follow pas1 and pae1");
    CHECK(l.panes[0].children.size() == 2 && l.panes[1].children.size() == 1 && l.panes[0].children[1] == 3, "children lists");
    const LayoutPane& n = l.panes[1];
    CHECK(!n.visible && n.origin == 5 && n.translate[0] == 3 && n.translate[1] == 4 && n.translate[2] == 7 && n.scale[0] == 2 &&
          n.scale[1] == 3 && n.size[0] == 10 && n.size[1] == 20, "a pane's visibility, origin, translate, scale and size");
    CHECK(l.panes[2].kind == PaneKind::Picture && l.panes[2].materials.size() == 1 && l.panes[2].materials[0] == 1, "a picture's material");
    CHECK(l.materials.size() == 2 && l.materials[1].textures.size() == 2 && l.materials[1].textures[0] == "two.bflim" &&
          l.materials[1].textures[1] == "one.bflim", "a material's texture names, through the texture list");
    CHECK(l.groups.size() == 2 && l.groups[0].name == "G_One" && l.groups[0].panes.size() == 2 && l.groups[0].panes[1] == "P_C" &&
          l.groups[1].panes.empty(), "groups and their pane names");
    CHECK(l.find_pane("P_C") == 2 && l.find_pane("none") == -1, "find_pane");
}

// ---- rectangles ----
// N1: translate (10,20), scale (2,2), size 100x50, origin 0 (center): its anchor is (10,20); size 200x100 once scaled: x -90..110,
// the y-up top is 20+50 = 70; pixels x 70..270, y 120-70 = 50..150.
// C in N1: translate (5,-5) becomes (10,-10) with N1's scale, origin 1 (left, vertical center), size 20x10 becomes 40x20: anchor
// (20,10); x 20..60, top 10+10 = 20; pixels x 180..220, y 100..120.
static void test_lr_rects() {
    P n1 = mk("N1", 10, 20, 100, 50);
    n1.s[0] = n1.s[1] = 2;
    P c = mk("C", 5, -5, 20, 10, 1);
    // right-bottom (origin 10): anchor (-10,-20), size 30x40: x -40..-10, y from -20 up 40 = top 20; pixels x 120..150, y 100..140
    P rb = mk("RB", -10, -20, 30, 40, 10);
    // top-left (origin 5 = left + top): anchor (-160,120), size 50x20: pixels 0..50, 0..20
    P tl = mk("TL", -160, 120, 50, 20, 5);
    // top-right (6): anchor (160,120), 40x30: x 120..160 from the center, so pixels x 280..320, y 0..30
    P tr = mk("TR", 160, 120, 40, 30, 6);
    // bottom-left (9): anchor (-160,-120), 10x10: pixels x 0..10, y 230..240
    P bl = mk("BL", -160, -120, 10, 10, 9);
    B f = file({lyt1("Rects"), pan(root()), pas(), pan(n1), pas(), bnd(c), pae(), pan(rb), pan(tl), pan(tr), pan(bl), pae()});
    Layout l = parse(f);
    std::vector<PlacedPane> v;
    PlaceReport rep;
    CHECK(place_layout(l, none(), &v, &rep) == LayoutStatus::Ok && v.size() == 6, "six panes placed below the root");
    CHECK(rect_is(find(v, "N1"), 70, 50, 270, 150), "a scaled, centered pane");
    CHECK(rect_is(find(v, "N1/C"), 180, 100, 220, 120), "a child: the parent's scale multiplies its offset and size; left anchor");
    CHECK(rect_is(find(v, "RB"), 120, 100, 150, 140), "right-bottom anchor");
    CHECK(rect_is(find(v, "TL"), 0, 0, 50, 20), "top-left anchor");
    CHECK(rect_is(find(v, "TR"), 280, 0, 320, 30), "top-right anchor");
    CHECK(rect_is(find(v, "BL"), 0, 230, 10, 240), "bottom-left anchor");
    CHECK(find(v, "N1/C")->kind == PaneKind::Bounding && find(v, "N1/C")->target == "C", "kind, and the target name outside any part");
    CHECK(rep.parent_anchor_used == 0 && rep.rotated_bounding == 0 && rep.parts_missing == 0, "nothing unusual reported");
    // a root with its own size is the screen: a 400x240 layout puts the center at 200,120
    B g = file({lyt1("Wide", 400, 240), pan(mk("RootPane", 0, 0, 400, 240)), pas(), pan(mk("Z", 0, 0, 20, 20)), pae()});
    Layout w = parse(g);
    place_layout(w, none(), &v);
    CHECK(rect_is(find(v, "Z"), 190, 110, 210, 130), "the layout's own size sets where the center is");
    // visibility is inherited
    P hid = mk("H", 0, 0, 10, 10);
    hid.visible = false;
    B h = file({lyt1("Vis"), pan(root()), pas(), pan(hid), pas(), pan(mk("K", 0, 0, 4, 4)), pae(), pan(mk("S", 0, 0, 4, 4)), pae()});
    Layout hl = parse(h);
    place_layout(hl, none(), &v);
    CHECK(!find(v, "H")->visible && !find(v, "H/K")->visible && find(v, "S")->visible, "a hidden pane hides what is inside it, not its sibling");
    // the parent-anchor bits are counted, not applied
    P pa = mk("PA", 0, 0, 10, 10, 0x11);
    Layout pl = parse(file({lyt1("PA"), pan(root()), pas(), pan(pa), pae()}));
    place_layout(pl, none(), &v, &rep);
    CHECK(rep.parent_anchor_used == 1 && rect_is(find(v, "PA"), 160, 120 - 5, 170, 125) , "the parent anchor is counted and the pane placed by its own anchor (left)");
}

static void test_lr_rotation() {
    P rot = mk("R", 0, 0, 10, 10);
    rot.r[2] = 30;
    P in = mk("B_In", 0, 0, 4, 4);
    P plain = mk("B_Plain", 0, 0, 4, 4);
    Layout l = parse(file({lyt1("Rot"), pan(root()), pas(), pan(rot), pas(), bnd(in), pae(), bnd(plain), pae()}));
    std::vector<PlacedPane> v;
    PlaceReport rep;
    place_layout(l, none(), &v, &rep);
    CHECK(find(v, "R")->rotated && find(v, "R/B_In")->rotated && !find(v, "B_Plain")->rotated, "a rotation marks the pane and what is inside it");
    CHECK(rep.rotated_bounding == 1 && rep.rotated_other == 1, "counted apart for bounding boxes and the rest");
}

// ---- parts ----
// Top: part L_Btn at (30,-40), 46x60, magnify 1. Sub "Btn": B_Btn_00 (0,0) 44x42 with a size override 80x20, N (4,6) holding P (-2,3) 10x10
// with a translate override (7,8,0) (bit 0x08: floats 2..4). The part is the anchor: B center (30,-40): x -10..70, top -40+10 = -30:
// pixels x 150..230, y 150..170. P: (30,-40) + (4,6) + (7,8) = (41,-26): x 36..46, top -26+5 = -21: pixels 196..206, y 141..151.
static void test_lr_parts() {
    Prop sz{"B_Btn_00", 0x10};
    sz.basic[10] = 80; sz.basic[11] = 20;
    Prop tr{"P", 0x08};
    tr.basic[2] = 7; tr.basic[3] = 8; tr.basic[4] = 0;
    B top = file({lyt1("Top"), pan(root()), pas(), prt(mk("L_Btn", 30, -40, 46, 60), "Btn", 1, 1, {sz, tr}), pae()});
    B sub = file({lyt1("Btn", 400, 240), pan(mk("RootPane", 0, 0, 400, 240)), pas(), bnd(mk("B_Btn_00", 0, 0, 44, 42)), pan(mk("N", 4, 6, 30, 40)), pas(),
                  pic(mk("P", -2, 3, 10, 10), 0), pae(), pae(), mat1({{"M", {}}})});
    Layout lt = parse(top), ls = parse(sub);
    LayoutResolver res = [&](const std::string& n) -> const Layout* { return n == "Btn" ? &ls : nullptr; };
    std::vector<PlacedPane> v;
    PlaceReport rep;
    CHECK(place_layout(lt, res, &v, &rep) == LayoutStatus::Ok && v.size() == 4, "the part and its three panes");
    CHECK(lt.panes[1].kind == PaneKind::Part && lt.panes[1].part_layout == "Btn" && lt.panes[1].properties.size() == 2 &&
          lt.panes[1].properties[0].name == "B_Btn_00" && lt.panes[1].properties[0].basic[10] == 80, "the part's reference and properties are read");
    CHECK(rect_is(find(v, "L_Btn"), 160 + 30 - 23, 120 + 40 - 30, 160 + 30 + 23, 120 + 40 + 30), "the part pane itself: 46x60 centered on (30,-40)");
    CHECK(rect_is(find(v, "L_Btn/B_Btn_00"), 150, 150, 230, 170), "a size override sets the button's size, centered on the part's anchor");
    CHECK(find(v, "L_Btn/B_Btn_00")->target == "L_Btn/B_Btn_00" && find(v, "L_Btn/N/P")->target == "L_Btn/P", "a path keeps every pane; a target keeps only the parts' names and the pane's own");
    CHECK(rect_is(find(v, "L_Btn/N/P"), 196, 141, 206, 151), "a translate override on a pane two levels down");
    CHECK(rep.overrides_applied == 2 && rep.parts_missing == 0, "two overrides applied");
    // the same without the overrides: B is 44x42 at the anchor: x 8..52 (anchor 30), pixels 168..212, top -40+21 = -19: y 139..181
    B top2 = file({lyt1("Top"), pan(root()), pas(), prt(mk("L_Btn", 30, -40, 46, 60), "Btn", 1, 1, {}), pae()});
    Layout lt2 = parse(top2);
    place_layout(lt2, res, &v);
    CHECK(rect_is(find(v, "L_Btn/B_Btn_00"), 168, 139, 212, 181), "without an override the part layout's own size is used");
    CHECK(rect_is(find(v, "L_Btn/N/P"), 160 + 30 + 4 - 2 - 5, 120 + 40 - 6 - 3 - 5, 160 + 30 + 4 - 2 + 5, 120 + 40 - 6 - 3 + 5), "and its own offsets");
    // magnify (2,1) scales what is inside: a part at the center, content child at (10,10) size 5x5: anchor (20,10), 10x5: x 20..30 -> 175..185
    // wait: centered: x 15..25, top 10+2.5: pixels x 175..185, y 107.5..112.5
    B top3 = file({lyt1("Top"), pan(root()), pas(), prt(mk("L_M", 0, 0, 46, 60), "Mg", 2, 1, {}), pae()});
    B sub3 = file({lyt1("Mg"), pan(root()), pas(), pan(mk("K", 10, 10, 5, 5)), pae()});
    Layout lt3 = parse(top3), ls3 = parse(sub3);
    place_layout(lt3, [&](const std::string&) -> const Layout* { return &ls3; }, &v);
    CHECK(rect_is(find(v, "L_M/K"), 175, 107.5f, 185, 112.5f), "the part's magnify scales its contents");
    // a scale override: bit 0x20 floats 8..9
    Prop sc{"K", 0x20};
    sc.basic[8] = 3; sc.basic[9] = 2;
    B top4 = file({lyt1("Top"), pan(root()), pas(), prt(mk("L_S", 0, 0, 46, 60), "Mg", 1, 1, {sc}), pae()});
    Layout lt4 = parse(top4);
    place_layout(lt4, [&](const std::string&) -> const Layout* { return &ls3; }, &v);
    // K scale (3,2): size 15x10 centered at (10,10): x 2.5..17.5 -> 162.5..177.5; top 10+5 = 15 -> y 105..115
    CHECK(rect_is(find(v, "L_S/K"), 162.5f, 105, 177.5f, 115), "a scale override");
    // a hidden part hides what it holds; a missing part is counted and left as one pane
    P hp = mk("L_H", 0, 0, 10, 10);
    hp.visible = false;
    Layout lt5 = parse(file({lyt1("Top"), pan(root()), pas(), prt(hp, "Mg", 1, 1, {}), prt(mk("L_Gone", 0, 0, 10, 10), "Nope", 1, 1, {}), pae()}));
    place_layout(lt5, [&](const std::string& n) -> const Layout* { return n == "Mg" ? &ls3 : nullptr; }, &v, &rep);
    CHECK(!find(v, "L_H/K")->visible && rep.parts_missing == 1 && v.size() == 3, "a hidden part hides its contents; a missing part is counted");
    // a property with no basic block changes nothing; a flag with nothing set is ignored
    Prop none_{"K", 0x10, {0}, false};
    Layout lt6 = parse(file({lyt1("Top"), pan(root()), pas(), prt(mk("L_N", 0, 0, 10, 10), "Mg", 1, 1, {none_}), pae()}));
    place_layout(lt6, [&](const std::string&) -> const Layout* { return &ls3; }, &v, &rep);
    CHECK(rect_is(find(v, "L_N/K"), 160 + 7.5f, 120 - 10 - 2.5f, 160 + 12.5f, 120 - 10 + 2.5f) && rep.overrides_applied == 0, "no basic block, no override");
}

// ---- hostile input ----
static void test_lr_hostile() {
    B ok = file({lyt1("H"), pan(root()), pas(), pan(mk("A", 0, 0, 1, 1)), pae()});
    LayoutStatus st;
    parse(ok, &st);
    CHECK(st == LayoutStatus::Ok, "the baseline reads");
    // every truncation of a good file is refused, not read past
    int refused = 0;
    for (size_t n = 0; n < ok.size(); n++) {
        Layout l;
        if (layout_parse(ok.data(), n, &l) != LayoutStatus::Ok) refused++;
    }
    CHECK(refused == (int)ok.size(), "every shorter prefix is refused");
    { Layout l; CHECK(layout_parse(nullptr, 0, &l) == LayoutStatus::TooShort, "no data"); }
    B bad = ok; bad[0] = 'X';
    parse(bad, &st); CHECK(st == LayoutStatus::BadMagic, "wrong magic");
    bad = ok; bad[4] = 0xFE; bad[5] = 0xFF;
    parse(bad, &st); CHECK(st == LayoutStatus::BadByteOrder, "big-endian mark");
    bad = ok; bad[6] = 0x10;
    parse(bad, &st); CHECK(st == LayoutStatus::BadHeader, "a header size under 0x14");
    parse(file({lyt1("H")}, 0x03000000, 4), &st); CHECK(st == LayoutStatus::BadSize, "a file size field that is not the size");
    parse(file({lyt1("H")}, 0x03000000, 0, 1), &st); CHECK(st == LayoutStatus::BadBlock, "a block count that runs past the end");
    parse(file({lyt1("H")}, 0x03000000, 0, 60000), &st); CHECK(st == LayoutStatus::TooManyBlocks, "a block count over the cap");
    bad = ok; bad[0x14 + 4] = 0x04;      // the first block's size under 8
    parse(bad, &st); CHECK(st == LayoutStatus::BadBlock, "a block size under 8");
    bad = ok; bad[0x14 + 5] = 0x7F;
    parse(bad, &st); CHECK(st == LayoutStatus::BadBlock, "a block size past the file");
    bad = ok; bad[ok.size() - 4] = 0x40;      // the last block says it is longer than the file
    parse(bad, &st); CHECK(st == LayoutStatus::BadBlock, "the last block's size runs past the end");
    parse(file({lyt1("H"), pas()}), &st); CHECK(st == LayoutStatus::BadTree, "pas1 before any pane");
    parse(file({lyt1("H"), pan(root()), pae()}), &st); CHECK(st == LayoutStatus::BadTree, "pae1 without pas1");
    parse(file({lyt1("H"), pan(root()), pas()}), &st); CHECK(st == LayoutStatus::BadTree, "pas1 never closed");
    parse(file({lyt1("H"), blk("pan1", B(0x40, 0))}), &st); CHECK(st == LayoutStatus::BadPane, "a pane block shorter than a pane");
    P nan = root();
    nan.size[0] = 0.0f / 0.0f;
    parse(file({lyt1("H"), pan(nan)}), &st); CHECK(st == LayoutStatus::BadPane, "a NaN in a pane");
    parse(file({lyt1("H"), txl1({"a"}), mat1({{"M", {3}}})}), &st); CHECK(st == LayoutStatus::BadMaterial, "a texture index past the list");
    parse(file({lyt1("H"), mat1({{"M", {}}}), pan(root()), pic(mk("P", 0, 0, 1, 1), 5)}), &st); CHECK(st == LayoutStatus::BadMaterial, "a material index past the table");
    { B t = txl1({"abc"}); t.back() = 'z'; parse(file({lyt1("H"), t}), &st); CHECK(st == LayoutStatus::BadString, "a texture name with no end"); }
    { B g = grp("G", {"a"}); put(g, 0, 0); g[8 + 24] = 200; parse(file({lyt1("H"), g}), &st); CHECK(st == LayoutStatus::BadGroup, "a group count past its block"); }
    { B pb = pane_body(root()); put(pb, 0xFFFFFF, 4); putf(pb, 1); putf(pb, 1); parse(file({lyt1("H"), blk("prt1", pb)}), &st); CHECK(st == LayoutStatus::BadPane, "a part with a property count past its block"); }
    { Prop p{"X", 0x10}; B t = prt(root(), "S", 1, 1, {p}); size_t o = 8 + 0x4C + 12 + 36; t[o] = 0xF0; t[o + 1] = 0xFF; parse(file({lyt1("H"), t}), &st);
      CHECK(st == LayoutStatus::BadPane, "a basic-info offset past the block"); }
    // nesting: 64 open panes pass, 65 do not
    {
        std::vector<B> bl = {lyt1("D"), pan(root())};
        for (int i = 0; i < 64; i++) { bl.push_back(pas()); bl.push_back(pan(mk("N", 0, 0, 1, 1))); }
        parse(file(bl), &st); CHECK(st == LayoutStatus::TooDeep || st == LayoutStatus::BadTree, "64 levels deep and unclosed is refused");
        std::vector<B> good = {lyt1("D"), pan(root())};
        for (int i = 0; i < 64; i++) { good.push_back(pas()); good.push_back(pan(mk("N", 0, 0, 1, 1))); }
        for (int i = 0; i < 64; i++) good.push_back(pae());
        parse(file(good), &st); CHECK(st == LayoutStatus::Ok, "64 levels closed reads");
        good.insert(good.begin() + 2, {pas(), pan(mk("X", 0, 0, 1, 1))});
        good.push_back(pae());
        parse(file(good), &st); CHECK(st == LayoutStatus::TooDeep, "a 65th level is refused");
    }
    {   // the block cap (20000) is also the pane cap: 19999 panes and the lyt1 read, one more block is refused
        std::vector<B> bl = {lyt1("D")};
        for (int i = 0; i < 19999; i++) bl.push_back(pan(mk("N", 0, 0, 1, 1)));
        Layout big = parse(file(bl), &st);
        CHECK(st == LayoutStatus::Ok && big.panes.size() == 19999, "19999 panes read");
        bl.push_back(pan(mk("N", 0, 0, 1, 1)));
        parse(file(bl), &st);
        CHECK(st == LayoutStatus::TooManyBlocks, "20001 blocks is refused");
    }
    // parts that loop, or multiply, are stopped
    {
        Layout self = parse(file({lyt1("Loop"), pan(root()), pas(), prt(mk("L", 0, 0, 1, 1), "Loop", 1, 1, {}), pae()}));
        std::vector<PlacedPane> v;
        CHECK(place_layout(self, [&](const std::string&) -> const Layout* { return &self; }, &v) == LayoutStatus::PartsTooDeep && v.empty(), "a part that refers to its own layout stops at the depth cap");
        std::vector<B> a = {lyt1("A"), pan(root()), pas()}, b = {lyt1("B"), pan(root()), pas()};
        for (int i = 0; i < 600; i++) { a.push_back(prt(mk("L", 0, 0, 1, 1), "B", 1, 1, {})); b.push_back(pan(mk("K", 0, 0, 1, 1))); }
        a.push_back(pae()); b.push_back(pae());
        Layout la = parse(file(a)), lb = parse(file(b));
        CHECK(place_layout(la, [&](const std::string&) -> const Layout* { return &lb; }, &v) == LayoutStatus::TooManyPlaced && v.empty(), "600 parts of 600 panes is stopped at the placed-pane cap");
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {{"lr_tree", test_lr_tree}, {"lr_rects", test_lr_rects}, {"lr_rotation", test_lr_rotation},
                              {"lr_parts", test_lr_parts}, {"lr_hostile", test_lr_hostile}};
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("layout_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
