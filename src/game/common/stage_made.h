// A place coming into being (docs/stages.md, "A place comes into being, ported"): its one call the tests answer.
#ifndef ALBW_GAME_COMMON_STAGE_MADE_H
#define ALBW_GAME_COMMON_STAGE_MADE_H

#include <cstdint>

namespace albw {

class StageObject;

struct StageParts {
    void (*load)(StageObject* stage, int32_t& entrance);   // 0x002761A0: StageObject::load
};
extern StageParts gStageParts;

}  // namespace albw

#endif
