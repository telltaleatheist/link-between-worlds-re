// Where each member of the effect system's objects is on the 3DS, for the tests that load them from the original's bytes or write
// them in its layout. `v` has a function for each kind of member: u8, s8, u16, u32, s32, f32, u32s and f32s for several, ptr for an object
// of the tests' own, raw for a buffer, words for commands, matrix and offsets.
#ifndef ALBW_TESTS_OBJECTS_EFFECT_VISITS_H
#define ALBW_TESTS_OBJECTS_EFFECT_VISITS_H

#include <cstdint>

#include "game/effect/effect_data.h"
#include "game/effect/effect_system.h"

namespace objtest {
namespace effect_visits {

using namespace albw::effect;

template <class V> void visit(V& v, EmitterRate& r, uint32_t at = 0) {   // but for its +0x10, its emitter
    v.f32(at, r.m00);
    v.f32(at + 0x4, r.rate);
    v.f32(at + 0x8, r.life);
    v.u32(at + 0xC, r.m0C);
}

template <class V> void visit(V& v, EffectSystem& s) {
    for (uint32_t i = 0; i < 64; ++i) {
        v.ptr(0x20 + 4 * i, s.emitterLists[i]);
        v.ptr(0x120 + 4 * i, s.drawn[i]);
        v.ptr(0x220 + 4 * i, s.drawnLast[i]);
        v.ptr(0x340 + 4 * i, s.setLists[i]);
    }
    v.s32(0x328, s.emitterCount);
    v.ptr(0x32C, s.particles);
    v.u32(0x330, s.m330);
    v.ptr(0x33C, s.sets);
    v.u32(0x444, s.m444);
    v.s32(0x450, s.setMax);
    v.u32(0x45C, s.setLast);
    v.s32(0x44C, s.particleMax);
    v.u32(0x458, s.particleLast);
    v.s32(0x474, s.m474);
    v.s32(0x478, s.particlesTaken);
}

template <class V> void visit(V& v, Slot288& s) {
    v.ptr(0x0, s.system);
    v.s32(0x4, s.liveEmitters);
    v.s32(0x8, s.emitterCount);
    v.s32(0xC, s.generation);
    for (uint32_t i = 0; i < uint32_t(Slot288::kEmitters); ++i)
        v.ptr(0x10 + 4 * i, s.emitters[i]);
    for (uint32_t i = 0; i < uint32_t(Slot288::kEmitters); ++i) {
        visit(v, s.rates[i], 0x50 + 0x14 * i);
        v.ptr(0x60 + 0x14 * i, s.rates[i].emitter);
    }
    v.s32(0x190, s.resource);
    v.s32(0x194, s.record);
    v.u32(0x198, s.group);
    v.ptr(0x278, s.next);
    v.ptr(0x27C, s.prev);
    v.f32s(0x19C, s.matrixScaled, 12);
    v.f32s(0x1CC, s.matrix, 12);
    v.f32s(0x1FC, s.axisLength, 3);
    v.f32s(0x208, s.ownScale, 2);
    v.f32s(0x210, s.particleScale, 2);
    v.f32s(0x218, s.m218, 2);
    v.f32s(0x220, s.shapeScale, 3);
    v.f32s(0x22C, s.color, 3);
    v.f32(0x238, s.alpha);
    v.f32(0x23C, s.shapeSpeed);
    v.f32(0x240, s.speedScale);
    v.f32(0x244, s.speedRandomScale);
    v.f32s(0x248, s.velocity, 3);
    v.f32s(0x254, s.direction, 3);
    v.s32(0x260, s.startFrame);
    v.f32s(0x264, s.angle, 3);
    v.s32(0x270, s.offsetCount);
    v.offsets(0x274, s.offsets);
    v.u8(0x280, s.fades);
    v.u8(0x281, s.hasDirection);
    v.s8(0x282, s.held);
    v.u8(0x283, s.b283);
    v.u8(0x284, s.endless);
    v.u8(0x285, s.b285);
}

template <class V> void visit(V& v, SetSlot& s) {
    v.ptr(0x0, s.particle);
    v.s32(0x4, s.oldestPoint);
    v.s32(0x8, s.nextPoint);
    for (uint32_t i = 0; i < uint32_t(SetSlot::kPoints); ++i) {
        TrailPoint& p = s.points[i];
        const uint32_t at = 0xC + 0x58 * i;
        v.f32s(at, p.place, 3);
        v.f32(at + 0xC, p.size);
        v.f32s(at + 0x10, p.matrix, 12);
        v.f32s(at + 0x40, p.side, 3);
        v.f32s(at + 0x4C, p.ahead, 3);
    }
    v.s32(0x580C, s.pointCount);
    v.s32(0x5810, s.group);
    v.ptr(0x5814, s.data);
    v.s32(0x5818, s.m5818);
    v.f32s(0x581C, s.worldScaled, 12);
    v.f32s(0x584C, s.ahead, 3);
    v.f32s(0x5858, s.behind, 3);
    v.f32s(0x5864, s.behind2, 3);
    v.ptr(0x5870, s.prev);
    v.ptr(0x5874, s.next);
    v.u32(0x5878, s.firstCorner);
    v.u32(0x587C, s.corners);
}

template <class V> void visit(V& v, EmitterSlot& e) {
    v.s32(0x00, e.frame);
    v.s32(0x04, e.emitCounter);
    v.u32(0x08, e.flags);
    v.s32(0x0C, e.countA);
    v.s32(0x10, e.countB);
    v.s32(0x14, e.group);
    v.ptr(0x18, e.set);
    v.ptr(0x1C, e.rate);
    v.s32(0x20, e.m20);
    v.f32s(0x24, e.world, 12);
    v.f32s(0x54, e.worldScaled, 12);
    v.u16(0x84, e.vectorIndex);
    v.u16(0x86, e.directionIndex);
    v.u32(0x88, e.seed);
    v.s32(0x8C, e.wait);
    v.f32(0x90, e.fade);
    v.f32s(0x94, e.lastPosition, 3);
    v.f32(0xA0, e.distanceLeft);
    v.f32s(0xA4, e.jitter, 9);
    v.u32(0xC8, e.ownMatrices);
    v.ptr(0xCC, e.prev);
    v.ptr(0xD0, e.next);
    v.ptr(0xD4, e.handler);
    v.ptr(0xD8, e.data);
    v.ptr(0xDC, e.headA);
    v.ptr(0xE0, e.headB);
    v.ptr(0xE4, e.tailA);
    v.ptr(0xE8, e.tailB);
    for (uint32_t i = 0; i < 2; ++i) {
        v.ptr(0xEC + 4 * i, e.shaders[i]);
        v.ptr(0xF4 + 4 * i, e.primitives[i]);
    }
    v.ptr(0xFC, e.animation);
    v.u32(0x100, e.curveCount);
    for (uint32_t i = 0; i < uint32_t(EmitterSlot::kCurves); ++i)
        v.ptr(0x104 + 4 * i, e.curves[i]);
    v.f32s(0x168, e.animated, EmitterSlot::kAnimated);
    v.f32s(0x1CC, e.local, 12);
    v.f32s(0x1FC, e.localScaled, 12);
    v.f32(0x22C, e.emitted);
    v.u8(0x230, e.b230);
    Record60& r = e.record;
    v.raw(0x23C, r.buffers[0]);
    v.raw(0x240, r.buffers[1]);
    v.u32(0x244, r.m08[0]);
    v.u32(0x248, r.m08[1]);
    v.u32(0x24C, r.m10[0]);
    v.u32(0x250, r.m10[1]);
    v.ptr(0x26C, r.heap);
    v.u8(0x274, r.held[0]);
    v.u8(0x275, r.held[1]);
    for (uint32_t i = 0; i < 2; ++i) {
        v.words(0x254 + 4 * i, r.textureWords[i]);
        v.u32(0x25C + 4 * i, r.textureCount[i]);
        v.u32(0x264 + 4 * i, r.colorCommands[i]);
        v.s32(0x27C + 8 * i, r.colorRows[i][0]);
        v.s32(0x280 + 8 * i, r.colorRows[i][1]);
        v.u8(0x28C + i, r.b50[i]);
        v.u8(0x28E + i, r.b52[i]);
        v.u8(0x290 + i, r.b54[i]);
        v.u32(0x294 + 4 * i, r.m58[i]);
    }
    v.u8(0x270, r.b34[0]);
    v.u8(0x272, r.b34[2]);
    v.u8(0x273, r.b34[3]);
    v.u8(0x292, r.b56);
    v.u32(0x234, e.particleFlags);
    v.u32(0x238, e.childMotion);
    v.u32(0x29C, e.written);
    v.u32(0x2A0, e.childrenWritten);
    v.u32(0x2A4, e.trailCorners);
    v.u8(0x2A8, e.motion);
    v.u8(0x2A9, e.turn);
    v.u8(0x2AA, e.scroll);
    v.u8(0x2AB, e.facesMotion);
    v.u8(0x2AC, e.fadesAlpha);
    v.u8(0x2AD, e.scales);
}

template <class V> void visit(V& v, EmitterData& d) { visitData(v, d); }

template <class V> void visit(V& v, ParticleAlpha& a) {
    v.f32(0x0, a.in);
    v.f32(0x4, a.out);
    v.s32(0x8, a.inEnd);
    v.s32(0xC, a.outStart);
}

template <class V> void visit(V& v, ParticleScale& s) {
    v.f32s(0x0, s.in, 2);
    v.f32s(0x8, s.out, 2);
    v.s32(0x10, s.inEnd);
    v.s32(0x14, s.outStart);
}

template <class V> void visit(V& v, ParticleSlot& p) {
    v.s32(0x00, p.age);
    v.s32(0x04, p.life);
    v.f32s(0x08, p.position, 3);
    v.f32s(0x14, p.startVelocity, 3);
    v.f32s(0x20, p.velocity, 3);
    v.f32s(0x2C, p.worldPosition, 3);
    v.f32s(0x38, p.offset, 3);
    v.f32s(0x44, p.angle, 3);
    v.f32s(0x50, p.angularVelocity, 3);
    v.f32(0x5C, p.alpha);
    v.ptr(0x60, p.alphaTiming);
    v.f32s(0x64, p.scale, 2);
    v.ptr(0x6C, p.scaleTiming);
    v.f32(0x70, p.m70);
    v.f32s(0x74, p.cell, 2);
    v.f32s(0x7C, p.m7C, 4);
    v.f32(0x8C, p.m8C);
    v.f32s(0x90, p.cell2, 2);
    v.f32s(0x98, p.m98, 4);
    v.f32(0xA8, p.mA8);
    v.f32(0xAC, p.mAC);
    v.u32s(0xB0, p.colors[0], 3);
    v.u32s(0xC0, p.colors[1], 3);
    v.u32(0xBC, p.colorLast[0]);
    v.u32(0xCC, p.colorLast[1]);
    v.f32s(0xD0, p.ownWorld, 12);
    v.f32s(0x100, p.ownWorldScaled, 12);
    v.matrix(0x130, p.world);
    v.matrix(0x134, p.worldScaled);
    v.ptr(0x138, p.data);
    v.ptr(0x13C, p.prev);
    v.ptr(0x140, p.next);
    v.ptr(0x144, p.emitter);
    v.ptr(0x148, p.childSet);
    v.s32(0x14C, p.kind);
    v.u32(0x150, p.random);
    v.f32(0x154, p.m154);
}

template <class V> void visit(V& v, EmitterHandler& h) {
    v.u32(0x8, h.m08);
    v.u32(0xC, h.m0C);
    v.u32(0x10, h.m10);
    v.u32(0x14, h.m14);
    v.u8(0x18, h.b18);
    v.u8(0x19, h.b19);
    v.u8(0x1A, h.b1A);
    v.u8(0x1B, h.b1B);
    v.u8(0x1C, h.b1C);
    v.u8(0x1D, h.b1D);
}

}  // namespace effect_visits
}  // namespace objtest

#endif
