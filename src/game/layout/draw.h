// What a layout's matrices and drawing pass down its panes (docs/startup-world.md, "Layout drawing"). The binary has no
// type names; these are ours.
#ifndef ALBW_GAME_LAYOUT_DRAW_H
#define ALBW_GAME_LAYOUT_DRAW_H

#include <cstdint>

namespace albw {
struct FontDrawer;
struct Object70B800Matrices;
}

namespace nw {
namespace lyt {

class Bounding;
class Pane;
class Parts;
class Picture;
class TextBox;
class Window;

// What the panes' matrices are computed with (0x18 bytes on 0x0040430C's stack; 0x0040001C fills it from the draw info).
struct MatrixContext {
    explicit MatrixContext(const albw::Object70B800Matrices& info);   // 0x0040001C

    const albw::FontDrawer* drawer;   // +0x00: the draw info's +0xC0
    const float* view;                // +0x04: its +0x44, the root pane's parent matrix
    float locationAdjust[2];          // +0x08: its +0xA4, the scale of the panes with flag 4
    float alpha = 1.0f;               // +0x10: the parents' alphas multiplied
    bool adjusts;                     // +0x14: the draw info's flags' bit 0
    bool invisible;                   // +0x15: bit 1: the hidden panes computed too
    bool transparent;                 // +0x16: bit 2: the panes of alpha 0 computed too
    bool influenced = false;          // +0x17: under a pane that passes its alpha down
};

// What the pane walk 0x0067F3A8 calls for each visible pane, by its class (0x10 bytes on 0x00503634's stack, vtable
// 0x0069C5F4): each answers whether the pane's children are drawn.
struct DrawVisitor {
    DrawVisitor(uint32_t* commands_, albw::Object70B800Matrices* info_, albw::FontDrawer* drawer_)
        : commands(commands_), info(info_), drawer(drawer_) {}
    bool pane(Pane& p);           // slot +0x00 (0x0043736C): drawn unless it passes down an alpha of 0
    bool bounding(Bounding& p);   // slot +0x04 (0x0043734C): the same
    virtual bool picture(Picture& p);     // slot +0x08 (0x0043729C): drawn unless its alpha is 0
    bool text(TextBox& p);        // slot +0x0C (0x004372F4): drawn unless its alpha is 0
    bool window(Window& p);       // slot +0x10 (0x00437244): the same as a picture's
    virtual bool parts(Parts& p);         // slot +0x14 (0x004371D8): its layout's panes, unless it draws itself

    uint32_t* commands;                  // +0x04
    albw::Object70B800Matrices* info;    // +0x08
    albw::FontDrawer* drawer;            // +0x0C
};

// 0x0067F3A8: `root` and its descendants, parents first, those of a pane hidden or answered false left out.
void walkPanes(DrawVisitor& visitor, Pane& root);

}  // namespace lyt
}  // namespace nw

#endif
