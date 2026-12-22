// A mesh's material written for the GPU (mesh_draw.h): what of it the mesh before left as it is wanted is not written again.
#include "game/common/not_ported.h"
#include "game/graphics/mesh_draw.h"

namespace albw {
namespace display {

void giveMaterial(MeshDraw&, gpu::CommandCursor&, bool) { notPorted(0x001708A0); }
void giveShader(const MeshDraw&, gpu::CommandCursor&, RenderSingleton&, const float*) { notPorted(0x00170378); }
bool lightChanged(const Object70BB18&, uint32_t) { notPorted(0x0016B658); }
uint16_t giveFog(const MaterialPlace&, gpu::CommandCursor&, const BchMaterialState&, const LightBuffers&, uint16_t) {
    notPorted(0x00565130);
}
void giveLightsNow(const MaterialPlace&, gpu::CommandCursor&, BchMaterialState&, LightBuffers&) { notPorted(0x00565B8C); }
void giveLightTables(const MaterialPlace&, gpu::CommandCursor&, const uint8_t*) { notPorted(0x00565A10); }
void giveInstanceColors(const ModelInstance&, gpu::CommandCursor&, const BchMaterialState&) { notPorted(0x004CF6E0); }
void giveSpotTables(const MaterialPlace&, gpu::CommandCursor&, const BchMaterialState&, const LightBuffers&) {
    notPorted(0x00565904);
}
void giveLightRow(gpu::CommandCursor&, const BchMaterialState&, const LightBuffers&) { notPorted(0x003FC2F8); }
uint32_t* flushColorCommands(uint32_t*) { notPorted(0x003CBAE4); }

}  // namespace display
}  // namespace albw
