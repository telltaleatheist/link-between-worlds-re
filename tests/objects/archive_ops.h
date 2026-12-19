// Our side of startup_archive.py's operations (the boot records' archives, their "arc" devices, the SARC reader and
// the SZS stream decoder), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_ARCHIVE_OPS_H
#define ALBW_TESTS_OBJECTS_ARCHIVE_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs the operation `text` when it is one of startup_archive.py's: returns true, with its answer and the heaps whose
// trees the state lists (the first root heap, `root`, which 'arload' also gives as the read's heap).
bool archiveOp(const std::string& text, sead::Heap* root, std::string& answer, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
