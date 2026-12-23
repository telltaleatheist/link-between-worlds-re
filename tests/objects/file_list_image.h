// The file select's list (src/game/common/file_select_list.h) written in the 3DS layout, with all it made: its three
// texts, its layout with the buttons' panes hung in it, its two machines, and the blocks of its buttons.
#ifndef ALBW_TESTS_OBJECTS_FILE_LIST_IMAGE_H
#define ALBW_TESTS_OBJECTS_FILE_LIST_IMAGE_H

#include "file_button_image.h"
#include "game/common/file_select_list.h"
#include "layout_build_image.h"
#include "message_window_image.h"

namespace objtest {
namespace file_list_image {

using W = BlockImage::Writer;
using sound_image::PmfName;
using L = albw::FileSelectList;

#define ALBW_NAMED(name, entryAt, frameAt) {&L::enter##name, entryAt}, {&L::execute##name, frameAt},
const PmfName<void (L::*)()> kHandlers[] = {ALBW_FILE_LIST_STATES(ALBW_NAMED) ALBW_FILE_LIST_HEADLINE_STATES(ALBW_NAMED)};
#undef ALBW_NAMED
const PmfName<void (L::*)(int32_t)> kExits[] = {{&L::exitWait, 0x0045737C}};

inline void list(BlockImage& img, const L& n) {
    W w = img.block(&n);
    game_ui_image::node4B9A10(img, w, n, 0x006F205C, 0x006F20B0);
    const auto plays = [&](uint32_t at, const albw::LayoutPlay* p, uint32_t count) {
        for (uint32_t i = 0; i < count; ++i)
            game_ui_image::layoutPlay(w.sub(at + 0xC * i), p[i]);
    };
    plays(0x74, n.icons, L::kIcons);
    plays(0xF8, n.plays0F8, 6);
    plays(0x140, &n.headLineIn, 1);
    plays(0x14C, &n.headLineText, 1);
    plays(0x158, n.plays158, 3);
    sound_image::stateMgr(img, w.sub(0x17C), n.screenState, kHandlers, kExits);
    sound_image::stateMgr(img, w.sub(0x1A0), n.headLineState, kHandlers, kExits);
    for (uint32_t i = 0; i < L::kChoices; ++i)
        w.ptr(0x1C4 + 4 * i, n.choices[i]);
    w.ptr(0x1DC, n.start);
    w.ptr(0x1E0, n.back);
    for (uint32_t i = 0; i < L::kFiles; ++i)
        w.ptr(0x1E4 + 4 * i, n.files[i]);
    const auto line = [&](uint32_t at, const L::Line& l) {
        w.ptr(at, l.text);
        w.ptr(at + 4, l.box);
        message_window_image::messageText(img, *l.text);
    };
    line(0x1F0, n.headLine);
    w.u32(0x1F8, 0x006F5988);
    w.u32(0x1FC, n.m1F8.cstr()[0] ? 1 : 0x0045BF34);   // the empty text in the constructor's own literals
    line(0x200, n.fileFull);
    line(0x208, n.deleteText);
    w.u32(0x210, uint32_t(n.m210));
    w.u32(0x214, uint32_t(n.m214));
    w.u8(0x218, n.m218);
    w.u32(0x21C, 0x006F599C);
    w.u32(0x220, n.m220[0] ? 1 : 0x0045BF34);
    w.u8(0x224, n.m224);
    w.u32(0x228, n.m228);
    w.u32(0x22C, n.m22C);
    w.u32(0x230, n.m230);
    w.u8(0x234, n.m234);
    game_ui_image::layoutHolder(img, *n.m1C, game_ui_image::ring3ds());
    // the files' boxes hang under the list's root by now, so this takes theirs too, the latest built first
    layout_build_image::leftInGivenBack(img, *n.m1C->layout);
    for (const albw::FileSelectChoice* b : n.choices)
        file_button_image::choice(img, *b);
    file_button_image::pushButton(img, *n.start, 0x006F3B98);
    file_button_image::pushButton(img, *n.back, 0x006F3B10);
    for (const albw::FileButton* b : n.files)
        file_button_image::button(img, *b);
}

}  // namespace file_list_image
}  // namespace objtest

#endif
