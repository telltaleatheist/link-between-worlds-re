// Our side of the operation of tests/objects/link_made_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_MADE_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_MADE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace albw::player {
class Player;
}

namespace objtest {

// Runs `text` when it is link_made_read.py's operation; false when it is not.
bool linkMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// What Link has past what every actor with a place has, written at `w`, and each part of his.
void linkImage(BlockImage& img, const BlockImage::Writer& w, const albw::player::Player& player);

}  // namespace objtest

#endif
