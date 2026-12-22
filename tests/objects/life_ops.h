// Our side of the operations of tests/objects/life_run.py.
#ifndef ALBW_TESTS_OBJECTS_LIFE_OPS_H
#define ALBW_TESTS_OBJECTS_LIFE_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw {
struct Object00706E20;
}

namespace objtest {

class BlockImage;

// The object at 0x00706E20 whole, with its table and the actors there.
void actorsImage(BlockImage& img, const albw::Object00706E20& actors);

// Runs `text` when it is one of life_run.py's operations; false when it is not.
bool lifeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
