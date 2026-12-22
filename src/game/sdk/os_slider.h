// The 3D slider, which the 3DS's kernel keeps in the second shared page (0x1FF81000). The game's cameras read it there
// to set how far apart the two eyes' pictures are (docs/render-task.md, "The 3D slider").
#ifndef ALBW_GAME_SDK_OS_SLIDER_H
#define ALBW_GAME_SDK_OS_SLIDER_H

#include <cstdint>

namespace nn {
namespace os {

struct SliderPage {
    float slider = 0.0f;   // 0x1FF81080: 0 all the way down, 1 all the way up
    uint8_t off = 0;       // 0x1FF81084: any value but 0 makes the slider count as 0
};
// The page's two values. Nothing in the game writes them; only the tests do.
SliderPage& sliderPage();

// What 0x003E27CC (at 0x003E2884), 0x003E23F4 (at 0x003E2590) and 0x00564688 (at 0x005646A0) read: the slider, or 0
// when the byte is set. Here always 0: one screen, no 3D (FIX (A), docs/fixes.md).
float Get3DSlider();

}  // namespace os
}  // namespace nn

#endif
