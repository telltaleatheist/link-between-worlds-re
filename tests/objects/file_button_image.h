// The file select's buttons and frame (src/game/common/file_select_button.h) written in the 3DS layout, with all each
// made: its layout, its input object, its machine, and what a button shows of its file.
#ifndef ALBW_TESTS_OBJECTS_FILE_BUTTON_IMAGE_H
#define ALBW_TESTS_OBJECTS_FILE_BUTTON_IMAGE_H

#include "game/common/file_select_button.h"
#include "layout_build_image.h"
#include "message_window_image.h"

namespace objtest {
namespace file_button_image {

using W = BlockImage::Writer;
using sound_image::a3;
using sound_image::PmfName;
using B = albw::FileButton;

#define ALBW_NAMED(name, entryAt, frameAt) {&B::enter##name, entryAt}, {&B::execute##name, frameAt},
const PmfName<void (B::*)()> kHandlers[] = {ALBW_FILE_BUTTON_STATES(ALBW_NAMED)};
#undef ALBW_NAMED
const PmfName<void (B::*)(int32_t)> kExits[] = {{nullptr, 0}};

inline void contents(BlockImage& img, const albw::FileStateNode& n) {
    W w = img.block(&n);
    w.u32(0, 0x006F379C);
    sound_image::listNode(img, w, 4, n.link);
    w.u8(0xC, uint8_t(n.before));
    w.u8(0xD, uint8_t(n.state));
    w.u8(0xE, uint8_t(n.next));
    w.u8(0xF, n.m0F);
    w.u32(0x10, n.m10 ? a3(n.m10) : 0);
    w.u32(0x14, n.input ? a3(n.input) : 0);
    w.u32(0x18, n.m18);
    w.ptr(0x1C, n.m1C);
    const albw::LayoutPlay* const plays[] = {&n.hardMode, &n.changeState, &n.setState, &n.number, &n.wait, &n.inOut};
    for (uint32_t i = 0; i < 6; ++i)
        game_ui_image::layoutPlay(w.sub(0x20 + 0xC * i), *plays[i]);
    for (uint32_t i = 0; i < albw::FileStateNode::kHearts; ++i)
        game_ui_image::layoutPlay(w.sub(0x68 + 0xC * i), n.hearts[i]);
    w.u8(0x158, n.hardModeShown);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
}

inline void button(BlockImage& img, const B& n) {
    W w = img.block(&n);
    game_ui_image::node1B6E04(img, w, n, 0x006F327C);
    w.u32(0x38, uint32_t(n.others.ptrNum));
    w.u32(0x3C, uint32_t(n.others.ptrNumMax));
    w.u32(0x40, w.address() + 0x44);
    for (int32_t i = 0; i < n.others.ptrNum; ++i)
        w.u32(0x44 + 4 * uint32_t(i), a3(n.others.ptrs[i]));
    w.u8(0xC4, n.othersIn);
    sound_image::stateMgr(img, w.sub(0xC8), n.fileState, kHandlers, kExits);
    game_ui_image::layoutPlay(w.sub(0xEC), n.anim);
    w.u8(0xF8, n.file);
    w.ptr(0xFC, n.contents);
    w.u8(0x100, n.copied);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    contents(img, *n.contents);
    message_window_image::input(img, *n.input);
}

using P = albw::UiPushButton;
#define ALBW_NAMED(name, entryAt, frameAt) {&P::enter##name, entryAt}, {&P::execute##name, frameAt},
const PmfName<void (P::*)()> kPushHandlers[] = {ALBW_PUSH_BUTTON_STATES(ALBW_NAMED)};
#undef ALBW_NAMED
const PmfName<void (P::*)(int32_t)> kPushExits[] = {{nullptr, 0}};

inline W pushButton(BlockImage& img, const albw::FileSelectButton& n, uint32_t vtable) {
    W w = img.block(&n);
    game_ui_image::node1B6E04(img, w, n, vtable);
    const albw::LayoutPlay* const plays[] = {&n.touchOff, &n.touchOn, &n.selecting, &n.deciding};
    for (uint32_t i = 0; i < 4; ++i)
        game_ui_image::layoutPlay(w.sub(0x38 + 0xC * i), *plays[i]);
    sound_image::stateMgr(img, w.sub(0x68), n.buttonState, kPushHandlers, kPushExits);
    w.u8(0x8C, n.decided);
    game_ui_image::layoutPlay(w.sub(0x90), n.waiting);
    game_ui_image::layoutPlay(w.sub(0x9C), n.m9C);
    w.u8(0xA8, n.byKeys);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    message_window_image::input(img, *n.input);
    return w;
}

inline void choice(BlockImage& img, const albw::FileSelectChoice& n) {
    const W w = pushButton(img, n, 0x006F3B54);
    w.u8(0xA9, n.pressed);
    w.u8(0xAA, n.over);
}

inline void frame(BlockImage& img, const albw::SelectFrameNode& n) {
    W w = img.block(&n);
    game_ui_image::node4B9A10(img, w, n, 0x006F1CE0, 0x006F1D34);
    game_ui_image::layoutPlay(w.sub(0x74), n.waiting);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
}

}  // namespace file_button_image
}  // namespace objtest

#endif
