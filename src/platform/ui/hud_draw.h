// Draws our HUD from the game's own layouts (docs/hud.md): each element is the layout the 3DS used, posed for the state's values with the
// game's own animations, drawn by the layout renderer and put down at the place the config gives. The model and the arithmetic are hud.h.
#pragma once
#include <functional>
#include <string>

#include "hud.h"
#include "layout_anim.h"
#include "layout_raster.h"

namespace albw_ui {

struct HudArt {
    albw_assets::LayoutResolver layout;                                              // a layout or part by name
    std::function<bool(const std::string& name, albw_assets::Anim* out)> anim;       // an animation by its file's name: "Gm_HeartActive_Life0-1"
    RasterResources res;                                                             // textures, by the layout's names
};

// Puts `src` over `dst` with its top left at (x, y) (parts outside are left off), the source's opacity multiplied by `strength` percent. Straight alpha.
void compose_over(RasterImage* dst, const RasterImage& src, int x, int y, int strength);

// Draws every enabled element into `out` (screen_w by screen_h, transparent where nothing is drawn), each at `strength_percent` of its
// opacity (100: as the layouts draw it). An element whose layouts the art does not hold is left out and named in *missing (one line each).
// False when the output size is not 1 to 4096 pixels.
bool draw_hud(const HudConfig& config, const HudState& state, const HudArt& art, int screen_w, int screen_h, int strength_percent,
              RasterImage* out, std::vector<std::string>* missing = nullptr);

}  // namespace albw_ui
