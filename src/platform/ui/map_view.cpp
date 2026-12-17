#include "map_view.h"

#include <algorithm>

#include "hud.h"
#include "toml_lite.h"

namespace albw_ui {

namespace {

bool button_name_ok(const std::string& n) {
    static const char* const names[] = {"a", "b", "x", "y", "l", "r", "zl", "zr", "start", "select"};
    for (const char* k : names)
        if (n == k) return true;
    return false;
}

}  // namespace

void parse_map_config(const std::string& text, MapConfig* out) {
    *out = MapConfig();
    const albw_input::TomlDoc d = albw_input::parse_toml(text);
    using albw_input::TomlValue;
    auto get = [&](const char* key) -> const TomlValue* {
        auto it = d.values.find(std::string("map.") + key);
        return it == d.values.end() ? nullptr : &it->second;
    };
    if (const TomlValue* v = get("zoom_percent")) {
        std::vector<int> levels{100};
        bool bad = v->type != TomlValue::kList;
        for (size_t i = 0; !bad && i < v->list.size(); i++) {
            const std::string& s = v->list[i];
            if (s.empty() || s.size() > 4 || s.find_first_not_of("0123456789") != std::string::npos) { bad = true; break; }
            const int p = std::stoi(s);
            if (p < 100 || p > 1600) { bad = true; break; }
            if (p > levels.back()) levels.push_back(p);
            else if (p != levels.back()) bad = true;   // not rising
        }
        if (bad || levels.size() < 2)
            out->errors.push_back("[map]: zoom_percent is a rising list of percentages from 100 to 1600 in quotes, such as [\"200\", \"400\"]; the defaults are kept");
        else
            out->zoom_percent = levels;
    }
    if (const TomlValue* v = get("pan_speed")) {
        if (v->type == TomlValue::kInt && v->num >= 1 && v->num <= 64)
            out->pan_speed = (int)v->num;
        else
            out->errors.push_back("[map]: pan_speed is a whole number from 1 to 64");
    }
    struct { const char* key; std::string* dst; } buttons[] = {{"maiamai_button", &out->maiamai_button}, {"world_button", &out->world_button},
        {"zoom_in_button", &out->zoom_in_button}, {"zoom_out_button", &out->zoom_out_button}, {"bell_button", &out->bell_button}};
    for (auto& b : buttons)
        if (const TomlValue* v = get(b.key)) {
            if (v->type == TomlValue::kString && (v->str.empty() || button_name_ok(v->str)))
                *b.dst = v->str;
            else
                out->errors.push_back(std::string("[map]: ") + b.key + " is a, b, x, y, l, r, zl, zr, start or select, or empty for none");
        }
    out->errors.insert(out->errors.begin(), d.errors.begin(), d.errors.end());
}

float MapView::scale() const {
    const int z = hud_clamp(zoom_, 0, std::max(0, zoom_count() - 1));
    return map_whole_scale() * (float)config_.zoom_percent[(size_t)z] / 100.0f;
}

void MapView::zoom_in() {
    if (zoom_ < zoom_count() - 1) zoom_++;
    pan_by(0, 0);
}

void MapView::zoom_out() {
    if (zoom_ > 0) zoom_--;
    pan_by(0, 0);
}

float MapView::pan_limit() const {
    const float half_view = (float)kMapBoxSize * 0.5f / scale();     // texture pixels from the box's center to its edge
    return std::max(0.0f, (float)kMapTextureSize * 0.5f - half_view);
}

void MapView::pan_by(float dx, float dy) {
    const float lim = pan_limit();
    pan_x_ = hud_clamp(pan_x_ + dx, -lim, lim);
    pan_y_ = hud_clamp(pan_y_ + dy, -lim, lim);
}

void MapView::center_on(float world_x, float world_z) {
    float tx = 0, ty = 0;
    map_texture_offset(world_x, world_z, &tx, &ty);
    pan_x_ = pan_y_ = 0;
    pan_by(tx, ty);
}

void MapView::to_screen(float world_x, float world_z, float cx, float cy, float* sx, float* sy) const {
    float tx = 0, ty = 0;
    map_texture_offset(world_x, world_z, &tx, &ty);
    *sx = cx + (tx - pan_x_) * scale();
    *sy = cy + (ty - pan_y_) * scale();
}

}  // namespace albw_ui
