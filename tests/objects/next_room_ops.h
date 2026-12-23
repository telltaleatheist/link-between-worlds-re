// Our side of the operations of tests/objects/next_room.py: Link walks into the next room.
#ifndef ALBW_TESTS_OBJECTS_NEXT_ROOM_OPS_H
#define ALBW_TESTS_OBJECTS_NEXT_ROOM_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of next_room.py's operations; false when it is not.
bool nextRoomOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
