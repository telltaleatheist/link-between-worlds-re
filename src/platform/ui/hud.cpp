#include "hud.h"

#include <algorithm>
#include <cstring>

#include "toml_lite.h"

namespace albw_ui {

namespace {

const char* const kAnchors[] = {"top-left", "top-right", "bottom-left", "bottom-right"};

bool starts_with(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

bool known_anchor(const std::string& a) {
    for (const char* k : kAnchors)
        if (a == k) return true;
    return false;
}

}  // namespace

std::vector<HeartLook> heart_looks(int max_hearts, int quarters) {
    max_hearts = hud_clamp(max_hearts, 0, kHudMaxHearts);
    quarters = hud_clamp(quarters, 0, max_hearts * 4);
    std::vector<HeartLook> r;
    for (int i = 0; i < max_hearts; i++) {
        const int held = quarters - i * 4;
        r.push_back(held >= 4 ? HeartLook::Full : held <= 0 ? HeartLook::Empty : held == 1 ? HeartLook::Quarter1 : held == 2 ? HeartLook::Quarter2 : HeartLook::Quarter3);
    }
    return r;
}

void rupee_digits(int rupees, int digits[kHudRupeeDigits]) {
    int v = hud_clamp(rupees, 0, kHudRupeeCap);
    for (int i = 0; i < kHudRupeeDigits; i++) {
        digits[i] = v % 10;
        v /= 10;
    }
}

int rupee_blank_places(int rupees) {
    const int v = hud_clamp(rupees, 0, kHudRupeeCap);
    return v >= 1000 ? 0 : v >= 100 ? 1 : v >= 10 ? 2 : 3;
}

int gauge_fill_permille(int energy, int energy_max) {
    if (energy_max <= 0) return 0;
    energy = hud_clamp(energy, 0, energy_max);
    return (int)((long long)energy * 1000 / energy_max);
}

float gauge_progress_frame(int fill_permille, int frame_count) {
    fill_permille = hud_clamp(fill_permille, 0, 1000);
    return (float)frame_count * (float)(1000 - fill_permille) / 1000.0f;
}

const char* hud_element_name(HudElement e) {
    static const char* const names[kHudElementCount] = {"hearts", "rupees", "gauge", "x_item", "y_item"};
    return names[(int)e];
}

void hud_native_size(HudElement e, bool gauge_large, int* w, int* h) {
    switch (e) {
        case HudElement::Hearts: *w = 142; *h = 30; break;    // ten positions 14 apart, 16 wide; two rows 14 apart, 16 high (Gm_MainGameSceneT)
        case HudElement::Rupees: *w = 98; *h = 31; break;     // what Gm_RupeeT draws for the wallet: the frame, the icon and four digits, measured from its picture
        case HudElement::Gauge: *w = 36; *h = gauge_large ? 104 : 96; break;   // P_HangonGaugeS_00 (32 by 92, or 100) and a margin for its glow
        default: *w = 72; *h = 72; break;                     // the item button Gm_SelectItemRootBtn with its X or Y badge
    }
}

std::string HudConfig::icon_for(int slot) const {
    for (const HudItemLook& i : items)
        if (i.slot == slot) return i.icon;
    return std::string();
}

void parse_hud(const std::string& text, HudConfig* out) {
    *out = HudConfig();
    // the shipped defaults: hearts top left, the rupees under them, the gauge beside them, the X and Y items top right
    const struct { const char* anchor; int x, y; } d[kHudElementCount] = {
        {"top-left", 4, 4}, {"top-left", 4, 38}, {"top-left", 152, 4}, {"top-right", 4, 4}, {"top-right", 80, 4}};
    for (int i = 0; i < kHudElementCount; i++) {
        out->elements[i].anchor = d[i].anchor;
        out->elements[i].x = d[i].x;
        out->elements[i].y = d[i].y;
    }
    const albw_input::TomlDoc doc = albw_input::parse_toml(text);
    out->errors = doc.errors;
    using albw_input::TomlValue;
    auto get = [&](const std::string& key) -> const TomlValue* {
        auto it = doc.values.find(key);
        return it == doc.values.end() ? nullptr : &it->second;
    };
    auto whole = [&](const std::string& table, const char* key, int lo, int hi, int* dst) {
        const TomlValue* v = get(table + "." + key);
        if (!v) return;
        if (v->type == TomlValue::kInt && v->num >= lo && v->num <= hi)
            *dst = (int)v->num;
        else
            out->errors.push_back("[" + table + "]: " + key + " is a whole number from " + std::to_string(lo) + " to " + std::to_string(hi));
    };
    auto flag = [&](const std::string& table, const char* key, bool* dst) {
        const TomlValue* v = get(table + "." + key);
        if (!v) return;
        if (v->type == TomlValue::kBool)
            *dst = v->flag;
        else
            out->errors.push_back("[" + table + "]: " + key + " is true or false");
    };
    if (const TomlValue* v = get("hud.under_menu")) {
        if (v->type == TomlValue::kString && (v->str == "hide" || v->str == "dim"))
            out->dim_under_menu = v->str == "dim";
        else
            out->errors.push_back("[hud]: under_menu is \"hide\" or \"dim\"");
    }
    whole("hud", "dim_percent", 0, 100, &out->dim_percent);
    flag("hud", "leading_zeros", &out->leading_zeros);
    for (int i = 0; i < kHudElementCount; i++) {
        const std::string t = hud_element_name((HudElement)i);
        HudElementConfig& e = out->elements[i];
        flag(t, "enabled", &e.enabled);
        if (const TomlValue* v = get(t + ".anchor")) {
            if (v->type == TomlValue::kString && known_anchor(v->str))
                e.anchor = v->str;
            else
                out->errors.push_back("[" + t + "]: anchor is top-left, top-right, bottom-left or bottom-right");
        }
        whole(t, "x", 0, 4000, &e.x);
        whole(t, "y", 0, 4000, &e.y);
        whole(t, "scale", 1, 8, &e.scale);
    }
    for (const std::string& t : doc.tables) {
        if (!starts_with(t, "item.")) continue;
        HudItemLook l;
        const std::string n = t.substr(5);
        const TomlValue* v = get(t + ".icon");
        if (n.empty() || n.size() > 2 || n.find_first_not_of("0123456789") != std::string::npos || std::stoi(n) >= kHudItemSlots || !v ||
            v->type != TomlValue::kString || v->str.empty()) {
            out->errors.push_back("[" + t + "]: needs a slot number 0 to 23 and icon = \"<texture name>\"");
            continue;
        }
        l.slot = std::stoi(n);
        l.icon = v->str;
        out->items.push_back(l);
    }
}

HudRect hud_element_rect(const HudConfig& c, HudElement e, bool gauge_large, int screen_w, int screen_h) {
    HudRect r;
    const HudElementConfig& ec = c.element(e);
    if (!ec.enabled) return r;
    int w = 0, h = 0;
    hud_native_size(e, gauge_large, &w, &h);
    r.w = w * ec.scale;
    r.h = h * ec.scale;
    const bool right = ec.anchor == "top-right" || ec.anchor == "bottom-right";
    const bool bottom = ec.anchor == "bottom-left" || ec.anchor == "bottom-right";
    r.x = right ? screen_w - ec.x - r.w : ec.x;
    r.y = bottom ? screen_h - ec.y - r.h : ec.y;
    return r;
}

}  // namespace albw_ui
