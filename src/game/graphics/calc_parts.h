// The functions the render task's calc calls that have no port (docs/render-task.md, "The calc"): the lights' and the
// environments' own steps, an instance's visibility and matrices, its shadow's slot, the camera holder's entries and an
// animator's step. Each is called through a pointer that stops the program at the function's address; the tests
// put their own answers in their place, so that the code after each call runs.
#ifndef ALBW_GAME_GRAPHICS_CALC_PARTS_H
#define ALBW_GAME_GRAPHICS_CALC_PARTS_H

#include <cstdint>

namespace albw {

struct Object70BB18Entry;

namespace display {

class AssetSingleton;
class Holder2330F8;
class LightCtrl;
class ModelAnimator;
class ModelInstance;
struct Entry50450C;
struct EnvironmentSource;
struct LightBuffers;
struct LightList;

struct CalcParts {
    void (*environments)(AssetSingleton* assets, int32_t one);   // 0x00273210
    void (*stepLight)(LightCtrl* light);                         // 0x0026F910
    void (*stepLightEntry)(Object70BB18Entry* entry);            // 0x001B74C0
    // 0x0026FB60: whether the light gave row `row` its number `place`.
    bool (*addLight)(LightCtrl* light, LightBuffers& buffers, uint16_t row, uint16_t place, const float left[12],
                     const float right[12]);
    // 0x00270D04: a list's lights given to row `row` from number `place` on.
    void (*addLights)(LightList* list, int32_t row, uint32_t place, LightBuffers& buffers, const float center[3],
                      const float left[12], const float right[12], int32_t ownColor);
    bool (*updateInstance)(ModelInstance* instance, uint32_t frame);   // 0x004CEF4C
    void (*instanceMatrices)(ModelInstance* instance, const float view[12], const float inverse[12], int32_t whole);   // 0x004D033C
    void (*shadowStillA)(Holder2330F8* holder, ModelInstance* instance, int32_t slot);    // 0x002330A4
    void (*shadowMovedA)(Holder2330F8* holder, ModelInstance* instance, int32_t slot);    // 0x002331F0
    void (*shadowStillB)(Holder2330F8* holder, ModelInstance* instance, int32_t slot);    // 0x002333F4
    void (*shadowMovedB)(Holder2330F8* holder, ModelInstance* instance, int32_t slot);    // 0x00233450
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

}  // namespace display
}  // namespace albw

#endif
