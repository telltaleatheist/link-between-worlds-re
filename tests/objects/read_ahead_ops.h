// Our side of the operations of tests/objects/read_ahead.py.
#ifndef ALBW_TESTS_OBJECTS_READ_AHEAD_OPS_H
#define ALBW_TESTS_OBJECTS_READ_AHEAD_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of read_ahead.py's operations; false when it is not. `root` is the heap whose tree the state lists.
bool readAheadOp(const std::string& text, sead::Heap* root, std::string& answer, std::string& blocks,
                 std::vector<const sead::Heap*>& heaps);

// Whether the background loading is in the middle of a read (read_ahead.py's reading()).
bool loadThreadReads();

}  // namespace objtest

#endif
