// Our side of the play camera's operations of tests/objects/play_camera_read.py.
#ifndef ALBW_TESTS_OBJECTS_PLAY_CAMERA_OPS_H
#define ALBW_TESTS_OBJECTS_PLAY_CAMERA_OPS_H

#include <cstdint>
#include <string>
#include <vector>

#include "game/common/follow_view.h"
#include "game/common/play_camera.h"
#include "game/sead/heap.h"

namespace objtest {

class BlockImage;

// The camera there is and what it made, and what the top camera set was given.
void playCameraImage(BlockImage& img);

// The view that follows Link and the pose, byte by byte as on the 3DS (0x2D0 and 0x1C of them).
std::vector<uint8_t> followViewBytes(const albw::CameraStates& s, const albw::FollowView& f, const albw::CameraPose& at);

// Runs `text` when it is one of play_camera_read.py's operations; false when it is not.
bool playCameraOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// At a stop after 'pvwatch': the line for it; false before.
bool playCameraStopLine(std::string& answer, std::string& blocks);

}  // namespace objtest

#endif
