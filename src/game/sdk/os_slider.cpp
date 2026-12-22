// The 3D slider's page (os_slider.h).
#include "game/sdk/os_slider.h"

namespace nn {
namespace os {

SliderPage& sliderPage() {
    static SliderPage page;
    return page;
}

float Get3DSlider() {
    const SliderPage& page = sliderPage();
    return page.off != 0 ? 0.0f : page.slider;
}

}  // namespace os
}  // namespace nn
