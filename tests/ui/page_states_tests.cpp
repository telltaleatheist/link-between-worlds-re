// Tests of the page state table (src/platform/ui/page_states): the table's text, the conditions, the group an animation is bound to, and
// resting an animation on its first or last frame. Layouts and animations are built here by hand; no game file is read. The last test
// reads the table the program ships (shared/page_states.toml, from the working folder, which is the repository's).
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "../../src/platform/ui/page_states.h"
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

// A page: Root > { Btn_A > Child_A, Btn_B }, groups G_A = {Btn_A}, G_B = {Btn_B}. Btn_A's picture uses material "Mat_A".
static Layout make_page() {
    Layout l;
    l.name = "Pg";
    l.panes.resize(5);
    const char* names[5] = {"RootPane", "Btn_A", "Child_A", "Btn_B", "Other"};
    for (int i = 0; i < 5; i++) l.panes[(size_t)i].name = names[i];
    l.panes[1].parent = 0; l.panes[2].parent = 1; l.panes[3].parent = 0; l.panes[4].parent = 0;
    l.panes[0].children = {1, 3, 4};
    l.panes[1].children = {2};
    LayoutMaterial m;
    m.name = "Mat_A";
    l.materials.push_back(m);
    m.name = "Mat_B";
    l.materials.push_back(m);
    l.panes[1].materials = {0};
    l.panes[3].materials = {1};
    LayoutGroup a, b;
    a.name = "G_A"; a.panes = {"Btn_A"};
    b.name = "G_B"; b.panes = {"Btn_B"};
    l.groups = {a, b};
    for (LayoutPane& p : l.panes) p.translate[0] = 100.0f;
    return l;
}

// An animation of 10 frames that moves each named pane's x from 0 (frame 0) to 50 (frame 10), and a material target.
static Anim make_anim(const std::vector<std::string>& panes, const std::string& material = "") {
    Anim a;
    a.name = "Pg_Move";
    a.frame_size = 10;
    for (const std::string& n : panes) {
        AnimTarget t;
        t.name = n;
        AnimTag tag;
        memcpy(tag.id, "FLPA", 5);
        AnimCurve c;
        c.target = 0;
        c.type = CurveType::Hermite;
        AnimKey k0, k1;
        k0.frame = 0; k0.value = 0; k0.slope = 5;
        k1.frame = 10; k1.value = 50; k1.slope = 5;
        c.keys = {k0, k1};
        tag.curves.push_back(c);
        t.tags.push_back(tag);
        a.targets.push_back(t);
    }
    if (!material.empty()) {
        AnimTarget t;
        t.name = material;
        t.material = true;
        a.targets.push_back(t);
    }
    return a;
}

static const char* kTable =
    "# a comment\n"
    "[condition.has_bell]\n"
    "getter = \"0x00100000\"\n"
    "meaning = \"the bell is owned\"\n"
    "viewer_value = true\n"
    "[condition.low]\n"
    "getter = \"0x00100004\"\n"
    "viewer_value = false\n"
    "[page.Pg]\n"
    "complete = true\n"
    "[page.Other]\n"
    "complete = false\n"
    "[hold.one]\n"
    "page = \"Pg\"\nanim = \"Out\"\ngroup = \"G_A\"\nat = \"last\"\naddress = \"0x00200000\"\n"
    "[hold.two]\n"
    "page = \"Pg\"\nanim = \"In\"\nat = \"first\"\nwhen = \"has_bell\"\naddress = \"0x00200004\"\nnote = \"hello\"\n"
    "[hold.three]\n"
    "page = \"Pg\"\nanim = \"In\"\nat = \"first\"\nwhen = \"!has_bell\"\naddress = \"0x00200008\"\n"
    "[hold.four]\n"
    "page = \"Pg\"\nanim = \"X\"\nat = \"last\"\nwhen = \"has_bell,!low\"\naddress = \"0x0020000C\"\n"
    "[hold.five]\n"
    "page = \"Elsewhere\"\nanim = \"X\"\nat = \"last\"\naddress = \"0x00200010\"\n";

static void test_ps_parse() {
    PageStates t;
    parse_page_states(kTable, &t);
    CHECK(t.errors.empty(), "a good table has no errors");
    CHECK(t.conditions.size() == 2, "two conditions");
    CHECK(t.conditions[0].key == "has_bell" && t.conditions[0].getter == "0x00100000" && t.conditions[0].viewer_value, "a condition's fields");
    CHECK(t.conditions[1].key == "low" && !t.conditions[1].viewer_value && t.conditions[1].meaning.empty(), "the second condition");
    CHECK(t.holds.size() == 5, "five rows, in file order");
    CHECK(t.holds[0].id == "one" && t.holds[0].page == "Pg" && t.holds[0].anim == "Out" && t.holds[0].group == "G_A", "row one's names");
    CHECK(t.holds[0].at_last && t.holds[0].address == "0x00200000" && t.holds[0].when.empty(), "row one rests on the last frame, no condition");
    CHECK(!t.holds[1].at_last && t.holds[1].group.empty() && t.holds[1].note == "hello", "row two rests on the first frame, whole layout");
    CHECK(t.is_complete("Pg") && !t.is_complete("Other") && !t.is_complete("Nope"), "only a page that says complete = true is complete");
    PageStates e;
    parse_page_states("", &e);
    CHECK(e.holds.empty() && e.conditions.empty() && e.errors.empty() && !e.is_complete("Pg"), "an empty table is empty");
}

static void test_ps_errors() {
    PageStates t;
    parse_page_states(
        "[condition.c]\nviewer_value = true\n"
        "[condition.nofield]\ngetter = \"0x1\"\n"
        "[hold.noaddr]\npage = \"P\"\nanim = \"A\"\nat = \"last\"\n"
        "[hold.badat]\npage = \"P\"\nanim = \"A\"\nat = \"middle\"\naddress = \"0x1\"\n"
        "[hold.nopage]\nanim = \"A\"\nat = \"last\"\naddress = \"0x1\"\n"
        "[hold.badwhen]\npage = \"P\"\nanim = \"A\"\nat = \"last\"\nwhen = \"c,missing\"\naddress = \"0x1\"\n"
        "[hold.good]\npage = \"P\"\nanim = \"A\"\nat = \"first\"\nwhen = \"c\"\naddress = \"0x1\"\n"
        "this is not toml\n",
        &t);
    CHECK(t.conditions.size() == 1 && t.conditions[0].key == "c", "a condition without viewer_value is dropped");
    CHECK(t.holds.size() == 1 && t.holds[0].id == "good", "only the good row is kept");
    CHECK(t.errors.size() == 6, "an error for the condition and for each of the four bad rows, and one for the line that is not TOML");
    bool names_badwhen = false, names_line = false;
    for (const std::string& e : t.errors) {
        if (e.find("missing") != std::string::npos) names_badwhen = true;
        if (e.find("line 30") != std::string::npos) names_line = true;
    }
    CHECK(names_badwhen, "an unknown condition key is named");
    CHECK(names_line, "a line that is not TOML is named by its number");
}

static void test_ps_when() {
    PageStates t;
    parse_page_states(kTable, &t);
    // the viewer's values: has_bell true, low false: rows one, two and four; not three
    std::vector<const PageHold*> r = holds_for_page(t, "Pg");
    CHECK(r.size() == 3 && r[0]->id == "one" && r[1]->id == "two" && r[2]->id == "four", "the viewer's values choose rows one, two and four, in file order");
    std::map<std::string, bool> v;
    v["has_bell"] = false;
    r = holds_for_page(t, "Pg", &v);
    CHECK(r.size() == 2 && r[0]->id == "one" && r[1]->id == "three", "has_bell false: rows one and three (a negated condition holds, an AND fails)");
    v["has_bell"] = true;
    v["low"] = true;
    r = holds_for_page(t, "Pg", &v);
    CHECK(r.size() == 2 && r[0]->id == "one" && r[1]->id == "two", "low true takes row four away (its AND needs !low)");
    CHECK(holds_for_page(t, "Elsewhere").size() == 1 && holds_for_page(t, "Nothing").empty(), "rows are by page");
    // an override for one key leaves the viewer's value for the other
    std::map<std::string, bool> only_low;
    only_low["low"] = true;
    r = holds_for_page(t, "Pg", &only_low);
    CHECK(r.size() == 2 && r[1]->id == "two", "an override of one key keeps the viewer's value of the others");
}

static float x_of(const Layout& l, const char* name) { return l.panes[(size_t)l.find_pane(name)].translate[0]; }

static void test_ps_group() {
    const Layout page = make_page();
    const Anim all = make_anim({"Btn_A", "Child_A", "Btn_B", "Other"}, "Mat_A");
    const Anim ga = anim_for_group(page, all, "G_A");
    // G_A = {Btn_A}: Btn_A and the pane below it, and the material Btn_A uses
    CHECK(ga.targets.size() == 3, "G_A keeps Btn_A, Child_A (below it) and Mat_A");
    bool has_a = false, has_child = false, has_mat = false, has_b = false, has_other = false;
    for (const AnimTarget& t : ga.targets) {
        has_a = has_a || (!t.material && t.name == "Btn_A");
        has_child = has_child || t.name == "Child_A";
        has_mat = has_mat || (t.material && t.name == "Mat_A");
        has_b = has_b || t.name == "Btn_B";
        has_other = has_other || t.name == "Other";
    }
    CHECK(has_a && has_child && has_mat && !has_b && !has_other, "nothing from G_B or from a pane in no group");
    const Anim gb = anim_for_group(page, all, "G_B");
    CHECK(gb.targets.size() == 1 && gb.targets[0].name == "Btn_B", "G_B keeps Btn_B only (Mat_A is not its material)");
    CHECK(anim_for_group(page, all, "G_Nope").targets.empty(), "an unknown group gives an animation with no targets");
    CHECK(ga.frame_size == 10 && ga.name == all.name, "the copy keeps the animation's frame size and name");
    CHECK(all.targets.size() == 5, "the original is untouched");
}

static void test_ps_hold() {
    Layout page = make_page();
    const Anim a = make_anim({"Btn_A", "Child_A", "Btn_B"});
    pose_hold(&page, a, "G_A", true);
    CHECK(x_of(page, "Btn_A") == 50.0f && x_of(page, "Child_A") == 50.0f, "G_A on its last frame: Btn_A and its child at 50");
    CHECK(x_of(page, "Btn_B") == 100.0f && x_of(page, "Other") == 100.0f, "panes outside G_A are not moved");
    pose_hold(&page, a, "G_B", false);
    CHECK(x_of(page, "Btn_B") == 0.0f && x_of(page, "Btn_A") == 50.0f, "G_B on its first frame: Btn_B at 0, Btn_A as it was");
    Layout whole = make_page();
    pose_hold(&whole, a, "", true);
    CHECK(x_of(whole, "Btn_A") == 50.0f && x_of(whole, "Btn_B") == 50.0f && x_of(whole, "Other") == 100.0f, "no group: every pane the animation names");
    Layout none = make_page();
    pose_hold(&none, a, "G_Nope", true);
    CHECK(x_of(none, "Btn_A") == 100.0f, "an unknown group moves nothing");
}

static void test_ps_shipped() {
    std::ifstream f("shared/page_states.toml");
    CHECK(f.good(), "shared/page_states.toml is readable from the repository folder");
    std::stringstream ss;
    ss << f.rdbuf();
    PageStates t;
    parse_page_states(ss.str(), &t);
    for (const std::string& e : t.errors) printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, e.c_str());
    g_failed += (int)t.errors.size();
    g_checks++;
    CHECK(t.holds.size() >= 10, "the shipped table has its rows");
    bool all_addr = true, base_complete = t.is_complete("Gm_MainSystemBaseB");
    for (const PageHold& h : t.holds) {
        all_addr = all_addr && h.address.size() == 10 && h.address.compare(0, 2, "0x") == 0 &&
                   h.address.find_first_not_of("0123456789ABCDEF", 2) == std::string::npos;
        if (!h.group.empty()) all_addr = all_addr && h.group.compare(0, 2, "G_") == 0;
    }
    CHECK(all_addr, "every row has an address as 0x and eight capital hex digits, and a group named G_...");
    for (const PageCondition& c : t.conditions) CHECK(c.getter.size() == 10 && c.getter.compare(0, 2, "0x") == 0, "every condition names its getter's address");
    CHECK(base_complete, "the base page's rows are its whole state");
    // the base page's rows: the item slide-out always, one icon row for each viewer value
    std::vector<const PageHold*> r = holds_for_page(t, "Gm_MainSystemBaseB");
    bool item01 = false, icon_last = false;
    for (const PageHold* h : r) {
        item01 = item01 || (h->anim == "Out" && h->group == "G_Item_01" && h->at_last);
        icon_last = icon_last || (h->anim == "InIcon" && h->at_last);
    }
    CHECK(item01 && icon_last && r.size() == 2, "with the viewer's values the base page has the Item_01 slide-out and the icon scale-in");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"ps_parse", test_ps_parse}, {"ps_errors", test_ps_errors}, {"ps_when", test_ps_when}, {"ps_group", test_ps_group},
        {"ps_hold", test_ps_hold}, {"ps_shipped", test_ps_shipped},
    };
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
