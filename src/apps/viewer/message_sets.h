// Which message set holds each layout's messages, from the player's World/Byaml/Message.byaml (docs/messages.md), read
// with the game's own BYAML reader (src/game/common/byaml_iter.h).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace albw_viewer {

// A layout's name -> the set that lists it: "Boot", the set the game's start-up reads, or one of the 64 the game asks
// for by a room kind's name (0x004AE4E0). A layout in several gets the first by name, as the file has them in order.
// Empty when the file is not one the reader takes. The reader checks the file's header and string tables only.
std::map<std::string, std::string> read_message_sets(const std::vector<uint8_t>& file);

}  // namespace albw_viewer
