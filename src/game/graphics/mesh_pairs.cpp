// A model that can fade, drawn (docs/bch.md, "A model that fades"), and a texture of its own given to a mesh. Decompiled by hand.
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

namespace {

constexpr int32_t kSolid = 0x3F800000;   // 1.0's bits, compared as a number

int32_t solidity(const ModelInstance& instance) { return int32_t(albw_f32_bits(instance.m154)); }

void callList(gpu::CommandCursor& cursor, const HeapCommands& list) {
    if (list.block)
        cursor.call(sead::Heap::address3dsOf(list.block), 4 * list.words);
}

void givePair(gpu::CommandCursor& cursor, uint32_t value, uint32_t header, uint32_t pc) {
    uint32_t* const out = gpu::commandSpace(cursor.at, 2, pc);
    out[0] = value;
    out[1] = header;
    cursor.at += 8;
}

}  // namespace

// 0x00330B40
bool MeshDraw0First::draw(uint32_t kind, gpu::CommandCursor& cursor) {
    if (kind && !drawnIn(int32_t(kind)))
        return false;
    if (solidity(*instance) == kSolid) {
        giveMaterial(*this, cursor, true);
        drawShape(cursor);
        return true;
    }
    RenderSingleton* const render = RenderSingleton::sInstance;
    if (mB1) {
        // Its texture says where it has holes, so its own material is needed; its lights are not.
        BchMaterialState& state = materialState(*this, 0x00330BD4);
        const uint16_t kept = state.flags & 0x101;
        state.flags &= uint16_t(~1);
        giveMaterial(*this, cursor, true);
        state.flags |= kept;
        callList(cursor, render->maskList);
        drawShape(cursor);
        return true;
    }
    giveShader({*materialFile, material}, *uniformRecord, cursor, *render, render->layerView);
    // FIX (A): with no hidden surface the original reads through null (docs/fixes.md).
    if (!render->surface)
        originalFaults(0x00330D20, "no surface to take a plain material from: read through null");
    if (render->surface->meshes.ptrNum == 0)
        originalFaults(0x001708B4, "a surface with no mesh: its material read through null");
    MeshDraw* const plain = static_cast<MeshDraw*>(render->surface->meshes.ptrs[0]);
    giveMaterial(*plain, cursor, false);
    drawShape(cursor);
    render->lastMesh = plain;
    return false;
}

// 0x003308E0
bool MeshDraw0Second::draw(uint32_t kind, gpu::CommandCursor& cursor) {
    if (kind && !drawnIn(int32_t(kind)))
        return false;
    RenderSingleton* const render = RenderSingleton::sInstance;
    // After a first with the same material its own is written whole: the first may have left its lights out.
    const auto* const last = dynamic_cast<const MeshDraw0First*>(render->lastMesh);   // its slot +0x00
    if (last && (last == other || &materialState(*last, 0x003309C8) == &materialState(*this, 0x003309E8)))
        render->lastMesh = nullptr;
    giveMaterial(*this, cursor, true);
    if (!mB0) {
        namespace record = albw_gfx::record;
        if (mB1) {
            givePair(cursor, 0, 0x00030104, 0x00330A40);
            record::tell(record::AlphaTest{false, record::Compare::Never});
            record::tell(record::AlphaReference{0});
        }
        callList(cursor, render->depthList);
        const uint32_t solid = albw_f32_to_u32(instance->m154 * 255.0f);
        givePair(cursor, solid << 24, 0x000F0103, 0x00330B04);
        record::tell(record::BlendColor{{0, 0, 0, uint8_t(solid)}});
    }
    drawShape(cursor);
    return true;
}

// 0x00330018
void MeshTexture::drawn(MeshDrawing& drawing) {
    if (texture.file && unit < 3)
        callListAt(*texture.file, {texture.at.section, texture.at.offset + 8 * unit}, *drawing.cursor, 0x003300CC);
}

}  // namespace display
}  // namespace albw
