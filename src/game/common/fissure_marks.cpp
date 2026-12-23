// The marks of the fissures on the field map (fissure_marks.h), decompiled by hand.
#include "game/common/fissure_marks.h"

#include <cstring>

#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/not_ported.h"
#include "game/crt/float_to_s64.h"

namespace albw {

namespace {

// 0x0070B8E0, as the static initializer 0x005CDA9C sets it: what of the field map is at the middle of its picture.
constexpr float kOrigin[2] = {145.0f, -102.0f};

// The sine of an angle in 2^32 to a turn, by the game's table (0x006C3AB8).
float sineOf(uint32_t angle) {
    const albw_crt::GameSineRow& row = albw_crt::game_sine_rows()[angle >> 24];
    const float share = float(angle & 0xFFFFFF) * 5.9604644775390625e-08f;   // 2^-24
    return row.sin + row.dsin * share;
}

}  // namespace

FissureMarks::FissureMarks() {
    m0F = 0x19;
    for (auto& color : colors)
        for (float& v : color)
            v = 1.0f;
    for (int32_t i = kMarks - 1; i >= 0; --i) {
        marks[i].nextFree = free;
        free = &marks[i];
    }
}

FissureMesh& FissureMarks::meshOf(void* mesh, uint32_t reader) const {
    if (!mesh)
        originalFaults(reader, "a mesh the fissures' marks do not have");
    return *static_cast<FissureMesh*>(mesh);
}

void FissureMarks::draw(UiTextDrawer&, Object70B800Matrices&) { notPorted(0x002C0E38); }

void FissureMarks::update() {
    if (used.count == 0)
        return;
    phase = phase + 0.003f;
    const uint32_t angle = uint32_t(float_bits_to_s64(albw_f32_bits(3.14159274f * phase * 683565248.0f)));   // 0x00114608
    const float r = sineOf(angle), g = sineOf(angle + 0x55555555u), b = sineOf(angle + 0xAAAAAAAAu);
    const float share[kKinds] = {blend, 1.0f - blend};
    for (int32_t i = 0; i < kKinds; ++i) {
        const float color[4] = {r, g, b, share[i]};
        std::memcpy(colors[i], color, sizeof color);
    }
    const sead::PtrArrayImpl& set = meshes[current].array;
    for (int32_t i = 0; i != set.ptrNum; ++i)
        meshOf(set.ptrs[i], 0x001138F4).vertex.setConstant(colorSymbol, 4, colors[i]);   // 0x00112EA0
}

void FissureMarks::clear() {
    for (sead::ListNode* n = used.front(); n != used.end();) {
        sead::ListNode* const next = n->next;
        used.erase(n);   // 0x0010F1F8
        Mark* const mark = static_cast<sead::TListNode<Mark>*>(n)->data;
        mark->nextFree = free;
        free = mark;
        n = next;
    }
}

// FIX (A): with fewer than 116 in use and none free, which can't be, the original goes through null.
void FissureMarks::add(const float place[2], uint32_t kind) {
    if (used.count >= capacity)
        return;
    Mark* const mark = free;
    if (!mark)
        originalFaults(0x0010F1E4, "no free mark for a fissure");
    free = mark->nextFree;
    used.pushBack(&mark->link);   // 0x0010F1DC
    const float w = 4.0f, h = kind == kLarge ? 8.0f : 4.0f;
    const float corners[6][3] = {{-w, -h, 1.0f}, {-w, h, 1.0f}, {w, h, 1.0f}, {-w, -h, 1.0f}, {w, h, 1.0f}, {w, -h, 1.0f}};
    for (int k = 0; k < 6; ++k) {
        mark->corners[k][0] = corners[k][0] - place[0];
        mark->corners[k][1] = corners[k][1] - place[1];
        mark->corners[k][2] = corners[k][2];
    }
    mark->kind = kind;
}

// Every mesh is given the first kind's color: the next update gives each its own.
void FissureMarks::build() {
    current = 1 - current;
    const sead::PtrArrayImpl& set = meshes[current].array;
    for (int32_t i = 0; i != set.ptrNum; ++i)
        meshOf(set.ptrs[i], 0x002C0B84).quads = 0;
    for (sead::ListNode* n = used.front(); n != used.end(); n = n->next) {
        const Mark& mark = *static_cast<sead::TListNode<Mark>*>(n)->data;
        float corners[6][3];
        for (int k = 0; k < 6; ++k) {
            corners[k][0] = mark.corners[k][0] - kOrigin[0];
            corners[k][1] = mark.corners[k][1] - kOrigin[1];
            corners[k][2] = mark.corners[k][2];
        }
        FissureMesh& mesh = meshOf(uint32_t(set.ptrNum) > mark.kind ? set.ptrs[mark.kind] : nullptr, 0x002C0C1C);
        const uint32_t at = mesh.quads * FissureMesh::kQuadFloats;
        if (mesh.quads >= FissureMesh::kMaxQuads || at >= FissureMesh::kFloats)
            continue;
        std::memcpy(mesh.positions + at, corners, sizeof corners);   // 0x0010E3C4
        ++mesh.quads;
    }
    for (int32_t i = 0; i != set.ptrNum; ++i) {
        FissureMesh& mesh = meshOf(set.ptrs[i], 0x002C0CA8);
        mesh.vertexCount = mesh.quads * FissureMesh::kQuadVertices;
        mesh.vertex.setConstant(colorSymbol, 4, colors[0]);   // 0x00112EA0
    }
}

}  // namespace albw
