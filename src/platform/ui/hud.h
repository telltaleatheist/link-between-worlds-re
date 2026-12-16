// Our HUD's model: what the one-screen game view shows over the picture (hearts, rupees, the energy gauge, the X and Y items), where each
// element sits and how big it is (shared/hud.toml), and the plain arithmetic from a game value to what is drawn (heart pieces, rupee
// digits, the gauge's fill). Presentation only: nothing here is the game's logic. The art is the game's own layouts (docs/hud.md); drawing
// them is hud_draw.h. No game file is read here.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace albw_ui {

// The library is built as C++14, which has no std::clamp.
template <class T>
T hud_clamp(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }

// The values the game will fill in later (docs/hud.md, "What feeds it"). The viewer's --hud mode changes them by hand.
struct HudState {
    int max_hearts = 3;        // heart containers, 1 to kHudMaxHearts (the save's maximum life byte, in quarters, shifted right by two: docs/saves.md)
    int quarters = 12;         // current life in quarter hearts (the save's first life byte), 0 to max_hearts * 4
    int rupees = 0;            // 0 to kHudRupeeCap
    int energy = 0;            // the gauge's level, 0 to energy_max
    int energy_max = 0;        // 0: the gauge is not shown
    bool gauge_large = false;  // the bigger gauge the game uses after the upgrade (Gm_HangonGaugeL)
    int x_item = -1;           // the equipped item slots (the save's bytes at block +0xC8 and +0xC9): -1 for none, else the slot, 0 to 23
    int y_item = -1;
};

constexpr int kHudMaxHearts = 20;          // the layout's heart positions: two rows of ten
constexpr int kHudHeartsPerRow = 10;
constexpr int kHudRupeeCap = 9999;         // the wallet's most (the add clamps at 0x270F: docs/saves.md); the counter has four digits
constexpr int kHudRupeeDigits = 4;
constexpr int kHudItemSlots = 24;          // equipped slot bytes are below 0x18

// One heart position's look.
enum class HeartLook { Empty, Quarter1, Quarter2, Quarter3, Full };

// The first `max_hearts` positions (held to 0 to 20) from the current life in quarters (held to 0 to max_hearts * 4): position i is Full
// when the life reaches the end of its fourth quarter, Empty when it does not reach its first, otherwise the quarters it holds.
std::vector<HeartLook> heart_looks(int max_hearts, int quarters);

// The counter's digits, ones first (index 0 is the ones place, as the layout's group G_Num_00), from the rupees held to 0 to the cap.
void rupee_digits(int rupees, int digits[kHudRupeeDigits]);
// How many leading places hold no digit worth showing: 0 for 1000 and more, 3 for 0 to 9.
int rupee_blank_places(int rupees);

// The gauge's fill, 0 to 1000 (thousandths), from its level and maximum, both held to their ranges; 0 when there is no maximum.
int gauge_fill_permille(int energy, int energy_max);
// The frame of the layout animation "Progress" that shows that fill: frame 0 is full, the last frame empty (docs/hud.md).
float gauge_progress_frame(int fill_permille, int frame_count);

enum class HudElement { Hearts, Rupees, Gauge, XItem, YItem };
constexpr int kHudElementCount = 5;
const char* hud_element_name(HudElement e);   // "hearts", "rupees", "gauge", "x_item", "y_item": the table names in hud.toml

// An element's native size in the game's own pixels, before the config's scale. For the gauge, the small or the large one.
void hud_native_size(HudElement e, bool gauge_large, int* w, int* h);

struct HudItemLook {
    int slot = -1;
    std::string icon;       // the item icon's texture name ("II_BowA32_00.bflim")
};

struct HudElementConfig {
    bool enabled = true;
    std::string anchor = "top-left";    // top-left, top-right, bottom-left, bottom-right
    int x = 0, y = 0;                   // the gap in output pixels from the anchor's two edges (inward)
    int scale = 1;                      // whole-number multiplier of the native size, 1 to 8
};

struct HudConfig {
    bool dim_under_menu = false;        // false: hide while the menu is open; true: draw dimmed
    int dim_percent = 40;               // how much of the picture's strength a dimmed HUD keeps, 0 to 100
    bool leading_zeros = true;          // show the counter's blank places as zeros (else leave them out)
    HudElementConfig elements[kHudElementCount];
    std::vector<HudItemLook> items;     // the stand-in icon for each slot the file names
    std::vector<std::string> errors;    // one line each; a bad value keeps its default
    const HudElementConfig& element(HudElement e) const { return elements[(int)e]; }
    // The icon for an item slot, or empty when the file names none.
    std::string icon_for(int slot) const;
};

// Reads the file. Always fills what it could read; unknown keys are ignored and missing ones keep the built-in defaults.
void parse_hud(const std::string& text, HudConfig* out);

struct HudRect { int x = 0, y = 0, w = 0, h = 0; };

// Where an element lands in an output of `screen_w` by `screen_h`: its native size times its scale, at its anchor and gap. An element that
// is turned off gives w = h = 0.
HudRect hud_element_rect(const HudConfig& c, HudElement e, bool gauge_large, int screen_w, int screen_h);

}  // namespace albw_ui
