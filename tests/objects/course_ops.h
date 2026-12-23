// Our side of course_read.py's operations (a course file's read and a course's message set), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_COURSE_OPS_H
#define ALBW_TESTS_OBJECTS_COURSE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace sead {
class Heap;
}

namespace albw {
struct MapKind;
}

namespace objtest {


// Runs the operation `text` when it is one of course_read.py's: returns true, with its answer, the blocks to compare and
// the heaps whose trees the state lists. `parent` is the heap the test's is made in; `calls` the log of the system calls.
bool courseOp(const std::string& text, sead::Heap* parent, std::vector<std::string>& calls, std::string& answer,
              std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The heap 'jheap' made last, null before any.
sead::Heap* courseHeap();

// What the kind's object, written by `w`, has made of its course.
void courseImage(BlockImage& img, const BlockImage::Writer& w, const albw::MapKind& kind);

}  // namespace objtest

#endif
