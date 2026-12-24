// Our side of the operation of tests/objects/link_frame_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_FRAME_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_FRAME_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw::player {
class Player;
}

namespace objtest {

// The field `name` of link_frame_read.py's FIELDS made `v`.
void linkFramePut(const std::string& name, albw::player::Player& player, uint32_t v);

// Runs `text` when it is link_frame_read.py's operation; false when it is not.
bool linkFrameOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
