// The CPU renderer: one model drawn end to end through our references, headless, no GPU. It is the exact picture a GPU renderer must match.
//
//   vertex stage   the mesh's vertices are read (bch_model), the pose gives each bone's skin matrix (bch_anim), and the mesh's own vertex shader
//                  runs in the interpreter (shader) with uniforms filled the way the game's draw code fills them (docs/cpu-render.md lists each
//                  uniform, its source and every stand-in);
//   rasterizer     clipping, viewport, fill rule, depth, perspective-correct varyings (raster.h);
//   fragment stage the material's textures sampled with its wrap and filter, fragment lighting (lighting), the combiner (combiner);
//   output merger  alpha test, stencil test, depth test and write, blend, write mask.
// Output is an RGBA image and a depth image of any size. No game byte lives in this code: the player's own files are passed in.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "../../assets/bch_anim.h"
#include "../../assets/bch_material.h"
#include "../../assets/bch_model.h"
#include "../combiner/combiner.h"
#include "../lighting/lighting.h"
#include "../shader/shader.h"
#include "raster.h"

namespace albw_gfx {
namespace cpu {

// ---- textures --------------------------------------------------------------------------------------------------------------------------

struct Texture {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;       // as texture.h decodes: row 0 first (the stored first row), R G B A
    bool valid() const { return width > 0 && height > 0 && rgba.size() >= (size_t)width * height * 4; }
};

// Wrap modes as the sampler registers number them: 0 clamp to edge, 1 clamp to border, 2 repeat, 3 mirrored repeat; 4 acts as 0 for a negative
// coordinate like repeat, 5 as a border only beyond the far edge, 6 and 7 as repeat (the rules are Azahar's, docs/cpu-render.md).
struct SamplerState {
    uint8_t wrap_s = 2, wrap_t = 2;
    bool linear = true;              // magnification filter; minification is not modeled (level 0 only)
    Rgba border;
};

// u and v are the texture coordinates (v = 0 is the stored last row: the picture's bottom). Nearest: the texel at floor(u * width), floor(v * height);
// linear: the four texels around the point, each tap wrapped on its own, weighted by the fractions, the sum rounded.
Rgba sample_texture(const Texture& t, const SamplerState& s, float u, float v);

// ---- the framebuffer and the output merger -------------------------------------------------------------------------------------

struct Framebuffer {
    int width = 0, height = 0;
    std::vector<Rgba> color;
    std::vector<uint32_t> depth;     // 24 bits, 0 to 0xFFFFFF
    std::vector<uint8_t> stencil;
    void init(int w, int h, Rgba clear_color, uint32_t clear_depth);
    // The picture with row 0 at the top (the window's row 0 is the bottom).
    std::vector<uint8_t> to_rgba_top_down() const;
    // The depth as one byte a pixel, top down, 255 the largest stored depth.
    std::vector<uint8_t> depth_top_down() const;
};

enum Compare : uint8_t { kNever = 0, kAlways, kEqual, kNotEqual, kLess, kLessEqual, kGreater, kGreaterEqual };
bool compare_test(uint8_t func, int a, int b);     // a func b

struct MergerState {
    bool alpha_test = false;
    uint8_t alpha_func = kAlways, alpha_ref = 0;
    bool stencil_test = false;
    uint8_t stencil_func = kAlways, stencil_ref = 0, stencil_mask = 0xFF, stencil_write_mask = 0xFF;
    uint8_t stencil_fail = 0, stencil_zfail = 0, stencil_zpass = 0;       // 0 keep 1 zero 2 replace 3 incr 4 decr 5 invert 6 incr wrap 7 decr wrap
    bool depth_test = true;
    uint8_t depth_func = kLess;
    bool depth_write = true;
    uint8_t color_write_mask = 0xF;   // bit 0 red, 1 green, 2 blue, 3 alpha
    bool blend = false;
    uint8_t eq_rgb = 0, eq_alpha = 0;                 // 0 add 1 subtract 2 reverse subtract 3 min 4 max
    uint8_t src_rgb = 1, dst_rgb = 0, src_alpha = 1, dst_alpha = 0;   // 0 zero 1 one 2 src color 3 1-src color 4 dst color 5 1-dst color 6 src alpha
                                                                    // 7 1-src alpha 8 dst alpha 9 1-dst alpha 10 const color 11 1-const color
                                                                    // 12 const alpha 13 1-const alpha 14 src alpha saturate
    Rgba blend_color;
};

// Alpha test, stencil test, depth test and write, blend and the write mask, in the hardware's order (docs/cpu-render.md).
void merge_fragment(const MergerState& m, Framebuffer& fb, int x, int y, uint32_t depth24, Rgba color);

// ---- the fragment stage ---------------------------------------------------------------------------------------------------------

struct FragmentState {
    CombinerConfig combiner;
    bool fragment_lighting = false;
    LightingConfig lighting;
    const LightingLuts* luts = nullptr;
    const Texture* texture[3] = {nullptr, nullptr, nullptr};
    SamplerState sampler[3];
    bool texture_enabled[3] = {false, false, false};
    bool texture2_uses_coord1 = false;
    MergerState merger;
};

// Shades one rasterized fragment: samples, lights, combines and returns the color (before the merger).
Rgba shade_fragment(const FragmentState& st, const Fragment& f);

// ---- the vertex stage and the draw ----------------------------------------------------------------------------------------------

struct Camera {
    float view[12];       // world to view, 3x4 row-major
    float proj[16];       // view to clip, 4x4 row-major (PICA clip space: z from -w to 0)
};

// A perspective camera looking from `eye` at `target`, y up, vertical field of view in radians, depth range near..far, aspect = width / height.
// Right-handed view space looking down -z; clip z/w is -1 at the near plane and 0 at the far plane (citro3d's Mtx_Persp). Not the game's
// projection (docs/cpu-render.md: the game's includes the screen's quarter turn).
Camera make_camera(const float eye[3], const float target[3], float fov_y, float aspect, float znear, float zfar);

struct DrawStats {
    RasterStats raster;
    int vertices = 0, shader_failures = 0, triangles = 0;
    long fragments_shaded = 0;
    std::string first_error;
};

// The things a draw takes that are the same for every mesh of a model.
struct DrawContext {
    const uint8_t* file = nullptr;      // the bytes of the model's file (vertex and index data live there)
    size_t file_size = 0;
    const albw_assets::Model* model = nullptr;
    const albw_assets::Pose* pose = nullptr;     // null: every bone at its bind pose is not computed, the skin matrices are identity
    const Camera* camera = nullptr;
    const std::map<std::string, Texture>* textures = nullptr;     // by the material's texture name
    const LightingConfig* lighting = nullptr;                      // used for materials with fragment lighting
    const LightingLuts* luts = nullptr;
    Viewport viewport;
    shader::Float24Mode float_mode = shader::Float24Mode::Round;
    uint8_t depth_func_override = 255;  // 255: the material's own
};

// Draws one mesh (every sub-mesh) of the model with `material` through `program`'s entry `entry_index`.
void draw_mesh(const DrawContext& ctx, const albw_assets::Mesh& mesh, const albw_assets::Material& material, const shader::Program& program,
               int entry_index, Framebuffer& fb, DrawStats* stats);

// The uniforms the vertex shader gets for one sub-mesh, so a test can inspect what was set.
void fill_uniforms(const DrawContext& ctx, const albw_assets::Mesh& mesh, const albw_assets::SubMesh& sub, const albw_assets::Material& material,
                   const shader::Entry& entry, shader::Uniforms* u);

// The UV set (0 to 2) the material's texture unit `n` reads, or -1 when the mesh has none.
int uv_set_of_unit(const albw_assets::Mesh& mesh, const albw_assets::Material& mat, int n);

// Maps one shader's outputs (by the entry's output table) to a ClipVertex.
ClipVertex vertex_from_outputs(const shader::Entry& entry, const shader::Vec4 outputs[shader::kOutputs]);

}  // namespace cpu
}  // namespace albw_gfx
