// Our side of the verbs of tests/objects/collision_hits.py.
#ifndef ALBW_TESTS_OBJECTS_COLLISION_HITS_H
#define ALBW_TESTS_OBJECTS_COLLISION_HITS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/collision/collider.h"

namespace objtest {

// Runs `verb` when it is one of them; false when it is not. `colliders`: those there are, which lend their plain shapes.
bool hitVerb(const std::string& verb, const std::vector<std::string>& w, const std::vector<albw::Collider*>& colliders, std::string& answer);

// The places in their lists of the targets its verbs made, for another module's image of those lists.
void nameTargets(BlockImage& img);

}  // namespace objtest

#endif
