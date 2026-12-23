// A mesh put on the screen (mesh_draw.h; docs/bch.md, "A mesh's drawing"): the walk over the meshes to draw is the render
// singleton's (render_singleton.cpp); here is each mesh's own part of it, and its shape. Decompiled by hand.
#include "game/graphics/mesh_draw.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/shader_holder.h"
#include "game/graphics/shadow_shapes.h"
#include "game/sdk/gx.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

constexpr float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
constexpr uint32_t kVram = 0x1F000000;     // where the GPU's memory starts for the game
constexpr uint32_t kGroupBones = 20;   // a group's room for bones' numbers, and the original's for their matrices

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

void open(const MeshDraw& mesh, gpu::CommandCursor& cursor, uint32_t faultAt) {
    callListAt(*mesh.meshFile, plus(mesh.mesh, 0x08), cursor, faultAt);
}
void close(const MeshDraw& mesh, gpu::CommandCursor& cursor, uint32_t faultAt) {
    callListAt(*mesh.meshFile, plus(mesh.mesh, 0x18), cursor, faultAt);
}

// The skeleton's matrix of bone `bone`. FIX (A): with no skeleton the original reads through null, and past its bones whatever
// is there.
const float* boneMatrix(const MeshDraw& mesh, uint32_t bone, uint32_t noSkeletonAt, uint32_t readAt) {
    const BchSkeleton* const skeleton = mesh.instance->skeleton;
    if (!skeleton)
        originalFaults(noSkeletonAt, "a mesh with bones of an instance with no skeleton: read through null");
    if (!skeleton->inverses || bone >= skeleton->inverseCount)
        originalFaults(readAt, "a mesh's bone past its skeleton's: read past them");
    return skeleton->inverses[bone];
}

// `count` matrices given to the shader at once, from the register `slot` names (inline in 0x005683D0, twice). With none the
// original's count is one short of nothing, and the first matrix's first row goes out all the same.
void giveMatrices(gpu::CommandCursor& cursor, const UniformSlot& slot, const float (*m)[12], uint32_t count, uint32_t pc) {
    const uint32_t rows = 3 * count, more = rows ? rows - 1 : 0;
    uint32_t* out = gpu::commandSpace(cursor.at, 8 + 4 * more, pc);
    const float* row = m[0];
    drawer_told::tellRows(slot.first, row, more + 1);
    *out++ = slot.first | 0x80000000u;
    *out++ = 0x000F02C0;
    std::memcpy(out++, row + 3, 4);
    *out++ = 0x000F02C1 | ((rows << 22) - 0x00100000);
    for (int i = 2; i >= 0; --i)
        std::memcpy(out++, row + i, 4);
    for (uint32_t r = 0; r < more; ++r) {
        row += 4;
        for (int i = 3; i >= 0; --i)
            std::memcpy(out++, row + i, 4);
    }
    *out = 0;
    cursor.at += 4 * (8 + 4 * more);
}

// The entry of the mesh in its model's culling table (0x1C bytes; the model's record at the mesh's +0x2C, its +0x68).
const uint8_t* treeOf(const MeshDraw& mesh, uint32_t faultAt) {
    const BchTarget record = bchTarget(*mesh.meshFile, plus(mesh.mesh, 0x2C), faultAt);
    const BchTarget table = bchTarget(*record.file, plus(record.ref, 0x68), faultAt);
    return bchBytes(*table.file, plus(table.ref, 0x1C * uint32_t(mesh.index)), 0x1C, faultAt);
}

// The segments seen, each drawn (inline in 0x00568224 and 0x00568798): the shader's switches as the table has them, then for
// each run its first index, how many there are, and the GPU told to draw them. FIX (A): no runs (an instance whose slot in the
// render holder isn't taken) is read through null.
void giveRuns(gpu::CommandCursor& cursor, uint16_t switches, const H3dRuns* runs, uint32_t firstPc, uint32_t runsAt,
              uint32_t pc) {
    uint32_t* const head = gpu::commandSpace(cursor.at, 2, firstPc);
    head[0] = switches | 0x7FFF0000u;
    head[1] = 0x000F02B0;
    cursor.at += 8;
    namespace record = albw_gfx::record;
    record::tell(record::Switches{record::Stage::Vertex, switches});
    if (!runs)
        originalFaults(runsAt, "a mesh with no segments looked at: their runs read through null");
    for (uint32_t i = 0; i < runs->used; ++i) {
        const uint32_t start = runs->runs[i][0], length = runs->runs[i][1];
        const uint32_t words[18] = {1, 0x000F025F, start, 0x000F0227, length, 0x000F0228, 0, 0x00010245, 1, 0x000F022F,
                                    1, 0x000F0245, 1, 0x000F0231, 0, 0x0008025E, 0, 0x0008025E};
        std::memcpy(gpu::commandSpace(cursor.at, 18, pc), words, sizeof words);
        cursor.at += sizeof words;
        if (record::told)   // where the triangles are is said from the start of the GPU's memory, and bit 31 how large their numbers are
            record::told->draw({start >> 31 ? record::Draw::Halves : record::Draw::Bytes, nn::gx::virtualToPhysical(kVram) + (start & 0x7FFFFFFF), length,
                                {record::Piece{{}, 0, length}}});
    }
}

// Our renderer told whose the next draws are, placed by `matrices` of the shader's.
void tellMesh(const MeshDraw& mesh, uint32_t matrices) {
    drawer_told::tellWhose(albw_gfx::record::Source::Model, mesh.instance, uint32_t(mesh.index), mesh.uniformRecord->slots[2].first, 3 * matrices);
}

// The runs of the mesh in its instance's slot of the render holder, from the half looked at last (as MeshDraw::update has
// it): null when the slot isn't taken.
const H3dRuns* runsOf(const MeshDraw& mesh, uint32_t holderAt) {
    Holder2330F8* const holder = Holder2330F8::sInstance;
    if (!holder)
        originalFaults(holderAt, "no render holder: an instance's slot read through null");
    const Half2334E0* h = &holder->halves[holder->mB848];
    if (!h->m7C)
        h = &holder->halves[1 - holder->mB848];
    const uint32_t slot = uint32_t(mesh.instance->shadowSlot);
    const Entry1B80C0& e = h->array[h->count > slot ? slot : 0];
    if (!e.m6C || !e.culling.runs)
        return nullptr;
    return e.culling.runs + mesh.index;
}

}  // namespace

// 0x003CC090
void callListAt(const H3dResource& h, BchRef at, gpu::CommandCursor& cursor, uint32_t faultAt) {
    const uint32_t address = bchWordAsRead(h, at, faultAt);
    const uint32_t words = le32(bchBytes(h, plus(at, 4), 4, faultAt));
    if (address)
        cursor.call(address, 4 * words);
}

void callTextureList(const BchMaterialState& state, int unit, gpu::CommandCursor& cursor, uint32_t faultAt) {
    const BchWordFrom& list = state.textureWords[2 * unit];
    if (list.file)
        callListAt(*list.file, list.at, cursor, faultAt);
    else if (list.own)
        cursor.call(list.own, 4 * state.textureWords[2 * unit + 1].own);
}

void giveMatrix(gpu::CommandCursor& cursor, const UniformSlot& slot, const float m[12], uint32_t pc) {
    uint32_t* const out = gpu::commandSpace(cursor.at, 0x40 / 4, pc);
    out[0] = slot.first | 0x80000000u;
    out[1] = 0x000F02C0;
    mtx34_to_shader_constants(out + 2, m, 0x00BF02C1);   // 0x001150CC
    cursor.at += 0x40;
    drawer_told::tellRows(slot.first, m, 3);
}

// 0x00170328
bool MeshDraw::draw(uint32_t kind, gpu::CommandCursor& cursor) {
    if (kind && !drawnIn(int32_t(kind)))
        return false;
    giveMaterial(*this, cursor, true);   // 0x001708A0
    drawShape(cursor);
    return true;
}

// 0x00170558. Where the instance stands is given to the shader unless the mesh drawn before was one of the same instance.
void MeshDraw::drawShape(gpu::CommandCursor& cursor) const {
    const RenderSingleton* const render = RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x0017056C, "no render singleton: the last mesh drawn read through null");
    const MeshDraw* const last = dynamic_cast<const MeshDraw*>(render->lastMesh);   // its slot +0x00
    const bool posed = instance->skinned != 0;
    if (!last || last->instance != instance) {
        if (posed)
            giveMatrix(cursor, uniformRecord->slots[0], kIdentity34, 0x00170680);
        else
            giveMatrix(cursor, uniformRecord->slots[2], instance->matrix104, 0x001706AC);
    }
    tellMesh(*this, 1);
    const bool culled = (instance->flags & 0x2000000) != 0;
    if (posed) {
        if (culled)
            drawSeenPosed(*this, cursor, runsOf(*this, 0x001706F8));
        else
            drawPosed(*this, cursor);
    } else if (culled) {
        drawSeen(*this, cursor, runsOf(*this, 0x001707D0));
    } else {
        drawWhole(*meshFile, mesh, cursor);
    }
}

// 0x005681C0
void drawWhole(const H3dResource& h, BchRef mesh, gpu::CommandCursor& cursor) {
    callListAt(h, plus(mesh, 0x08), cursor, 0x005681C8);
    if (le32(bchBytes(h, plus(mesh, 0x14), 4, 0x005681E0))) {
        const BchTarget groups = bchTarget(h, plus(mesh, 0x10), 0x005681F8);
        callListAt(*groups.file, plus(groups.ref, 0x2C), cursor, 0x005681F8);
    }
    callListAt(h, plus(mesh, 0x18), cursor, 0x0056820C);
}

// 0x005683D0. FIX (A): a group has room for 20 bones' numbers, and the original's stack for as many matrices; with more it
// reads the next words as numbers and writes on over its stack (a rigid group's over the record's address, read next). A group
// of no bones that says it has some gives the first row of the group's before it, or of whatever the stack held: here zeros.
void drawPosed(const MeshDraw& mesh, gpu::CommandCursor& cursor) {
    const H3dResource& h = *mesh.meshFile;
    const UniformSlot& slot = mesh.uniformRecord->slots[2];
    open(mesh, cursor, 0x005683E4);
    float smooth[kGroupBones][12] = {}, rigid[kGroupBones][12] = {};
    const uint32_t count = le32(bchBytes(h, plus(mesh.mesh, 0x14), 4, 0x005683F8));
    for (uint32_t i = 0; i < count; ++i) {
        const BchTarget groups = bchTarget(h, plus(mesh.mesh, 0x10), 0x0056841C);
        const BchRef at = plus(groups.ref, 0x34 * i);
        const uint8_t* const g = bchBytes(*groups.file, at, 0x34, 0x0056841C);
        const uint32_t bones = le16(g + 2);
        if (g[0] & 3 && bones > kGroupBones)
            originalFaults(g[0] & 1 ? 0x00568440 : 0x005685CC, "a mesh's group of more than 20 bones: their numbers read past it");
        if (g[0] & 1) {
            for (uint32_t k = 0; k < bones; ++k) {
                const uint32_t bone = le16(g + 4 + 2 * k);
                const float* const now = boneMatrix(mesh, bone, 0x00568444, 0x00114E78);
                const BchTarget record = bchTarget(h, plus(mesh.mesh, 0x2C), 0x0056844C);
                const BchTarget list = bchTarget(*record.file, plus(record.ref, 0x70), 0x0056844C);
                float inverse[12];   // where the bone stood when the model was made, undone
                std::memcpy(inverse, bchBytes(*list.file, plus(list.ref, 100 * bone + 0x2C), sizeof inverse, 0x0056846C),
                            sizeof inverse);
                mtx34_multiply(smooth[k], now, inverse);   // 0x00114E74
            }
            giveMatrices(cursor, slot, smooth, bones, 0x005684A4);
            tellMesh(mesh, bones);
        } else if (g[0] & 2) {
            for (uint32_t k = 0; k < bones; ++k)
                std::memcpy(rigid[k], boneMatrix(mesh, le16(g + 4 + 2 * k), 0x0056856C, 0x0056858C), sizeof rigid[k]);
            giveMatrices(cursor, slot, rigid, bones, 0x005685DC);
            tellMesh(mesh, bones);
        } else {
            giveMatrix(cursor, slot, boneMatrix(mesh, le16(g + 4), 0x00568698, 0x001150CC), 0x005686AC);
            tellMesh(mesh, 1);
        }
        callListAt(*groups.file, plus(at, 0x2C), cursor, 0x005686D4);
    }
    close(mesh, cursor, 0x00568774);
}

// 0x00568798
void drawSeen(const MeshDraw& mesh, gpu::CommandCursor& cursor, const H3dRuns* runs) {
    open(mesh, cursor, 0x005687A8);
    giveRuns(cursor, le16(treeOf(mesh, 0x005687F0) + 0x18), runs, 0x00568800, 0x00568808, 0x00568844);
    close(mesh, cursor, 0x0056888C);
}

// 0x00568224
void drawSeenPosed(const MeshDraw& mesh, gpu::CommandCursor& cursor, const H3dRuns* runs) {
    open(mesh, cursor, 0x00568238);
    const uint8_t* const tree = treeOf(mesh, 0x0056828C);
    giveMatrix(cursor, mesh.uniformRecord->slots[2], boneMatrix(mesh, le16(tree + 0x1A), 0x00568288, 0x001150CC), 0x00568294);
    giveRuns(cursor, le16(tree + 0x18), runs, 0x005682F8, 0x00568308, 0x00568348);
    close(mesh, cursor, 0x00568394);
}

}  // namespace display
}  // namespace albw
