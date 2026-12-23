// The picture of one of Link's items (ui_item_icon.h), decompiled by hand.
#include "game/common/ui_item_icon.h"

#include <bitset>

#include "crt/arm_arith.h"
#include "game/common/bit_count.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"

namespace albw {

// The frame of each follows from the pictures of those before it.
const ItemIcon::Frames ItemIcon::kFrames[kNone] = {
    {0, 0x1E}, {4, 6},  {6, 0xE}, {9, 7},  {12, 7}, {15, 7}, {18, 7}, {21, 7}, {24, 2}, {25, 7}, {28, 7},
    {31, 7},   {34, 7}, {37, 6},  {39, 6}, {41, 2}, {42, 2}, {43, 2}, {44, 2}, {45, 2}, {46, 2}, {47, 2},
    {48, 2},   {49, 2}, {50, 2},  {51, 2}, {52, 2}, {53, 2}, {54, 2}, {55, 2}, {56, 2}, {57, 2},
};

ItemIcon::ItemIcon(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

// FIX (A): with no singleton the original reads its lists through null.
ItemIcon::~ItemIcon() {
    if (!Object70B800::sInstance)
        originalFaults(0x0012DEF0, "an item's picture destroyed with no interface");
    sead::PtrArrayImpl& list = Object70B800::sInstance->mF1C[node.m10 && (node.m10->m68 & 0x18) ? 1 : 0].array;   // 0x0012DEC8
    const int32_t at = list.indexOf(node.m1C);
    if (at >= 0)
        list.erase(at, 1);   // 0x0048C320
}

void ItemIcon::setUp(LayoutHolder* parent, const sead::SafeString& name) {
    if (node.m1C)
        return;
    LayoutHolder* const holder = game_new<LayoutHolder>();
    if (!holder)   // FIX (A)
        originalFaults(0x00168110, "no room for an item picture's layout holder");
    holder->attach(parent, name);   // 0x00168100
    node.m1C = holder;
    node.m18 |= 0x10;
    holder->allocAnims(kAnims);
    holder->bindAnim(kOnOff, sead::SafeString("OnOff"), nullptr);   // 0x00166C20
    holder->bindAnim(kItem, sead::SafeString("Item"), nullptr);
    onOff.layout = holder;
    onOff.index = kOnOff;
    onOff.mode = LayoutPlay::Forward;
    picture.layout = holder;
    picture.index = kItem;
    picture.mode = 5;   // never played: only held at a frame
    holder->at(kItem, 0x0031B304).loop = 1;
    pane = holder->findPane(sead::SafeString("Item_00"));   // 0x005229AC
    holder->flags |= 8;
}

void ItemIcon::setOn(bool on) {
    on ? onOff.holdAtEnd() : onOff.holdAtStart();
    node.update();   // slot +0x08
    onOff.stop();
    if (!node.m1C)   // FIX (A)
        originalFaults(0x0031BF00, "an item's picture with no layout");
    node.m1C->flags |= 8;
}

void ItemIcon::showPicture(bool shown) {
    if (!pane)
        return;
    if (!node.m1C)   // FIX (A): the original sets the holder's flag through null when the pane is shown
        originalFaults(0x0031B380, "an item's picture with no layout");
    node.m1C->setVisible(pane, shown);
}

bool ItemIcon::pictureShown() const { return pane && (pane->flags & 1); }

int32_t ItemIcon::numberOf(int32_t item) {
    static constexpr int8_t kGear[18] = {0, 1, 3, 4, 7, 8, 5, 0xB, 9, 0xA, 0xC, 6, 0xD, 0xE, 0xF, kNone, 0x10, 0x11};
    static constexpr int8_t kBottled[14] = {0x12, 0x13, 0x14, 0x16, 0x15, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1F, 0x1D, 0x1E};
    if (uint32_t(item) >= 0x17)
        return kNone;
    if (item < 18)
        return kGear[item];
    const uint32_t content = Object0070FB60::bottleContents(Object0070FB60::sInstance, uint32_t(item - 0x12));   // 0x00537C00
    return content < 14 ? kBottled[content] : kNone;
}

void ItemIcon::setItem(int32_t item, bool leaveShown) {
    if (!node.m1C)
        return;
    const int32_t number = numberOf(item);
    const Object0070FB60* const link = Object0070FB60::sInstance;
    const int32_t level = link && uint32_t(number) < uint32_t(kNone) ? Object0070FB60::itemLevel(link, item) : 0;
    if (level == 0) {
        showPicture(false);
        return;
    }
    if (!leaveShown)
        showPicture(true);
    const Frames& of = kFrames[number];
    const uint32_t below = uint32_t(level - 1);
    if (!(of.levels & albw_lsl(1, below)))
        return;
    const uint32_t at = (count_bits_through(of.levels, below) - 1) & 0xFF;   // 0x0048ACAC
    if (at == 0xFF || int32_t(at) > int32_t(std::bitset<8>(of.levels).count()))   // 0x0048AC68
        return;
    const int32_t held = albw_f32_to_s32(float(of.first) + float(at));
    if (held == frame)
        return;
    picture.holdAt(float(held));
    node.update();
    frame = held;
}

}  // namespace albw
