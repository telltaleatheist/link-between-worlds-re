// Our side of the operation of tests/objects/stage_made.py.
#ifndef ALBW_TESTS_OBJECTS_STAGE_MADE_OPS_H
#define ALBW_TESTS_OBJECTS_STAGE_MADE_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is stage_made.py's operation; false when it is not.
bool stageMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
