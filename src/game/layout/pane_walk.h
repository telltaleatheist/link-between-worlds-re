// The walks over a pane and all under it, parents first, that the drawing makes (docs/startup-world.md, "Parts drawn together").
#ifndef ALBW_GAME_LAYOUT_PANE_WALK_H
#define ALBW_GAME_LAYOUT_PANE_WALK_H

#include <cstdint>

#include "game/layout/pane.h"

namespace nw {
namespace lyt {

// The first child as the walks read the list, and the next of `pane`; null at the end.
inline Pane* firstChild(const Pane& pane) {
    return pane.children.prev == &pane.children ? nullptr : static_cast<ItemLink<Pane>*>(pane.children.prev)->owner;
}
inline Pane* nextSibling(const Pane& pane, const Pane& parent) {
    return pane.link.prev == &parent.children ? nullptr : static_cast<ItemLink<Pane>*>(pane.link.prev)->owner;
}

// `root` and those under it: `enter` for each before its children, which are left out when it answers false or the pane counts none;
// `leave` for each after them.
template <class Enter, class Leave>
void walkTree(Pane& root, Enter enter, Leave leave) {
    const auto under = [&](Pane& p) { return enter(p) && p.childCount != 0 ? firstChild(p) : nullptr; };
    Pane* pane = &root;
    for (Pane* child = under(root); child; child = under(*pane))
        pane = child;
    for (;;) {
        leave(*pane);
        if (pane == &root)
            return;
        Pane* const next = nextSibling(*pane, *pane->parent);
        pane = next ? next : pane->parent;
        if (next)
            for (Pane* child = under(*pane); child; child = under(*pane))
                pane = child;
    }
}

// Whether each pane of a part shows, itself and all above it in the part (0x58 bytes on 0x0026E1B0's stack): the answers for the panes above
// the one looked at are kept in a ring.
struct ShownWalk {
    static constexpr int32_t kRoom = 0x40;
    explicit ShownWalk(GameParts::Shown* out_) : out(out_) {}
    // 0x0067F578: each pane of `root` answered in `out`, as many as it has room for. A pane more than kRoom deep isn't kept, but is
    // taken out all the same, so those after it are answered by one further up.
    void run(Pane& root);

    int8_t own[kRoom];       // +0x10
    int8_t* ring = own;      // +0x00
    int32_t room = kRoom;    // +0x04
    int32_t start = 0;       // +0x08
    int32_t num = 0;         // +0x0C
    GameParts::Shown* out;   // +0x50; the word after it is -1, and nothing that was read uses it

private:
    int8_t& at(int32_t i);
};

}  // namespace lyt
}  // namespace nw

#endif
