// Our side of startup_effect.py's operations (the effect system and its per-frame work), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_OPS_H
#define ALBW_TESTS_OBJECTS_EFFECT_OPS_H

#include <string>
#include <vector>

#include "game/effect/effect_system.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"

namespace objtest {

// Runs the operation `text` when it is one of startup_effect.py's: returns true, with its answer, the blocks line and
// the heaps whose trees the state lists; calls the original logs go in `calls`. `fw` is the framework main made.
bool effectOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls,
              std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The effect system 'esys' made.
albw::effect::EffectSystem* effectSystem();

}  // namespace objtest

#endif
