// The touch targets of a page as they sit after some layout animations have played: the page's layout is posed by the animations,
// placed (layout.h), and each Bounding pane becomes a navigation target (focus_nav.h). A button that slides in from off-screen is
// reached at the frame where it has landed.
#pragma once
#include <string>
#include <vector>

#include "focus_nav.h"
#include "../assets/layout_anim.h"

namespace albw_ui {

struct PageTarget {
    std::string name;          // the catalog's form (albw_assets::PlacedPane::target)
    NavTarget nav;             // its rectangle; enabled when the pane and everything above it is shown
};

// Poses a copy of `page` with each animation in turn at `frame` (each through anim_frame, so a looping one wraps and any other is held
// at its ends), places it with parts resolved through `resolve`, and returns its Bounding panes in tree order. Null animations are
// skipped. An empty list of animations gives the base state.
albw_assets::LayoutStatus page_targets(const albw_assets::Layout& page, const std::vector<const albw_assets::Anim*>& anims, float frame,
                                       const albw_assets::LayoutResolver& resolve, std::vector<PageTarget>* out,
                                       albw_assets::PlaceReport* report = nullptr);

// Which of a page's animations are its open state, by name (the game's own choice was not found in its code): the suffix after
// "<page>_" is "In" or "In" followed by a capital letter or digit, and not "InOut..." (an in-and-out pair whose halves cannot be told
// apart by name). `names` are file stems such as "Gm_FieldMap_InBtnScope". Returns indexes into `names`, in order.
std::vector<size_t> open_animation_indexes(const std::string& page, const std::vector<std::string>& names);

}  // namespace albw_ui
