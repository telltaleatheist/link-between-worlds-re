// Our side of reaction_read.py's operations, the verb 'x' of enemy_made_ops.cpp.
#ifndef ALBW_TESTS_REACTION_OPS_H
#define ALBW_TESTS_REACTION_OPS_H

#include <functional>
#include <string>
#include <vector>

#include "game/enemies/enemy.h"

namespace objtest {

// What the verbs gave back; what was called goes to `log`.
std::string reactionVerb(albw::enemies::Enemy* enemy, const std::vector<std::string>& w,
                         const std::function<void(const std::string&)>& log);
// A blow told to the enemy, written out, while the fakes are in; else nothing.
std::string reactionToldBlow(const albw::enemies::Blow& blow);
// The reactions' parts as the game has them.
void reactionPartsBack();

}  // namespace objtest

#endif
