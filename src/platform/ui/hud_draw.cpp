#include "hud_draw.h"

#include <algorithm>
#include <cstring>

#include "page_states.h"

namespace albw_ui {

using namespace albw_assets;

namespace {

constexpr int kHeartPitch = 14;     // between neighbouring heart positions in Gm_MainGameSceneT (x -154 step 14; the rows y -107 and -121)

struct Ctx {
    const HudArt& art;
    std::vector<std::string>* missing;
    void miss(const std::string& what) {
        if (missing && std::find(missing->begin(), missing->end(), what) == missing->end()) missing->push_back(what);
    }
};

// A layout drawn at `scale` and cut to the box of `bw` by `bh` layout pixels whose center is (dx, dy) from the layout's center (y up).
bool render_box(Ctx& c, const Layout& l, const LayoutResolver& resolve, int scale, int dx, int dy, int bw, int bh, RasterImage* out) {
    RasterOptions opt;
    opt.scale = scale;
    opt.draw_at_scale = true;
    RasterImage full;
    if (!render_layout(l, resolve, c.art.res, opt, &full)) return false;
    out->width = (uint32_t)(bw * scale);
    out->height = (uint32_t)(bh * scale);
    out->rgba.assign((size_t)out->width * out->height * 4, 0);
    const int ox = (int)full.width / 2 + dx * scale - (int)out->width / 2;
    const int oy = (int)full.height / 2 - dy * scale - (int)out->height / 2;
    for (int y = 0; y < (int)out->height; y++)
        for (int x = 0; x < (int)out->width; x++) {
            const int sx = ox + x, sy = oy + y;
            if (sx < 0 || sy < 0 || sx >= (int)full.width || sy >= (int)full.height) continue;
            memcpy(out->at((uint32_t)x, (uint32_t)y), full.at((uint32_t)sx, (uint32_t)sy), 4);
        }
    return true;
}

bool find_anim(Ctx& c, const std::string& name, Anim* a) {
    if (c.art.anim && c.art.anim(name, a)) return true;
    c.miss("animation " + name);
    return false;
}

const Layout* find_layout(Ctx& c, const std::string& name) {
    const Layout* l = c.art.layout ? c.art.layout(name) : nullptr;
    if (!l) c.miss("layout " + name);
    return l;
}

void hide_pane(Layout* l, const char* name) {
    const int i = l->find_pane(name);
    if (i >= 0) l->panes[(size_t)i].visible = false;
}

// The texture a material of `pane` names first, replaced.
void set_pane_texture(Layout* l, const char* pane, const std::string& texture) {
    const int i = l->find_pane(pane);
    if (i < 0) return;
    for (int m : l->panes[(size_t)i].materials)
        if (m >= 0 && (size_t)m < l->materials.size() && !l->materials[(size_t)m].textures.empty()) l->materials[(size_t)m].textures[0] = texture;
}

void draw_hearts(Ctx& c, const HudConfig& cfg, const HudState& st, const HudRect& r, int scale, int strength, RasterImage* out) {
    const Layout* inactive = find_layout(c, "Gm_HeartInactive");
    const Layout* active = find_layout(c, "Gm_HeartActive");
    if (!inactive) return;
    // Gm_HeartInactive's "State" holds the position's two looks on its two frames: dark (0) and red (1)
    Anim state;
    const bool have_state = find_anim(c, "Gm_HeartInactive_State", &state);
    RasterImage empty, full, partial[3];
    if (have_state) {
        Layout l = *inactive;
        apply_anim(&l, state, anim_frame(state, 0.0f));
        render_box(c, l, c.art.layout, scale, 0, 0, 18, 18, &empty);
        l = *inactive;
        apply_anim(&l, state, anim_frame(state, (float)state.frame_size));
        render_box(c, l, c.art.layout, scale, 0, 0, 18, 18, &full);
    }
    // Gm_HeartActive's Life animations end on the quarter held: 0-1 on none, 1-2 on one, 2-3 on two, 3-4 on three (docs/hud.md)
    static const char* const kLife[3] = {"Gm_HeartActive_Life1-2", "Gm_HeartActive_Life2-3", "Gm_HeartActive_Life3-4"};
    for (int q = 0; q < 3 && active; q++) {
        Anim a;
        if (!find_anim(c, kLife[q], &a)) continue;
        Layout l = *active;
        apply_anim(&l, a, anim_frame(a, (float)a.frame_size));
        render_box(c, l, c.art.layout, scale, 0, 0, 24, 24, &partial[q]);
    }
    const std::vector<HeartLook> looks = heart_looks(st.max_hearts, st.quarters);
    for (size_t i = 0; i < looks.size(); i++) {
        const RasterImage* src = looks[i] == HeartLook::Full ? &full : looks[i] == HeartLook::Empty ? &empty : &partial[(int)looks[i] - (int)HeartLook::Quarter1];
        if (src->width == 0) continue;
        const int cx = r.x + (8 + (int)(i % kHudHeartsPerRow) * kHeartPitch) * scale;
        const int cy = r.y + (8 + (int)(i / kHudHeartsPerRow) * kHeartPitch) * scale;
        compose_over(out, *src, cx - (int)src->width / 2, cy - (int)src->height / 2, strength);
    }
    (void)cfg;
}

void draw_rupees(Ctx& c, const HudConfig& cfg, const HudState& st, const HudRect& r, int scale, int strength, RasterImage* out) {
    const Layout* top = find_layout(c, "Gm_RupeeT");
    const Layout* num = find_layout(c, "Gm_RupeeNum");
    if (!top || !num) return;
    Layout l = *top;
    // only the wallet's own counter: the other branches are the Maiamai, the game coin and the like (docs/hud.md)
    for (const char* n : {"N_KimoB_00", "N_KimoY_00", "N_KimoP_00", "N_Kinsuta_00", "N_GameCoin_00"}) hide_pane(&l, n);
    // the layout puts the counter against the screen's corner for its slide in; here it sits in the middle of its box
    for (const char* n : {"N_Pos_00", "N_InOut_00"}) {
        const int i = l.find_pane(n);
        if (i >= 0) { l.panes[(size_t)i].translate[0] = 0; l.panes[(size_t)i].translate[1] = 0; }
    }
    int digits[kHudRupeeDigits];
    rupee_digits(st.rupees, digits);
    const int blank = rupee_blank_places(st.rupees);
    Layout n = *num;
    for (int k = 0; k < kHudRupeeDigits; k++) {
        Anim a;
        if (!find_anim(c, "Gm_RupeeNum_Wait" + std::to_string(digits[k]), &a)) continue;
        pose_hold(&n, a, "G_Num_0" + std::to_string(k), false);
        if (!cfg.leading_zeros && k >= kHudRupeeDigits - blank) hide_pane(&n, ("P_Num_0" + std::to_string(k)).c_str());
    }
    const LayoutResolver resolve = [&](const std::string& name) -> const Layout* { return name == "Gm_RupeeNum" ? &n : c.art.layout(name); };
    RasterImage img;
    if (render_box(c, l, resolve, scale, -47, -13, 98, 31, &img)) compose_over(out, img, r.x, r.y, strength);
}

void draw_gauge(Ctx& c, const HudState& st, const HudRect& r, int scale, int strength, RasterImage* out) {
    if (st.energy_max <= 0) return;
    const std::string name = st.gauge_large ? "Gm_HangonGaugeL" : "Gm_HangonGauge";
    const Layout* top = find_layout(c, name);
    Anim a;
    if (!top || !find_anim(c, name + "_Progress", &a)) return;
    Layout l = *top;
    apply_anim(&l, a, anim_frame(a, gauge_progress_frame(gauge_fill_permille(st.energy, st.energy_max), (int)a.frame_size)));
    int bw = 0, bh = 0;
    hud_native_size(HudElement::Gauge, st.gauge_large, &bw, &bh);
    RasterImage img;
    if (render_box(c, l, c.art.layout, scale, 0, 0, bw, bh, &img)) compose_over(out, img, r.x, r.y, strength);
}

void draw_item(Ctx& c, const HudConfig& cfg, int slot, bool is_x, const HudRect& r, int scale, int strength, RasterImage* out) {
    const Layout* top = find_layout(c, "Gm_SelectItemRootBtn");
    const Layout* icon = find_layout(c, "Cm_ItemIcon");
    Anim a;
    if (!top || !icon || !find_anim(c, "Gm_SelectItemRootBtn_Normal", &a)) return;
    Layout l = *top;
    apply_anim(&l, a, anim_frame(a, 0.0f));
    if (!is_x) set_pane_texture(&l, "P_BtnIcon_00", "ISS_YbtnIcon_00.bflim");
    const std::string tex = cfg.icon_for(slot);
    Layout ic = *icon;
    if (slot < 0 || tex.empty())
        hide_pane(&l, "L_Item_00");
    else
        set_pane_texture(&ic, "Item_00", tex);
    const LayoutResolver resolve = [&](const std::string& name) -> const Layout* { return name == "Cm_ItemIcon" ? &ic : c.art.layout(name); };
    RasterImage img;
    if (render_box(c, l, resolve, scale, 0, 0, 72, 72, &img)) compose_over(out, img, r.x, r.y, strength);
}

}  // namespace

void compose_over(RasterImage* dst, const RasterImage& src, int x, int y, int strength) {
    for (int sy = 0; sy < (int)src.height; sy++) {
        const int dy = y + sy;
        if (dy < 0 || dy >= (int)dst->height) continue;
        for (int sx = 0; sx < (int)src.width; sx++) {
            const int dx = x + sx;
            if (dx < 0 || dx >= (int)dst->width) continue;
            const uint8_t* s = src.at((uint32_t)sx, (uint32_t)sy);
            const int sa = s[3] * strength / 100;
            if (sa == 0) continue;
            uint8_t* d = dst->at((uint32_t)dx, (uint32_t)dy);
            const int da = d[3];
            const int oa = sa + da * (255 - sa) / 255;
            for (int k = 0; k < 3; k++) d[k] = (uint8_t)((s[k] * sa * 255 + d[k] * da * (255 - sa)) / (oa * 255));
            d[3] = (uint8_t)oa;
        }
    }
}

bool draw_hud(const HudConfig& config, const HudState& state, const HudArt& art, int screen_w, int screen_h, int strength_percent, RasterImage* out,
              std::vector<std::string>* missing) {
    if (screen_w < 1 || screen_h < 1 || screen_w > 4096 || screen_h > 4096) return false;
    out->width = (uint32_t)screen_w;
    out->height = (uint32_t)screen_h;
    out->rgba.assign((size_t)screen_w * screen_h * 4, 0);
    const int strength = hud_clamp(strength_percent, 0, 100);
    Ctx c{art, missing};
    for (int i = 0; i < kHudElementCount; i++) {
        const HudElement e = (HudElement)i;
        const HudRect r = hud_element_rect(config, e, state.gauge_large, screen_w, screen_h);
        if (r.w == 0) continue;
        const int scale = config.element(e).scale;
        switch (e) {
            case HudElement::Hearts: draw_hearts(c, config, state, r, scale, strength, out); break;
            case HudElement::Rupees: draw_rupees(c, config, state, r, scale, strength, out); break;
            case HudElement::Gauge: draw_gauge(c, state, r, scale, strength, out); break;
            case HudElement::XItem: draw_item(c, config, state.x_item, true, r, scale, strength, out); break;
            case HudElement::YItem: draw_item(c, config, state.y_item, false, r, scale, strength, out); break;
        }
    }
    return true;
}

}  // namespace albw_ui
