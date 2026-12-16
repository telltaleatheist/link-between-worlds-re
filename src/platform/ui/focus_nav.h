// Moving a highlight between touch targets with a d-pad or stick: for each target, its neighbor up, down, left and right.
//
// The rule is directional focus search by weighted distance, the scheme of Android's FocusFinder (a candidate must lie in the
// direction; its score is 13*major^2 + minor^2 of the distances along and across the direction, smallest wins) and the CSS Spatial
// Navigation draft's "nearest candidate in the direction" with an alignment penalty. Here, because the pages mix tiny slots and wide
// bars, it works on the targets' centers:
//   * major  = the center-to-center distance along the direction (it must be > 0: the candidate's center lies ahead);
//   * minor  = the center-to-center distance across it;
//   * the candidate must lie within a cone: |minor| <= major * tan(cone_half_angle) (default 60 degrees: wide enough that a
//     sparse row still reaches the next row's nearest button, narrow enough not to jump sideways);
//   * score  = sqrt(major^2 + minor^2) + off_axis_penalty * |minor| (default 2), the nearest and best aligned wins;
//   * ties go to the smaller |minor|, then the lower index, so the result never depends on the order of evaluation;
//   * a disabled or hidden target is neither a start nor a candidate;
//   * with wrap on, a direction with no candidate goes to the best aligned target at the far side (the smallest |minor|, then the
//     one farthest back along the direction, then the lower index).
// Centers are used instead of edges so two wide bars stacked above one another stay reachable from every slot beside them, and so
// the same rule gives the same answer for a 5x4 grid and an irregular row.
#pragma once
#include <vector>

namespace albw_ui {

struct NavTarget {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // pixels, y down
    bool enabled = true;                    // false for a hidden or disabled target
    float cx() const { return (x0 + x1) * 0.5f; }
    float cy() const { return (y0 + y1) * 0.5f; }
};

struct NavOptions {
    float cone_half_angle_degrees = 60.0f;   // 0 to 89
    float off_axis_penalty = 2.0f;
    bool wrap = false;
};

struct NavLinks {
    int up = -1, down = -1, left = -1, right = -1;     // an index into the targets, or -1 for none
};

// One NavLinks per target, in the same order. A disabled target's links are all -1.
std::vector<NavLinks> build_navigation(const std::vector<NavTarget>& targets, const NavOptions& opt = NavOptions());

// The target to start on: the enabled one nearest the top-left (smallest y of its center, then x, then index); -1 for none.
int first_target(const std::vector<NavTarget>& targets);

}  // namespace albw_ui
