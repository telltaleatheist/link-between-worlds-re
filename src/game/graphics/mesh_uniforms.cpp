// What a material's state gives the shader for itself (mesh_draw.h): its colors, its texture matrices and its lights' colors.
#include "game/common/not_ported.h"
#include "game/graphics/mesh_draw.h"

namespace albw {
namespace display {

void giveUniforms(const MaterialPlace&, gpu::CommandCursor&, BchMaterialState&, LightBuffers&) { notPorted(0x00565204); }
uint32_t* rowCommands(uint32_t*, uint8_t, const float*, uint32_t) { notPorted(0x003CBE84); }
void giveLightColors(const MaterialPlace&, gpu::CommandCursor&, LightBuffers&, const BchMaterialState&) { notPorted(0x00565D80); }
uint32_t* lightColorCommands(const uint8_t*, uint32_t*) { notPorted(0x00562A88); }
bool makeTextureMatrices(BchMaterialState&, const LightBuffers&) { notPorted(0x003FA8AC); }

}  // namespace display
}  // namespace albw
