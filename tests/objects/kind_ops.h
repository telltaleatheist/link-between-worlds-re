// Our side of kind_ready.py's operations (a world, a set of caves or a dungeon made ready), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_KIND_OPS_H
#define ALBW_TESTS_OBJECTS_KIND_OPS_H

#include <string>
#include <vector>

namespace sead {
class Heap;
}

namespace objtest {

// Runs the operation `text` when it is one of kind_ready.py's: returns true, with its answer and the heaps whose trees the
// state lists. `root` is the first root heap.
bool kindOp(const std::string& text, sead::Heap* root, std::string& answer, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
