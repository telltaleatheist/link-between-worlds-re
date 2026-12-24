// Our side of the operation of tests/objects/enemy_made_read.py.
#ifndef ALBW_TESTS_OBJECTS_ENEMY_MADE_OPS_H
#define ALBW_TESTS_OBJECTS_ENEMY_MADE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace albw::enemies {
class Enemy;
}

namespace objtest {

// Runs `text` when it is enemy_made_read.py's operation; false when it is not.
bool enemyMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// What an enemy has past what every actor with a place has, written at `w`, and each part of its.
void enemyImage(BlockImage& img, const BlockImage::Writer& w, const albw::enemies::Enemy& enemy);

}  // namespace objtest

#endif
