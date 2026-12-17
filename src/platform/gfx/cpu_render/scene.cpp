#include "scene.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "../../assets/bch_material.h"
#include "../../assets/bch_model.h"
#include "game_camera.h"

namespace albw_gfx {
namespace cpu {

using namespace albw_assets;

namespace {

constexpr int kSceneW = 400, kSceneH = 240;

Mat34 placement_matrix(const float s[3], const float r[3], const float t[3]) { return compose_transform(s, r, t); }

void note_once(SceneResult* out, const std::string& n) {
    if (std::find(out->notes.begin(), out->notes.end(), n) == out->notes.end()) out->notes.push_back(n);
}

// Every bone's world matrix and skin matrix with no animation: each bone at its bind transform.
void rest_pose(const Model& m, Pose* out) {
    const size_t n = m.bones.size();
    out->local.resize(n);
    out->world.resize(n);
    out->skin.resize(n);
    for (size_t i = 0; i < n; i++) {
        const Bone& b = m.bones[i];
        out->local[i] = compose_transform(b.scale, b.rotation, b.translation);
        out->world[i] = (b.parent >= 0 && (size_t)b.parent < i) ? multiply(out->world[(size_t)b.parent], out->local[i]) : out->local[i];
        Mat34 inv;
        std::memcpy(inv.m, b.inverse_bind, sizeof inv.m);
        out->skin[i] = multiply(out->world[i], inv);
    }
}

struct Loaded {
    BchModels models;
    BchMaterials materials;
    bool ok = false;
};

bool load_model(const SceneModel& m, Loaded* l, SceneResult* out) {
    if (!m.file || bch_read_models(m.file->data(), m.file->size(), &l->models) != BchStatus::Ok) {
        note_once(out, "the model file of " + m.label + " could not be read");
        return false;
    }
    if (m.model_index < 0 || (size_t)m.model_index >= l->models.models.size()) {
        note_once(out, m.label + " names a model its file does not hold");
        return false;
    }
    if (bch_read_materials(m.file->data(), m.file->size(), &l->materials) != BchStatus::Ok || (size_t)m.model_index >= l->materials.models.size()) {
        note_once(out, "the materials of " + m.label + " could not be read");
        return false;
    }
    return true;
}

void mul_point(const Mat34& a, const float p[3], float o[3]) {
    for (int r = 0; r < 3; r++) o[r] = a.m[r * 4] * p[0] + a.m[r * 4 + 1] * p[1] + a.m[r * 4 + 2] * p[2] + a.m[r * 4 + 3];
}

// Each triangle of a model's sub-meshes, in world space, through `fn(const float tri[3][3])`.
template <class F>
bool for_each_triangle(const SceneModel& sm, F fn) {
    BchModels models;
    if (!sm.file || bch_read_models(sm.file->data(), sm.file->size(), &models) != BchStatus::Ok || (size_t)sm.model_index >= models.models.size()) return false;
    const Model& model = models.models[(size_t)sm.model_index];
    Mat34 place = placement_matrix(sm.scale, sm.rotation, sm.position);
    Mat34 world;
    std::memcpy(world.m, model.world, sizeof world.m);
    if (world.m[0] != 0 || world.m[5] != 0 || world.m[10] != 0) place = multiply(place, world);
    Pose pose;
    if (sm.use_rest_pose) rest_pose(model, &pose);
    for (const Mesh& mesh : model.meshes) {
        const Attribute* pos = nullptr;
        for (const Attribute& a : mesh.attributes)
            if (a.semantic == kAttrPosition) pos = &a;
        if (!pos) continue;
        for (const SubMesh& sub : mesh.submeshes) {
            if (sub.primitive != kPrimTriangles) continue;
            for (uint32_t i = 0; i + 2 < sub.index_count; i += 3) {
                float tri[3][3];
                bool good = true;
                for (int k = 0; k < 3 && good; k++) {
                    uint32_t idx;
                    float p[4];
                    good = read_index(sm.file->data(), sm.file->size(), sub, i + (uint32_t)k, &idx) &&
                           read_vertex_attribute(sm.file->data(), sm.file->size(), mesh, *pos, idx, p);
                    if (!good) break;
                    p[0] += mesh.position_offset[0]; p[1] += mesh.position_offset[1]; p[2] += mesh.position_offset[2];
                    Mat34 m = place;
                    if (sm.use_rest_pose && sub.bone_count > 0 && sub.bones[0] < pose.skin.size()) m = multiply(place, pose.skin[sub.bones[0]]);
                    mul_point(m, p, tri[k]);
                }
                if (good) fn(tri);
            }
        }
    }
    return true;
}

}  // namespace

SceneChoice choose_room_models(const Stage& stage, const std::function<bool(const std::string&)>& has_model) {
    SceneChoice c;
    for (const StageActor& a : stage.actors) {
        if (a.name.empty() || a.name == "Invalid") { c.skipped_unnamed++; continue; }
        if (!has_model(a.name)) {
            c.skipped_no_model++;
            if (std::find(c.skipped_names.begin(), c.skipped_names.end(), a.name) == c.skipped_names.end()) c.skipped_names.push_back(a.name);
            continue;
        }
        ScenePlacement p;
        p.name = a.name;
        for (int i = 0; i < 3; i++) { p.scale[i] = a.scale[i]; p.rotation[i] = a.rotation[i]; p.position[i] = a.position[i]; }
        c.models.push_back(p);
    }
    return c;
}

bool scene_model_bounds(const SceneModel& m, float lo[3], float hi[3]) {
    bool any = false;
    const bool ok = for_each_triangle(m, [&](const float tri[3][3]) {
        for (int k = 0; k < 3; k++)
            for (int a = 0; a < 3; a++) {
                if (!any) { lo[a] = hi[a] = tri[k][a]; }
                lo[a] = std::min(lo[a], tri[k][a]);
                hi[a] = std::max(hi[a], tri[k][a]);
            }
        any = true;
    });
    return ok && any;
}

bool scene_floor_height(const std::vector<SceneModel>& models, float x, float z, float* y) {
    bool found = false;
    float best = 0;
    for (const SceneModel& m : models)
        for_each_triangle(m, [&](const float t[3][3]) {
            // the triangle's normal must point up (y), and (x, z) must lie inside it seen from above
            const float ux = t[1][0] - t[0][0], uy = t[1][1] - t[0][1], uz = t[1][2] - t[0][2];
            const float vx = t[2][0] - t[0][0], vy = t[2][1] - t[0][1], vz = t[2][2] - t[0][2];
            const float ny = uz * vx - ux * vz;
            const float nx = uy * vz - uz * vy, nz = ux * vy - uy * vx;
            const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
            if (len < 1e-9f || std::fabs(ny) / len < 0.7f) return;
            const float d = ny;      // twice the signed area seen from above
            auto side = [&](const float* a, const float* b) { return (b[0] - a[0]) * (z - a[2]) - (b[2] - a[2]) * (x - a[0]); };
            const float s0 = side(t[0], t[1]), s1 = side(t[1], t[2]), s2 = side(t[2], t[0]);
            const bool inside = d > 0 ? (s0 <= 0 && s1 <= 0 && s2 <= 0) : (s0 >= 0 && s1 >= 0 && s2 >= 0);
            if (!inside || d == 0) return;
            const float w0 = std::fabs(s1 / d), w1 = std::fabs(s2 / d), w2 = std::fabs(s0 / d);
            const float h = t[0][1] * w0 + t[1][1] * w1 + t[2][1] * w2;
            if (!found || h < best) { best = h; found = true; }
        });
    if (found) *y = best;
    return found;
}

bool render_scene(const std::vector<SceneModel>& models, const SceneAssets& assets, const SceneCamera& cam, SceneResult* out) {
    out->width = kSceneW;
    out->height = kSceneH;
    out->meshes_drawn = out->meshes_skipped = 0;
    out->fragments = 0;
    out->notes.clear();
    Framebuffer fb;
    // the portrait window the game draws in, turned later to landscape
    fb.init(kSceneH, kSceneW, Rgba{40, 52, 72, 255}, 0xFFFFFFu);
    GameCameraParams gp;
    const float cp = std::cos(cam.pitch), sp = std::sin(cam.pitch);
    gp.target[0] = cam.target[0]; gp.target[1] = cam.target[1]; gp.target[2] = cam.target[2];
    gp.eye[0] = cam.target[0] + cam.distance * cp * std::sin(cam.yaw);
    gp.eye[1] = cam.target[1] + cam.distance * sp;
    gp.eye[2] = cam.target[2] + cam.distance * cp * std::cos(cam.yaw);
    const Camera camera = make_game_camera(gp);
    LightingConfig lighting;
    lighting.light[0].directional = true;
    lighting.light[0].position[1] = 0x38CD;       // toward (0, 0.6, 0.8), as 16-bit floats
    lighting.light[0].position[2] = 0x3A66;
    lighting.light[0].diffuse.r = lighting.light[0].diffuse.g = lighting.light[0].diffuse.b = 120;
    lighting.light[0].ambient.r = lighting.light[0].ambient.g = lighting.light[0].ambient.b = 110;
    lighting.disable_dist_atten = 0xFF;
    lighting.disable_spot_atten = 0xFF;
    lighting.config = kLightConfig3;
    lighting.disable_lut_fr = lighting.disable_lut_rr = lighting.disable_lut_rg = lighting.disable_lut_rb = true;
    lighting.input[kSlotD0] = lighting.input[kSlotD1] = kInLN;
    // stand-in tables: D0 rises evenly from 0 to 1 with light . normal, D1 holds 1 (the game's tables are not traced: docs/scene.md)
    LightingLuts luts;
    for (int i = 0; i < 256; i++) {
        const uint32_t v = (uint32_t)(i * 4095 / 255), next = (uint32_t)((i + 1 < 256 ? (i + 1) * 4095 / 255 : 4095));
        luts.entry[kLutD0][i] = v | (next - v) << 12;
        luts.entry[kLutD1][i] = 4095u;
    }
    std::map<std::string, Texture> textures;     // the textures this scene's materials name, by name
    DrawStats total;
    for (int layer = 0; layer < 4; layer++) {
        for (const SceneModel& sm : models) {
            Loaded l;
            if (!load_model(sm, &l, out)) continue;
            Model model = l.models.models[(size_t)sm.model_index];
            Mat34 place = placement_matrix(sm.scale, sm.rotation, sm.position), world;
            std::memcpy(world.m, model.world, sizeof world.m);
            if (world.m[0] != 0 || world.m[5] != 0 || world.m[10] != 0) place = multiply(place, world);
            std::memcpy(model.world, place.m, sizeof place.m);
            Pose pose;
            if (sm.use_rest_pose) rest_pose(model, &pose);
            // a pose's skin matrices are in the model's own space; the placement rides in model.world
            const std::vector<Material>& mats = l.materials.models[(size_t)sm.model_index].materials;
            DrawContext ctx;
            ctx.file = sm.file->data();
            ctx.file_size = sm.file->size();
            ctx.model = &model;
            ctx.pose = sm.use_rest_pose ? &pose : nullptr;
            ctx.camera = &camera;
            ctx.textures = &textures;
            ctx.lighting = &lighting;
            ctx.luts = &luts;
            ctx.viewport = make_game_viewport(0, 0, (uint32_t)kSceneH, (uint32_t)kSceneW);
            for (const Mesh& mesh : model.meshes) {
                if (mesh.layer != layer) continue;
                if (mesh.material >= mats.size()) { out->meshes_skipped++; note_once(out, sm.label + ": a mesh names a material the model lacks"); continue; }
                Material mat = mats[mesh.material];
                // a material is lit by what its combiner reads (docs/cpu-render.md)
                mat.fragment_lighting = mat.combiner_uses_source(kSrcFragmentPrimary) || mat.combiner_uses_source(kSrcFragmentSecondary);
                int entry = 0;
                const shader::Program* prog = assets.shader ? assets.shader(mat.shader_ref, &entry) : nullptr;
                if (!prog) { out->meshes_skipped++; note_once(out, "no vertex shader for " + mat.shader_ref); continue; }
                for (int u = 0; u < 3; u++) {
                    const std::string& tn = mat.texture_name[u];
                    if (tn.empty() || !(mat.texture_enable >> u & 1) || textures.count(tn)) continue;
                    const Texture* t = assets.texture ? assets.texture(tn) : nullptr;
                    if (t) textures[tn] = *t;
                    else note_once(out, "texture " + tn + " is not in the player's files; what uses it draws without it");
                }
                // a texture named *_nrm on unit 1 is the material's normal map
                LightingConfig lit = lighting;
                const std::string& n1 = mat.texture_name[1];
                if (n1.size() > 4 && n1.compare(n1.size() - 4, 4, "_nrm") == 0) { lit.bump_mode = kBumpNormalMap; lit.bump_selector = 1; }
                ctx.lighting = &lit;
                DrawStats st;
                draw_mesh(ctx, mesh, mat, *prog, entry, fb, &st);
                total.fragments_shaded += st.fragments_shaded;
                if (st.shader_failures) note_once(out, "the vertex shader failed on " + sm.label + ": " + st.first_error);
                out->meshes_drawn++;
            }
        }
    }
    out->fragments = total.fragments_shaded;
    const std::vector<uint8_t> portrait = fb.to_rgba_top_down();
    out->rgba = rotate_pivot_to_landscape(portrait, kSceneH, kSceneW, 4);
    return out->meshes_drawn > 0 && total.fragments_shaded > 0;
}

const SceneResult* SceneCache::get(const std::string& key, const std::function<bool(SceneResult*)>& render) {
    if (!tried_ || key != key_) {
        key_ = key;
        tried_ = true;
        renders_++;
        ok_ = render(&result_);
    }
    return ok_ ? &result_ : nullptr;
}

}  // namespace cpu
}  // namespace albw_gfx
