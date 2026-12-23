// Our side of the operations of tests/objects/way_in.py: the event of a way in and what it calls.
#ifndef ALBW_TESTS_OBJECTS_WAY_IN_OPS_H
#define ALBW_TESTS_OBJECTS_WAY_IN_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of way_in.py's operations; false when it is not.
bool wayInOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
