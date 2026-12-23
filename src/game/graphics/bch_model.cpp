#include "game/graphics/bch_model.h"

#include <cfloat>
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le32;
using albw_ctr::le16;
using albw_ctr::f32;
using albw_ctr::floats;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// The unit cube's corners, as the function's static table (0x0074F6DC, built once under the guard 0x0070BC48) has them.
constexpr float kCorners[8][3] = {{1, 1, 1},  {-1, 1, 1},  {-1, 1, -1},  {1, 1, -1},
                                  {1, -1, 1}, {-1, -1, 1}, {-1, -1, -1}, {1, -1, -1}};

const char kBoxName[] = "OBBox";   // 0x006F9DC4, through the pointer at 0x00714C58

// The words of the material's command list (0x10 bytes past its parameters' +0xC0: +0xCC the count, +0xD0 the
// pointer) read as 0x0016DAD0 reads them: command by command (a value word, then the header: the register in bits 0
// to 15, the count of words more in bits 20 to 27; each command ends on 8 bytes from the list's start) until both
// registers 0x104 (the alpha test: its bit 0) and 0x107 (depth and color masks: bit 12, depth writes) were seen.
// FIX (A): a list past the end of its part is read by the original into whatever follows (docs/fixes.md).
void readCommandFlags(const H3dResource& h, BchRef params, uint8_t& noDepthWrite, uint8_t& alphaTest) {
    const uint32_t count = le32(bchBytes(h, plus(params, 0xCC), 4, 0x0016DE5C));
    const uint32_t end = count << 2;
    if (!end)
        return;
    const BchTarget list = bchTarget(h, plus(params, 0xD0), 0x0016DE7C);
    auto word = [&](uint32_t off, uint32_t faultAt) {
        if (uint64_t(off) + 4 > list.room)
            originalFaults(faultAt, "a material's command list past the end of its part");
        return le32(list.host + off);
    };
    uint32_t cur = 0, next = 0, reg = 0;
    auto load = [&](uint32_t at, uint32_t faultAt) {
        cur = at;
        const uint32_t header = word(at + 4, faultAt);
        reg = header & 0xFFFF;
        next = at + 8 + ((header >> 20) & 0xFF) * 4;
        if (end <= next)
            next = end;
        else if (next & 4)
            next += 4;
    };
    load(0, 0x0016DE7C);
    uint32_t seen = 0;
    for (;;) {
        if (reg == 0x104) {
            seen |= 2;
            if (word(cur, 0x0016DF44) & 1)
                alphaTest = 1;
        } else if (reg == 0x107) {
            seen |= 1;
            if (word(cur, 0x0016DF2C) & 0x1000)
                noDepthWrite = 0;
        }
        if (seen == 3 || next == end)
            return;
        load(next, 0x0016DF74);
    }
}

// 0x0058BAF0: the render manager's uniform record for the shader the word at `shaderAt` names (the one whose +0x04
// is that shader's record), or null. FIX (A): no manager, or a null record in its table, is read through null.
UniformRecord* uniformFor(const H3dResource& h, BchRef shaderAt) {
    const BchShaderSetUp* want = nullptr;
    bool none = true;
    if (bchIsSet(h, shaderAt, 0x0016DCA8)) {
        none = false;
        const BchTarget t = bchTarget(h, shaderAt, 0x0016DCA8);
        for (const BchShaderSetUp& su : t.file->shaders)
            if (t.place == su.record.section && t.ref.offset == su.record.offset)
                want = &su;
    }
    RenderMgr* const mgr = RenderMgr::sInstance;
    if (!mgr)
        originalFaults(0x0058BAF0, "no render manager: its uniform records read through null");
    const int32_t n = int32_t(mgr->uniformCount);
    for (int32_t i = 0; i < n; ++i) {
        UniformRecord* const r = mgr->uniforms[i];
        if (!r)
            originalFaults(0x0058BB1C, "a null uniform record in the render manager's table");
        if (none ? r->uniform == nullptr : (want && r->uniform == want))
            return r;
    }
    return nullptr;
}

}  // namespace

// 0x0016E460
BchModel::BchModel() {
    for (int i = 0; i < 3; ++i) {
        boxMin[i] = FLT_MAX;
        boxMax[i] = -FLT_MAX;
    }
}

// 0x0016DAD0. FIX (A): where a block has no room, or the file lacks what is read, the original reads or writes through
// null or past the file's part; ours stops with the instruction's address (docs/fixes.md).
void BchModel::load(sead::Heap* heap, BchResource* res, H3dResource* file, BchRef record) {
    const H3dResource& h = *file;
    resource = res;
    h3d = file;
    model = record;
    loaded = true;
    const uint8_t* const m = bchBytes(h, record, 0x94, 0x0016DAF4);
    h3dModelSizes(sizes, h, record, m, 3);   // 0x0056613C
    auto heapOf = [&](uint32_t faultAt) {
        sead::Heap* const hp = heap ? heap : sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
        if (!hp)
            originalFaults(faultAt, "no heap for a model's blocks: its allocation read through null");
        return hp;
    };
    for (Unit& u : units) {
        sead::Heap* const hp = heapOf(0x0016DB38);
        const uint32_t count = sizes[7] / BchMaterialState::k3dsSize;
        void* const states = hp->tryAlloc(sizes[0], 4, count * sizeof(BchMaterialState) + 4);
        void* const work = hp->tryAlloc(sizes[1], 4, sizes[1]);
        h3dBuildStates(u, h, record, sizes, states, work, work ? sead::Heap::address3ds(work) : 0);   // 0x00566A28
        for (uint32_t i = 0; i < u.count; ++i)
            if (!(u.states[i].flags & 1))
                u.states[i].flags = uint16_t(u.states[i].flags & ~0x100u);
        u.m08 = -1;
        u.m08Written = true;
    }
    unit = &units[0];
    {
        sead::Heap* const hp = heapOf(0x0016DC00);
        skeletonBlock = hp->tryAlloc(sizes[2], 4, sizes[2]);
        h3dBuildSkeleton(skeleton, h, record, m, sizes, skeletonBlock,   // 0x00566350
                         skeletonBlock ? sead::Heap::address3ds(skeletonBlock) : 0);
    }
    const uint32_t materials = le16(m + 0x38);
    if (int32_t(materials) > 0) {
        void* const p = sead::allocFromHeap(materials * 4, heap, 4, materials * sizeof(UniformRecord*));   // 0x0010CEE0
        if (p) {
            uniforms = static_cast<UniformRecord**>(p);
            uniformCount = materials;
        }
    }
    for (uint32_t i = 0; i < materials; ++i) {
        const BchRef mat = h3dMaterialAt(h, record, i, 0x0016DC8C);
        if (!bchIsSet(h, mat, 0x0016DC9C))
            originalFaults(0x0016DCA8, "a material with no parameters: its shader read through null");
        const BchTarget pt = bchTarget(h, mat, 0x0016DC9C);
        UniformRecord* const r = uniformFor(*pt.file, plus(pt.ref, 8));
        if (!uniforms)
            originalFaults(0x0016DCB4, "no room for a model's uniform records: stored through null");
        uniforms[uniformCount > i ? i : 0] = r;
    }
    if (int32_t(materials) > 0) {
        void* const p = sead::allocFromHeap(materials, heap, 4, materials);
        if (p) {
            noDepthWrite = static_cast<uint8_t*>(p);
            noDepthWriteCount = materials;
        }
    }
    for (uint32_t i = 0; int32_t(i) < int32_t(noDepthWriteCount); ++i)
        noDepthWrite[i] = 1;
    if (int32_t(materials) > 0) {
        void* const p = sead::allocFromHeap(materials, heap, 4, materials);
        if (p) {
            alphaTest = static_cast<uint8_t*>(p);
            alphaTestCount = materials;
        }
    }
    for (uint32_t i = 0; int32_t(i) < int32_t(alphaTestCount); ++i)
        alphaTest[i] = 0;
    if (int32_t(materials) > 0) {
        void* const p = sead::allocFromHeap(materials * 4, heap, 4, materials * sizeof(BchWordFrom));
        if (p) {
            commandLists = static_cast<BchWordFrom*>(p);
            commandListCount = materials;
            for (uint32_t i = 0; i < materials; ++i)
                new (&commandLists[i]) BchWordFrom();
        }
    }
    for (uint32_t i = 0; int32_t(i) < int32_t(noDepthWriteCount); ++i) {
        const BchRef mat = h3dMaterialAt(h, record, i, 0x0016DE24);
        if (!bchIsSet(h, mat, 0x0016DE34))
            originalFaults(0x0016DE40, "a material with no parameters: its command list read through null");
        const BchTarget pt = bchTarget(h, mat, 0x0016DE34);
        bchBytes(*pt.file, plus(pt.ref, 0xD0), 4, 0x0016DE40);
        if (!commandLists)
            originalFaults(0x0016DE44, "no room for a model's command lists: stored through null");
        commandLists[commandListCount > i ? i : 0] = {pt.file, plus(pt.ref, 0xD0)};
        uint8_t depth = 1, alpha = 0;
        readCommandFlags(*pt.file, pt.ref, depth, alpha);
        noDepthWrite[noDepthWriteCount > i ? i : 0] = depth;
        if (!alphaTest)
            originalFaults(0x0016E034, "no room for a model's alpha flags: stored through null");
        alphaTest[alphaTestCount > i ? i : 0] = alpha;
    }

    // 0x0016E044: the bounding box of each shape's "OBBox" (its user data, +0x34: a center, a 3x3 orientation at +0x0C
    // and a size at +0x30), over the shapes up to the first with no user data.
    float lo[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, hi[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    bool found = false;
    for (uint32_t i = 0; i < le32(m + 0x44); ++i) {
        const BchTarget shapes = bchTarget(h, plus(record, 0x40), 0x0016E0A4);
        const BchRef shape = plus(shapes.ref, 0x38 * i);
        if (!bchIsSet(*shapes.file, plus(shape, 0x34), 0x0016E0AC))
            break;
        const BchTarget user = bchTarget(*shapes.file, plus(shape, 0x34), 0x0016E0AC);
        const uint16_t k = findName(*user.file, plus(user.ref, 4), kBoxName, sizeof kBoxName - 1);   // 0x00564ABC
        if (k == 0xFFFF)
            continue;
        const BchTarget entries = bchTarget(*user.file, user.ref, 0x0016E0F0);
        const BchTarget box = bchTarget(*entries.file, plus(entries.ref, 12 * uint32_t(k) + 8), 0x0016E0F8);
        const uint8_t* const b = bchBytes(*box.file, box.ref, 0x3C, 0x0016E100);
        float center[3], orientation[9], half[3];
        floats(center, b, 3);
        floats(orientation, b + 0xC, 9);
        floats(half, b + 0x30, 3);
        vec3_scale(half, half, 0.5f);   // 0x00115D70
        for (const auto& corner : kCorners) {
            float c[3];
            vec3_mul(c, corner, half);                     // 0x00115C8C
            mtx33_transform_vector(c, orientation, c);     // 0x00115CE4
            vec3_add(c, c, center);                        // 0x00115C54
            for (int a = 0; a < 3; ++a) {
                if (albw_fcmp_gt(lo[a], c[a]))
                    lo[a] = c[a];
                if (albw_fcmp_le(hi[a], c[a]))
                    hi[a] = c[a];
            }
        }
        found = true;
    }
    if (!found)
        return;
    for (int a = 0; a < 3; ++a)
        center[a] = (lo[a] + hi[a]) * 0.5f;
    const float ex = (hi[0] - lo[0]) * 0.5f, ey = (hi[1] - lo[1]) * 0.5f, ez = (hi[2] - lo[2]) * 0.5f;
    if (albw_fcmp_gt(ex, ey))
        radius = albw_fcmp_gt(ex, ez) ? ex : ez;
    else
        radius = albw_fcmp_gt(ey, ez) ? ey : ez;
    for (int a = 0; a < 3; ++a) {
        boxMin[a] = lo[a];
        boxMax[a] = hi[a];
    }
}

// 0x0016E354. The words of +0xFC are the lists' places as load read them, in the commands as read, which stay where they
// are when the commands move: each is what the file's word holds again, so only the places the original goes through to
// store it are read here.
void BchModel::takeTextures(sead::Heap* heap) {
    for (Unit& u : units) {
        u.m08 = -1;
        for (uint32_t i = 0; i < u.count; ++i) {
            h3dTakeTextures(*h3d, model, uint16_t(i), u.states[i]);
            u.states[i].flags |= 0x100;
        }
    }
    for (uint32_t i = 0; int32_t(i) < int32_t(commandListCount); ++i)
        if (!bchIsSet(*h3d, h3dMaterialAt(*h3d, model, i, 0x0016E3F0), 0x0016E40C))
            originalFaults(0x0016E418, "a material with no parameters: its command list's word stored through null");
    if (instances.count == 0)
        return;
    for (sead::ListNode* n = instances.front(); n != instances.end(); n = n->next)
        static_cast<sead::TListMember<ModelInstance>*>(n)->data->takeTextures(heap);
}

namespace {

// The heap a model's build asks: the one given, else the current one. FIX (A): with neither, the original calls
// through null at `faultAt`.
sead::Heap* heapFor(sead::Heap* heap, uint32_t faultAt) {
    sead::Heap* const hp = heap ? heap : sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
    if (!hp)
        originalFaults(faultAt, "no heap for a model instance's block: its allocation calls through null");
    return hp;
}

}  // namespace

// 0x00522E1C
void BchModel::buildSkeleton(BchSkeleton& sk, sead::Heap* heap) const {
    sead::Heap* const hp = heapFor(heap, 0x00522E40);
    void* const block = hp->tryAlloc(sizes[2], 4, sizes[2]);
    sk.block = block;
    const uint8_t* const m = bchBytes(*h3d, model, 0x94, 0x00522E60);
    h3dBuildSkeleton(sk, *h3d, model, m, sizes, block, block ? sead::Heap::address3ds(block) : 0);   // 0x00566350
}

// 0x00522E7C
void BchModel::buildStates(BchStateSet& set, sead::Heap* heap, sead::Heap* workHeap) const {
    sead::Heap* const hp = heapFor(heap, 0x00522EA4);
    sead::Heap* const work = workHeap ? workHeap : hp;
    const uint32_t count = sizes[7] / BchMaterialState::k3dsSize;
    void* const states = hp->tryAlloc(sizes[0], 4, count * sizeof(BchMaterialState) + 4);
    void* const workBlock = work->tryAlloc(sizes[1], 4, sizes[1]);
    h3dBuildStates(set, *h3d, model, sizes, states, workBlock, workBlock ? sead::Heap::address3ds(workBlock) : 0);
    for (uint32_t i = 0; i < set.count; ++i)
        if (!(set.states[i].flags & 1))
            set.states[i].flags = uint16_t(set.states[i].flags & ~0x100u);
}

// 0x00522F44
void BchModel::buildBits(BchBits& bits, sead::Heap* heap) const {
    sead::Heap* const hp = heapFor(heap, 0x00522F68);
    void* const block = hp->tryAlloc(sizes[3], 4, sizes[3]);
    bits.block = block;
    const uint8_t* const m = bchBytes(*h3d, model, 0x94, 0x00522F88);
    h3dBuildBits(bits, *h3d, model, m, sizes, block, block ? sead::Heap::address3ds(block) : 0);   // 0x005666D4
}

// 0x00522FA4. The view is the caller's stack: its box and planes are left as they were, and neither is used.
void BchModel::buildCulling(BchCulling& c, sead::Heap* heap, sead::Heap* runsHeap) const {
    sead::Heap* const hp = heapFor(heap, 0x00522FD0);
    sead::Heap* const runsHp = runsHeap ? runsHeap : hp;
    void* const boxes = hp->tryAlloc(sizes[4], 4, h3dNodeBoxesHostBytes(*h3d, model));
    c.boxesBlock = boxes;
    h3dBuildNodeBoxes(c.boxes, c.boxesAt, c.boxCount, *h3d, model, sizes, boxes,
                      boxes ? sead::Heap::address3ds(boxes) : 0);   // 0x00566D08
    void* const runs = runsHp->tryAlloc(sizes[5], 4, h3dRunsHostBytes(*h3d, model));
    c.runsBlock = runs;
    h3dBuildRuns(c.runs, c.runsAt, c.runCount, *h3d, model, sizes, runs, runs ? sead::Heap::address3ds(runs) : 0);
    cullMeshes(c, H3dCullView(), 0x00523098);
}

// FIX (A): a mesh past the runs' entries is written past them by the original, or at address 8 (0x00568920) when a
// model has no records, so no entries; ours stops (docs/fixes.md).
void BchModel::cullMeshes(BchCulling& c, const H3dCullView& view, uint32_t faultAt) const {
    const uint32_t meshes = le32(bchBytes(*h3d, model, 0x48, faultAt) + 0x44);
    for (uint32_t i = 0; i < meshes; ++i) {
        if (i >= c.runCount)
            originalFaults(c.runCount ? faultAt : 0x00568920, "a mesh past its model's culling runs: written past them");
        const H3dNodeBoxes none;   // a mesh past the boxes' entries: read past them only when the view has a box or planes
        const BchTarget list = bchTarget(*h3d, BchRef{model.section, model.offset + 0x40}, faultAt);
        h3dCullMesh(*list.file, BchRef{list.ref.section, list.ref.offset + 0x38 * i}, c.runs[i],
                    i < c.boxCount ? c.boxes[i] : none, view);
    }
}

}  // namespace display
}  // namespace albw
