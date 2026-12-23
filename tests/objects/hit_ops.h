// Our side of the operations of tests/objects/hit_run.py.
#ifndef ALBW_TESTS_OBJECTS_HIT_OPS_H
#define ALBW_TESTS_OBJECTS_HIT_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of hit_run.py's operations; false when it is not.
bool hitOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
