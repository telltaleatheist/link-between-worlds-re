// The 3DS's screen buffers as our renderer's screens, by the addresses the 3DS's GPU has them at (docs/renderer.md). A game draws in one,
// copies it to another and names that one for a display to show next.
#pragma once
#include <cstdint>
#include <map>

#include "renderer.h"

namespace albw_gfx {

class ScreenBuffers {
public:
    static constexpr int kWidth = 240, kTopHeight = 400, kBottomHeight = 320;   // the 3DS keeps its pictures on their sides
    enum Display : uint32_t { Top = 0, Bottom = 1 };

    explicit ScreenBuffers(Renderer* renderer) : renderer_(renderer) {}

    // Our screen for the buffer at `address`, made (black) the first time it's asked for and again when it comes to have another size; -1 when it
    // can't be.
    Renderer::Screen at(uint32_t address, int width, int height);
    // The same for a buffer of depths.
    Renderer::Depths depths_at(uint32_t address, int width, int height);
    // Whether both are there already in this size (0 for no depths).
    bool has(uint32_t address, uint32_t depths, int width, int height) const;
    // The buffer that holds the pixel at `address`, of `bytes` bytes a pixel, and the row it is in; its screen -1 for none. A row is known only
    // when it starts there: the 3DS keeps its buffers in blocks of 8 by 8 pixels, whose rows of 8 can be told apart and nothing less.
    struct Found { Renderer::Screen screen = -1; int row = 0, width = 0, height = 0; };
    Found find(uint32_t address, int bytes) const;

    // The buffer the display shows from its next refresh on.
    void show_next(Display display, uint32_t address) { next_[display] = at(address, kWidth, display == Top ? kTopHeight : kBottomHeight); }
    // A refresh of the screens: the top one's picture in the window. The bottom one's isn't shown: what it holds becomes menus of ours.
    void refresh();
    Renderer::Screen shown(Display display) const { return shown_[display]; }
    // How many pictures the window has been given.
    uint64_t pictures() const { return pictures_; }

private:
    struct Buffer { int number, width, height; };
    Renderer* renderer_;
    std::map<uint32_t, Buffer> screens_, depths_;
    Renderer::Screen next_[2] = {-1, -1}, shown_[2] = {-1, -1};
    uint64_t pictures_ = 0;
};

}  // namespace albw_gfx
