// Our side of the verbs of tests/objects/collision_flat.py.
#ifndef ALBW_TESTS_OBJECTS_COLLISION_FLAT_H
#define ALBW_TESTS_OBJECTS_COLLISION_FLAT_H

#include <string>
#include <vector>

#include "game/collision/collider.h"

namespace objtest {

// Runs `verb` when it is one of them; false when it is not. `colliders`: those there are.
bool flatVerb(const std::string& verb, const std::vector<std::string>& w, const std::vector<albw::Collider*>& colliders, std::string& answer);

}  // namespace objtest

#endif
