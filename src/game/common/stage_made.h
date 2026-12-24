// A place coming into being (docs/stages.md, "A place comes into being, ported"): what that calls that is not ported.
#ifndef ALBW_GAME_COMMON_STAGE_MADE_H
#define ALBW_GAME_COMMON_STAGE_MADE_H

#include <cstdint>

namespace albw {

class StageObject;

// Those not ported stop at their address. The tests put their own answers in their place.
struct StageParts {
    // 0x002761A0: the place's file read into the stage object just made, each thing moved by the map's `origin`, and the room of
    // the entrance numbered `entrance` entered. One that is not there becomes the first there is; below 0 there is none.
    void (*load)(StageObject* stage, int32_t& entrance);
};
extern StageParts gStageParts;

}  // namespace albw

#endif
