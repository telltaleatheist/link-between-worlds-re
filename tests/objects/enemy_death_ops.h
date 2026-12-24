// Our side of startup_enemy_death.py's ops: an enemy dies and leaves something.
#ifndef ALBW_TESTS_OBJECTS_ENEMY_DEATH_OPS_H
#define ALBW_TESTS_OBJECTS_ENEMY_DEATH_OPS_H

#include <string>

namespace objtest {

bool enemyDeathOp(const std::string& text, std::string& answer);

}  // namespace objtest

#endif
