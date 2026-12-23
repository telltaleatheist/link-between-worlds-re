#include "screen_buffers.h"

namespace albw_gfx {

Renderer::Screen ScreenBuffers::at(Display display, uint32_t address) {
    const auto key = std::make_pair(uint32_t(display), address);
    const auto kept = screens_.find(key);
    if (kept != screens_.end())
        return kept->second;
    const Renderer::Screen made = renderer_->make_screen(kWidth, display == Top ? kTopHeight : kBottomHeight);
    if (made >= 0)
        screens_[key] = made;
    return made;
}

void ScreenBuffers::refresh() {
    for (int d = 0; d < 2; ++d)
        shown_[d] = next_[d];
    if (shown_[Top] >= 0 && renderer_->show(shown_[Top], true))
        ++pictures_;
}

}  // namespace albw_gfx
