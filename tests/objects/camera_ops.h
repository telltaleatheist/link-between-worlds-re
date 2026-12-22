// Our side of the camera area operations of tests/objects/camera_read.py.
#ifndef ALBW_TESTS_OBJECTS_CAMERA_OPS_H
#define ALBW_TESTS_OBJECTS_CAMERA_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

class BlockImage;

// The object at 0x00708974, its areas and what they made.
void cameraAreasImage(BlockImage& img);

// Runs `text` when it is one of camera_read.py's operations; false when it is not.
bool cameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
