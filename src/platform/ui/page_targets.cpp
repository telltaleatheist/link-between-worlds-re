#include "page_targets.h"

namespace albw_ui {

using namespace albw_assets;

LayoutStatus page_targets(const Layout& page, const std::vector<const Anim*>& anims, float frame, const LayoutResolver& resolve,
                          std::vector<PageTarget>* out, PlaceReport* report) {
    out->clear();
    Layout posed = page;
    for (const Anim* a : anims)
        if (a) apply_anim(&posed, *a, anim_frame(*a, frame));
    std::vector<PlacedPane> placed;
    LayoutStatus s = place_layout(posed, resolve, &placed, report);
    if (s != LayoutStatus::Ok) return s;
    for (const PlacedPane& p : placed) {
        if (p.kind != PaneKind::Bounding) continue;
        PageTarget t;
        t.name = p.target;
        t.nav.x0 = p.rect.x0;
        t.nav.y0 = p.rect.y0;
        t.nav.x1 = p.rect.x1;
        t.nav.y1 = p.rect.y1;
        t.nav.enabled = p.shown();
        out->push_back(t);
    }
    return LayoutStatus::Ok;
}

std::vector<size_t> open_animation_indexes(const std::string& page, const std::vector<std::string>& names) {
    std::vector<size_t> r;
    const std::string prefix = page + "_";
    for (size_t i = 0; i < names.size(); i++) {
        const std::string& n = names[i];
        if (n.compare(0, prefix.size(), prefix) != 0) continue;
        std::string suf = n.substr(prefix.size());
        if (suf.compare(0, 2, "In") != 0) continue;
        if (suf.size() > 2) {
            char c = suf[2];
            if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) continue;
        }
        if (suf.compare(0, 5, "InOut") == 0) continue;
        r.push_back(i);
    }
    return r;
}

}  // namespace albw_ui
