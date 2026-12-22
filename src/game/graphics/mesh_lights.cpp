// A material's lights written for the GPU (mesh_draw.h; docs/lighting-setup.md).
#include "game/common/not_ported.h"
#include "game/graphics/mesh_draw.h"

namespace albw {
namespace display {

void colorLights(const MaterialPlace&, LightBuffers&, const BchMaterialState&) { notPorted(0x00564DA0); }
uint32_t* lightingCommands(const uint8_t*, uint32_t*, bool) { notPorted(0x005626C0); }
uint32_t* lightsCommands(const uint8_t*, uint32_t*) { notPorted(0x00562930); }
uint32_t* lightCommands(const uint8_t*, uint32_t*) { notPorted(0x00562978); }
uint32_t* depthOffsetCommands(const LightBuffers&, uint32_t*, float) { notPorted(0x0056497C); }
void giveLights(const MaterialPlace&, gpu::CommandCursor&, BchMaterialState&, LightBuffers&) { notPorted(0x005655D0); }
void giveKeptLights(const MaterialPlace&, gpu::CommandCursor&, const BchMaterialState&, const LightBuffers&) {
    notPorted(0x00564C14);
}

}  // namespace display
}  // namespace albw
