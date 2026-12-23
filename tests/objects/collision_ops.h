// Our side of the operation of tests/objects/collision_read.py.
#ifndef ALBW_TESTS_OBJECTS_COLLISION_OPS_H
#define ALBW_TESTS_OBJECTS_COLLISION_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is collision_read.py's operation; false when it is not.
bool collisionOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
