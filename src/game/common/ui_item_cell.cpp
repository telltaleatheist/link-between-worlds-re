// A cell of the Items page and the picture dragged from it (ui_item_cell.h), decompiled by hand.
#include "game/common/ui_item_cell.h"

#include <cstring>

#include "game/common/float_leaves.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b850.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

template <class B>
struct Row {
    const char* name;
    typename StateMgr<B>::Func enter, execute;
};
#define ALBW_STATE_ROW(name, entryAt, frameAt) {"cState_" #name, &B::enter##name, &B::execute##name},
constexpr Row<ItemCell> kCellRows[ItemCell::kStates] = {
#define B ItemCell
    ALBW_ITEM_CELL_STATES(ALBW_STATE_ROW)
#undef B
};
constexpr Row<ItemDragPicture> kDragRows[ItemDragPicture::kStates] = {
#define B ItemDragPicture
    ALBW_ITEM_DRAG_STATES(ALBW_STATE_ROW)
#undef B
};
#undef ALBW_STATE_ROW

template <class B>
void makeStates(B& owner, StateMgr<B>& states, const Row<B> (&rows)[B::kStates], uint32_t faultEnter, uint32_t faultExit) {
    states.owner = &owner;
    states.allocTables(B::kStates, nullptr, nullptr, faultEnter, faultExit);   // 0x0010BA78
    states.allocNames(B::kStates);                                             // 0x0010CEE0, 0x00100118
    for (int32_t i = 0; i < B::kStates; ++i) {
        states.setStateName(i, sead::SafeString(rows[i].name), 0x0010BEE4);   // 0x0010BEC4
        states.enter[i] = rows[i].enter;
        states.execute[i] = rows[i].execute;
    }
}

// The layout both make for themselves: the part `part` of the page's.
LayoutHolder* partOf(UiNode232540& node, LayoutHolder* parent, const sead::SafeString& part) {
    LayoutHolder* const holder = game_new<LayoutHolder>();
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "no room for a menu item's layout holder");
    holder->attach(parent, part);   // 0x00168100
    node.m1C = holder;
    node.m18 |= 0x10;
    return holder;
}

// 0x003FFE6C
void move(nw::lyt::Pane& pane, float x, float y, float z) {
    pane.translate[0] = x;
    pane.translate[1] = y;
    pane.translate[2] = z;
    pane.flags = uint8_t((pane.flags & ~0x10) | 0x10);
}

// The pane drawn after the child of `parent` called `name`; null when there is no such child or none after it.
nw::lyt::Pane* paneAfter(const nw::lyt::Pane& parent, const char* name) {
    for (const nw::lyt::ListLink* l = parent.children.prev; l != &parent.children; l = l->prev) {
        const auto* const child = static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner;
        if (std::strcmp(child->name, name) == 0)
            return l->prev != &parent.children
                       ? static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l->prev)->owner
                       : nullptr;
    }
    return nullptr;
}

}  // namespace

// 0x00422298. No state is entered: startShown enters the first.
ItemCell::ItemCell(LayoutHolder* parent, const sead::SafeString& part)
    : icon(sead::Heap::address3ds(this) + 0x78) {
    name.copy(part);
    LayoutHolder* const holder = partOf(*this, parent, part);
    holder->allocAnims(kAnims);   // 0x0016773C
    static constexpr const char* kNames[kAnims] = {"Get", "Lost", "In", "OnOff", "Out", "Empty"};
    for (int32_t i = 0; i < kAnims; ++i)
        holder->bindAnim(i, sead::SafeString(kNames[i]), nullptr);   // 0x00166C20
    in.mode = LayoutPlay::Forward;
    in.index = kGet;
    in.layout = holder;
    in.holdAtStart();   // 0x002313DC
    out.mode = LayoutPlay::Forward;
    out.index = kLost;
    out.layout = holder;
    icon.setUp(holder, sead::SafeString("L_Item_00"));
    input = game_new<UiInput>();   // 0x002C0294
    if (!input)   // FIX (A)
        originalFaults(0x002C00D8, "no room for a cell's input object");
    input->setUp(this, m1C);   // 0x002C00D4
    input->reset();
    input->flags = uint16_t(input->flags | UiInput::kDisabled);
    input->flags = uint16_t(input->flags & ~UiInput::kHasPane);
    makeStates(*this, cellState, kCellRows, 0x004225A4, 0x004225EC);
}

void ItemCell::startIn() {
    UiNode1B6E04::startIn();
    icon.setOn(false);
    if (finishNow) {
        in.finish();   // 0x00231340
        finishNow = 0;
    }
}

void ItemCell::startOut() {
    UiNode1B6E04::startOut();
    if (finishNow) {
        out.finish();
        finishNow = 0;
    }
}

void ItemCell::startShown() {
    UiNode232540::startShown();
    cellState.changeState(Idle);   // 0x0066BE5C
}

void ItemCell::shown() { cellState.executeState(0x00421DC8); }

void ItemCell::swap(ItemCell& other) {
    if (!m1C || !m1C->layout)   // FIX (A)
        originalFaults(0x00421E18, "a cell with no layout moved");
    if (!other.m1C || !other.m1C->layout)   // FIX (A)
        originalFaults(0x00421E24, "a cell moved to the place of one with no layout");
    nw::lyt::Pane* const mine = m1C->layout->rootPane;
    nw::lyt::Pane* const theirs = other.m1C->layout->rootPane;
    if (!mine || !theirs)
        return;
    const float x = mine->translate[0], y = mine->translate[1], z = mine->translate[2];
    move(*mine, theirs->translate[0], theirs->translate[1], theirs->translate[2]);
    move(*theirs, x, y, z);
    m1C->flags |= 2;
    other.m1C->flags |= 2;
    nw::lyt::Pane* const myParent = mine->parent;
    nw::lyt::Pane* const theirParent = theirs->parent;
    if (!myParent || !theirParent)
        return;
    nw::lyt::Pane* const afterMine = paneAfter(*myParent, name.cstr());
    nw::lyt::Pane* const afterTheirs = paneAfter(*theirParent, other.name.cstr());
    myParent->removeChild(mine);   // 0x003FF904
    if (!theirs->link.next)   // FIX (A): a cell changed with itself is taken out twice
        originalFaults(0x00111EFC, "a pane taken out that is in no parent");
    theirParent->removeChild(theirs);
    if (afterMine)
        myParent->insertChild(afterMine, theirs);   // 0x003FF8D0
    else
        myParent->appendChild(theirs);              // 0x003FF898
    if (afterTheirs)
        theirParent->insertChild(afterTheirs, mine);
    else
        theirParent->appendChild(mine);
}

// 0x0031BE60
void ItemCell::enterIdle() {
    lit.layout = m1C;
    lit.index = kOnOff;
    lit.mode = LayoutPlay::Forward;
    chosen ? lit.holdAtEnd() : lit.holdAtStart();   // 0x00231524, 0x002313DC
    icon.setOn(chosen != 0);
}

// 0x00422244
void ItemCell::executeIdle() {
    if (!input)   // FIX (A)
        originalFaults(0x00422248, "a cell with no input object");
    if ((input->flags & UiInput::kTouched) && input->m08 == 0)
        cellState.changeState(Push);
}

void ItemCell::enterPush() {}   // 0x004221EC

// 0x00422274
void ItemCell::executePush() {
    if (!input)   // FIX (A)
        originalFaults(0x00422278, "a cell with no input object");
    if (!(input->flags & UiInput::kTouched))
        cellState.changeState(Idle);
}

// 0x004221A4
void ItemCell::enterOff() {
    change.layout = m1C;
    change.index = kOut;
    change.mode = LayoutPlay::Forward;
    change.play(1.0f);   // 0x002317C0
}

// 0x00422218
void ItemCell::executeOff() {
    if (!change.playing())   // 0x00532C78
        cellState.changeState(Hide);
}

// 0x004221C8
void ItemCell::enterHide() {
    lit.layout = m1C;
    lit.index = kEmpty;
    lit.mode = LayoutPlay::Forward;
    lit.play(1.0f);
}

void ItemCell::executeHide() {}   // 0x00422240

// 0x00422144
void ItemCell::enterOn() {
    if (chosen)
        return;
    change.layout = m1C;
    change.index = kIn;
    change.mode = LayoutPlay::Forward;
    change.play(1.0f);
}

// 0x004221F0
void ItemCell::executeOn() {
    if (!change.playing())
        cellState.changeState(Idle);
}

// 0x00422CC4
ItemDragPicture::ItemDragPicture(LayoutHolder* parent, const sead::SafeString& part)
    : icon(sead::Heap::address3ds(this) + 0x44) {
    LayoutHolder* const holder = partOf(*this, parent, part);
    holder->allocAnims(kAnims);
    holder->bindAnim(kTouchOnOff, sead::SafeString("TouchOnOff"), nullptr);
    holder->bindAnim(kDragAnim, sead::SafeString("Drag"), nullptr);
    anim.layout = holder;
    anim.index = kDragAnim;
    anim.mode = LayoutPlay::Forward;
    anim.play(1.0f);
    icon.setUp(holder, sead::SafeString("L_Item_00"));
    makeStates(*this, dragState, kDragRows, 0x00422E34, 0x00422E78);
    dragState.changeState(Idle);   // 0x0066BF2C
}

void ItemDragPicture::startIn() {
    UiNode232540::startIn();
    icon.setOn(true);
}

void ItemDragPicture::shown() { dragState.executeState(0x004228FC); }

void ItemDragPicture::hide() {
    dragState.changeState(Idle);
    UiNode232540::hide();
}

nw::lyt::Pane* ItemDragPicture::root(uint32_t noLayout, uint32_t noRoot) const {
    if (!m1C || !m1C->layout)
        originalFaults(noLayout, "a dragged picture with no layout");
    if (!m1C->layout->rootPane)
        originalFaults(noRoot, "a dragged picture with no root pane");
    return m1C->layout->rootPane;
}

void ItemDragPicture::place(float x, float y, uint32_t noLayout) {
    move(*root(noLayout, 0x003FFE74), x, y, 0.0f);
    m1C->flags |= 2;
}

void ItemDragPicture::play(int16_t index) {
    anim.layout = m1C;
    anim.index = index;
    anim.mode = LayoutPlay::Forward;
    anim.play(1.0f);
}

// 0x0042299C
void ItemDragPicture::enterIdle() {
    if (!m1C || !m1C->layout)   // FIX (A)
        originalFaults(0x004229A8, "a dragged picture with no layout");
    m1C->setVisible(m1C->layout->rootPane, false);   // 0x00167E04
}

void ItemDragPicture::executeIdle() {}   // 0x00422B88

// 0x004229B8
void ItemDragPicture::enterPick() {
    place(targetX, targetY, 0x004229D8);
    m1C->setVisible(m1C->layout->rootPane, true);
    play(kTouchOnOff);
}

// 0x00422A48: under the finger.
void ItemDragPicture::executeDrag() {
    const Object70B850* const menus = Object70B850::sInstance;
    if (!menus)   // FIX (A)
        originalFaults(0x00522958, "no singleton for the menus");
    if (menus->held())
        place(menus->m10[0], menus->m10[1], 0x00422A74);
}

// 0x00422954
void ItemDragPicture::enterDrag() { play(kDragAnim); }

// 0x00422AB4: back to the cell it came from.
void ItemDragPicture::executeDrop() {
    const nw::lyt::Pane* const pane = root(0x00422AE4, 0x00422AE8);
    float x = pane->translate[0], y = pane->translate[1];
    bool there = approach(x, targetX, 0.4f, 1.0f, 32.0f);   // 0x0068C794
    there &= approach(y, targetY, 0.4f, 1.0f, 32.0f);
    place(x, y, 0x00422B28);
    if (there)
        dragState.changeState(End);
}

// 0x00422978
void ItemDragPicture::enterDrop() { play(kDragAnim); }

// 0x00422B8C: after the finger, until the animation is over.
void ItemDragPicture::executePick() {
    const Object70B850* const menus = Object70B850::sInstance;
    if (!menus)   // FIX (A)
        originalFaults(0x00522958, "no singleton for the menus");
    if (menus->held()) {
        const nw::lyt::Pane* const pane = root(0x00422BD4, 0x00422BD8);
        float x = pane->translate[0], y = pane->translate[1];
        approach(x, menus->m10[0], 0.25f, 1.0f, 32.0f);
        approach(y, menus->m10[1], 0.25f, 1.0f, 32.0f);
        place(x, y, 0x00422C14);
    }
    if (!m1C)   // FIX (A)
        originalFaults(0x00422C44, "a dragged picture with no layout");
    const LayoutAnim& a = m1C->at(anim.index, 0x00422C58);
    if (a.loop)
        return;
    if (!(a.speed >= 0.0f)) {
        if (!(a.frame <= 0.0f))
            return;
    } else if (a.frame != a.frames) {
        return;
    }
    dragState.changeState(Drag);
}

void ItemDragPicture::enterEnd() {}     // 0x00422950
void ItemDragPicture::executeEnd() {}   // 0x00422A44

}  // namespace albw
