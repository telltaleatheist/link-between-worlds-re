// Our side of the operations of tests/objects/links_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINKS_OPS_H
#define ALBW_TESTS_OBJECTS_LINKS_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

class BlockImage;

// All there is of the links.
void linksImage(BlockImage& img);

// Runs `text` when it is one of links_read.py's operations; false when it is not.
bool linksOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
