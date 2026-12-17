// A message as the text a text box shows: its text runs, with the control codes handled as far as the font and layout can show them
// (docs/messages.md, "Control codes"). Pure: a Message in, a UTF-8 string out.
#pragma once
#include <cstdint>
#include <string>

#include "message.h"

namespace albw_assets {

struct MessageTextReport {
    int markers = 0;         // value tags shown as a marker (the game fills these in as it plays)
    int dropped = 0;         // tags that draw nothing (color, size, waits, sounds, flow marks)
    bool only_markers = false;   // no text at all besides markers and spaces: the box is set by game code
    int colored = 0;         // color tags turned into color marks (only when asked for)
};

// A color mark in the text: the private-use code point kMsgColorBase + n starts the n-th color of the message project's list (docs/messages.md, "Colors"),
// and kMsgColorEnd goes back to the box's own color. No font has these; the layout renderer reads them and draws nothing for them.
constexpr uint32_t kMsgColorBase = 0x10F000;
constexpr uint32_t kMsgColorMax = 0xFF;          // the largest color number marked
constexpr uint32_t kMsgColorEnd = 0x10F100;

// Text runs as they stand; a value tag becomes "{group.type}" (a group 2 tag adds ":" and its first parameter byte: "{2.1:13}"); every other tag is
// dropped. The value tags are group 1 types 0, 2, 3, 4, 5 and 10, and group 2 types 0, 1 and 2, read off the labels and contexts of the messages that
// hold them (a player name, an item name, a rupee count, a place name), not off the game's code (docs/messages.md).
// With `color_marks` a color tag (group 0, type 3) whose parameter is a number up to kMsgColorMax becomes its mark, and the end value 0xFFFF becomes
// kMsgColorEnd; without it every color tag is dropped.
std::string message_display_text(const Message& m, MessageTextReport* report = nullptr, bool color_marks = false);

}  // namespace albw_assets
