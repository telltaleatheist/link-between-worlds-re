// How the interface's nodes take input: buttons, the touch panel and the cursor (docs/input.md, "The menus' input"),
// decompiled by hand.
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/app/game_input.h"
#include "game/engine/mtx_math.h"
#include "game/layout/pane.h"

namespace albw {

namespace {

using Pad = sead::ControllerBase;

UiInput* inputOf(sead::ListNode* n) { return static_cast<sead::TListNode<UiInput>*>(n)->data; }

// The first of `node`'s inputs that `answers`, or null.
template <class F>
UiInput* firstAnswer(UiNode4B9A10& node, F answers) {
    for (sead::ListNode* n = node.m58.front(); n != node.m58.end(); n = n->next)
        if (answers(*inputOf(n)))
            return inputOf(n);
    return nullptr;
}

// Whether one of `mask`'s buttons was pressed this frame, a held one's repeats counted when the flags say so; flag 0x80
// kept while one is held. Inlined in 0x002C0174 and 0x002C020C.
bool pressedOf(UiInput& i, uint32_t mask, const Pad& pad) {
    i.flags &= uint16_t(~(UiInput::kActive | UiInput::kHeld));
    if (mask == 0)
        return false;
    if (mask & pad.padHold)
        i.flags |= UiInput::kHeld;
    const uint32_t now = i.flags & UiInput::kRepeats ? pad.padRepeat | pad.padTrig : pad.padTrig;
    return (now & mask) != 0;
}

// 0x004077E4 over 0x00568AA4: whether the point is on the pane, its edges counted.
bool onPane(const nw::lyt::Pane& pane, const float point[2]) {
    float inverse[12], local[3], corner[2];
    mtx34_try_inverse(inverse, pane.mtx);   // 0x00114F58
    const float at[3] = {point[0], point[1], 0.0f};
    mtx34_transform_point(local, inverse, at);   // 0x00115074
    pane.cornerFromOrigin(corner);
    return corner[0] <= local[0] && local[0] <= corner[0] + pane.size[0] && corner[1] - pane.size[1] <= local[1] &&
           local[1] <= corner[1];
}

// One step along an axis of the cursor (`at` of `count`), and, by its rule at an edge, along the other one. A step on
// from the edge puts the other axis past its end when it comes to its last place, not past it: the original's compare.
void stepAxis(int16_t& at, int step, uint8_t count, uint8_t rule, int16_t& other, uint8_t otherCount, uint8_t otherRule) {
    const int last = count - 1, otherLast = otherCount - 1;
    at = int16_t(at + step);
    const bool before = at < 0;
    if (!before && at <= last)
        return;
    if (rule == UiCursor::kWrap || rule == UiCursor::kWrapOn)
        at = int16_t(before ? last : 0);
    else if (rule == UiCursor::kStay)
        at = int16_t(before ? 0 : last);
    if (rule != UiCursor::kWrapOn)
        return;
    other = int16_t(other + (before ? -1 : 1));
    if (before ? other >= 0 : other < otherLast)
        return;
    if (otherRule == UiCursor::kWrap || otherRule == UiCursor::kWrapOn)
        other = int16_t(before ? otherLast : 0);
    else if (otherRule == UiCursor::kStay)
        other = int16_t(before ? 0 : otherLast);
}

}  // namespace

// 0x001684B8
bool UiCursor::move(const Pad& pad) {
    const uint32_t now = flags & 1 ? pad.padTrig | pad.padRepeat : pad.padTrig;
    const int16_t oldColumn = column, oldRow = row;
    if (now & kLeft)
        stepAxis(column, -1, columns, columnRule, row, rows, rowRule);
    else if (now & kRight)
        stepAxis(column, 1, columns, columnRule, row, rows, rowRule);
    else if (now & kUp)
        stepAxis(row, 1, rows, rowRule, column, columns, columnRule);
    else if (now & kDown)
        stepAxis(row, -1, rows, rowRule, column, columns, columnRule);
    return column != oldColumn || row != oldRow;
}

// 0x002C00A8
void UiInput::reset() {
    m08 = 0;
    flags &= uint16_t(~(kActive | kTouched | kLetGo | kSlidOff | kHeld));
}

// 0x002C0174
bool UiInput::press(const Pad& pad) {
    if (!pressedOf(*this, buttons, pad))
        return false;
    flags |= kHeld;
    if (!(flags & kSelected))
        return false;
    flags |= kActive;
    return true;
}

// 0x002C020C
bool UiInput::pressShortcut(const Pad& pad) {
    if (!pressedOf(*this, m10, pad))
        return false;
    flags |= kHeld | kActive;
    return true;
}

// 0x005438EC. FIX (A): with no node the original reads its state through null.
bool UiInput::selectable() const {
    if (!node)
        originalFaults(0x005438F0, "an input object with no node: its state read through null");
    return node->state == UiNode::kShown && node->next == UiNode::kShown && !(flags & kDisabled);
}

// 0x002BFF00
bool UiInput::touch(bool on, bool first, const float point[2]) {
    flags &= uint16_t(~(kLetGo | kSlidOff));
    if (!node || node->state != UiNode::kShown || node->next != UiNode::kShown) {
        flags &= uint16_t(~kTouched);
        m08 = 0;
        return false;
    }
    if (!(flags & kHasPane) || !pane)
        return (flags & kTouched) != 0;
    if (on && onPane(*pane, point)) {
        if (flags & kTouched) {
            ++m08;
        } else if (first) {
            flags |= kTouched;
            m08 = 0;
        }
    } else {
        if (flags & kTouched)
            flags |= on ? kSlidOff : kLetGo;
        m08 = 0;
        flags &= uint16_t(~kTouched);
    }
    return (flags & kTouched) != 0;
}

UiNode4B9A10* Object70B850::top() const {
    return m18.ptrNum > 0 ? static_cast<UiNode4B9A10*>(m18.ptrs[m18.ptrNum - 1]) : nullptr;
}

// 0x00522828
bool Object70B850::touched(const UiNode4B9A10* node) const {
    if (m18.ptrNum == 0 || (node && m18.ptrs[m18.ptrNum - 1] != node))
        return false;
    const UiNode4B9A10* const on = top();
    if (!on)   // FIX (A)
        originalFaults(0x00522878, "an empty place on top of the menus' stack");
    if (!GameInput::sInstance || on->m70 >= GameInput::kWrappers)   // FIX (A)
        originalFaults(0x00522890, "no wrapper for the menu on top");
    return (GameInput::sInstance->wrapper(on->m70)->base.pointerFlag & 2) != 0;
}

// 0x00522958
bool Object70B850::held() const {
    if (m18.ptrNum == 0)
        return false;
    const UiNode4B9A10* const on = top();
    if (!on)   // FIX (A)
        originalFaults(0x00522980, "an empty place on top of the menus' stack");
    if (!GameInput::sInstance || on->m70 >= GameInput::kWrappers)   // FIX (A)
        originalFaults(0x00522998, "no wrapper for the menu on top");
    return (GameInput::sInstance->wrapper(on->m70)->base.pointerFlag & 1) != 0;
}

// 0x00166488
void Object70B850::restartFor(int32_t wrapper) {
    UiNode4B9A10* const node = top();
    if (node && node->m70 == wrapper && (node->m18 & 0x100))
        mA5 = 1;
}

// 0x00166720. FIX (A): with no input singleton the original reads the wrappers through null.
void Object70B850::step() {
    if (mA4 == 0 || m18.ptrNum == 0)
        return;
    UiNode4B9A10* const node = top();
    if (!node)
        originalFaults(0x00166754, "an empty place on top of the menus' stack");
    if (!(node->m18 & 0x80)) {
        node->slot48();
        return;
    }
    if (!GameInput::sInstance)
        originalFaults(0x00166790, "no input singleton: a wrapper read through null");
    if (node->m70 >= GameInput::kWrappers)
        originalFaults(0x00166790, "a menu of a wrapper past the four");
    const sead::ControllerWrapperBase& wrapper = *GameInput::sInstance->wrapper(node->m70);
    const Pad& pad = wrapper.base;
    if (pad.pointerFlag & 1) {
        m10[0] = pad.pointer[0] - 160.0f;
        m10[1] = 120.0f - pad.pointer[1];
    }
    UiCursor* const cursor = node->m6C;
    if (mA5) {
        for (sead::ListNode* n = node->m58.front(); n != node->m58.end(); n = n->next)
            inputOf(n)->reset();
        if (cursor) {
            cursor->column = cursor->startColumn;
            cursor->row = cursor->startRow;
        }
    }
    mA5 = 0;

    UiInput* used = nullptr;
    if (wrapper.controller) {
        used = firstAnswer(*node, [&](UiInput& i) { return i.pressShortcut(pad); });
        if (used)
            used->flags |= UiInput::kSelected;
    }
    if (!used)
        used = firstAnswer(*node, [&](UiInput& i) { return i.press(pad); });
    if (!used && (node->m68 & 4))
        used = firstAnswer(*node, [&](UiInput& i) { return i.touch(pad.pointerFlag & 1, pad.pointerFlag & 2, m10); });

    if (!cursor)
        return;
    if (used && used->level >= 0) {
        if (cursor->columns == 0)   // FIX (A)
            originalFaults(0x00166B18, "a cursor of no columns: a level divided by 0");
        cursor->column = int16_t(uint8_t(used->level) % cursor->columns);   // 0x00110710
        cursor->row = int16_t(uint8_t(used->level) / cursor->columns);
    } else {
        cursor->move(pad);
    }
    const uint16_t place = uint16_t(cursor->row * cursor->columns + cursor->column);
    for (sead::ListNode* n = node->m58.front(); n != node->m58.end(); n = n->next) {
        UiInput& i = *inputOf(n);
        if (int32_t(i.level) == int32_t(place) && i.selectable())
            i.flags |= UiInput::kSelected;
        else
            i.flags &= uint16_t(~UiInput::kSelected);
    }
}

}  // namespace albw
