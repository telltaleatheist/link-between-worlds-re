// A mesh put on the screen (docs/bch.md, "A mesh's drawing"): what a mesh of a model instance writes into the GPU's
// commands, its material (its shader, lights, colors and textures) and then its shape (its place or its bones, and its
// triangles). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_MESH_DRAW_H
#define ALBW_GAME_GRAPHICS_MESH_DRAW_H

#include <cstdint>

#include "game/graphics/bch_file.h"
#include "game/graphics/model_instance.h"
#include "game/sead/disposer.h"
#include "game/sdk/h3d_model.h"

namespace albw {

struct Object70BB18;

namespace gpu {
struct CommandCursor;
}

namespace display {

struct LightBuffers;
class RenderSingleton;

// What is attached to a mesh is given this when the mesh's material is written (8 bytes on 0x001708A0's stack).
struct MeshDrawing {
    gpu::CommandCursor* cursor;   // +0x00
    BchMaterialState* state;      // +0x04: the mesh's material's
};

// A texture that takes the place of a material's own on one of its units, attached to a mesh (0x44 bytes, vtable 0x006E16C8). The
// four that make one have its constructor inline: they set the texture and the unit, and attach it (0x004CE68C).
struct MeshTexture : sead::IDisposer, MeshAttachment {
    explicit MeshTexture(uint32_t address3ds) : IDisposer(address3ds) { onDraw = &call; }
    MeshTexture(const MeshTexture&) = delete;
    MeshTexture& operator=(const MeshTexture&) = delete;
    virtual void drawn(MeshDrawing& drawing);   // 0x00330018, its slot +0x08: the texture's list for the unit called
    sead::Delegate1<MeshTexture, MeshDrawing&> call{this, &MeshTexture::drawn};   // +0x24
    BchWordFrom texture;                                                         // +0x3C: the texture's record, or none
    uint32_t unit = 0;                                                           // +0x40
};

// The state of a mesh's material (0x154 bytes): its instance's, by the number at the start of the mesh's record.
BchMaterialState& materialState(const MeshDraw& mesh, uint32_t faultAt);

// A material as its writers read it: the entry (0x2C bytes) in its file.
struct MaterialPlace {
    const H3dResource& file;
    BchRef at;
};

// 0x003CC090 on a list named in a file: its address at `at`, its words after it. Nothing with no list.
void callListAt(const H3dResource& h, BchRef at, gpu::CommandCursor& cursor, uint32_t faultAt);
// The list of unit `unit`'s texture as the state has it (+0x13C + 8 * unit), which may be one of the game's own, in no file.
void callTextureList(const BchMaterialState& state, int unit, gpu::CommandCursor& cursor, uint32_t faultAt);
// A matrix given to the shader from the register `slot` names (0x40 bytes: its last word is left as it was); inline in many.
void giveMatrix(gpu::CommandCursor& cursor, const UniformSlot& slot, const float m[12], uint32_t pc);

// The material (mesh_material.cpp).

// 0x001708A0: the material of `mesh`, but for what the mesh drawn before it (the render singleton's +0x1C) left as it is wanted:
// its shader (with `shader`), its lights and its uniforms; then what is attached to the mesh.
void giveMaterial(MeshDraw& mesh, gpu::CommandCursor& cursor, bool shader);
// 0x00170378: the shader, when it isn't the one in use (+0x14 to +0x1A of `render`), and the view it reads.
void giveShader(const MaterialPlace& material, const UniformRecord& uniforms, gpu::CommandCursor& cursor, RenderSingleton& render,
                const float* view);
// 0x0016B658: whether light `number`'s row was filled anew.
bool lightChanged(const Object70BB18& lights, uint32_t number);
// 0x00565130: the fog of the material's environment, whole or, when `last` is its number already, its switch alone. Its number.
//
uint16_t giveFog(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state,
                 const LightBuffers& lights, uint16_t last);
// 0x00565B8C: the material's lights written there and then, for an instance with bit 13 of its flags.
void giveLightsNow(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers& lights);
// 0x00565A10: the material's lighting tables. `light` is the lighting state of the light's row (+0x04).
void giveLightTables(const MaterialPlace& material, gpu::CommandCursor& cursor, const uint8_t* light);
// 0x004CF6E0: the instance's own two colors (+0x150).
void giveInstanceColors(const ModelInstance& instance, gpu::CommandCursor& cursor, const BchMaterialState& state);
// 0x00565904: the tables of the row's eight lights, for their cones and their distances.
void giveSpotTables(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state,
                    const LightBuffers& lights);
// 0x003FC2F8: the row's commands in the lights' table called.
void giveLightRow(gpu::CommandCursor& cursor, const BchMaterialState& state, const LightBuffers& lights);
// 0x0070BB6C: the bits of an instance's flags that have its meshes mark the stencil. Nothing found writes it.
extern uint32_t gMarkFlags;
// 0x003CBAE4: four words, the GPU's stored colors and depths let go of.
uint32_t* flushColorCommands(uint32_t* out);

// The material's lights (mesh_lights.cpp).

// 0x00564DA0: the row's lights' colors, each times the material's, and what lights the scene where no light reaches.
void colorLights(const MaterialPlace& material, LightBuffers& lights, const BchMaterialState& state);
// 0x005626C0: the lighting state's own registers, after the lights turned on with `head`; the end.
uint32_t* lightingCommands(const uint8_t* light, uint32_t* out, bool head);
// 0x00562930: each of its lights in use (0x00562978), and one of them; the end.
uint32_t* lightsCommands(const uint8_t* light, uint32_t* out);
uint32_t* lightCommands(const uint8_t* part, uint32_t* out);
// 0x0056497C: how far the material is moved in depth, by the depth buffer's format (`lights` +0x50); the end.
uint32_t* depthOffsetCommands(const LightBuffers& lights, uint32_t* out, float offset);
// 0x005655D0: the material's lights, written into its state's work array and called, or that called again.
void giveLights(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers& lights);
// 0x00564C14: the ones its state's work array holds.
void giveKeptLights(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state,
                    const LightBuffers& lights);

// The material's uniforms (mesh_uniforms.cpp).

// 0x00565204: the state's colors, texture matrices and light colors, those that changed (docs/bch.md, "What a material gives the
// shader"). `lights` is null before a layer is chosen, and read only for a lit material or a texture placed by a camera.
void giveUniforms(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers* lights);
// 0x003CBE84: `rows` rows of floats from the shader's register `first`, at least one; the end.
uint32_t* rowCommands(uint32_t* out, uint8_t first, const float* values, uint32_t rows);
// 0x00565D80: the row's lights' colors times the material's, for the lights that are on, and the light around it, which stays in the row.
void giveLightColors(const MaterialPlace& material, gpu::CommandCursor& cursor, LightBuffers& lights,
                     const BchMaterialState& state);
// 0x00562A88: one light's four colors; the end.
uint32_t* lightColorCommands(const uint8_t* part, uint32_t* out);
// 0x003FA8AC: the state's texture matrices made again where they changed; whether any did. How a texture is moved, turned and scaled is
// texcoord_matrix's (game/engine/texcoord_math.h).
bool makeTextureMatrices(BchMaterialState& state, const LightBuffers* lights);

// The shape (mesh_draw.cpp). Each calls the mesh's opening commands first and its closing ones last (its record's +0x08 and
// +0x18), and stands between them what its kind of mesh needs.

// 0x005681C0: a mesh with no bones, whole: its first group's triangles.
void drawWhole(const H3dResource& h, BchRef mesh, gpu::CommandCursor& cursor);
// 0x005683D0: a mesh with bones, whole: for each group its bones' matrices, then its triangles. A smooth group's are from the
// pose the model was made in (each vertex follows several bones); a rigid one's, and the one of a group that is neither, are the
// skeleton's own.
void drawPosed(const MeshDraw& mesh, gpu::CommandCursor& cursor);
// 0x00568798: a mesh with no bones, only its segments the camera sees (`runs`; docs/bch.md, "A model's culling trees").
void drawSeen(const MeshDraw& mesh, gpu::CommandCursor& cursor, const H3dRuns* runs);
// 0x00568224: the same of a mesh with bones, placed by its culling tree's bone.
void drawSeenPosed(const MeshDraw& mesh, gpu::CommandCursor& cursor, const H3dRuns* runs);

}  // namespace display
}  // namespace albw

#endif
