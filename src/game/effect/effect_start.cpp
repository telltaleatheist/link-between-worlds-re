// An effect started: its set taken, and an emitter made for each its file has (docs/effects.md, "An effect started"),
// decompiled by hand.
#include <cstring>
#include <initializer_list>

#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_emit.h"
#include "game/effect/effect_frame.h"
#include "game/effect/effect_heap.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/engine/camera_math.h"
#include "game/sdk/gx.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace effect {

namespace {

constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007AF2A4, made behind the guard 0x007270F4
constexpr float kWhite[4] = {1.0f, 1.0f, 1.0f, 1.0f};                   // 0x006F8250

// The group's place among a system's 64 lists. FIX (A): past them the original reads and writes the system's other members.
uint32_t listOf(uint32_t group, uint32_t pc) {
    if (group >= 64)
        originalFaults(pc, "an effect's group past the system's 64 lists");
    return group;
}

// 0x001132CC. FIX (A): past those the file has, the original takes the word there for one.
const EffectShader* shaderOf(const EffectSetRecord& record, uint32_t number) {
    if (number >= record.shaderCount || !record.shaders)
        originalFaults(0x001132E0, "a shader past those an effect file has");
    return record.shaders[number];
}

// Where in the file's command tables an emitter's textures' commands are: 0x001125A0 on, and 0x0011265C for its children's.
// FIX (A): none for commands that are not all in the file, or a file with no such tables, and a draw that needs them stops.
const uint32_t* texturesOf(const EffectResource& resource, const EffectSetRecord& record, const EmitterLook& look, uint32_t from) {
    if (!record.matcSet || !record.matc.host)
        return nullptr;
    const uint64_t at = uint64_t(record.matc.host - resource.data) + look.words + from;
    if (at > resource.size || resource.size - at < uint64_t(look.count) * 4)
        return nullptr;
    return static_cast<const uint32_t*>(static_cast<const void*>(resource.data + at));
}

// What each particle is drawn as when that is one of the file's shapes: found, and the commands that draw it put in the
// emitter's own buffer. Twice in 0x001124C8: for the emitter's particles (0) and for their children (1).
void drawAsShape(EmitterSlot* e, const EffectSetRecord& record, uint32_t number, int which) {
    EffectPrimitive* const shape = number < record.primitiveCount ? record.primitives[number] : nullptr;
    e->primitives[which] = shape;
    e->record.held[which] = 1;   // 0x00112F68
    if (!shape || !e->shaders[which])
        return;
    nn::gr::AttributeSymbol position, texture, color;
    position.reg = 0;
    texture.reg = 1;
    color.reg = 2;
    using nn::gx::virtualToPhysical;   // 0x001139F8
    nn::gr::Vertex& vertex = shape->vertex;
    if (shape->gpu[0])
        vertex.enableArray(position, virtualToPhysical(shape->gpu[0]), 0xB);
    if (shape->gpu[1])
        vertex.enableArray(color, virtualToPhysical(shape->gpu[1]), 0xF);
    else
        vertex.setConstant(color, 4, kWhite);
    if (shape->gpu[2])
        vertex.enableArray(texture, virtualToPhysical(shape->gpu[2]), 7);
    if (shape->indicesGpu) {
        shape->m7F8 = virtualToPhysical(shape->indicesGpu);
        shape->b800 = 0;
        shape->m7FC = shape->count;
    }
    uint32_t words[0x9D8 / 4];
    mem_clear(words, sizeof words);
    if (vertex.m000 == 0)
        vertex.m000 = uint32_t(vertex.makeEnableCommands(vertex.commands) - vertex.commands);   // 0x00113388
    mem_copy(words, vertex.commands, vertex.m000 * 4);
    const uint32_t* const end = nn::gr::makeDrawCommands(words + vertex.m000, {shape->m7F8, shape->m7FC, shape->b800});   // 0x001132E8
    const uint32_t count = uint32_t(end - words);
    e->record.makeBuffer(count, which);
    e->record.fill(words, count, which);
}

}  // namespace

// --- an emitter's record ---

// 0x0011307C
void Record60::take(EffectHeap* heap_) {
    if (heap)
        for (void* const buffer : buffers)
            if (buffer)
                heap->free(buffer);
    for (int i = 0; i < 2; ++i) {
        buffers[i] = nullptr;
        m08[i] = m10[i] = 0;
        held[i] = 0;
    }
    heap = heap_;
}

// 0x00112F74
void Record60::setLook(const EmitterLook& look, const uint32_t* textures, int which) {
    textureWords[which] = textures;
    textureCount[which] = look.count;
    b50[which] = look.b0C;
    b52[which] = look.b0D;
    b54[which] = look.b0E;
    m58[which] = look.m14;
    colorCommands[which] = look.colorCommands;
    if (which == 0) {
        b56 = look.b0F;
        b34[0] = look.b1C;
    }
    b34[2 + which] = look.b1D;
    colorRows[which][0] = look.colorRows[0];
    colorRows[which][1] = look.colorRows[1];
}

// 0x0011300C
void Record60::makeBuffer(uint32_t words, int which) {
    if (!heap)
        return;
    if (buffers[which])
        heap->free(buffers[which]);
    m08[which] = 0;
    m10[which] = words;
    buffers[which] = heap->alloc(words * 4, 0x80, words * 4);
}

// 0x00112F38
void Record60::fill(const uint32_t* commands, uint32_t words, int which) {
    if (m10[which] < words)
        return;
    m08[which] = words;
    if (!buffers[which])
        originalFaults(0x0010E4D8, "no room for the commands that draw a particle: copied to null");
    mem_cpy(buffers[which], commands, words * 4);   // 0x0010E3C4
}

// --- the system's rings and lists ---

// 0x00112448
Slot288* EffectSystem::takeSet(Slot288*& set) {
    for (int32_t tried = 0;;) {
        m440 = (m440 + 1) & slotsCLast;
        if (slots288[m440].liveEmitters == 0)
            return set = &slots288[m440];
        if (slotsC <= ++tried)
            return set = nullptr;
    }
}

// 0x00112394
EmitterSlot* EffectSystem::takeEmitter(int32_t group) {
    for (int32_t tried = 0;;) {
        m324 = (m324 + 1) & emitterLast;
        if (!emitters[m324].handler)
            break;
        if (emitterMax <= ++tried)
            return nullptr;
    }
    EmitterSlot* const e = &emitters[m324];
    EmitterSlot*& head = emitterLists[listOf(uint32_t(group), 0x00112408)];
    e->next = head;
    if (head)
        head->prev = e;
    head = e;
    e->prev = nullptr;
    emitterCount = albw_s32_sub(emitterCount, 1);
    return e;
}

// 0x00112D2C
void EffectSystem::linkDrawn(Slot288* set, uint32_t group) {
    const uint32_t list = listOf(group, 0x00112D34);
    if (drawn[list]) {
        drawnLast[list]->next = set;
        set->next = nullptr;
        set->prev = drawnLast[list];
    } else {
        drawn[list] = set;
        set->next = set->prev = nullptr;
    }
    drawnLast[list] = set;
}

// 0x00111F1C
bool EffectSystem::startSet(Slot288*& handle, int32_t& number, const float matrix[12], int32_t record, int32_t resource, uint32_t group,
                            uint32_t mask) {
    // FIX (A): a file past the system's table, or a set before a file's first, is read all the same by the original.
    if (resource < 0 || uint32_t(resource) >= resources.size())
        originalFaults(0x00111F40, "an effect file past the system's table");
    EffectResource* const file = resources[std::size_t(resource)];
    if (!file || int32_t(albw_ctr::le32(file->data + 8)) <= record)
        return false;
    if (record < 0)
        originalFaults(0x00111F8C, "an effect before its file's first");
    sead::Random& random = effectRandom();
    const EffectSetRecord& sets = file->sets[record];
    const int32_t count = sets.count;
    if (count > emitterCount)
        return false;
    Slot288* const set = takeSet(handle);
    if (!set)
        return false;

    std::memcpy(set->matrixScaled, matrix, sizeof set->matrixScaled);
    std::memcpy(set->matrix, matrix, sizeof set->matrix);
    for (int k = 0; k < 3; ++k) {
        set->axisLength[k] = 1.0f;
        set->shapeScale[k] = 1.0f;
        set->color[k] = 1.0f;
        set->velocity[k] = 0.0f;
        set->angle[k] = 0.0f;
    }
    for (int k = 0; k < 2; ++k)
        set->ownScale[k] = set->particleScale[k] = set->m218[k] = 1.0f;
    set->alpha = 1.0f;
    set->shapeSpeed = set->speedScale = set->speedRandomScale = 1.0f;
    set->startFrame = 0;
    set->offsetCount = 0;
    set->fades = set->hasDirection = 0;
    set->held = 0;
    set->b283 = set->endless = 0;
    set->b285 = 0x80;
    for (EmitterSlot*& e : set->emitters)
        e = nullptr;
    set->generation = int32_t(m490);
    set->resource = resource;
    set->record = record;
    set->next = set->prev = nullptr;
    set->group = group;
    linkDrawn(set, group);
    const uint32_t shared = random.getU32();
    number = int32_t(m490);

    for (int32_t i = albw_s32_sub(count, 1); i >= 0; --i) {
        const uint32_t bit = uint32_t(i) & 0xFF;   // what a shift goes by
        if (!(bit < 32 && mask >> bit & 1))
            continue;
        EmitterSlot* const e = takeEmitter(int32_t(group));
        if (!e)
            break;
        // FIX (A): with more than its 16 the original writes them over what follows in the set.
        if (i >= Slot288::kEmitters)
            originalFaults(0x001121B8, "an effect of more than sixteen emitters");
        set->emitters[set->liveEmitters++] = e;
        e->rate = &set->rates[i];
        e->set = set;
        set->rates[i] = {1.0f, 1.0f, 1.0f, 0x3F, e};
        e->group = int32_t(group);
        startEmitter(e, *file, sets.emitters ? sets.emitters[i] : nullptr, record, shared, false);
        if (e->data->m31C == 0x7FFFFFFF)
            set->endless = 1;
    }
    set->emitterCount = set->liveEmitters;
    m474 = albw_s32_add(m474, 1);
    ++m490;
    return true;
}

// --- an emitter ---

namespace {

// How its particles move, turn and scroll, chosen from what its data has. 0x00113F2C: 0x001130F4 and 0x00113A34 run on into it.
void chooseSteps(EmitterSlot* e) {
    const EmitterData& data = *e->data;
    const auto any = [](std::initializer_list<float> all) {   // a NaN too
        for (const float f : all)
            if (f != 0.0f)
                return true;
        return false;
    };
    // By which of three things there are, the first's bit the lowest.
    static constexpr uint8_t kTurn[8] = {0, 1, 2, 4, 3, 5, 6, 0}, kMotion[8] = {0, 1, 2, 4, 3, 5, 6, 7};
    const uint32_t flags = data.particleFlags;
    const bool scrolls = any({albw_f32_from_bits(data.cellOffset[0]), albw_f32_from_bits(data.cellOffset[1]), data.scroll2[0], data.scroll2[1], data.scroll70});
    const bool falls = any({data.gravity[0], data.gravity[1], data.gravity[2]});
    const bool slows = albw_f32_bits(data.drag) != 0x3F800000;
    e->turn = kTurn[(flags & 4 ? 1 : 0) | (flags & 0x100 ? 2 : 0) | (flags & 0x200 ? 4 : 0)];
    e->scroll = uint8_t((flags & 0x2000 ? 1 : 0) | (scrolls ? 2 : 0));
    e->motion = kMotion[(falls ? 1 : 0) | (slows ? 2 : 0) | (e->ownMatrices == 2 ? 4 : 0)];
    e->facesMotion = flags & 0x10 ? 1 : 0;
    e->fadesAlpha = flags & 0x80 ? 1 : 0;
    e->scales = flags & 0x40 ? 1 : 0;
}

// 0x001130F4: as it is before its first frame, with the data it has from now on.
void beginEmitter(EmitterSlot* e, const EmitterData& data) {
    e->data = &data;
    e->frame = e->emitCounter = 0;
    e->countA = e->countB = 0;
    e->flags = 0;
    const uint32_t drawn = drawSeed(e);
    uint32_t high = uint32_t((uint64_t(drawn) * uint32_t(data.waitRange)) >> 32);   // of the draw, unsigned, times the range, signed
    if (data.waitRange < 0)
        high -= drawn;
    e->wait = albw_s32_from_u32(uint32_t(data.waitBase) - high);
    e->fade = 1.0f;
    e->ownMatrices = data.ownMatrices;
    e->headA = e->headB = e->tailA = e->tailB = nullptr;
    e->animation = data.animation;
    e->emitted = 0.0f;
    e->b230 = 0;
    e->shaders[0] = e->shaders[1] = nullptr;
    e->primitives[0] = e->primitives[1] = nullptr;
    mtx34_copy(e->local, kIdentity);         // 0x001119F4
    mtx34_copy(e->localScaled, kIdentity);
    e->distanceLeft = 0.0f;
    e->written = e->childrenWritten = e->trailCorners = 0;
    e->lastPosition[0] = e->world[3];   // where whoever had the slot before was
    e->lastPosition[1] = e->world[7];
    e->lastPosition[2] = e->world[11];
    jitterEmitter(e);   // 0x0011410C
    chooseSteps(e);
}

// 0x00113A34: its animated values from its data, the curves that drive them, and its two matrices.
void readEmitter(EmitterSlot* e) {
    const EmitterData& data = *e->data;
    float* const a = e->animated;
    e->ownMatrices = data.ownMatrices;
    a[0] = data.emitCount;
    a[1] = float(data.m31C);
    for (int k = 0; k < 3; ++k) {
        a[2 + k] = data.scale[k] + e->jitter[k];
        a[5 + k] = data.angles[k] + e->jitter[3 + k];
        a[8 + k] = data.translation[k] + e->jitter[6 + k];
        a[11 + k] = data.m290[k];
        a[19 + k] = data.m2A0[k];
        a[22 + k] = data.m284[k];
    }
    a[14] = data.m2B0;
    a[15] = data.shapeSpeed;
    a[16] = data.speed;
    a[17] = a[18] = 1.0f;
    e->particleFlags = data.particleFlags;
    e->childMotion = 0;
    if (e->animation) {
        e->curveCount = 0;
        const EffectCurve* curve = e->animation->first();
        for (uint32_t i = 0; i < e->animation->count; ++i) {
            // FIX (A): past its 25 the original writes them over the emitter's other members.
            if (e->curveCount >= uint32_t(EmitterSlot::kCurves))
                originalFaults(0x00113BE0, "an emitter of more than 25 curves");
            e->curves[e->curveCount++] = curve;
            const uint32_t target = curve->target;
            if (target == 8)
                e->flags |= 1;
            if (target == 5)
                e->flags |= 2;
            if (target == 8 || target == 5 || target == 2)
                e->flags |= 4;
            curve = EffectAnimation::after(curve);
        }
    }
    if (data.kind != 0 && data.childFlags & kHasChildren)
        e->childMotion = data.childMotion;
    buildMatrices(e, a + 2, a + 5, a + 8);
    chooseSteps(e);
}

}  // namespace

// 0x001124C8
void EffectSystem::startEmitter(EmitterSlot* e, EffectResource& resource, EffectEmitter* from, int32_t record, uint32_t shared, bool keep) {
    sead::Random& random = effectRandom();
    const EmitterData* const read = from ? from->read(resource) : nullptr;
    if (!read)
        originalFaults(0x001124F8, "an emitter with no data in its file: read through null");
    const EmitterData& data = *read;
    const EffectSetRecord& sets = resource.sets[record];
    const uint32_t seed = data.seed == -1 ? shared : data.seed == 0 ? random.getU32() : uint32_t(data.seed);
    e->vectorIndex = uint16_t(seed);
    e->directionIndex = uint16_t(seed >> 16);
    e->seed = seed;
    if (!keep)
        e->m20 = int32_t(m490);
    beginEmitter(e, data);
    // FIX (A): for a kind there is no handler for, the original takes what follows them in the system.
    if (!(data.flags & 0x400000) && uint32_t(data.kind) >= 3)
        originalFaults(0x0011254C, "an emitter of a kind past the system's three");
    e->handler = data.flags & 0x400000 ? callbacks[2] : callbacks[data.kind];
    e->rate->emitter->ownMatrices = data.ownMatrices;   // 0x001132C0
    e->shaders[0] = shaderOf(sets, data.shader);
    e->record.take(heap);
    if (data.drawsParticles)
        e->record.setLook(data.look, texturesOf(resource, sets, data.look, 0xC), 0);
    const bool children = data.kind == 1 && data.childFlags & kHasChildren;
    if (children) {
        e->shaders[1] = shaderOf(sets, data.childShader);
        e->record.setLook(data.childLook, texturesOf(resource, sets, data.childLook, 8), 1);
    }
    readEmitter(e);
    e->primitives[0] = nullptr;
    if (data.drawnAs == 1)
        drawAsShape(e, sets, data.primitive, 0);
    e->primitives[1] = nullptr;
    if (children && data.childDrawnAs == 1)
        drawAsShape(e, sets, data.childPrimitive, 1);
}

}  // namespace effect
}  // namespace albw
