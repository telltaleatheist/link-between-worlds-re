#include "cpu_render.h"

#include "../../../game/engine/texcoord_math.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace albw_gfx {
namespace cpu {

using namespace albw_assets;

// ---- textures --------------------------------------------------------------------------------------------------------------------------

namespace {

int posmod(int a, int m) { int r = a % m; return r < 0 ? r + m : r; }

int wrap_coord(uint8_t mode, int val, int size) {
    switch (mode) {
        case 4:
            if (val < 0) return posmod(val, size);
            // fall through: a coordinate at or past the far edge clamps like mode 0
        case 0:
        default: return std::min(std::max(val, 0), size - 1);
        case 1: return std::min(std::max(val, 0), size - 1);        // the border case is decided before this is called
        case 5: case 6: case 7: case 2: return posmod(val, size);
        case 3: {
            int c = posmod(val, 2 * size);
            return c >= size ? 2 * size - 1 - c : c;
        }
    }
}

// True when mode `mode` reads the border color for the integer coordinate `val` of a texture `size` wide.
bool use_border(uint8_t mode, int val, int size) {
    if (mode == 1) return val < 0 || val >= size;
    if (mode == 5) return val >= size;
    return false;
}

Rgba texel_at(const Texture& t, const SamplerState& s, int x, int y) {
    if (use_border(s.wrap_s, x, t.width) || use_border(s.wrap_t, y, t.height)) return s.border;
    const int xs = wrap_coord(s.wrap_s, x, t.width);
    const int ys = wrap_coord(s.wrap_t, y, t.height);
    const int row = t.height - 1 - ys;                     // v = 0 is the last stored row
    const uint8_t* p = &t.rgba[((size_t)row * t.width + xs) * 4];
    Rgba c;
    c.r = p[0]; c.g = p[1]; c.b = p[2]; c.a = p[3];
    return c;
}

uint8_t round_u8(double v) { return (uint8_t)std::min(255.0, std::max(0.0, std::floor(v + 0.5))); }

}  // namespace

Rgba sample_texture(const Texture& t, const SamplerState& s, float u, float v) {
    if (!t.valid()) return Rgba();
    if (!s.linear) {
        const int x = (int)std::floor((double)u * t.width), y = (int)std::floor((double)v * t.height);
        return texel_at(t, s, x, y);
    }
    const double fx = (double)u * t.width - 0.5, fy = (double)v * t.height - 0.5;
    const int x0 = (int)std::floor(fx), y0 = (int)std::floor(fy);
    const double wx = fx - x0, wy = fy - y0;
    const Rgba c00 = texel_at(t, s, x0, y0), c10 = texel_at(t, s, x0 + 1, y0), c01 = texel_at(t, s, x0, y0 + 1), c11 = texel_at(t, s, x0 + 1, y0 + 1);
    auto mix = [&](uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
        return round_u8((a * (1 - wx) + b * wx) * (1 - wy) + (c * (1 - wx) + d * wx) * wy);
    };
    Rgba o;
    o.r = mix(c00.r, c10.r, c01.r, c11.r);
    o.g = mix(c00.g, c10.g, c01.g, c11.g);
    o.b = mix(c00.b, c10.b, c01.b, c11.b);
    o.a = mix(c00.a, c10.a, c01.a, c11.a);
    return o;
}

// ---- framebuffer and merger ------------------------------------------------------------------------------------------------------------

void Framebuffer::init(int w, int h, Rgba clear_color, uint32_t clear_depth) {
    width = w;
    height = h;
    color.assign((size_t)w * h, clear_color);
    depth.assign((size_t)w * h, clear_depth);
    stencil.assign((size_t)w * h, 0);
}

std::vector<uint8_t> Framebuffer::to_rgba_top_down() const {
    std::vector<uint8_t> out((size_t)width * height * 4);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const Rgba& c = color[(size_t)(height - 1 - y) * width + x];
            uint8_t* p = &out[((size_t)y * width + x) * 4];
            p[0] = c.r; p[1] = c.g; p[2] = c.b; p[3] = c.a;
        }
    return out;
}

std::vector<uint8_t> Framebuffer::depth_top_down() const {
    std::vector<uint8_t> out((size_t)width * height);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) out[(size_t)y * width + x] = (uint8_t)(depth[(size_t)(height - 1 - y) * width + x] >> 16);
    return out;
}

bool compare_test(uint8_t func, int a, int b) {
    switch (func) {
        case kNever: return false;
        case kAlways: return true;
        case kEqual: return a == b;
        case kNotEqual: return a != b;
        case kLess: return a < b;
        case kLessEqual: return a <= b;
        case kGreater: return a > b;
        case kGreaterEqual: return a >= b;
        default: return true;
    }
}

namespace {

uint8_t stencil_apply(uint8_t op, uint8_t cur, uint8_t ref) {
    switch (op) {
        case 0: return cur;
        case 1: return 0;
        case 2: return ref;
        case 3: return cur == 255 ? 255 : (uint8_t)(cur + 1);
        case 4: return cur == 0 ? 0 : (uint8_t)(cur - 1);
        case 5: return (uint8_t)~cur;
        case 6: return (uint8_t)(cur + 1);
        case 7: return (uint8_t)(cur - 1);
        default: return cur;
    }
}

int blend_factor(uint8_t f, int channel, const Rgba& src, const Rgba& dst, const Rgba& konst) {
    auto ch = [&](const Rgba& c) { return channel == 0 ? c.r : channel == 1 ? c.g : channel == 2 ? c.b : c.a; };
    switch (f) {
        case 0: return 0;
        case 1: return 255;
        case 2: return ch(src);
        case 3: return 255 - ch(src);
        case 4: return ch(dst);
        case 5: return 255 - ch(dst);
        case 6: return src.a;
        case 7: return 255 - src.a;
        case 8: return dst.a;
        case 9: return 255 - dst.a;
        case 10: return ch(konst);
        case 11: return 255 - ch(konst);
        case 12: return konst.a;
        case 13: return 255 - konst.a;
        case 14: return channel == 3 ? 255 : std::min<int>(src.a, 255 - dst.a);
        default: return 255;
    }
}

int blend_channel(uint8_t eq, int s, int sf, int d, int df) {
    switch (eq) {
        case 0: return std::min(255, (s * sf + d * df) / 255);
        case 1: return std::max(0, (s * sf - d * df) / 255);
        case 2: return std::max(0, (d * df - s * sf) / 255);
        case 3: return std::min(s, d);
        case 4: return std::max(s, d);
        default: return std::min(255, (s * sf + d * df) / 255);
    }
}

}  // namespace

void merge_fragment(const MergerState& m, Framebuffer& fb, int x, int y, uint32_t depth24, Rgba color) {
    if (x < 0 || y < 0 || x >= fb.width || y >= fb.height) return;
    const size_t i = (size_t)y * fb.width + x;
    if (m.alpha_test && !compare_test(m.alpha_func, color.a, m.alpha_ref)) return;
    uint8_t& st = fb.stencil[i];
    if (m.stencil_test) {
        const bool pass = compare_test(m.stencil_func, m.stencil_ref & m.stencil_mask, st & m.stencil_mask);
        // the comparison is "reference func buffer": a less test passes when the reference is less than the stored value
        if (!pass) {
            st = (uint8_t)((st & ~m.stencil_write_mask) | (stencil_apply(m.stencil_fail, st, m.stencil_ref) & m.stencil_write_mask));
            return;
        }
    }
    const bool zpass = !m.depth_test || compare_test(m.depth_func, (int)depth24, (int)fb.depth[i]);
    if (m.stencil_test) {
        const uint8_t op = zpass ? m.stencil_zpass : m.stencil_zfail;
        st = (uint8_t)((st & ~m.stencil_write_mask) | (stencil_apply(op, st, m.stencil_ref) & m.stencil_write_mask));
    }
    if (!zpass) return;
    if (m.depth_test && m.depth_write) fb.depth[i] = depth24;
    Rgba out = color;
    const Rgba dst = fb.color[i];
    if (m.blend) {
        int s[4] = {color.r, color.g, color.b, color.a}, d[4] = {dst.r, dst.g, dst.b, dst.a}, r[4];
        for (int c = 0; c < 4; c++) {
            const bool alpha = c == 3;
            const int sf = blend_factor(alpha ? m.src_alpha : m.src_rgb, c, color, dst, m.blend_color);
            const int df = blend_factor(alpha ? m.dst_alpha : m.dst_rgb, c, color, dst, m.blend_color);
            r[c] = blend_channel(alpha ? m.eq_alpha : m.eq_rgb, s[c], sf, d[c], df);
        }
        out.r = (uint8_t)r[0]; out.g = (uint8_t)r[1]; out.b = (uint8_t)r[2]; out.a = (uint8_t)r[3];
    }
    Rgba& dest = fb.color[i];
    if (m.color_write_mask & 1) dest.r = out.r;
    if (m.color_write_mask & 2) dest.g = out.g;
    if (m.color_write_mask & 4) dest.b = out.b;
    if (m.color_write_mask & 8) dest.a = out.a;
}

// ---- the fragment stage --------------------------------------------------------------------------------------------------------------

namespace {

Rgba to_rgba(const float* c) {
    auto q = [](float x) { return round_u8((double)x * 255.0); };
    Rgba o;
    o.r = q(c[0]); o.g = q(c[1]); o.b = q(c[2]); o.a = q(c[3]);
    return o;
}

}  // namespace

Rgba shade_fragment(const FragmentState& st, const Fragment& f) {
    CombinerInputs in;
    in.primary = to_rgba(&f.attr[kVarColor]);
    Rgba tex[4];
    for (int u = 0; u < 3; u++) {
        if (!st.texture_enabled[u] || !st.texture[u]) continue;
        const int base = u == 0 ? kVarTc0 : u == 1 ? kVarTc1 : (st.texture2_uses_coord1 ? kVarTc1 : kVarTc2);
        tex[u] = sample_texture(*st.texture[u], st.sampler[u], f.attr[base], f.attr[base + 1]);
    }
    for (int u = 0; u < 4; u++) in.texture[u] = tex[u];
    if (st.fragment_lighting && st.luts) {
        albw_gfx::Fragment lf;
        float q[4];
        float len = 0;
        for (int k = 0; k < 4; k++) { q[k] = f.attr[kVarQuat + k]; len += q[k] * q[k]; }
        len = std::sqrt(len);
        for (int k = 0; k < 4; k++) lf.quaternion[k] = len > 0 ? q[k] / len : (k == 3 ? 1.0f : 0.0f);
        lf.view.x = f.attr[kVarView]; lf.view.y = f.attr[kVarView + 1]; lf.view.z = f.attr[kVarView + 2];
        for (int u = 0; u < 4; u++) lf.texture[u] = tex[u];
        const LightingResult r = light(st.lighting, *st.luts, lf);
        in.fragment_primary = r.primary;
        in.fragment_secondary = r.secondary;
    }
    return combine(st.combiner, in);
}

// ---- the camera ---------------------------------------------------------------------------------------------------------------------

Camera make_camera(const float eye[3], const float target[3], float fov_y, float aspect, float znear, float zfar) {
    auto sub = [](const float* a, const float* b, float* o) { for (int i = 0; i < 3; i++) o[i] = a[i] - b[i]; };
    auto cross = [](const float* a, const float* b, float* o) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; };
    auto norm = [](float* a) { const float l = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]); if (l > 0) for (int i = 0; i < 3; i++) a[i] /= l; };
    auto dot = [](const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    float f[3], r[3], u[3];
    const float up[3] = {0, 1, 0};
    sub(target, eye, f);
    norm(f);
    cross(f, up, r);
    norm(r);
    cross(r, f, u);
    Camera c;
    const float nf[3] = {-f[0], -f[1], -f[2]};
    const float* rows[3] = {r, u, nf};
    for (int i = 0; i < 3; i++) {
        c.view[i * 4 + 0] = rows[i][0];
        c.view[i * 4 + 1] = rows[i][1];
        c.view[i * 4 + 2] = rows[i][2];
        c.view[i * 4 + 3] = -dot(rows[i], eye);
    }
    std::memset(c.proj, 0, sizeof c.proj);
    const float t = std::tan(fov_y / 2);
    c.proj[0] = 1.0f / (aspect * t);
    c.proj[5] = 1.0f / t;
    c.proj[10] = znear / (znear - zfar);
    c.proj[11] = zfar * znear / (znear - zfar);
    c.proj[14] = -1.0f;
    return c;
}

// ---- the vertex stage ----------------------------------------------------------------------------------------------------------------

ClipVertex vertex_from_outputs(const shader::Entry& entry, const shader::Vec4 outputs[shader::kOutputs]) {
    ClipVertex v;
    for (const shader::OutputEntry& o : entry.outputs) {
        if (o.reg >= shader::kOutputs) continue;
        const shader::Vec4& r = outputs[o.reg];
        for (int c = 0; c < 4; c++) {
            if (!(o.mask >> c & 1)) continue;
            switch (o.type) {
                case shader::kOutPosition: v.pos[c] = r.v[c]; break;
                case shader::kOutNormalQuat: v.attr[kVarQuat + c] = r.v[c]; break;
                case shader::kOutView: if (c < 3) v.attr[kVarView + c] = r.v[c]; break;
                case shader::kOutColor: v.attr[kVarColor + c] = r.v[c]; break;
                case shader::kOutTexcoord0: if (c < 2) v.attr[kVarTc0 + c] = r.v[c]; break;
                case shader::kOutTexcoord0W: v.attr[kVarTc0 + 2] = r.v[c]; break;
                case shader::kOutTexcoord1: if (c < 2) v.attr[kVarTc1 + c] = r.v[c]; break;
                case shader::kOutTexcoord2: if (c < 2) v.attr[kVarTc2 + c] = r.v[c]; break;
                default: break;
            }
        }
    }
    return v;
}

namespace {

void set_c(shader::Uniforms* u, int idx, float x, float y, float z, float w, shader::Float24Mode mode) {
    const float v[4] = {x, y, z, w};
    u->set_float(idx, v, mode);
}

void colour_floats(uint32_t word, float out[4]) {      // alpha in the top byte, red in the low byte
    out[0] = (word & 0xFF) / 255.0f;
    out[1] = (word >> 8 & 0xFF) / 255.0f;
    out[2] = (word >> 16 & 0xFF) / 255.0f;
    out[3] = (word >> 24 & 0xFF) / 255.0f;
}

bool has_attribute(const Mesh& m, int semantic) {
    for (const Attribute& a : m.attributes) if (a.semantic == semantic && (a.in_buffer || a.fixed)) return true;
    return false;
}

Mat34 mul34(const Mat34& a, const Mat34& b) {      // a * b, both 3x4 with an implied bottom row 0 0 0 1
    Mat34 r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++) {
            float s = j == 3 ? a.m[i * 4 + 3] : 0.0f;
            for (int k = 0; k < 3; k++) s += a.m[i * 4 + k] * b.m[k * 4 + j];
            r.m[i * 4 + j] = s;
        }
    return r;
}

}  // namespace

// The UV set (0 to 2) the material's unit `n` reads: its mapping number when that is a set the mesh has, else the unit's own number, else set 0.
int uv_set_of_unit(const Mesh& mesh, const Material& mat, int n) {
    const int want = mat.texcoord[n].mapping;
    if (want >= 0 && want <= 2 && has_attribute(mesh, kAttrTexcoord0 + want)) return want;
    if (has_attribute(mesh, kAttrTexcoord0 + n)) return n;
    if (has_attribute(mesh, kAttrTexcoord0)) return 0;
    return -1;
}

void fill_uniforms(const DrawContext& ctx, const Mesh& mesh, const SubMesh& sub, const Material& mat, const shader::Entry& entry,
                   shader::Uniforms* u) {
    const shader::Float24Mode fm = ctx.float_mode;
    *u = shader::Uniforms();
    // c0-c2 WrldMtx: the program never reads it; identity
    set_c(u, 0, 1, 0, 0, 0, fm); set_c(u, 1, 0, 1, 0, 0, fm); set_c(u, 2, 0, 0, 1, 0, fm);
    const Camera& cam = *ctx.camera;
    // c3-c5 NormMtx: the view's rotation (the shader normalizes what it gets)
    for (int i = 0; i < 3; i++) set_c(u, 3 + i, cam.view[i * 4], cam.view[i * 4 + 1], cam.view[i * 4 + 2], 0, fm);
    // c6 PosOffs
    set_c(u, 6, mesh.position_offset[0], mesh.position_offset[1], mesh.position_offset[2], mesh.position_offset[3], fm);
    // c7, c8 IrScale: the attribute scales are applied when the vertices are read, so each is 1 where the attribute exists (the shader tests
    // c7.y and c7.z against zero to learn whether a normal and a tangent come)
    set_c(u, 7, 1, has_attribute(mesh, kAttrNormal) ? 1.0f : 0.0f, has_attribute(mesh, kAttrTangent) ? 1.0f : 0.0f, has_attribute(mesh, kAttrColor) ? 1.0f : 0.0f, fm);
    set_c(u, 8, 1, 1, 1, 1, fm);
    // c10 TexcMap: the material's mapping of each unit
    set_c(u, 10, (float)mat.texcoord[0].mapping, (float)mat.texcoord[1].mapping, (float)mat.texcoord[2].mapping, 0, fm);
    // c11-c18 TexMtx0..2: the game's own rows (0x003FA8AC, src/game/engine/texcoord_math): the first three rows of each unit's matrix (two for unit 2) from the
    // material's scale, rotation and translation by its transform type. A material with no parameter block gets the identity.
    const int first[3] = {11, 14, 17};
    for (int t = 0; t < 3; t++) {
        const MaterialTexCoord& tc = mat.texcoord[t];
        float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        if (mat.has_params) {
            uint8_t rec[24] = {tc.flags, tc.transform_type, tc.mapping, tc.reference_camera};
            std::memcpy(rec + 4, tc.scale, 8);
            std::memcpy(rec + 12, &tc.rotation, 4);
            std::memcpy(rec + 16, tc.translation, 8);
            albw::texcoord_matrix(rec, m);
        }
        for (int r = 0; r < (t < 2 ? 3 : 2); r++) set_c(u, first[t] + r, m[r * 4], m[r * 4 + 1], m[r * 4 + 2], m[r * 4 + 3], fm);
    }
    set_c(u, 19, 0, 0, 0, 0, fm);                                  // TexTran
    float amb[4], dif[4];
    colour_floats(mat.color[kColorAmbient], amb);
    colour_floats(mat.color[kColorDiffuse], dif);
    set_c(u, 20, amb[0], amb[1], amb[2], mat.color_scale != 0 ? mat.color_scale : 1.0f, fm);   // MatAmbi (w multiplies a vertex color)
    set_c(u, 21, dif[0], dif[1], dif[2], dif[3], fm);                                           // MatDiff
    for (int i = 22; i <= 24; i++) set_c(u, i, 0, 0, 0, 0, fm);    // HslGCol, HslSCol, HslSDir
    // c25-c84 UnivReg: the palette's skin matrices, three rows each
    for (int b = 0; b < 20; b++) {
        Mat34 m = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}};
        if (b < sub.bone_count && ctx.pose && sub.bones[b] < ctx.pose->skin.size()) m = ctx.pose->skin[sub.bones[b]];
        if (ctx.model) {
            const float* w = ctx.model->world;
            if (w[0] != 0 || w[5] != 0 || w[10] != 0) { Mat34 wm; std::memcpy(wm.m, w, sizeof wm.m); m = mul34(wm, m); }
        }
        for (int r = 0; r < 3; r++) set_c(u, 25 + b * 3 + r, m.m[r * 4], m.m[r * 4 + 1], m.m[r * 4 + 2], m.m[r * 4 + 3], fm);
    }
    // c86-c89 ProjMtx, c90-c92 ViewMtx
    for (int r = 0; r < 4; r++) set_c(u, 86 + r, cam.proj[r * 4], cam.proj[r * 4 + 1], cam.proj[r * 4 + 2], cam.proj[r * 4 + 3], fm);
    for (int r = 0; r < 3; r++) set_c(u, 90 + r, cam.view[r * 4], cam.view[r * 4 + 1], cam.view[r * 4 + 2], cam.view[r * 4 + 3], fm);
    // the program's own constants c93-c95 and its bool b0
    u->load_constants(entry);
    // i0 LightCt: no per-vertex lights
    u->i[0][0] = 0;
    u->b[1] = sub.skinning == kSkinSmooth;                   // IsSmoSk
    u->b[2] = sub.skinning == kSkinRigid;                    // IsRgdSk
    u->b[3] = mat.fragment_lighting;                         // IsQuate: the quaternion is only for fragment lighting
    for (int n = 0; n < 3; n++) u->b[9 + n] = uv_set_of_unit(mesh, mat, n) >= 0;      // UvMap0..2: the unit's coordinates come from a UV set
}

namespace {

MergerState merger_of(const Material& m, uint8_t depth_override) {
    MergerState s;
    s.alpha_test = m.alpha_test;
    s.alpha_func = m.alpha_func;
    s.alpha_ref = m.alpha_ref;
    s.stencil_test = m.stencil_test;
    s.stencil_func = m.stencil_func;
    s.stencil_ref = m.stencil_ref;
    s.stencil_mask = m.stencil_mask;
    s.stencil_write_mask = m.stencil_write_mask;
    s.stencil_fail = m.stencil_fail;
    s.stencil_zfail = m.stencil_zfail;
    s.stencil_zpass = m.stencil_zpass;
    s.depth_test = m.depth_test;
    s.depth_func = depth_override != 255 ? depth_override : m.depth_func;
    s.depth_write = m.depth_write;
    s.color_write_mask = m.color_write_mask;
    s.blend = m.blend_enable;
    s.eq_rgb = m.blend_equation_rgb;
    s.eq_alpha = m.blend_equation_alpha;
    s.src_rgb = m.blend_src_rgb;
    s.dst_rgb = m.blend_dst_rgb;
    s.src_alpha = m.blend_src_alpha;
    s.dst_alpha = m.blend_dst_alpha;
    s.blend_color.r = m.blend_color & 0xFF;
    s.blend_color.g = m.blend_color >> 8 & 0xFF;
    s.blend_color.b = m.blend_color >> 16 & 0xFF;
    s.blend_color.a = m.blend_color >> 24 & 0xFF;
    return s;
}

}  // namespace

void draw_mesh(const DrawContext& ctx, const Mesh& mesh, const Material& mat, const shader::Program& program, int entry_index, Framebuffer& fb,
               DrawStats* stats) {
    DrawStats local;
    DrawStats& S = stats ? *stats : local;
    if (entry_index < 0 || entry_index >= (int)program.entries.size()) { if (S.first_error.empty()) S.first_error = "no such shader entry"; return; }
    const shader::Entry& entry = program.entries[entry_index];

    FragmentState fs;
    fs.combiner = mat.combiner;
    fs.fragment_lighting = mat.fragment_lighting;
    if (ctx.lighting) fs.lighting = *ctx.lighting;
    fs.luts = ctx.luts;
    fs.texture2_uses_coord1 = mat.texture2_uses_coord1;
    fs.merger = merger_of(mat, ctx.depth_func_override);
    for (int u = 0; u < 3; u++) {
        fs.texture_enabled[u] = (mat.texture_enable >> u & 1) != 0;
        if (ctx.textures && !mat.texture_name[u].empty()) {
            auto it = ctx.textures->find(mat.texture_name[u]);
            if (it != ctx.textures->end()) fs.texture[u] = &it->second;
        }
        fs.sampler[u].wrap_s = mat.sampler[u].wrap_s;
        fs.sampler[u].wrap_t = mat.sampler[u].wrap_t;
        fs.sampler[u].linear = mat.sampler[u].mag_filter != 0;
        const uint32_t b = mat.sampler[u].border;
        fs.sampler[u].border.r = b & 0xFF; fs.sampler[u].border.g = b >> 8 & 0xFF; fs.sampler[u].border.b = b >> 16 & 0xFF; fs.sampler[u].border.a = b >> 24 & 0xFF;
    }
    Cull cull = mat.cull == 1 ? Cull::KeepClockwise : mat.cull == 2 ? Cull::KeepCounterClockwise : Cull::KeepAll;

    for (const SubMesh& sub : mesh.submeshes) {
        shader::Uniforms uni;
        fill_uniforms(ctx, mesh, sub, mat, entry, &uni);
        if (sub.primitive == kPrimGeometry) { if (S.first_error.empty()) S.first_error = "a geometry-shader sub-mesh is not drawn"; continue; }
        // the vertices of this sub-mesh's indices, run once each
        std::map<uint32_t, ClipVertex> cache;
        auto vertex = [&](uint32_t index, ClipVertex* out) -> bool {
            auto it = cache.find(index);
            if (it != cache.end()) { *out = it->second; return true; }
            shader::Vec4 in[shader::kInputs], outs[shader::kOutputs];
            for (const Attribute& a : mesh.attributes) {
                if (a.semantic >= shader::kInputs) continue;
                float x[4];
                read_vertex_attribute(ctx.file, ctx.file_size, mesh, a, index, x);
                for (int k = 0; k < 4; k++) in[a.semantic].v[k] = x[k];
            }
            for (int n = 0; n < 3; n++) {      // each unit's coordinates go to its own input (v4 to v6) from the UV set it maps
                const int set = uv_set_of_unit(mesh, mat, n);
                if (set < 0 || set == n) continue;
                for (const Attribute& a : mesh.attributes) if (a.semantic == kAttrTexcoord0 + set) { float x[4]; read_vertex_attribute(ctx.file, ctx.file_size, mesh, a, index, x); for (int k = 0; k < 4; k++) in[kAttrTexcoord0 + n].v[k] = x[k]; }
            }
            if (!has_attribute(mesh, kAttrBoneWeight)) { in[kAttrBoneWeight].v[0] = 1; for (int k = 1; k < 4; k++) in[kAttrBoneWeight].v[k] = 0; }
            shader::RunOptions ro;
            ro.mode = ctx.float_mode;
            const shader::Status st = shader::run(program, entry, uni, in, outs, ro);
            S.vertices++;
            if (st != shader::Status::Ok) {
                S.shader_failures++;
                if (S.first_error.empty()) S.first_error = std::string("vertex shader: ") + shader::status_text(st);
                return false;
            }
            *out = vertex_from_outputs(entry, outs);
            cache[index] = *out;
            return true;
        };
        std::vector<uint32_t> idx;
        for (uint32_t i = 0; i < sub.index_count; i++) { uint32_t v; if (!read_index(ctx.file, ctx.file_size, sub, i, &v)) break; idx.push_back(v); }
        auto tri = [&](uint32_t a, uint32_t b, uint32_t c) {
            ClipVertex t[3];
            if (!vertex(a, &t[0]) || !vertex(b, &t[1]) || !vertex(c, &t[2])) return;
            S.triangles++;
            rasterize_triangle(t, ctx.viewport, cull, fb.width, fb.height, [&](const Fragment& f) {
                S.fragments_shaded++;
                const Rgba c = shade_fragment(fs, f);
                merge_fragment(fs.merger, fb, f.x, f.y, (uint32_t)(f.depth * 16777215.0f), c);
            }, &S.raster);
        };
        if (sub.primitive == kPrimTriangles) {
            for (size_t i = 0; i + 2 < idx.size(); i += 3) tri(idx[i], idx[i + 1], idx[i + 2]);
        } else if (sub.primitive == kPrimStrip) {
            for (size_t i = 0; i + 2 < idx.size(); i++) (i & 1) ? tri(idx[i + 1], idx[i], idx[i + 2]) : tri(idx[i], idx[i + 1], idx[i + 2]);
        } else if (sub.primitive == kPrimFan) {
            for (size_t i = 1; i + 1 < idx.size(); i++) tri(idx[0], idx[i], idx[i + 1]);
        }
    }
}

}  // namespace cpu
}  // namespace albw_gfx
