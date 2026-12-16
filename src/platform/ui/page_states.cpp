#include "page_states.h"

#include <algorithm>
#include <cstring>
#include <set>

#include "toml_lite.h"

namespace albw_ui {

using namespace albw_assets;

namespace {

bool starts_with(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

std::string str_of(const albw_input::TomlDoc& d, const std::string& key) {
    auto it = d.values.find(key);
    return it != d.values.end() && it->second.type == albw_input::TomlValue::kString ? it->second.str : std::string();
}

// "a,!b": every condition must hold (a "!" negates one). Empty gives none.
std::vector<std::string> split_when(const std::string& when) {
    std::vector<std::string> r;
    size_t i = 0;
    while (i <= when.size() && !when.empty()) {
        size_t j = when.find(',', i);
        if (j == std::string::npos) j = when.size();
        std::string w = when.substr(i, j - i);
        while (!w.empty() && w[0] == ' ') w.erase(0, 1);
        while (!w.empty() && w.back() == ' ') w.pop_back();
        if (!w.empty()) r.push_back(w);
        i = j + 1;
    }
    return r;
}

}  // namespace

bool PageStates::is_complete(const std::string& page) const {
    return std::find(complete_pages.begin(), complete_pages.end(), page) != complete_pages.end();
}

void parse_page_states(const std::string& text, PageStates* out) {
    *out = PageStates();
    const albw_input::TomlDoc d = albw_input::parse_toml(text);
    out->errors = d.errors;
    for (const std::string& t : d.tables) {
        if (starts_with(t, "condition.")) {
            PageCondition c;
            c.key = t.substr(10);
            c.getter = str_of(d, t + ".getter");
            c.meaning = str_of(d, t + ".meaning");
            auto it = d.values.find(t + ".viewer_value");
            if (c.key.empty() || it == d.values.end() || it->second.type != albw_input::TomlValue::kBool) {
                out->errors.push_back("[" + t + "]: needs a key and viewer_value = true or false");
                continue;
            }
            c.viewer_value = it->second.flag;
            out->conditions.push_back(c);
        } else if (starts_with(t, "page.")) {
            const std::string page = t.substr(5);
            auto it = d.values.find(t + ".complete");
            if (!page.empty() && it != d.values.end() && it->second.type == albw_input::TomlValue::kBool && it->second.flag)
                out->complete_pages.push_back(page);
        }
    }
    for (const std::string& t : d.tables) {
        if (!starts_with(t, "hold.")) continue;
        PageHold h;
        h.id = t.substr(5);
        h.page = str_of(d, t + ".page");
        h.anim = str_of(d, t + ".anim");
        h.group = str_of(d, t + ".group");
        h.when = str_of(d, t + ".when");
        h.address = str_of(d, t + ".address");
        h.note = str_of(d, t + ".note");
        const std::string at = str_of(d, t + ".at");
        if (h.page.empty() || h.anim.empty() || (at != "first" && at != "last") || h.address.empty()) {
            out->errors.push_back("[" + t + "]: needs page, anim, at = \"first\" or \"last\", and the call's address");
            continue;
        }
        h.at_last = at == "last";
        bool bad = false;
        for (const std::string& w : split_when(h.when)) {
            const std::string key = w[0] == '!' ? w.substr(1) : w;
            bool known = false;
            for (const PageCondition& c : out->conditions) known = known || c.key == key;
            if (!known) {
                out->errors.push_back("[" + t + "]: when = \"" + h.when + "\" names no condition (" + key + ")");
                bad = true;
            }
        }
        if (bad) continue;
        out->holds.push_back(h);
    }
}

std::vector<const PageHold*> holds_for_page(const PageStates& t, const std::string& page, const std::map<std::string, bool>* values) {
    std::vector<const PageHold*> r;
    for (const PageHold& h : t.holds) {
        if (h.page != page) continue;
        bool holds = true;
        for (const std::string& w : split_when(h.when)) {
            const bool neg = w[0] == '!';
            const std::string key = neg ? w.substr(1) : w;
            bool v = false;
            bool found = false;
            if (values) {
                auto it = values->find(key);
                if (it != values->end()) { v = it->second; found = true; }
            }
            if (!found)
                for (const PageCondition& c : t.conditions)
                    if (c.key == key) v = c.viewer_value;
            if (v == neg) holds = false;
        }
        if (!holds) continue;
        r.push_back(&h);
    }
    return r;
}

Anim anim_for_group(const Layout& layout, const Anim& anim, const std::string& group) {
    Anim r = anim;
    r.targets.clear();
    const LayoutGroup* g = nullptr;
    for (const LayoutGroup& x : layout.groups)
        if (x.name == group) { g = &x; break; }
    if (!g) return r;
    // the group's panes and everything below them
    std::set<int> panes;
    std::vector<int> work;
    for (const std::string& n : g->panes) {
        const int i = layout.find_pane(n);
        if (i >= 0) work.push_back(i);
    }
    while (!work.empty()) {
        const int i = work.back();
        work.pop_back();
        if (!panes.insert(i).second) continue;
        for (int c : layout.panes[(size_t)i].children) work.push_back(c);
    }
    std::set<std::string> pane_names, material_names;
    for (int i : panes) {
        pane_names.insert(layout.panes[(size_t)i].name);
        for (int m : layout.panes[(size_t)i].materials)
            if (m >= 0 && (size_t)m < layout.materials.size()) material_names.insert(layout.materials[(size_t)m].name);
    }
    for (const AnimTarget& t : anim.targets)
        if (t.material ? material_names.count(t.name) != 0 : pane_names.count(t.name) != 0) r.targets.push_back(t);
    return r;
}

void pose_hold(Layout* layout, const Anim& anim, const std::string& group, bool at_last) {
    const float frame = at_last ? (float)anim.frame_size : 0.0f;
    if (group.empty()) {
        apply_anim(layout, anim, anim_frame(anim, frame));
        return;
    }
    const Anim g = anim_for_group(*layout, anim, group);
    apply_anim(layout, g, anim_frame(g, frame));
}

}  // namespace albw_ui
