// A message as the text a text box shows: its text runs, with the control codes handled as far as the font and layout can show them
// (docs/messages.md, "Control codes"). Pure: a Message in, a UTF-8 string out.
#pragma once
#include <string>

#include "message.h"

namespace albw_assets {

struct MessageTextReport {
    int markers = 0;         // value tags shown as a marker (the game fills these in as it plays)
    int dropped = 0;         // tags that draw nothing (color, size, waits, sounds, flow marks)
    bool only_markers = false;   // no text at all besides markers and spaces: the box is set by game code
};

// Text runs as they stand; a value tag becomes "{group.type}" (a group 2 tag adds ":" and its first parameter byte: "{2.1:13}"); every other tag is
// dropped. The value tags are group 1 types 0, 2, 3, 4, 5 and 10, and group 2 types 0, 1 and 2, read off the labels and contexts of the messages that
// hold them (a player name, an item name, a rupee count, a place name), not off the game's code (docs/messages.md).
std::string message_display_text(const Message& m, MessageTextReport* report = nullptr);

}  // namespace albw_assets
