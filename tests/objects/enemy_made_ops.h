// Our side of the operation of tests/objects/enemy_made_read.py.
#ifndef ALBW_TESTS_OBJECTS_ENEMY_MADE_OPS_H
#define ALBW_TESTS_OBJECTS_ENEMY_MADE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace albw {
class ActorEffects;
namespace enemies {
class Enemy;
}
}  // namespace albw

namespace objtest {

// Runs `text` when it is enemy_made_read.py's operation; false when it is not.
bool enemyMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The one it made last, until it is destroyed; else null.
albw::enemies::Enemy* madeEnemy();

// What an enemy has past what every actor with a place has, written at `w`, and each part of its.
void enemyImage(BlockImage& img, const BlockImage::Writer& w, const albw::enemies::Enemy& enemy);

// Its effects' two links while something of it runs, each made anew, or none; and what was played since this was last asked.
void linkEffects(bool on);
void linkAlso(albw::ActorEffects& effects);   // the same two links for another's
std::string playedByEnemy();
// The two numbers of the ground that were set in them; and its model's colors with what else of it is said.
std::string groundOfEffects();
std::string enemyModel();

}  // namespace objtest

#endif
