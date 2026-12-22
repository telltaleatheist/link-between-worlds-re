// Our side of the stage file operations of tests/objects/stage_read.py.
#ifndef ALBW_TESTS_OBJECTS_STAGE_OPS_H
#define ALBW_TESTS_OBJECTS_STAGE_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of stage_read.py's operations; false when it is not. The files are read with no call added
// to `calls`.
bool stageOp(const std::string& text, std::vector<std::string>& calls, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
