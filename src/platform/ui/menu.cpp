#include "menu.h"

#include <algorithm>
#include <cstring>

#include "toml_lite.h"

namespace albw_ui {

void parse_menu(const std::string& text, MenuConfig* out) {
    *out = MenuConfig();
    const albw_input::TomlDoc d = albw_input::parse_toml(text);
    out->errors = d.errors;
    auto it = d.values.find("menu.slide_frames");
    if (it != d.values.end()) {
        if (it->second.type == albw_input::TomlValue::kInt && it->second.num >= 0 && it->second.num <= kMenuMaxSlideFrames)
            out->slide_frames = (int)it->second.num;
        else
            out->errors.push_back("[menu]: slide_frames is a whole number from 0 to " + std::to_string(kMenuMaxSlideFrames));
    }
    auto top = [&](const char* k) {
        auto v = d.values.find(std::string("menu.") + k);
        return v != d.values.end() && v->second.type == albw_input::TomlValue::kString ? v->second.str : std::string();
    };
    out->skip_page = top("skip_page");
    out->skip_button = top("skip_button");
    if (!out->skip_page.empty() && button_label(out->skip_button).empty()) {
        out->errors.push_back("[menu]: skip_button is a, b, x, y, l, r, start or select; the skip prompt is off");
        out->skip_page.clear();
    }
    for (const std::string& t : d.tables) {
        if (t.compare(0, 5, "page.") != 0) continue;
        auto str = [&](const char* k) {
            auto v = d.values.find(t + "." + k);
            return v != d.values.end() && v->second.type == albw_input::TomlValue::kString ? v->second.str : std::string();
        };
        MenuPage p;
        p.id = t.substr(5);
        p.layout = str("layout");
        p.label = str("label");
        if (p.id.empty() || p.layout.empty() || p.label.empty()) {
            out->errors.push_back("[" + t + "]: needs layout and label");
            continue;
        }
        out->pages.push_back(p);
    }
}

bool MenuState::turn(int dir) {
    if (!open_ || count() < 2 || dir == 0) return false;
    const int n = count();
    page_ = ((page_ + (dir > 0 ? 1 : -1)) % n + n) % n;
    slide_dir_ = dir > 0 ? 1 : -1;
    slide_left_ = config_.slide_frames;
    return true;
}

float MenuState::slide_progress() const {
    if (slide_left_ <= 0 || config_.slide_frames <= 0) return 1.0f;
    return 1.0f - (float)slide_left_ / (float)config_.slide_frames;
}

void corner_origin(int cw, int ch, int tw, int th, int margin, int* x, int* y) {
    *x = cw - margin - tw;
    *y = ch - margin - th;
}

std::string button_label(const std::string& name) {
    static const struct { const char* name; const char* label; } t[] = {
        {"a", "A"}, {"b", "B"}, {"x", "X"}, {"y", "Y"}, {"l", "L"}, {"r", "R"}, {"start", "Start"}, {"select", "Select"}};
    for (const auto& e : t) if (name == e.name) return e.label;
    return std::string();
}

int largest_scale(int w, int h, int cw, int ch) {
    if (w <= 0 || h <= 0) return 1;
    return std::max(1, std::min(cw / w, ch / h));
}

}  // namespace albw_ui
