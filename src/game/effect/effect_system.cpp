// The effect system's set-up (effect_system.h), decompiled by hand.
#include "game/effect/effect_system.h"

#include <cmath>
#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_tables.h"

namespace albw {
namespace effect {

EffectRenderer* gRenderer = nullptr;
EffectSystem* gLastSystem = nullptr;

namespace {

// The heap's slot +8 for an array of `count` elements of `size3ds` bytes on the 3DS, each built in place. The 3DS size
// is the 32-bit product, as the original multiplies.
template <class T>
T* allocArray(EffectHeap* heap, uint32_t count, uint32_t size3ds) {
    void* block = heap->alloc(count * size3ds, 0x80, std::size_t(count) * sizeof(T));
    if (!block)
        return nullptr;
    T* items = static_cast<T*>(block);
    for (uint32_t i = 0; i < count; ++i)
        new (&items[i]) T;
    return items;
}

}  // namespace

// 0x003F3600
void Record60::release() {
    if (!heap)
        return;
    for (int i = 0; i < 2; ++i) {
        if (buffers[i]) {
            heap->free(buffers[i]);   // the heap's slot +0xC
            m08[i] = 0;
            m10[i] = 0;
            buffers[i] = nullptr;
        }
        held[i] = 0;
    }
    heap = nullptr;
}

// 0x003F8600
EffectSystem::EffectSystem(const EffectConfig& config) {
    if (config.heap())
        setUp(config.heap(), config);
}

// 0x003F8500
void EffectSystem::setSlotWord(int64_t index, SlotHandler handler) {
    // FIX (A): the original's compare is signed, so a negative index writes before the eight words, into the rest of
    // the object; ours ignores it. Its only caller (0x002E2F78) gives 0.
    if (index >= 0 && index < 8)
        slotWords[index] = handler;
}

// 0x003F8518
EffectSystem::SlotHandler EffectSystem::slotHandler(const EmitterSlot* emitter) const {
    int32_t index = m4B8;
    if ((m4B8 & m4BC) == -1) {
        index = emitter->data->slotHandler;
        if (index == -1)
            return nullptr;
    }
    // FIX (A): a number past the eight reads another word of the system, and its caller calls it.
    if (index < 0 || index > 7)
        originalFaults(0x003F018C, "an emitter's function past the system's eight");
    return slotWords[index];
}

// 0x003F6FF4
void EffectSystem::setUp(EffectHeap* heap_, const EffectConfig& config) {
    heap = heap_;
    words = config.words;
    emitterMax = config.emitters;
    particleMax = config.particles;
    slotsC = config.slotsC;
    setMax = config.sets;
    emitterLast = uint32_t(config.emitters) - 1u;
    particleLast = uint32_t(config.particles) - 1u;
    slotsCLast = uint32_t(config.slotsC) - 1u;
    setLast = uint32_t(config.sets) - 1u;
    emitterCount = config.emitters;
    m324 = 0;
    m330 = 0;
    m444 = m460 = m470 = m464 = m468 = m46C = m47C = m480 = m490 = m440 = m474 = 0;
    m4B8 = -1;
    m4BC = -1;
    // 0x00110490 on each of the four 0x100-byte blocks
    for (auto& head : emitterLists)
        head = nullptr;
    for (Slot288*& head : drawn)
        head = nullptr;
    for (Slot288*& tail : drawnLast)
        tail = nullptr;
    for (auto& head : setLists)
        head = nullptr;

    makeRandomVectors(heap);   // 0x003E70C8

    const uint32_t tableBytes = (uint32_t(words) << 2) + 0x40;
    table = static_cast<uint8_t*>(heap->alloc(tableBytes, 0x80, tableBytes));
    if (!table)
        originalFaults(0x001104A8, "no room for the system's table: it is cleared through null");
    mem_clr(table, tableBytes);   // 0x001164F4
    resources.assign(tableBytes / 4, nullptr);

    // The 0x288-byte slots, one for each of +0x18, in a block 0x20 bytes longer, built by the C library's array
    // constructor (0x00100118) with 0x003E7050, each then given the system.
    const uint32_t n = uint32_t(slotsC);
    void* block = heap->alloc(0x20u + n * 0x288u, 0x80, std::size_t(n) * sizeof(Slot288) + 1);
    slots288 = nullptr;
    if (block) {
        slots288 = static_cast<Slot288*>(block);
        for (uint32_t i = 0; i < n; ++i)
            new (&slots288[i]) Slot288;
    }
    if (slotsC > 0) {
        if (!slots288)
            originalFaults(slotsC & 1 ? 0x003F7190 : 0x003F71C0,
                           "no room for the system's slots: the system is written through null");
        for (int32_t i = 0; i < slotsC; ++i)
            slots288[i].system = this;
    }

    emitters = allocArray<EmitterSlot>(heap, uint32_t(emitterMax), 0x2B0);
    for (int32_t i = 0; i < emitterMax; ++i) {
        if (!emitters)
            originalFaults(0x003F7224, "no room for the emitter slots: they are written through null");
        emitters[i].handler = nullptr;
        Record60 made;   // 0x003F35A8, on the stack, then copied (0x00110D44) and released (0x003F3600)
        emitters[i].record = made;
        made.release();
    }

    particles = allocArray<ParticleSlot>(heap, uint32_t(particleMax), 0x158);
    particleTable10 = static_cast<uint8_t*>(heap->alloc(uint32_t(particleMax) << 4, 0x80, uint32_t(particleMax) << 4));
    const uint32_t bytes18 = uint32_t(particleMax) * 24u;
    particleTable18 = static_cast<uint8_t*>(heap->alloc(bytes18, 0x80, bytes18));
    for (int32_t i = 0; i < particleMax; ++i) {
        if (!particles)
            originalFaults(0x003F7304, "no room for the particle slots: they are written through null");
        particles[i].data = nullptr;
        // FIX (A): with no room for a table the original stores the offset from address 0; ours stores null.
        particles[i].alphaTiming = particleTable10 ? reinterpret_cast<ParticleAlpha*>(particleTable10 + 16 * i) : nullptr;
        particles[i].scaleTiming = particleTable18 ? reinterpret_cast<ParticleScale*>(particleTable18 + 24 * i) : nullptr;
    }

    // Each in its block of 0x24 bytes; the system kept as the last made for each one made.
    auto make = [&](auto kind) -> EmitterHandler* {
        using T = decltype(kind);
        void* const p = heap->alloc(0x24, 0x80, sizeof(T));
        if (!p)
            return nullptr;
        T* const c = new (p) T;
        gLastSystem = this;
        return c;
    };
    callbacks[0] = make(Callback24A());
    callbacks[1] = make(Callback24B());
    callbacks[2] = make(Callback24C());

    makeWeights(heap);   // 0x003ECB98

    sets = allocArray<SetSlot>(heap, uint32_t(setMax), 0x5880);
    for (int32_t i = 0; i < setMax; ++i) {
        if (!sets)
            originalFaults(0x003F74A8, "no room for the emitter set slots: they are written through null");
        sets[i].oldestPoint = 0;
        sets[i].nextPoint = 0;
        sets[i].data = nullptr;
        sets[i].corners = 0;
    }

    for (auto& w : slotWords)
        w = nullptr;
    m4E4 = config.b1C;
    m4E8 = config.b1D;
    m4EC = config.b1E;
    m4F0 = config.m20;

    if (heap && !gRenderer) {
        void* r = heap->alloc(EffectRenderer::k3dsSize, 4, sizeof(EffectRenderer));
        gRenderer = r ? new (r) EffectRenderer : nullptr;
    }
    if (!gRenderer)
        originalFaults(0x003F3868, "no renderer: its set-up reads its flag through null");
    gRenderer->setUp(heap, m4F0, uint8_t(m4EC));   // 0x003F3854
    ready = 1;
}

// 0x003F6FBC
void EffectSystem::startFrame() {
    m460 = m464 = m468 = m46C = m470 = m47C = m480 = m488 = m48C = m4E0 = 0;
    particlesTaken = 0;
}

// 0x003F7D78
void EffectSystem::clear() {
    for (EmitterSlot*& head : emitterLists)
        head = nullptr;
    for (Slot288*& head : drawn)
        head = nullptr;
    for (Slot288*& tail : drawnLast)
        tail = nullptr;
    for (SetSlot*& head : setLists)
        head = nullptr;
    for (int32_t i = 0; i < emitterMax; ++i)
        emitters[i].handler = nullptr;
    for (int32_t i = 0; i < particleMax; ++i)
        particles[i].data = nullptr;
    for (int32_t i = 0; i < setMax; ++i)
        sets[i].data = nullptr;
    for (int32_t i = 0; i < slotsC; ++i)
        slots288[i].liveEmitters = 0;
    m474 = 0;
    emitterCount = emitterMax;
    m330 = 0;
}

void Callback24A::step(EmitterSlot* emitter) { updateEmitter(gLastSystem, emitter); }
void Callback24B::step(EmitterSlot* emitter) { updateEmitter(gLastSystem, emitter); }
void Callback24C::step(EmitterSlot* emitter) { updateSimpleEmitter(gLastSystem, emitter); }

// 0x003F8250
uint32_t* EffectSystem::drawSet(uint32_t* commands, Slot288* set, int32_t hidden) {
    if (set->liveEmitters <= 0 && !set->prev && !set->next)
        return commands;
    if (set->b283 && set->held)
        return commands;
    const bool held = (set->held | hidden) != 0;
    if (set->liveEmitters > 0) {
        if (set->emitterCount > Slot288::kEmitters)
            originalFaults(0x003F82F0, "a set of more than 16 emitters: what follows them read as one");
        if (set->emitterCount <= 0)
            return commands;
        for (int32_t i = set->emitterCount - 1; i >= 0; --i) {
            EmitterSlot* const e = set->emitters[i];
            if (!e)
                originalFaults(0x003F82F0, "no emitter in the set's place for one: read through null");
            if (e->m20 != set->generation || !e->handler)
                continue;
            if (!held) {
                e->handler->step(e);
                ++m460;
                if (!e->handler)   // it ended
                    continue;
            }
            commands = e->handler->draw(commands, e, held);
            if (!e->rate)
                originalFaults(0x003F8358, "an emitter with no rate: read through null");
            const bool counted = e->rate->m0C != 0 && set->b283 == 0;
            if (counted) {
                ++m464;
                m4E0 += e->handler->m08;
                m46C += e->handler->m10;
                m480 += e->handler->m14;
            }
            if (!e->data)
                originalFaults(0x003F837C, "an emitter with no data: read through null");
            if (e->data->kind == 1 && (e->data->childFlags & 1)) {
                commands = e->handler->drawChildren(commands, e, held);
                if (counted)
                    m4E0 += e->handler->m08;
            }
        }
        if (set->liveEmitters > 0)
            return commands;
    }
    unlinkDrawn(set);
    return commands;
}

// 0x003E6D64
EmitterSlot* Slot288::aliveEmitter(int32_t n) const {
    for (int32_t i = 0, found = 0; i < emitterCount; ++i)
        if (emitters[i]->m20 == generation && emitters[i]->handler && found++ == n)
            return emitters[i];
    return nullptr;
}

// 0x003E6F60
void Slot288::runAhead(int32_t frames) {
    for (int32_t n = 0; liveEmitters > 0 && n < frames; ++n) {
        if (emitterCount > kEmitters)
            originalFaults(0x003E6FA0, "a set of more than 16 emitters: what follows them read as one");
        for (int32_t i = 0; i < emitterCount; ++i) {   // the first one first: a frame that is drawn goes from the last
            EmitterSlot* const e = emitters[i];
            if (!e)
                originalFaults(0x003E6FA0, "no emitter in the set's place for one: read through null");
            if (e->m20 != generation || !e->handler)
                continue;
            e->handler->step(e);
            if (!e->handler)   // it ended
                continue;
            e->handler->moveParticles(e);
            if (e->data->kind == 1 && (e->data->childFlags & kHasChildren))
                e->handler->moveChildren(e);
        }
        if (liveEmitters <= 0)
            system->unlinkDrawn(this);
    }
}

// 0x003E6DD4. `m` may be the set's own matrix: it's read again after each store, as the original does.
void Slot288::setMatrix(const float m[12]) {
    for (int i = 0; i < 12; ++i)
        matrixScaled[i] = m[i];
    for (int k = 0; k < 3; ++k)
        axisLength[k] = std::sqrt(albw_vfp_mla(albw_vfp_mla(m[k] * m[k], m[4 + k], m[4 + k]), m[8 + k], m[8 + k]));
    for (int k = 0; k < 3; ++k) {
        const bool some = !arm_fcmp(axisLength[k], 0.0f).le();   // an axis with no length, or a NaN: zeros
        const float over = some ? 1.0f / axisLength[k] : 0.0f;
        for (int row = 0; row < 3; ++row)
            matrix[4 * row + k] = some ? m[4 * row + k] * over : 0.0f;
    }
    for (int row = 0; row < 3; ++row)
        matrix[4 * row + 3] = m[4 * row + 3];
    for (int k = 0; k < 2; ++k)
        m218[k] = ownScale[k] * axisLength[k];
}

// 0x003F8470
Slot288* EffectSystem::unlinkDrawn(Slot288* set) {
    if (set->group >= 64)
        originalFaults(0x003F8488, "a drawn set's group past the system's 64 lists");
    Slot288*& head = drawn[set->group];
    Slot288*& last = drawnLast[set->group];
    Slot288* const next = set->next;
    if (head == set) {
        head = next;
        if (next)
            next->prev = nullptr;
        if (last == set)
            last = nullptr;
    } else {
        if (last == set)
            last = set->prev;
        if (next)
            next->prev = set->prev;
        if (set->prev)
            set->prev->next = next;
    }
    set->next = nullptr;
    set->prev = nullptr;
    return next;
}

}  // namespace effect
}  // namespace albw
