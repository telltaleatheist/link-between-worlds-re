// Where in an effect file each number of an emitter's data is (effect_system.h, EmitterData).
#ifndef ALBW_GAME_EFFECT_EFFECT_DATA_H
#define ALBW_GAME_EFFECT_EFFECT_DATA_H

#include <cstdint>

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// Each of them given to `v` with its offset, but for +0x138, which the file's set-up makes (EffectEmitter::m138). `v` has a function
// for each kind: u8, u16, s16, u32, s32 and f32, u32s and f32s for several, and `on`, `pulse` and `trail` for what a halfword
// says is so many bytes on.
template <class V> void visitData(V& v, EmitterData& d) {
    v.u32(0x4, d.flags);
    v.u8(0x17D, d.keepsEmitting);
    v.u8(0x17E, d.pointList);
    v.u8(0x17F, d.randomStart);
    v.u8(0x181, d.byDistance);
    v.u8(0x182, d.cap);
    v.u8(0x183, d.jitters);
    for (uint32_t k = 0; k < 3; ++k)
        v.u8(0x184 + k, d.flips[k]);
    v.f32s(0x208, d.scale, 3);
    v.f32s(0x214, d.angles, 3);
    v.f32s(0x220, d.translation, 3);
    v.f32s(0x22C, d.jitterRange, 6);
    v.s32(0x250, d.shape);
    v.f32s(0x254, d.size, 3);
    v.s32(0x260, d.startAngle);
    v.u32(0x264, d.arc);
    v.f32(0x268, d.spacedJitter);
    v.f32(0x26C, d.fill);
    v.f32(0x270, d.capAngle);
    v.f32s(0x274, d.axis, 3);
    v.f32(0x280, d.m280);
    v.f32(0x2B4, d.distanceStep);
    v.f32(0x2B8, d.distanceMax);
    v.f32(0x2BC, d.distanceMin);
    v.f32(0x2C0, d.distanceThreshold);
    v.f32(0x2C4, d.emitCount);
    v.s32(0x2C8, d.emitStart);
    v.s32(0x2CC, d.emitEnd);
    v.s32(0x2D0, d.waitBase);
    v.s32(0x2D4, d.waitRange);
    v.f32(0x2DC, d.speed);
    v.f32(0x2E0, d.speedRandom);
    v.f32s(0x2E4, d.direction, 3);
    v.f32(0x2F0, d.coneAngle);
    v.f32s(0x2F4, d.randomVelocity, 3);
    v.f32(0x314, d.randomOffset);
    v.f32(0x310, d.push);
    v.f32(0x318, d.inherit);
    v.s32(0x31C, d.m31C);
    v.s32(0x320, d.lifeRange);
    v.s32(0x328, d.childKind);
    v.u8(0x33B, d.cellsAcross);
    v.u8(0x33D, d.cellCount);
    v.f32s(0x368, d.cellSize, 2);
    v.u32s(0x374, d.cellOffset, 2);
    v.f32s(0x37C, d.m37C.base, 2);
    v.f32s(0x384, d.m37C.range, 2);
    v.f32s(0x394, d.m394.base, 2);
    v.f32s(0x39C, d.m394.range, 2);
    v.f32s(0x3A8, d.m3A8, 2);
    v.u8(0x3B3, d.cellsAcross2);
    v.u8(0x3B5, d.cellCount2);
    v.f32s(0x3E0, d.cellSize2, 2);
    v.f32s(0x3F4, d.m3F4.base, 2);
    v.f32s(0x3FC, d.m3F4.range, 2);
    v.f32s(0x40C, d.m40C.base, 2);
    v.f32s(0x414, d.m40C.range, 2);
    v.f32s(0x420, d.m420, 2);
    v.s32(0x428, d.colorChoice[0]);
    v.s32(0x42C, d.colorChoice[1]);
    for (uint32_t c = 0; c < 2; ++c)
        for (uint32_t r = 0; r < 3; ++r) {
            v.u32s(0x430 + 0x30 * c + 0x10 * r, d.colors[c][r].words, 3);
            v.u32(0x43C + 0x30 * c + 0x10 * r, d.colors[c][r].m0C);
        }
    v.f32(0x4B8, d.colorScale);
    v.f32(0x4BC, d.alpha);
    v.f32(0x4C0, d.alphaIn);
    v.f32(0x4C4, d.alphaOut);
    v.s32(0x4C8, d.alphaInEnd);
    v.s32(0x4CC, d.alphaOutStart);
    v.s32(0x4D8, d.scaleInEnd);
    v.s32(0x4DC, d.scaleOutStart);
    v.f32(0x4E0, d.scaleRandom);
    v.f32s(0x4E4, d.baseScale, 2);
    v.f32s(0x4EC, d.scaleStart, 2);
    v.f32s(0x4F4, d.scaleIn, 2);
    v.f32s(0x4FC, d.scaleOut, 2);
    v.f32s(0x508, d.angle, 3);
    v.f32s(0x514, d.spin, 3);
    v.f32s(0x520, d.angularVelocity, 3);
    v.f32s(0x52C, d.angularRandom, 3);
    v.f32(0x53C, d.fadeStep);
    v.f32(0x14, d.size14);
    v.s32(0x34, d.slotHandler);
    v.u8(0x17B, d.worldGravity);
    v.u8(0x180, d.drawsParticles);
    v.f32(0x300, d.drag);
    v.f32s(0x304, d.gravity, 3);
    v.f32s(0x32C, d.m32C, 2);
    v.f32(0x334, d.m334);
    for (uint32_t t = 0; t < 2; ++t) {
        const uint32_t at = t ? 0x3B0 : 0x338;
        TexturePattern& p = d.patterns[t];
        v.u8(at + 1, p.random);
        v.u8(at + 2, p.once);
        v.s16(at + 8, p.frames);
        v.s16(at + 0xA, p.count);
        for (uint32_t i = 0; i < sizeof p.cells; ++i)
            v.u8(at + 0xC + i, p.cells[i]);
    }
    v.u32(0x188, d.particleFlags);
    v.f32s(0x3EC, d.scroll98, 2);
    v.f32s(0x404, d.scrollA0, 2);
    v.f32(0x41C, d.scroll8C);
    v.f32(0x504, d.stretch);
    v.f32(0x538, d.spinDrag);
    v.f32s(0x38C, d.scroll2, 2);
    v.f32(0x3A4, d.scroll70);
    for (uint32_t c = 0; c < 2; ++c) {
        for (uint32_t k = 0; k < 3; ++k)
            v.s32(0x490 + 8 * k + 4 * c, d.colorMarks[k][c]);
        v.s32(0x4A8 + 4 * c, d.colorRepeat[c]);
        v.s32(0x4B0 + 4 * c, d.colorRandom[c]);
    }
    v.s32(0x0, d.kind);
    v.u32(0x548, d.childFlags);
    v.u16(0x54C, d.fieldBits);
    v.u16(0x54E, d.pulseFlags);
    v.u16(0x550, d.trailFlags);
    v.on(0x556, d.fields);
    v.pulse(0x558, d.pulse);
    v.trail(0x55A, d.trail);
    v.s32(0x560, d.childCount);
    v.s32(0x564, d.childStart);
    v.s32(0x568, d.childLife);
    v.s32(0x56C, d.childEvery);
    v.u32(0x570, d.childMotion);
    v.f32(0x574, d.childInherit);
    v.f32(0x578, d.childBurst);
    v.f32s(0x57C, d.childRandomVelocity, 3);
    v.f32(0x588, d.childOffset);
    v.f32s(0x630, d.childFirstColor, 3);
    v.f32s(0x63C, d.childColor, 3);
    v.f32(0x64C, d.childAlpha);
    v.f32(0x650, d.childAlphaEnd);
    v.f32(0x654, d.childAlphaStart);
    v.f32(0x658, d.childScaleShare);
    v.f32s(0x65C, d.childScale, 2);
    v.f32(0x664, d.childScaleRandom);
    v.s32(0x668, d.childAxis);
    v.f32s(0x66C, d.childAngle, 3);
    v.f32s(0x678, d.childAngleRandom, 3);
    v.f32s(0x684, d.childSpin, 3);
    v.f32s(0x690, d.childSpinRandom, 3);
    v.f32(0x69C, d.childSpinDrag);
    for (uint32_t k = 0; k < 3; ++k)
        v.u8(0x6A0 + k, d.childFlips[k]);
    v.f32s(0x6A4, d.child6A4, 2);
    v.f32s(0x6AC, d.childGravity, 3);
    v.s32(0x6B8, d.childAlphaOutStart);
    v.s32(0x6BC, d.childAlphaInEnd);
    v.s32(0x6C0, d.childScaleOutStart);
    v.f32s(0x6C4, d.childScaleEnd, 2);
    v.u16(0x6CC, d.childCellCount);
    v.u8(0x6CE, d.childCellsAcross);
    v.f32s(0x6D0, d.childCellSize, 2);
    for (uint32_t i = 0; i < sizeof d.childCells; ++i)
        v.u8(0x6D8 + i, d.childCells[i]);
    v.s16(0x6F8, d.childFrames);
    v.s16(0x6FA, d.childPatternCount);
    v.u8(0x6FC, d.childOnce);
    v.f32(0x708, d.childDrag);
    v.s32(0x8, d.seed);
    v.u32(0x14C, d.primitive);
    v.u32(0x190, d.ownMatrices);
    v.f32s(0x284, d.m284, 3);
    v.f32s(0x290, d.m290, 3);
    v.f32s(0x2A0, d.m2A0, 3);
    v.f32(0x2B0, d.m2B0);
    v.f32(0x2D8, d.shapeSpeed);
    v.s32(0x324, d.drawnAs);
    v.u32(0x544, d.shader);
    v.u32(0x594, d.childPrimitive);
    v.s32(0x5A0, d.childDrawnAs);
    v.u32(0x738, d.childShader);
    for (uint32_t k = 0; k < 2; ++k) {
        const uint32_t at = k ? 0x70C : 0x150;
        EmitterLook& l = k ? d.childLook : d.look;
        v.u32(at + 0x4, l.count);
        v.u32(at + 0x8, l.words);
        v.u8(at + 0xC, l.b0C);
        v.u8(at + 0xD, l.b0D);
        v.u8(at + 0xE, l.b0E);
        v.u8(at + 0xF, l.b0F);
        v.u32(at + 0x14, l.m14);
        v.u32(at + 0x18, l.colorCommands);
        v.u8(at + 0x1C, l.b1C);
        v.u8(at + 0x1D, l.b1D);
        v.s32(at + 0x20, l.colorRows[0]);
        v.s32(at + 0x24, l.colorRows[1]);
    }
}

}  // namespace effect
}  // namespace albw

#endif
