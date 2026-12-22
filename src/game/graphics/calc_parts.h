// The functions the render task's calc calls that have no port (docs/render-task.md, "The calc"): an instance's pose, the
// camera holder's entries and an animator's step. Each is called
// through a pointer that stops the program at the function's address; the tests put their own answers in their place, so
// that the code after each call runs.
#ifndef ALBW_GAME_GRAPHICS_CALC_PARTS_H
#define ALBW_GAME_GRAPHICS_CALC_PARTS_H

#include <cstdint>

namespace albw {

namespace display {

class ModelAnimator;
class ModelInstance;
struct Entry50450C;
struct EnvironmentSource;
struct LightBuffers;

struct CalcParts {
    void (*placeInstance)(ModelInstance* instance);                                       // 0x004CEAF0
    void (*stepEntry)(Entry50450C* entry);                                                // 0x00504804
    // 0x00564B90: environment `number` of the light buffers written from `source`.
    void (*writeEnvironment)(EnvironmentSource* source, LightBuffers* buffers, uint32_t number, const float inverse[16]);
    void (*stepAnimator)(ModelAnimator* animator);                                        // 0x00169A80
    void (*applyAnimator)(ModelAnimator* animator, ModelInstance* instance, int32_t zero);   // 0x00168E9C
};
extern CalcParts gCalcParts;

// How much of the way left to go a count of `frames` steps, each `step` of the whole, takes at step `count`, as three
// of the calc's functions have it inline: 0 with no steps, all of it at the last and at most all of it.
float fadeShare(uint32_t count, uint32_t frames, float step);

// 0x0049C154: the color `share` of the way from `a` to `b` (held to 0 to 1, a NaN kept), each of the four parts.
void mixColors(float out[4], const float a[4], const float b[4], float share);

}  // namespace display
}  // namespace albw

#endif
