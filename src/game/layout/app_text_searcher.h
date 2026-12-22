// The game's own text searcher, "AppTextSearcher" (its name is in its own text for a message not found; vtable
// 0x006EF5F8, 4 bytes on the stack of 0x001673D0): what gives each text box of a layout its words from the message files.
// docs/text.md, "Where a box's words come from".
#ifndef ALBW_GAME_LAYOUT_APP_TEXT_SEARCHER_H
#define ALBW_GAME_LAYOUT_APP_TEXT_SEARCHER_H

#include "game/layout/pane.h"

namespace albw {

class AppTextSearcher final : public nw::lyt::TextSearcher {
public:
    // Slot +0x08 (0x00167E48): the message labelled `textId` in the file named as the layout the box's block is from
    // (`setLayout`), with the room its text needs. Nothing given (the block's own text stays) for an ID that is null or
    // starts with '@', with no message manager, or with no such file; an empty text for a box whose user data starts
    // with '@', with the room its size and font say.
    void searchText(nw::lyt::TextSearchResult* out, const char* textId, nw::lyt::Layout* layout, nw::lyt::TextBox* box,
                    nw::lyt::Layout* setLayout) override;
};

}  // namespace albw

#endif
