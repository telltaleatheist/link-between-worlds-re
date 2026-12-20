// The vertex and index tables of sead's primitive renderer's meshes (docs/render-task.md, "The primitive renderer's
// meshes"): a quad, a cube, a circle, a sphere and a cylinder, each as vertices and the indices of its triangles. The
// binary has no type names: the names are sead's (its PrimitiveRendererUtil), taken because the renderer is sead's.
#ifndef ALBW_GAME_GRAPHICS_PRIMITIVE_UTIL_H
#define ALBW_GAME_GRAPHICS_PRIMITIVE_UTIL_H

#include <cstdint>

namespace sead {
namespace PrimitiveRendererUtil {

// A vertex (0x24 bytes): its position, texture coordinates and color, of which the meshes keep the color's first value
// (the shader's ColorRate).
struct Vertex {
    // 0x00499094: the color (0, 0, 0, 1), from the two words at 0x006A8B44 and 0x006A8B40 (read-only data); the rest
    // is left.
    Vertex();

    float pos[3];     // +0x00
    float uv[2];      // +0x0C
    float color[4];   // +0x14
};
static_assert(sizeof(Vertex) == 0x24, "the original's vertex");

// 0x004989EC: the quad's 4 vertices (into `vertices`, when given) and its 6 indices (into `indices`, when given), from
// a table made on the first call (sQuad).
void setQuadVertex(Vertex* vertices, uint16_t* indices);
// 0x00498700: the cube's 8 vertices and 36 indices the same way (sCube).
void setCubeVertex(Vertex* vertices, uint16_t* indices);
// 0x004988D4: a circle of `divisions` vertices round the center (the last vertex), and a triangle for each.
void setCircleVertex(Vertex* vertices, uint16_t* indices, int32_t divisions);
// 0x00498B18: a sphere of `stacks` rings of `slices` vertices (every other ring turned by half a slice) and its two
// poles (the last two), with the triangles between them: 6 * slices * stacks indices.
void setSphereVertex(Vertex* vertices, uint16_t* indices, int32_t slices, int32_t stacks);
// 0x00498E5C: a cylinder of two circles of `divisions` vertices, each with its center after it, and its sides:
// 12 * divisions indices.
void setCylinderVertex(Vertex* vertices, uint16_t* indices, int32_t divisions);

// The tables the first calls make, each with its guard word (set by the C library's 0x00100174 as the table is
// made, never set back).
extern uint32_t sQuadGuard;     // 0x0070BD28
extern uint32_t sCubeGuard;     // 0x0070BD2C
extern Vertex sQuad[4];         // 0x0074F8B8
extern Vertex sCube[8];         // 0x0074F948

}  // namespace PrimitiveRendererUtil
}  // namespace sead

#endif
