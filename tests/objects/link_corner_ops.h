// Our side of the operation of tests/objects/link_corner_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_CORNER_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_CORNER_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is link_corner_read.py's operation; false when it is not.
bool linkCornerOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
