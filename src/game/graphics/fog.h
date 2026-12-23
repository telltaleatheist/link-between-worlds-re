// A place's fog as the GPU has it: how much of a model's own color is left at 128 depths, computed from the fog's record and the
// camera's projection (docs/lighting-setup.md, "Fog"). The binary has no names for these; they are ours.
#ifndef ALBW_GAME_GRAPHICS_FOG_H
#define ALBW_GAME_GRAPHICS_FOG_H

#include <cstdint>

namespace albw {
namespace display {

struct EnvironmentSource;
struct LightBuffers;

// How the fog thickens from its start to its end (the record's +0x28). The player's files have the first two.
enum class FogShape : uint8_t { Straight = 0, Curve = 1, CurveSquared = 2, CurveNoEnd = 3, CurveSquaredNoEnd = 4 };

struct FogRange {
    float start = 0.0f, end = 0.0f;   // distances from the camera
    float density = 0.0f;             // of the curves
};

constexpr int kFogSteps = 128;

// 0x003FBEE8: what is left of a model's color at each depth: depth i is `from` - i / 128, over `to` - `from`, held from -1 to 0, and
// its distance from the camera is found through the inverse of the projection. Answers what comes to the last value on the way to the
// depth after it.
float fogCurve(float out[kFogSteps], uint8_t shape, const float inverse[16], const FogRange& range, float from, float to);

// 0x003CC288: the curve as the GPU's words in an environment's bytes, from +0x08: 11 bits of each value and 13 of what comes to it on
// the way to the next.
void writeFogTable(uint8_t* env, const float curve[kFogSteps], float last);

// 0x00564B90: environment `number` of the light buffers written from a fog's record: its table, color and switches; and the table
// kept for our renderer (`LightBuffers::fogs`).
void writeEnvironment(const EnvironmentSource* source, LightBuffers& buffers, uint32_t number, const float inverse[16]);

}  // namespace display
}  // namespace albw

#endif
