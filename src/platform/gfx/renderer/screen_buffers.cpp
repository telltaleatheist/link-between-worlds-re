#include "screen_buffers.h"

namespace albw_gfx {

Renderer::Screen ScreenBuffers::at(uint32_t address, int width, int height) {
    const auto kept = screens_.find(address);
    if (kept != screens_.end() && kept->second.width == width && kept->second.height == height)
        return kept->second.number;
    const Renderer::Screen made = renderer_->make_screen(width, height, false);
    if (kept != screens_.end()) {
        for (Renderer::Screen* const which : {next_, shown_})
            for (int d = 0; d < 2; ++d)
                which[d] = which[d] == kept->second.number ? made : which[d];
        renderer_->forget_screen(kept->second.number);
        screens_.erase(kept);
    }
    if (made >= 0)
        screens_[address] = {made, width, height};
    return made;
}

Renderer::Depths ScreenBuffers::depths_at(uint32_t address, int width, int height) {
    const auto kept = depths_.find(address);
    if (kept != depths_.end() && kept->second.width == width && kept->second.height == height)
        return kept->second.number;
    if (kept != depths_.end()) {
        renderer_->forget_depths(kept->second.number);
        depths_.erase(kept);
    }
    const Renderer::Depths made = renderer_->make_depths(width, height);
    if (made >= 0)
        depths_[address] = {made, width, height};
    return made;
}

bool ScreenBuffers::has(uint32_t address, uint32_t depths, int width, int height) const {
    const auto same = [&](const std::map<uint32_t, Buffer>& all, uint32_t at) {
        const auto it = all.find(at);
        return it != all.end() && it->second.width == width && it->second.height == height;
    };
    return same(screens_, address) && (!depths || same(depths_, depths));
}

ScreenBuffers::Found ScreenBuffers::find(uint32_t address, int bytes) const {
    auto it = screens_.upper_bound(address);
    if (it == screens_.begin())
        return {};
    const Buffer& b = (--it)->second;
    const uint32_t row_bytes = uint32_t(b.width * bytes), into = address - it->first;
    if (into % (8 * row_bytes) || into / row_bytes >= uint32_t(b.height))
        return {};
    return {b.number, int(into / row_bytes), b.width, b.height};
}

void ScreenBuffers::refresh() {
    for (int d = 0; d < 2; ++d)
        shown_[d] = next_[d];
    if (shown_[Top] >= 0 && renderer_->show(shown_[Top], true))
        ++pictures_;
}

}  // namespace albw_gfx
