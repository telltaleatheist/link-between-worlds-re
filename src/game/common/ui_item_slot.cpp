// The X and Y buttons of the Items page (ui_item_slot.h), decompiled by hand.
#include "game/common/ui_item_slot.h"

#include <cstring>

#include "game/common/object_0070b850.h"
#include "game/common/ui_item_parts.h"
#include "game/app/game_input.h"
#include "game/layout/animation.h"
#include "game/layout/pane.h"
#include "game/sound/sound_system.h"

namespace albw {

ItemSlotParts gItemSlotParts = {
    [](Object007142C8::ItemWheel*, int32_t, int32_t) { notPorted(0x0045F6B0); },
    [](Object007142C8::ItemWheel*, int32_t) { notPorted(0x0045F6F8); },
    [](Object007142C8::ItemWheel*) -> bool { notPorted(0x00576874); },
    [](Object007142C8*) -> bool { notPorted(0x0058DE90); },
    [](Object007142C8*, const float*, bool) { notPorted(0x0051B2AC); },
    [](Object007142C8*) { notPorted(0x0051B220); },
    [](Object007142C8*) { notPorted(0x0051B6D0); },
    [](Object007142C8*) -> bool { notPorted(0x0058DC40); },
    [](const char* name, const LayoutHolder* heardAt) {
        sound::SoundSystem::startOn(sound::SoundSystem::sInstance, sead::SafeString(name), heardAt, nullptr);
    },
};

namespace {

#define ALBW_SLOT_ROW(name, entryAt, frameAt) {"cState_" #name, &ItemSlot::enter##name, &ItemSlot::execute##name},
constexpr ItemStateRow<ItemSlot> kBaseRows[ItemSlot::kStates] = {ALBW_ITEM_SLOT_STATES(ALBW_SLOT_ROW)};
#undef ALBW_SLOT_ROW

struct SlotRows {
    ItemStateRow<ItemSlot> row[ItemSlot::kStates];
};
constexpr SlotRows withExits() {
    SlotRows rows{};
    for (int32_t i = 0; i < ItemSlot::kStates; ++i)
        rows.row[i] = kBaseRows[i];
    rows.row[ItemSlot::Hide].exit = &ItemSlot::exitHide;
    rows.row[ItemSlot::Set].exit = &ItemSlot::exitSet;
    return rows;
}
constexpr SlotRows kSlotRows = withExits();

constexpr uint32_t kShortCutFlag = 0x383;   // the story flag from which the wheel opens from this page

// The pad's buttons: the two that turn the wheel by each slot's own, and the one that keeps the wheel up.
constexpr uint32_t kPadA = 1, kPadB = 2, kPadX = 8, kPadY = 0x10, kPadKeepUp = 0x4000;

Object007142C8* ui(uint32_t reader) {
    if (!Object007142C8::sInstance)   // FIX (A)
        originalFaults(reader, "no object at 0x007142C8");
    return Object007142C8::sInstance;
}

bool storyFlag(uint32_t id) {
    if (!Object0070B728::sInstance)   // FIX (A)
        originalFaults(0x00584B94, "no object at 0x0070B728");
    return Object0070B728::sInstance->flag(id);
}

Object70B850& menus(uint32_t reader) {
    if (!Object70B850::sInstance)   // FIX (A)
        originalFaults(reader, "no singleton for the menus");
    return *Object70B850::sInstance;
}

}  // namespace

// 0x00423F68
ItemSlot::ItemSlot(LayoutHolder* parent, const sead::SafeString& part, ItemSlotPage* page_, bool isY_)
    : page(page_), icon(sead::Heap::address3ds(this) + 0x60) {
    isY = isY_;
    LayoutHolder* const holder = makePartOf(*this, parent, part);
    holder->allocAnims(kAnims);
    const auto bind = [holder](int16_t index, const char* anim, const char* group = nullptr) {
        nw::lyt::Group* g = nullptr;
        if (group)
            g = nw::lyt::findGroupByName(holder->layout->groups, group);   // 0x003FDF90
        holder->bindAnim(index, sead::SafeString(anim), g);                // 0x00166C20
    };
    bind(kTouchOnOff, "TouchOnOffDefault");
    bind(kTouchDecide, "TouchDecideDefault");
    bind(kScroll, isY ? "TouchOnOffScrollY" : "TouchOnOffScrollX");
    const char* const arrow = isY ? "TouchOnOffScrollBtnY" : "TouchOnOffScrollBtnX";
    bind(kScrollTop, arrow, "G_ScrollBtnT_00");
    bind(kScrollBottom, arrow, "G_ScrollBtnB_00");
    bind(kScrollDecide, isY ? "TouchDecideScrollY" : "TouchDecideScrollX");
    static constexpr const char* kRest[] = {"Select",       "SelectEmpty",    "Default", "Disable", "Normal", "ShortCut", "OpenNormal",
                                            "OpenShortCut", "ChangeShortCut", "InIcon",  "Set",     "OutIcon"};
    for (int16_t i = kSelect; i < kAnims; ++i)
        bind(i, kRest[i - kSelect]);
    top.layout = holder;
    top.index = kScrollTop;
    bottom.layout = holder;
    bottom.index = kScrollBottom;
    bottom.mode = LayoutPlay::Forward;
    icon.setUp(holder, sead::SafeString("L_Item_00"));
    icon.showPicture(false);
    all = holder->findPane(sead::SafeString("N_BtnAll_00"));   // 0x005229AC
    input = game_new<UiInput>();                               // 0x002C0294
    if (!input)   // FIX (A)
        originalFaults(0x002C00D8, "no room for a slot's input object");
    input->setUp(this, m1C);   // 0x002C00D4
    makeItemStates(*this, slotState, kSlotRows.row, 0x00424510, 0x00424554);
    slotState.changeState(OffIdle);   // 0x0066BFFC
}

// 0x00423480
void ItemSlot::shown() { slotState.executeState(0x004234C0); }

UiInput& ItemSlot::inputAt(uint32_t reader) const {
    if (!input)
        originalFaults(reader, "a slot with no input object");
    return *input;
}

// Whether a finger on its pane touches it.
void ItemSlot::touchable(bool yes, uint32_t reader) {
    UiInput& in = inputAt(reader);
    in.flags = uint16_t(yes ? in.flags | UiInput::kHasPane : in.flags & ~UiInput::kHasPane);
}

void ItemSlot::start(LayoutPlay& play, int16_t index) {
    play.layout = m1C;
    play.index = index;
    play.mode = LayoutPlay::Forward;
    play.play(1.0f);   // 0x002317C0
}

// The wheel's arrows on the button: the one of the finger's way lit.
void ItemSlot::arrows(int32_t way) {
    way == 1 ? top.holdAtEnd() : top.holdAtStart();         // 0x00231524, 0x002313DC
    way == 2 ? bottom.holdAtEnd() : bottom.holdAtStart();
}

float ItemSlot::fingerY(uint32_t reader) const { return menus(reader).m10[1]; }

// 1 for 12 or more above where the frame was shown, 2 for 12 or more below, else 0: the original compares the difference's
// bits as integers, so a NaN counts as far up or down by its sign.
int32_t ItemSlot::fingerWay(uint32_t reader) const {
    const float d = fingerY(reader) - frameY;
    uint32_t bits;
    std::memcpy(&bits, &d, sizeof(bits));
    if (int32_t(bits) >= 0x41400000)
        return 1;
    return bits >= 0xC1400000u ? 2 : 0;
}

// 0x00423CFC
void ItemSlot::enterOffIdle() {
    touchable(true, 0x00423D14);
    start(look, kDefault);
    start(mark, storyFlag(kShortCutFlag) ? kShortCut : kNormal);
}

// 0x00423790: touched, once the wheel is the player's: the way into it.
void ItemSlot::executeOffIdle() {
    const UiInput& in = inputAt(0x0042379C);
    if (!(in.flags & UiInput::kTouched) || in.m08 != 0)
        return;
    Object007142C8* const u = ui(0x004237BC);
    Object007142C8::ItemWheel* const wheel = u->itemWheel;
    if (!page)   // FIX (A)
        originalFaults(0x004237C4, "a slot of no page");
    if (page->m30C || page->mD0 || !storyFlag(kShortCutFlag) || !wheel)
        return;
    if (gItemSlotParts.wheelMayOpen(wheel) && gItemSlotParts.pageAllowsWheel(u))
        slotState.changeState(BarIn);
}

// 0x004239F0: the item frame shown beside the button, and the finger's height measured from there.
void ItemSlot::enterBarIn() {
    inputAt(0x002C00AC).reset();
    touchable(false, 0x00423A10);
    start(look, kScroll);
    if (!m1C || !m1C->layout || !m1C->layout->rootPane)   // FIX (A)
        originalFaults(0x00423A48, "a slot with no root pane");
    const nw::lyt::Pane& root = *m1C->layout->rootPane;
    frameY = root.mtx[7] + 3.0f;
    const float at[2] = {root.mtx[3] - 3.0f, root.mtx[7]};
    gItemSlotParts.showFrame(Object007142C8::sInstance, at, isY != 0);
}

// 0x004233C0: held near the button the wheel stays still; further than half the button's height it turns; let go of, decided.
void ItemSlot::executeBarIn() {
    Object70B850& m = menus(0x00522958);
    if (!m.held()) {
        slotState.changeState(BarDecide);
        return;
    }
    const nw::lyt::Pane* const pane = inputAt(0x004233EC).pane;
    const float half = (pane ? pane->size[1] : 0.0f) * 0.5f;
    const float limit = 1.0f + half;
    float d = m.m10[1] - frameY;
    if (!(d > 0.0f))
        d = -d;
    if (d > limit) {
        slotState.changeState(BarTap);
        return;
    }
    Object007142C8::ItemWheel* const wheel = ui(0x00423440)->itemWheel;
    if (wheel)
        gItemSlotParts.holdWheel(wheel, 0, 0);
}

// 0x00423AE4
void ItemSlot::enterBarTap() {
    const int32_t way = fingerWay(0x00423B00);
    arrows(way);
    Object007142C8::ItemWheel* const wheel = ui(0x00423B78)->itemWheel;
    if (wheel)
        gItemSlotParts.turnWheel(wheel, way);
    held = 0;
    gItemSlotParts.sound("SE_S_ITEM_SHORT_CUT_ON", m1C);
}

// 0x00423520: after 30 frames held, the wheel turns for as long as the finger is up or down.
void ItemSlot::executeBarTap() {
    if (!menus(0x00522958).held()) {
        top.holdAtStart();
        bottom.holdAtStart();
        slotState.changeState(BarDecide);
        gItemSlotParts.sound("SE_S_ITEM_SHORT_CUT_OFF", m1C);
        return;
    }
    if (held < 30) {
        ++held;
        return;
    }
    Object007142C8::ItemWheel* const wheel = ui(0x0042355C)->itemWheel;
    if (!wheel)
        return;
    const int32_t way = fingerWay(0x00423574);
    if (way == 1) {
        gItemSlotParts.holdWheel(wheel, 1, 0);
        arrows(1);
    } else {
        if (way == 0)
            gItemSlotParts.holdWheel(wheel, 0, 0);
        arrows(way);
        if (way == 2)
            gItemSlotParts.holdWheel(wheel, 2, 0);
    }
}

// 0x00423DAC
void ItemSlot::enterBarDecide() {
    Object007142C8::ItemWheel* const wheel = ui(0x00423DB4)->itemWheel;
    if (wheel)
        gItemSlotParts.holdWheel(wheel, 0, 0);
}

// 0x00423958: the wheel stays up. A touch on the item frame puts it away; one on the right of the screen turns it again.
void ItemSlot::executeBarDecide() {
    Object70B850& m = menus(0x00522828);
    if (!m.touched(nullptr))
        return;
    Object007142C8* const u = Object007142C8::sInstance;
    if (gItemSlotParts.frameTouched(u)) {
        gItemSlotParts.flashFrame(u);
        slotState.changeState(BarWait);
        return;
    }
    int32_t x;
    std::memcpy(&x, &m.m10[0], sizeof(x));
    if (x < 0x42C40000)   // 98.0, compared as integers
        return;
    if (!u)   // FIX (A)
        originalFaults(0x004239BC, "no object at 0x007142C8");
    if (u->itemWheel)
        u->itemWheel->m122 = 0x78;
    slotState.changeState(BarTap);
}

// 0x00423934
void ItemSlot::enterSlot() {
    inputAt(0x002C00AC).reset();
    touchable(false, 0x00423948);
}

// 0x00423E30: the wheel by the pad, while this menu is on top and the button that keeps it up is held: Y's slot turns it with Y
// and B, X's with X and A, one step for a press and on for as long as it is held.
void ItemSlot::executeSlot() {
    const UiNode4B9A10* const self = m10;
    Object007142C8* const u = ui(0x00423E48);
    Object007142C8::ItemWheel* const wheel = u->itemWheel;
    const Object70B850& m = menus(0x005228A4);
    const sead::ControllerBase* pad = nullptr;
    if (m.isTop(self)) {
        if (!GameInput::sInstance || self->m70 >= GameInput::kWrappers)   // FIX (A)
            originalFaults(0x00423E80, "no wrapper for the slot's menu");
        pad = &GameInput::sInstance->wrapper(self->m70)->base;
    }
    if (!pad || !(pad->padHold & kPadKeepUp)) {
        gItemSlotParts.flashFrame(u);
        slotState.changeState(BarWait);
        return;
    }
    if (!wheel)
        return;
    const uint32_t first = isY ? kPadY : kPadX, second = isY ? kPadB : kPadA;
    if (pad->padTrig & first)
        gItemSlotParts.turnWheel(wheel, 1);
    else if (pad->padHold & first)
        gItemSlotParts.holdWheel(wheel, 1, 0);
    else if (pad->padTrig & second)
        gItemSlotParts.turnWheel(wheel, 2);
    else if (pad->padHold & second)
        gItemSlotParts.holdWheel(wheel, 2, 0);
    else
        gItemSlotParts.holdWheel(wheel, 0, 0);
}

void ItemSlot::enterBarWait() {}     // 0x00423C9C
void ItemSlot::executeBarWait() {}   // 0x00423734

// 0x00423AA8
void ItemSlot::enterBarOut() {
    start(look, kScrollDecide);
    gItemSlotParts.closeFrame(Object007142C8::sInstance);
}

// 0x004234F8
void ItemSlot::executeBarOut() {
    if (!look.playing())   // 0x00532C78
        slotState.changeState(OffIdle);
}

void ItemSlot::enterPushOn() { start(look, kTouchDecide); }   // 0x00423C78

// 0x0042370C
void ItemSlot::executePushOn() {
    if (!look.playing())
        slotState.changeState(OnIdle);
}

// 0x00423C00
void ItemSlot::enterOnIdle() {
    touchable(true, 0x00423C0C);
    start(look, icon.pictureShown() ? kSelect : kSelectEmpty);   // 0x0054C850
}

// 0x004236AC
void ItemSlot::executeOnIdle() {
    if (item == -1)
        return;
    const UiInput& in = inputAt(0x004236BC);
    if ((in.flags & UiInput::kTouched) && in.m08 == 0)
        slotState.changeState(OnPush);
}

void ItemSlot::enterOnPush() {}   // 0x00423C74

// 0x004236E8
void ItemSlot::executeOnPush() {
    if (!(inputAt(0x004236EC).flags & UiInput::kTouched))
        slotState.changeState(OnIdle);
}

// 0x00423868
void ItemSlot::enterHide() {
    inputAt(0x002C00AC).reset();
    touchable(false, 0x0042387C);
    icon.showPicture(false);
    start(look, kSelectEmpty);
}

void ItemSlot::executeHide() {}   // 0x00423DFC

// 0x0042383C
void ItemSlot::exitHide(int32_t) {
    touchable(true, 0x00423840);
    if (item != -1)
        icon.showPicture(true);
}

void ItemSlot::enterSet() { start(look, kSetAnim); }   // 0x0042376C

// 0x00423DD4
void ItemSlot::executeSet() {
    if (!look.playing())
        slotState.changeState(OnIdle);
}

// 0x0042373C
void ItemSlot::exitSet(int32_t) {
    if (look.playing()) {
        look.finish();   // 0x00231340
        look.stop();     // 0x00231448
    }
}

// 0x00423CA0
void ItemSlot::enterDisable() {
    opened = 0;
    inputAt(0x002C00AC).reset();
    touchable(false, 0x00423CC4);
    start(look, kDisable);
    mark.stop();
}

void ItemSlot::executeDisable() {}   // 0x00423738

// 0x004238C0
void ItemSlot::enterOpen() { start(look, storyFlag(kShortCutFlag) ? kOpenShortCut : kOpenNormal); }

// 0x00423E00
void ItemSlot::executeOpen() {
    if (!look.playing()) {
        opened = 1;
        slotState.changeState(OffIdle);
    }
}

void ItemSlot::enterChange() { start(look, kChangeShortCut); }   // 0x00423BDC

// 0x00423684
void ItemSlot::executeChange() {
    if (!look.playing())
        slotState.changeState(OffIdle);
}

}  // namespace albw
