// A layout drawn by the interface object's drawer, and its panes' matrices (docs/startup-world.md, "Layout drawing").
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/game_sine.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/drawer_told.h"
#include "game/layout/draw.h"
#include "game/layout/layout.h"
#include "game/layout/pane_walk.h"

namespace nw {
namespace lyt {

namespace {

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

// 0x00568B68
void Pane::cornerFromOrigin(float out[2]) const {
    const uint32_t x = basePosition & 3, y = basePosition >> 2 & 3;
    out[0] = x == 0 ? size[0] * -0.5f : x == 2 ? -size[0] : 0.0f;
    out[1] = y == 0 ? size[1] * 0.5f : y == 2 ? size[1] : 0.0f;
}

void Pane::setGlobalAlpha(const MatrixContext& context) {
    globalAlpha = context.influenced && parent ? uint8_t(albw_f32_to_u32(float(alpha) * context.alpha)) : alpha;
}

// The pane's alpha with its parents', or false for one left out: hidden, or its alpha 0 and passed down (inlined in both
// computations). One left out that was to be computed is marked for the next time.
bool Pane::startMtx(const MatrixContext& context, bool force) {
    if (!(flags & 1) && !context.invisible) {
        if (force)
            flags = uint8_t((flags & 0xEF) | 0x10);
        return false;
    }
    setGlobalAlpha(context);
    if (alpha == 0 && (flags & 2) && !context.transparent) {
        if (force)
            flags = uint8_t((flags & 0xEF) | 0x10);
        return false;
    }
    return true;
}

// The pane's matrix, when it or a parent changed or `force`; whether its children's are to be made (the same code twice, in 0x003FF964
// and 0x0026E1B0). FIX (A): a pane placed by its parent's size with no parent, or with flag 0x20 and no matrix, reads through null in
// the original, where `readsParent` says for the first.
bool Pane::placeMtx(const MatrixContext& context, bool force, const uint32_t (&readsParent)[4]) {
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
            albw::originalFaults(readsParent[originX - 1], "a pane placed by no parent's width");
        if (originX == 1)
            tx = albw_vfp_mla(tx, -parent->size[0], 0.5f);
        else if (originX == 2)
            tx = albw_vfp_mla(tx, parent->size[0], 0.5f);
        if ((originY == 1 || originY == 2) && !parent)
            albw::originalFaults(readsParent[originY + 1], "a pane placed by no parent's height");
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
    return dirty;
}

// 0x003FF964
void Pane::calculateMtx(MatrixContext& context, bool force) {
    if (!startMtx(context, force))
        return;
    const bool dirty = placeMtx(context, force, {0x003FFAD8, 0x003FFAE8, 0x003FFB0C, 0x003FFB1C});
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

// 0x0026E1B0. A part drawn by another needs no matrix but its own, and its children's alphas only to say whether they show: they don't have the
// part's own in them, and those further down keep what they had. One that is left out keeps what it had of `shown` too.
void GameParts::calculateMtx(MatrixContext& context, bool force) {
    if (drawnByFirst && !drawsForOthers) {
        if (!startMtx(context, force))
            return;
        placeMtx(context, force, {0x0026E398, 0x0026E3A8, 0x0026E3B8, 0x0026E3C8});
        for (Pane* c = firstChild(*this); c; c = nextSibling(*c, *this))
            if ((c->flags & 1) || context.invisible)
                c->setGlobalAlpha(context);
    } else {
        Pane::calculateMtx(context, force);   // 0x003FF964
        if (!drawsForOthers)
            return;
    }
    shown.num = 0;
    ShownWalk(&shown).run(*this);   // 0x0067F578
}

// Slots +0x44: 0x003FFE90, 0x00405EEC, 0x004054B4, 0x0040500C, 0x00400634
bool Pane::accept(DrawVisitor& v) { return v.pane(*this); }
bool Bounding::accept(DrawVisitor& v) { return v.bounding(*this); }
bool Picture::accept(DrawVisitor& v) { return v.picture(*this); }
bool Window::accept(DrawVisitor& v) { return v.window(*this); }
bool Parts::accept(DrawVisitor& v) { return v.parts(*this); }

bool DrawVisitor::pane(Pane& p) { return !(p.flags & 2) || p.alpha != 0; }
bool DrawVisitor::bounding(Bounding& p) { return !(p.flags & 2) || p.alpha != 0; }
bool DrawVisitor::window(Window& w) {
    if (w.globalAlpha)
        commands = drawer->window(commands, w, *info);   // slot +0x30
    return !(w.flags & 2) || w.alpha != 0;
}
// The game's part's bytes are read of any part; a part of the library's own class is smaller.
bool DrawVisitor::parts(Parts& p) {
    auto& part = static_cast<GameParts&>(p);
    if (part.drawnByFirst)
        return false;
    if (part.drawsForOthers) {
        if (part.globalAlpha)
            commands = drawer->batch(commands, part.batch, *info);   // 0x005036A0
        return false;
    }
    return !(part.flags & 2) || part.alpha != 0;
}

// 0x0067F3A8
void walkPanes(DrawVisitor& visitor, Pane& root) {
    walkTree(root, [&](Pane& p) { return (p.flags & 1) && p.accept(visitor); }, [](Pane&) {});
}

}  // namespace lyt
}  // namespace nw

namespace albw {

namespace {

// The bytes of `buffer` copied after `to`; the word after its last whole one.
uint32_t* appendBuffer(uint32_t* to, const font::CommandBuffer& buffer) {
    mem_copy(to, buffer.base, buffer.used);   // 0x00110D44
    if (drawer_told::told && buffer.used)
        drawer_told::told->call(buffer.base);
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

// 0x00420028 (slot +0x0C), and 0x00420074
uint32_t* FontDrawer::beginCommands(uint32_t* commands, uint32_t options) {
    m61C[1] = 0;
    m61C[2] = 0;
    m61C[0] = 0;
    m62A = 7;
    m628 = 1;
    commands = forgetTextures(commands, false);
    if (!(options & 1)) {
        static const uint32_t kStart[8] = {0, 0x0002006F, 0, 0x00200080, 0, 0, 0x1000, 0x000B0080};
        std::memcpy(commands, kStart, sizeof kStart);
        drawer_told::tell(drawer_told::TextureUse());
        commands = appendBuffer(commands + 8, rect.commands);
    }
    m35 = 1;
    calls.first = nullptr;
    for (uint8_t& b : deltas)
        b = 0;
    return commands;
}

// 0x0041F734: the projection kept, then sent with the four floats after it (+0x78) as the vertex shader's constants
// from c0 (0x0041F3C0, five rows)
uint32_t* FontDrawer::setProjection(uint32_t* commands, const float projection[16]) {
    std::memcpy(m38, projection, sizeof m38);
    float rows[5][4];
    std::memcpy(rows, m38, sizeof m38);
    std::memcpy(rows[4], m78, sizeof m78);
    return loadUniforms(commands, rows, 0, 5);
}

// 0x00503634 (the game's drawer's slot +0x24)
uint32_t* UiTextDrawer::draw(uint32_t* commands, nw::lyt::Layout* layout, Object70B800Matrices& info) {
    if (!commands || !info.mC0 || !layout->rootPane)
        return commands;
    info.mB0 = layout;
    nw::lyt::DrawVisitor visitor(commands, &info, this);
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
    commands = drawIfWaiting(commands);
    m35 = 0;
    colorRow = 0;
    colorRowFlushed = 0;
    texRow = 0;
    texRowFlushed = 0;
    return options & 1 ? commands : appendBuffer(commands, rect.tail);
}

}  // namespace albw
