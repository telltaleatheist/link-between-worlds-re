// The 3DS's screen buffers as our renderer's screens, by the 3DS addresses a game keeps them at (docs/renderer.md). A game draws in one
// while another is shown; which one a screen shows next is named by its address.
#pragma once
#include <cstdint>
#include <map>
#include <utility>

#include "renderer.h"

namespace albw_gfx {

class ScreenBuffers {
public:
    static constexpr int kWidth = 240, kTopHeight = 400, kBottomHeight = 320;   // the 3DS keeps its pictures on their sides
    enum Display : uint32_t { Top = 0, Bottom = 1 };

    explicit ScreenBuffers(Renderer* renderer) : renderer_(renderer) {}

    // Our screen for the buffer at `address`, made (black) the first time it's asked for; -1 when it can't be.
    Renderer::Screen at(Display display, uint32_t address);
    // The buffer the display shows from its next refresh on.
    void show_next(Display display, uint32_t address) { next_[display] = at(display, address); }
    // A refresh of the screens: the top one's picture in the window. The bottom one's isn't shown: what it holds becomes menus of ours.
    void refresh();
    Renderer::Screen shown(Display display) const { return shown_[display]; }
    // How many pictures the window has been given.
    uint64_t pictures() const { return pictures_; }

private:
    Renderer* renderer_;
    std::map<std::pair<uint32_t, uint32_t>, Renderer::Screen> screens_;
    Renderer::Screen next_[2] = {-1, -1}, shown_[2] = {-1, -1};
    uint64_t pictures_ = 0;
};

}  // namespace albw_gfx
