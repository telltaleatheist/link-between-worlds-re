// Our side of the operations of tests/objects/camera_tour.py: the title's camera and the animations it plays.
#ifndef ALBW_TESTS_OBJECTS_CAMERA_TOUR_OPS_H
#define ALBW_TESTS_OBJECTS_CAMERA_TOUR_OPS_H

#include <array>
#include <cstdint>
#include <string>

#include "game/common/file_select.h"

namespace objtest {

// The camera as the original's 0x98 bytes are, but its animation is where the record is in the file's contents, plus 1.
std::array<uint32_t, 0x26> tourWords(const albw::FileSelectCamera& camera);
std::string tourText(const albw::FileSelectCamera& camera);

// Runs `text` when it is one of camera_tour.py's operations; false when it is not.
bool cameraTourOp(const std::string& text, std::string& answer);

}  // namespace objtest

#endif
