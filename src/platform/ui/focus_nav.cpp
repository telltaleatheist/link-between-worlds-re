#include "focus_nav.h"

#include <cmath>

namespace albw_ui {

namespace {

// dir: 0 up, 1 down, 2 left, 3 right. Screen y grows downward.
void axes(int dir, float dx, float dy, float* major, float* minor) {
    switch (dir) {
        case 0: *major = -dy; *minor = dx; break;
        case 1: *major = dy; *minor = dx; break;
        case 2: *major = -dx; *minor = dy; break;
        default: *major = dx; *minor = dy; break;
    }
}

int pick(const std::vector<NavTarget>& t, int from, int dir, const NavOptions& o) {
    float cone = o.cone_half_angle_degrees;
    if (!(cone >= 0)) cone = 0;
    if (cone > 89) cone = 89;
    const float tan_cone = std::tan(cone * 3.14159265358979f / 180.0f);
    const float fx = t[(size_t)from].cx(), fy = t[(size_t)from].cy();
    int best = -1;
    float best_score = 0, best_minor = 0;
    int wrap_best = -1;
    float wrap_minor = 0, wrap_major = 0;
    for (size_t i = 0; i < t.size(); i++) {
        if ((int)i == from || !t[i].enabled) continue;
        float major, minor;
        axes(dir, t[i].cx() - fx, t[i].cy() - fy, &major, &minor);
        float am = std::fabs(minor);
        if (major > 0) {
            if (am > major * tan_cone) continue;
            float score = std::sqrt(major * major + minor * minor) + o.off_axis_penalty * am;
            if (best < 0 || score < best_score || (score == best_score && am < best_minor)) {
                best = (int)i; best_score = score; best_minor = am;
            }
        } else if (o.wrap && major < 0) {
            // behind us: the far side of the page, in our row or column
            if (wrap_best < 0 || am < wrap_minor || (am == wrap_minor && -major > wrap_major)) {
                wrap_best = (int)i; wrap_minor = am; wrap_major = -major;
            }
        }
    }
    return best >= 0 ? best : (o.wrap ? wrap_best : -1);
}

}  // namespace

std::vector<NavLinks> build_navigation(const std::vector<NavTarget>& t, const NavOptions& o) {
    std::vector<NavLinks> out(t.size());
    for (size_t i = 0; i < t.size(); i++) {
        if (!t[i].enabled) continue;
        out[i].up = pick(t, (int)i, 0, o);
        out[i].down = pick(t, (int)i, 1, o);
        out[i].left = pick(t, (int)i, 2, o);
        out[i].right = pick(t, (int)i, 3, o);
    }
    return out;
}

int first_target(const std::vector<NavTarget>& t) {
    int best = -1;
    for (size_t i = 0; i < t.size(); i++) {
        if (!t[i].enabled) continue;
        if (best < 0 || t[i].cy() < t[(size_t)best].cy() || (t[i].cy() == t[(size_t)best].cy() && t[i].cx() < t[(size_t)best].cx())) best = (int)i;
    }
    return best;
}

}  // namespace albw_ui
