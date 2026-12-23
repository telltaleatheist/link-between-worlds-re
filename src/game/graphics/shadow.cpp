// A shadow and how the shadows are drawn (shadow_shapes.h; docs/render-task.md, "The shadows drawn"). Decompiled by hand.
#include <cfloat>
#include <cstring>

#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/shadow_shapes.h"
#include "game/sead/random.h"

namespace albw {
namespace display {

namespace {

constexpr float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0
constexpr float kIdentity33[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};             // 0x007A95DC

sead::OffsetList& listOf(ShadowShapes& shapes, int8_t kind) { return shapes.lists[uint32_t(int32_t(kind)) < 2 ? kind : 0]; }

ShadowShapes& theShapes(uint32_t faultAt) {
    if (!ShadowShapes::sInstance)
        originalFaults(faultAt, "a shadow with no shadow shapes made: read through null");
    return *ShadowShapes::sInstance;
}

// Without its sign; 0 and a NaN are negated too.
float size(float x) { return x > 0.0f ? x : -x; }

}  // namespace

// 0x002C3980
Shadow::Shadow(uint32_t address3ds, uint8_t shape_)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), shape(shape_), boxMin{FLT_MAX, FLT_MAX, FLT_MAX},
      boxMax{-FLT_MAX, -FLT_MAX, -FLT_MAX} {
    std::memcpy(matrix, kIdentity34, sizeof matrix);
    std::memcpy(rotation, kIdentity33, sizeof rotation);
    if (!sead::GlobalRandom::sInstance)
        originalFaults(0x00111A64, "a shadow with no random numbers made: read through null");
    wait = uint16_t(uint64_t(sead::GlobalRandom::sInstance->getU32()) * kWait >> 32);
    boxed = shape < 5;
    ShadowShapes& shapes = theShapes(0x002C3A6C);
    listOf(shapes, kind).pushBack(&node);
    if (boxed) {
        const BchModel* const model = shapes.bounds[shape].model;
        if (!model)
            originalFaults(0x002C3AAC, "a shadow of a shape not set up: its box read through null");
        std::memcpy(boxMin, model->boxMin, sizeof boxMin);
        std::memcpy(boxMax, model->boxMax, sizeof boxMax);
    }
}

// 0x002C3B08
Shadow::~Shadow() {
    if (!node.next && !node.prev)
        return;
    listOf(theShapes(0x002C3B44), kind).erase(&node);
}

// 0x002C352C
void Shadow::setKind(int32_t kind_) {
    if (kind == kind_)
        return;
    ShadowShapes& shapes = theShapes(0x002C3558);
    listOf(shapes, kind).erase(&node);
    kind = int8_t(kind_);
    listOf(shapes, kind).pushBack(&node);
}

// 0x002C34A4
void Shadow::setShown(int32_t shown_) {
    if (int8_t(shown) == shown_)
        return;
    sead::OffsetList& list = listOf(theShapes(shown_ ? 0x002C34DC : 0x002C3500), kind);
    if (shown_)
        list.pushBack(&node);
    else
        list.erase(&node);
    shown = uint8_t(shown_);
}

void ShadowAC::draw(gpu::CommandCursor&, const UniformRecord&, const BchModel&) { notPorted(0x00387E58); }

// Inline in both of the next two.
void Shadow::place() {
    if (!moved)
        return;
    moved = 0;
    boxOld = 1;
    mtx34_from_mtx33_translation(matrix, rotation, position);
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 3; ++k)
            matrix[4 * row + k] *= scale[k];
}

// 0x002C35A4
bool Shadow::isSeen() {
    if (!shown) {
        seen = 0;
        boxOld = 1;
        return false;
    }
    if (!boxed) {
        seen = 1;
        return true;
    }
    if (seen && --wait != 0)
        return true;
    place();
    if (boxOld && shape < 5) {
        const ShapeBounds& b = theShapes(0x002C3728).bounds[shape];
        float half[3], center[3];
        for (int k = 0; k < 3; ++k) {
            const float side[3] = {size(matrix[k]), size(matrix[4 + k]), size(matrix[8 + k])};
            if (k == 0)
                vec3_scale(half, side, b.half[0]);
            else
                vec3_scale_add(half, side, b.half[k], half);
        }
        mtx34_transform_point_copy(center, matrix, b.center);
        vec3_sub(boxMin, center, half);
        vec3_add(boxMax, center, half);
        boxOld = 0;
    }
    if (!RenderSingleton::sInstance)
        originalFaults(0x0051E75C, "a shadow with no render singleton: its view read through null");
    seen = boxInView(RenderSingleton::sInstance->views[0], boxMin, boxMax);
    if (seen)
        wait = kWait;
    return seen != 0;
}

// 0x002C3870
void Shadow::draw(gpu::CommandCursor& cursor, const UniformRecord& uniforms, const BchModel& model) {
    place();
    giveMatrix(cursor, uniforms.slots[2], matrix, 0x002C3948);
    drawer_told::tellWhose(albw_gfx::record::Source::ModelShadow, this, 0, uniforms.slots[2].first, 3);
    const BchTarget meshes = bchTarget(*model.h3d, {model.model.section, model.model.offset + 0x40}, 0x002C3968);
    drawWhole(*meshes.file, meshes.ref, cursor);
}

// 0x0051E740
bool boxInView(const H3dCullView& view, const float low[3], const float high[3]) {
    if (view.hasBox)
        for (int k = 0; k < 3; ++k)
            if (view.box[k] > high[k] || low[k] > view.box[3 + k])
                return false;
    for (uint32_t i = 0; i < view.planeCount; ++i) {
        const float* const p = view.planes[i];
        const float x = p[0] >= 0.0f ? low[0] : high[0];   // the corner farthest behind the plane; of a NaN, the highest
        const float y = p[1] >= 0.0f ? low[1] : high[1];
        const float z = p[2] >= 0.0f ? low[2] : high[2];
        if ((p[1] * y + p[2] * z) + (p[3] + p[0] * x) > 0.0f)
            return false;
    }
    return true;
}

// 0x0058D680
bool ShadowDraw::drawnIn(int32_t pass) const {
    return uint32_t(pass) < 6 && m95 && listOf(*owner, int8_t(second)).count != 0;
}

// 0x00518694
bool ShadowDraw::draw(uint32_t kind, gpu::CommandCursor& cursor) {
    if (!drawnIn(int32_t(kind)))
        return false;
    RenderSingleton* const render = RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x005186C8, "a shadow drawn with no render singleton: read through null");
    const BchTarget list = bchTarget(*shape->h3d, {shape->model.section, shape->model.offset + 0x34}, 0x005186DC);
    const MaterialPlace material{*list.file, list.ref};
    BchMaterialState& state = shape->unit->states[0];
    const UniformRecord& uniforms = *shape->uniforms[0];
    giveShader(material, uniforms, cursor, *render, render->layerView);   // inline
    uint32_t* const out = gpu::commandSpace(cursor.at, 2, 0x005188B4);
    out[0] = 0;   // no fog
    out[1] = 0x000100E0;
    cursor.at += 8;
    albw_gfx::record::tell(albw_gfx::record::FogOn{false});
    if (state.flags & 0x100)
        giveLights(material, cursor, state, *render->lights);
    else
        giveKeptLights(material, cursor, state, *render->lights);
    if (owner->ready) {
        const sead::OffsetList& shadows = listOf(*owner, int8_t(second));
        for (sead::ListNode* n = shadows.front(); n != shadows.end(); n = n->next) {
            Shadow& shadow = *static_cast<sead::TListNode<Shadow>*>(n)->data;
            if (!shadow.isSeen())
                continue;
            if (const BchModel* const model = owner->shapes[shadow.shape < 8 ? shadow.shape : 0])
                shadow.draw(cursor, uniforms, *model);   // its slot +0x10
        }
    }
    render->lastMesh = nullptr;
    render->m2C = 0;
    render->m2D = 0xFF;
    render->m2E = 0xFFFF;
    render->m28 = 0;
    return true;
}

}  // namespace display
}  // namespace albw
