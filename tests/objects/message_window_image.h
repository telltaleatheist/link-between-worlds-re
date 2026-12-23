// The game's message window written in the 3DS layout (src/game/common/message_window.h): the window, its icon and
// buttons, their input objects, and the writer of its text.
#ifndef ALBW_TESTS_OBJECTS_MESSAGE_WINDOW_IMAGE_H
#define ALBW_TESTS_OBJECTS_MESSAGE_WINDOW_IMAGE_H

#include <cstdint>
#include <cstring>

#include "game/common/message_window.h"
#include "game_ui_image.h"

namespace objtest {
namespace message_window_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::PmfName;
using B = albw::MessageButton;
using Base = albw::MessageWindowBase;
using Win = albw::MessageWindow;

const PmfName<void (B::*)()> kButton[] = {
    {&B::enterToIdle, 0x00425B24},     {&B::executeToIdle, 0x0042599C},     {&B::enterIdle, 0x004259EC},
    {&B::executeIdle, 0x00425D20},     {&B::enterToSelected, 0x00425BCC},   {&B::executeToSelected, 0x00425B48},
    {&B::enterSelected, 0x00425BAC},   {&B::executeSelected, 0x00425A04},   {&B::enterDecide, 0x00425A34},
    {&B::executeDecide, 0x00425954},   {&B::enterDecided, 0x00425B90},      {&B::executeDecided, 0x004259E8}};
const PmfName<void (B::*)(int32_t)> kButtonExit[] = {{&B::exitSelected, 0x00425B94}};
const PmfName<void (Base::*)()> kBase[] = {
    {&Base::enterInvalid, 0x004411CC},    {&Base::executeInvalid, 0x00440E64},    {&Base::enterRunMsg, 0x00440F34},
    {&Base::executeRunMsg, 0x00440D04},   {&Base::enterWaitNext, 0x004411D0},     {&Base::executeWaitNext, 0x00440E6C},
    {&Base::enterWaitChoice, 0x004411F4}, {&Base::executeWaitChoice, 0x00440FD0}, {&Base::enterEndMsg, 0x00440F20},
    {&Base::executeEndMsg, 0x00440D00},   {&Base::enterReset, 0x00440EE8},        {&Base::executeReset, 0x00440C18}};
const PmfName<void (Base::*)(int32_t)> kBaseExit[] = {{&Base::exitRunMsg, 0x00440F14}};
const PmfName<void (Win::*)()> kWindow[] = {
    {&Win::enterInvalidWindow, 0x00487EDC}, {&Win::executeInvalidWindow, 0x00487C20}, {&Win::enterWriteMsg, 0x00487EE0},
    {&Win::executeWriteMsg, 0x00487C24},    {&Win::enterBtnIn, 0x00487C78},           {&Win::executeBtnIn, 0x004877DC},
    {&Win::enterBtnWait, 0x00487ED8},       {&Win::executeBtnWait, 0x00487C00},       {&Win::enterBranch, 0x00487E74},
    {&Win::executeBranch, 0x00487988},      {&Win::enterBtnOut, 0x00487EB0},          {&Win::executeBtnOut, 0x0048798C}};
const PmfName<void (Win::*)(int32_t)> kWindowExit[] = {{nullptr, 0}};

inline void input(BlockImage& img, const albw::UiInput& i) {
    W w = img.block(&i);
    w.ptr(0, i.node);
    w.ptr(4, i.pane);
    w.u32(8, i.m08);
    w.u32(0xC, i.buttons);
    w.u32(0x10, i.m10);
    w.u8(0x14, uint8_t(i.level));
    w.u16(0x16, i.flags);
    sound_image::listNode(img, w, 0x18, i.link);
}

inline void messageText(BlockImage& img, const albw::MessageText& t) {
    W w = img.block(&t);
    w.ptr(0, t.tags);
    w.u16(4, t.bytes);
    w.u16(6, t.m06);
    w.ptr(8, t.text);
    w.ptr(0xC, t.buffer);
    w.ptr(0x10, t.found.text);
    w.ptr(0x14, t.found.file);
    w.u32(0x18, uint32_t(t.found.length));
    w.u32(0x1C, uint32_t(t.found.index));
    w.u16(0x20, t.m20);
    w.u16(0x22, t.place);
    w.u16(0x24, t.m24);
    w.u16(0x26, t.m26);
    for (uint32_t i = 0; i < 3; ++i)
        w.u8(0x28 + i, t.m28[i]);
    w.u8(0x2B, t.m2B);
    w.u8(0x2C, uint8_t(t.m2C));
    w.u8(0x2D, t.m2D);
    w.u8(0x2E, t.inner);
    w.u8(0x2F, t.m2F);
    w.u16(0x30, t.m30);
    w.u16(0x32, t.lines);
    w.u16(0x34, t.maxLines);
    w.u16(0x36, t.m36);
    w.u16(0x38, t.m38);
    w.u16(0x3A, t.id);
    w.u8(0x3C, t.idAfter);
    w.u8(0x3D, t.idCount);
    w.u8(0x3E, t.m3E);
    w.u8(0x3F, t.m3F);
    w.u8(0x40, t.m40);
    w.u8(0x41, t.m41);
    w.u32(0x44, uint32_t(t.texts.ptrNum));
    w.u32(0x48, uint32_t(t.texts.ptrNumMax));
    w.u32(0x4C, w.address() + 0x50);
    for (int32_t i = 0; i < t.texts.ptrNum; ++i)
        w.ptr(0x50 + 4 * uint32_t(i), t.texts.ptrs[i]);
    for (uint32_t i = 0; i < 4; ++i)
        w.u16(0x60 + 2 * i, t.m60[i]);
    w.u32(0x68, t.m68 ? 0x201E0A00u : 0u);   // the text given: where startup_window.py puts its own (GIVEN)
    w.u32(0x6C, t.m6C);
    w.u32(0x70, uint32_t(t.m70));
    w.u32(0x74, uint32_t(t.m74));
    if (t.buffer)
        img.block(t.buffer);
    for (int32_t i = 0; i < t.texts.ptrNum; ++i)
        if (const auto* inner = static_cast<const albw::MessageText*>(t.texts.ptrs[i]))
            messageText(img, *inner);
}

inline void nextIcon(BlockImage& img, const albw::MessageNextIcon& n) {
    W w = img.block(&n);
    game_ui_image::node1B6E04(img, w, n, 0x006D682C);
    game_ui_image::layoutPlay(w.sub(0x38), n.loop);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    input(img, *n.input);
}

inline void button(BlockImage& img, const B& n) {
    W w = img.block(&n);
    game_ui_image::node1B6E04(img, w, n, 0x006F0D18);
    sound_image::stateMgr(img, w.sub(0x38), n.state, kButton, kButtonExit);
    game_ui_image::layoutPlay(w.sub(0x5C), n.onOff);
    game_ui_image::layoutPlay(w.sub(0x68), n.loop);
    w.ptr(0x74, n.text);
    w.u8(0x78, n.m78);
    w.u8(0x79, n.m79);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    input(img, *n.input);
}

// The window without its buttons, and all it made, the class's own vtables given.
inline W windowBase(BlockImage& img, const Base& n, uint32_t vtable, uint32_t disposerVtable) {
    W w = img.block(&n);
    game_ui_image::node4B9A10(img, w, n, vtable, disposerVtable);
    w.ptr(0x74, n.text);
    w.ptr(0x78, n.textBox);
    w.f32(0x7C, n.lineSpace);
    w.f32(0x80, n.penY);
    w.u8(0x84, n.m84);
    w.u8(0x88, n.textPlace);
    w.u8(0x89, n.m89);
    w.u8(0x8A, n.m8A);
    sound_image::stateMgr(img, w.sub(0x8C), n.baseState, kBase, kBaseExit);
    W s = w.sub(0xB0);
    s.u32(0, 0x006F5BF8);
    s.u32(4, s.address() + 0xC);
    s.u32(8, 0x20);
    s.u8(0xC + 0x1F, uint8_t(n.layoutName.buffer[0x1F]));
    s.bytes(0xC, n.layoutName.buffer, uint32_t(std::strlen(n.layoutName.buffer)) + 1);
    w.ptr(0xDC, n.icon);
    w.u16(0xE0, n.mE0);
    w.u8(0xE2, n.mE2);
    w.u8(0xE3, n.mE3);
    messageText(img, *n.text);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    layout_build_image::leftInGivenBack(img, *n.m1C->layout);
    if (n.icon)
        nextIcon(img, *n.icon);
    return w;
}

inline W window(BlockImage& img, const Win& n, uint32_t vtable, uint32_t disposerVtable) {
    W w = windowBase(img, n, vtable, disposerVtable);
    sound_image::stateMgr(img, w.sub(0xE4), n.state, kWindow, kWindowExit);
    for (uint32_t i = 0; i < 4; ++i)
        game_ui_image::layoutPlay(w.sub(0x108 + 0xC * i), n.buttonsIn[i]);
    w.u32(0x138, n.buttonsShown ? w.address() + 0x108 + 0xC * uint32_t(n.buttonsShown - n.buttonsIn) : 0);
    for (uint32_t i = 0; i < 4; ++i)
        w.ptr(0x13C + 4 * i, n.buttons[i]);
    w.ptr(0x14C, n.namePlate);
    w.f32(0x150, n.namePlateWidth);
    input(img, *n.input);
    for (const B* b : n.buttons)
        button(img, *b);
    return w;
}

inline void systemWindow(BlockImage& img, const albw::SystemMessageWindow& n) {
    W w = window(img, n, 0x006F3090, 0x006F313C);
    game_ui_image::layoutPlay(w.sub(0x154), n.saveIcon);
    w.u8(0x160, n.m160);
    w.u8(0x161, n.m161);
}

inline void systemMessage(BlockImage& img, const albw::SystemMessage& s) {
    W w = img.block(&s);
    w.u32(0, 0x006DD8F8);
    sound_image::disposer(w.sub(4), 0x006EF760, s.singletonDisposer);
    w.ptr(0x14, s.window);
    if (s.window)
        systemWindow(img, *s.window);
}

}  // namespace message_window_image
}  // namespace objtest

#endif
