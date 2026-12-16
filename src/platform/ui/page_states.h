// The state each touch-screen page shows once it has opened, as the game's page controllers leave it: which layout animations the
// controller holds, on which group of panes, at which end. The table is data (shared/page_states.toml), one row per animation call
// the game's code makes, each with the address of the call; docs/touch-screen.md, "What a page shows when it opens", has the findings.
//
// A page controller binds each animation to one group of the layout (the group's panes and everything below them) and starts it with
// a helper that plays it forward from frame 0 (so it ends on its last frame), holds frame 0, holds the last frame, or plays it backward
// (so it ends on frame 0). A row records the frame the animation rests on: "first" or "last".
#pragma once
#include <map>
#include <string>
#include <vector>

#include "../assets/layout_anim.h"

namespace albw_ui {

// A named fact about the save or the game that decides a row, read by a getter in the game. The viewer has no save, so each carries the
// value the viewer takes, `viewer_value`.
struct PageCondition {
    std::string key, getter, meaning;
    bool viewer_value = false;
};

struct PageHold {
    std::string id;           // the row's name in the file
    std::string page;         // the layout: "Gm_MainSystemBaseB"
    std::string anim;         // the animation's name after "<page>_": "Out"
    std::string group;        // the group it is bound to; empty: bound to the whole layout
    bool at_last = false;     // rests on the animation's last frame (else on frame 0)
    std::string when;         // a condition's key, or "!key"; empty: always
    std::string address;      // the call in the game's code
    std::string note;
};

struct PageStates {
    std::vector<PageCondition> conditions;
    std::vector<PageHold> holds;                 // in file order
    std::vector<std::string> complete_pages;     // pages whose rows are the whole state: the open-by-name rule is not used for them
    std::vector<std::string> errors;             // one line each; a row with an error is left out
    bool is_complete(const std::string& page) const;
};

// Reads the table. Always fills what it could read; errors name the line or row.
void parse_page_states(const std::string& text, PageStates* out);

// The rows of one page whose condition holds, in file order. `values` overrides a condition's viewer value.
std::vector<const PageHold*> holds_for_page(const PageStates& t, const std::string& page, const std::map<std::string, bool>* values = nullptr);

// A copy of `anim` that keeps only what concerns the panes of `group` and the panes below them (and the materials those panes use).
// An unknown group gives an animation with no targets.
albw_assets::Anim anim_for_group(const albw_assets::Layout& layout, const albw_assets::Anim& anim, const std::string& group);

// Rests `anim` on its first or last frame, limited to `group` when one is named.
void pose_hold(albw_assets::Layout* layout, const albw_assets::Anim& anim, const std::string& group, bool at_last);

}  // namespace albw_ui
