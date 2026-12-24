// Our side of the operations of tests/objects/follow_step_read.py: the frame of the view that follows Link.
#ifndef ALBW_TESTS_OBJECTS_FOLLOW_STEP_OPS_H
#define ALBW_TESTS_OBJECTS_FOLLOW_STEP_OPS_H

#include <cstdint>
#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of follow_step_read.py's operations; false when it is not.
bool followStepOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// At a stop inside the frame: the line for it; false elsewhere, and where only ours stops.
bool followStepStopLine(uint32_t address, std::string& answer, std::string& blocks);

}  // namespace objtest

#endif
