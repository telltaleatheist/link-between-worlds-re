// A layout drawn by the interface object's drawer, and its panes' matrices (docs/startup-world.md, "Layout drawing").
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/mtx_math.h"
#include "game/layout/draw.h"
#include "game/layout/layout.h"

namespace nw {
namespace lyt {

namespace {

// The first child as the walks read the list, and the next of `pane`; null at the end.
Pane* firstChild(const Pane& pane) {
    return pane.children.prev == &pane.children ? nullptr : static_cast<ItemLink<Pane>*>(pane.children.prev)->owner;
}
Pane* nextSibling(const Pane& pane, const Pane& parent) {
    return pane.link.prev == &parent.children ? nullptr : static_cast<ItemLink<Pane>*>(pane.link.prev)->owner;
}

const float kDegreesToUnits = albw_f32_from_bits(0x3F360B61);   // 256 units a turn

}  // namespace

// 0x0040001C
MatrixContext::MatrixContext(const albw::Object70B800Matrices& info)
    : drawer(info.mC0),
      view(info.m44),
      locationAdjust{info.mA4, info.mA8},
      adjusts(info.mC4 & 1),
      invisible(info.mC4 >> 1 & 1),
      transparent(info.mC4 >> 2 & 1) {}

// 0x0040430C
void Layout::calculateMtx(const albw::Object70B800Matrices& info, bool force) {
    if (!rootPane)
        return;
    MatrixContext context(info);
    rootPane->calculateMtx(context, force);   // slot +0x40
}

// 0x003FF964. FIX (A): a pane placed by its parent's size with no parent, or with flag 0x20 and no matrix, reads
// through null in the original.
void Pane::calculateMtx(MatrixContext& context, bool force) {
    if (!(flags & 1) && !context.invisible) {
        if (force)
            flags = uint8_t((flags & 0xEF) | 0x10);
        return;
    }
    globalAlpha = context.influenced && parent ? uint8_t(albw_f32_to_u32(float(alpha) * context.alpha)) : alpha;
    if (alpha == 0 && (flags & 2) && !context.transparent) {
        if (force)
            flags = uint8_t((flags & 0xEF) | 0x10);
        return;
    }
    bool dirty = (flags & 0x10) || force;
    const float* const p = parent ? parent->mtx : context.view;
    if (flags & 0x40) {   // its matrix is set by someone else
        dirty = true;
    } else if (flags & 0x20) {   // its own matrix, given whole
        dirty = true;
        if (!userMtx)
            albw::originalFaults(0x00114E84, "a pane's given matrix read through null");
        albw::mtx34_multiply(mtx, p, userMtx);   // 0x00114E74
    } else if (dirty) {
        flags &= 0xEF;
        float sx = scale[0], sy = scale[1];
        if (context.adjusts && (flags & 4)) {
            sx = sx * context.locationAdjust[0];
            sy = sy * context.locationAdjust[1];
        }
        float tx = translate[0], ty = translate[1];
        const float tz = translate[2];
        const uint32_t originX = basePosition >> 4 & 3, originY = basePosition >> 6;
        if ((originX == 1 || originX == 2) && !parent)
            albw::originalFaults(originX == 1 ? 0x003FFAD8 : 0x003FFAE8, "a pane placed by no parent's width");
        if (originX == 1)
            tx = albw_vfp_mla(tx, -parent->size[0], 0.5f);
        else if (originX == 2)
            tx = albw_vfp_mla(tx, parent->size[0], 0.5f);
        if ((originY == 1 || originY == 2) && !parent)
            albw::originalFaults(originY == 1 ? 0x003FFB0C : 0x003FFB1C, "a pane placed by no parent's height");
        if (originY == 1)
            ty = albw_vfp_mla(ty, parent->size[1], 0.5f);
        else if (originY == 2)
            ty = albw_vfp_mla(ty, -parent->size[1], 0.5f);
        if (!(rotate[0] == 0.0f && rotate[1] == 0.0f)) {
            float sinX, cosX, sinY, cosY, sinZ, cosZ;
            albw_crt::game_sin_cos(rotate[0] * kDegreesToUnits, &sinX, &cosX);   // 0x003E183C
            albw_crt::game_sin_cos(rotate[1] * kDegreesToUnits, &sinY, &cosY);
            albw_crt::game_sin_cos(rotate[2] * kDegreesToUnits, &sinZ, &cosZ);
            const float sinXsinY = sinX * sinY, cosXcosZ = cosX * cosZ, cosXsinZ = cosX * sinZ;
            const float own[12] = {
                sx * (cosY * cosZ),
                sy * (sinXsinY * cosZ - cosXsinZ),
                albw_vfp_mla(cosXcosZ * sinY, sinX, sinZ),
                tx,
                sx * (cosY * sinZ),
                sy * albw_vfp_mla(cosXcosZ, sinXsinY, sinZ),
                cosXsinZ * sinY - sinX * cosZ,
                ty,
                -(sx * sinY),
                sy * (sinX * cosY),
                cosX * cosY,
                tz,
            };
            albw::mtx34_multiply(mtx, p, own);
        } else if (rotate[2] != 0.0f) {
            float sn, cs;
            albw_crt::game_sin_cos(rotate[2] * kDegreesToUnits, &sn, &cs);
            const float own[12] = {sx * cs, -(sy * sn), 0.0f, tx, sx * sn, sy * cs, 0.0f, ty, 0.0f, 0.0f, 1.0f, tz};
            albw::mtx34_multiply(mtx, p, own);
        } else {
            for (uint32_t r = 0; r < 12; r += 4) {
                const float a = p[r], b = p[r + 1], c = p[r + 2], d = p[r + 3];
                mtx[r] = a * sx;
                mtx[r + 1] = b * sy;
                mtx[r + 2] = c;
                mtx[r + 3] = albw_vfp_mla(albw_vfp_mla(c * tz, b, ty), a, tx) + d;
            }
        }
    }
    const float alphaWas = context.alpha;
    const bool influencedWas = context.influenced;
    const bool passes = (flags & 2) && alpha != 0xFF;
    if (passes) {
        context.alpha = float(alpha) * context.alpha * albw_f32_from_bits(0x3B808081);   // 1/255
        context.influenced = true;
    }
    for (Pane* c = firstChild(*this); c; c = nextSibling(*c, *this))
        c->calculateMtx(context, dirty);   // slot +0x40
    if (passes) {
        context.alpha = alphaWas;
        context.influenced = influencedWas;
    }
}

void GameParts::calculateMtx(MatrixContext&, bool) { albw::notPorted(0x0026E1B0); }

// Slots +0x44: 0x003FFE90, 0x00405EEC, 0x004054B4, 0x0040500C, 0x00400634
bool Pane::accept(DrawVisitor& v) { return v.pane(*this); }
bool Bounding::accept(DrawVisitor& v) { return v.bounding(*this); }
bool Picture::accept(DrawVisitor& v) { return v.picture(*this); }
bool Window::accept(DrawVisitor& v) { return v.window(*this); }
bool Parts::accept(DrawVisitor& v) { return v.parts(*this); }

bool DrawVisitor::pane(Pane& p) { return !(p.flags & 2) || p.alpha != 0; }
bool DrawVisitor::bounding(Bounding& p) { return !(p.flags & 2) || p.alpha != 0; }
bool DrawVisitor::picture(Picture&) { albw::notPorted(0x0043729C); }
bool DrawVisitor::window(Window&) { albw::notPorted(0x00437244); }
bool DrawVisitor::parts(Parts&) { albw::notPorted(0x004371D8); }

// 0x0067F3A8
void walkPanes(DrawVisitor& visitor, Pane& root) {
    if (!(root.flags & 1) || !root.accept(visitor) || root.childCount == 0)
        return;
    for (Pane* pane = firstChild(root); pane;) {
        if ((pane->flags & 1) && pane->accept(visitor) && pane->childCount != 0) {
            if (Pane* const child = firstChild(*pane)) {
                pane = child;
                continue;
            }
        }
        Pane* next = nextSibling(*pane, *pane->parent);
        while (!next) {
            pane = pane->parent;
            if (pane == &root)
                return;
            next = nextSibling(*pane, *pane->parent);
        }
        pane = next;
    }
}

}  // namespace lyt
}  // namespace nw

namespace albw {

namespace {

// The bytes of `buffer` copied after `to`; the word after its last whole one.
uint32_t* appendBuffer(uint32_t* to, const font::CommandBuffer& buffer) {
    mem_copy(to, buffer.base, buffer.used);   // 0x00110D44
    return to + buffer.used / 4;
}

}  // namespace

// 0x00403F7C (the drawer's slot +0x20)
uint32_t* FontDrawer::begin(uint32_t* commands, Object70B800Matrices& info, uint32_t options) {
    commands = beginCommands(commands, options);   // slot +0x0C
    info.mB0 = nullptr;
    info.mC0 = this;
    info.mC0Written = true;
    return options & 1 ? commands : setProjection(commands, info.m04);
}

// 0x00420028 (slot +0x0C), its call of 0x00401E14 with no commands asked for (0x0041F7EC, not reached), and 0x00420074
uint32_t* FontDrawer::beginCommands(uint32_t* commands, uint32_t options) {
    m61C[1] = 0;
    m61C[2] = 0;
    m61C[0] = 0;
    m62A = 7;
    m628 = 1;
    m634[2] = 0;
    m634[10] = 0;
    m634[18] = 0;
    if (!(options & 1)) {
        static const uint32_t kStart[8] = {0, 0x0002006F, 0, 0x00200080, 0, 0, 0x1000, 0x000B0080};
        std::memcpy(commands, kStart, sizeof kStart);
        commands = appendBuffer(commands + 8, rect.commands);
    }
    m35 = 1;
    m60C[0] = 0;
    for (uint8_t& b : m5F8)
        b = 0;
    return commands;
}

// 0x0041F734: the projection kept, then sent with the four floats after it (+0x78) as the vertex shader's constants
// from c0 (0x0041F3C0, five rows)
uint32_t* FontDrawer::setProjection(uint32_t* commands, const float projection[16]) {
    std::memcpy(m38, projection, sizeof m38);
    uint32_t rows[20];
    std::memcpy(rows, m38, sizeof m38);
    std::memcpy(rows + 16, m78, sizeof m78);
    return vertexConstants(commands, rows, 0, 5);
}

// 0x0041F3C0
uint32_t* FontDrawer::vertexConstants(uint32_t* commands, const uint32_t* rows, uint8_t first, uint32_t count) {
    const uint32_t words = 4 * count;
    commands[0] = 0x80000000u | first;
    commands[1] = 0x000F02C0;
    commands[2] = rows[0];
    commands[3] = 0x000F02C1 | ((words << 20) - 0x100000);
    std::memcpy(commands + 4, rows + 1, 4 * (words - 1));
    commands[3 + words] = 0;
    return commands + 4 + words;
}

// 0x00503634 (the game's drawer's slot +0x24)
uint32_t* UiTextDrawer::draw(uint32_t* commands, nw::lyt::Layout* layout, Object70B800Matrices& info) {
    if (!commands || !info.mC0 || !layout->rootPane)
        return commands;
    info.mB0 = layout;
    nw::lyt::DrawVisitor visitor{commands, &info, this};
    nw::lyt::walkPanes(visitor, *layout->rootPane);   // 0x0067F3A8
    info.mB0 = nullptr;
    return visitor.commands;
}

// 0x00403F18
uint32_t* FontDrawer::end(uint32_t* commands, Object70B800Matrices& info, uint32_t options) {
    commands = endCommands(commands, options);   // slot +0x10
    info.mC0 = nullptr;
    info.mB0 = nullptr;
    return commands;
}

// 0x0041FFA0 (slot +0x10), with 0x0041FFDC
uint32_t* FontDrawer::endCommands(uint32_t* commands, uint32_t options) {
    if (!commands)
        return nullptr;
    if (rect.setUpDone)   // +0x30: what is still to be sent
        notPorted(0x00401D90);
    m35 = 0;
    m31 = 0;
    m32 = 0;
    m33 = 0;
    m34 = 0;
    return options & 1 ? commands : appendBuffer(commands, rect.tail);
}

}  // namespace albw
