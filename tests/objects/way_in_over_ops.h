// Our side of the operations of tests/objects/way_in_over.py: the end of a way in, the other rooms and the map of a dungeon.
#ifndef ALBW_TESTS_OBJECTS_WAY_IN_OVER_OPS_H
#define ALBW_TESTS_OBJECTS_WAY_IN_OVER_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of way_in_over.py's operations; false when it is not.
bool wayInOverOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
