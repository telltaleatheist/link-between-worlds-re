// Our side of startup_resload.py's operations (the resource root's load and the factory loader), run from
// startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_RESLOAD_OPS_H
#define ALBW_TESTS_OBJECTS_RESLOAD_OPS_H

#include <cstdint>
#include <string>

namespace objtest {

// Runs the operation `text` when it is one of startup_resload.py's: returns true, with its answer and the blocks it
// made (block_image.h's line, empty when it made none).
bool resloadOp(const std::string& text, std::string& answer, std::string& blocks);
// The original's address of a boot record the test made (startup_resload.py's REC), or 0 for anything else.
uint32_t resloadRecordAddress(const void* record);

}  // namespace objtest

#endif
