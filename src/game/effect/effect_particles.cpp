// What the draw of any kind of particle shares (effect_particles.h), decompiled by hand.
#include "game/effect/effect_particles.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_resource.h"

namespace albw {
namespace effect {

ParticleDraw gParticleDraw;

uint32_t* commandRoom(uint32_t* at, uint32_t words, uint32_t pc) {
    if (words == 0)
        return at;
    if (!at)
        originalFaults(pc, "no place for an emitter's commands: written through null");
    const uint32_t* const end = gParticleDraw.end;
    if (end && int64_t(words) > end - at)
        originalFaults(pc, "an emitter's commands past the end of their block");
    return at;
}

uint32_t* put(uint32_t* at, const void* words, uint32_t count) {
    if (count == 0)
        return at;
    std::memcpy(commandRoom(at, count, 0x0010E3C4), words, 4 * size_t(count));
    return at + count;
}

const EffectRenderer& renderer(uint32_t at) {
    if (!gRenderer)
        originalFaults(at, "no effect renderer: its lists read through null");
    return *gRenderer;
}
uint32_t* putList(uint32_t* at, const CommandCopy& list, uint32_t pc) {
    if (list.count == 0)
        return at;
    if (!list.list)
        originalFaults(pc, "no room for the renderer's list: read through null");
    return put(at, list.list, list.count);
}

namespace {

// A share of a color as the byte the GPU takes. The compare is of the bits, as an integer: a NaN is 1, a negative number 0.
uint8_t colorByte(float x) {
    x = albw_f32_canon(x);
    return albw_f32_to_u8((albw_f32_bits_s(x) > 0x3F800000 ? 1.0f : x) * 255.0f);
}

}  // namespace

// 0x003F6E84
uint32_t* putShader(const EffectShader* shader, uint32_t* at) {
    if (!shader)
        originalFaults(0x003F6E8C, "an emitter with no shader: read through null");
    if (shader->binary.address3ds == 0 || shader->size == 0)
        return at;
    if (!shader->binary.host)
        originalFaults(0x003F6EAC, "a shader's binary outside the effect file");
    return put(at, shader->binary.host, shader->size);
}

// 0x005647D4
uint32_t* putColors(const Record60& record, uint32_t* at, uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t which) {
    static constexpr uint32_t kRegisters[6] = {0x000F00C3, 0x000F00CB, 0x000F00D3, 0x000F00DB, 0x000F00F3, 0x000F00FB};
    const uint32_t color = r | uint32_t(g) << 8 | uint32_t(b) << 16 | uint32_t(a) << 24;
    for (int i = 0; i < 6; ++i) {
        if (record.colorCommands[which] >> i & 1) {
            const uint32_t words[2] = {i == 0 ? 0xFFFFFFFF : color, kRegisters[i]};
            at = put(at, words, 2);
        }
    }
    return at;
}

void putEmitterCommands(EmitterSlot* e, int32_t which) {
    ParticleDraw& draw = gParticleDraw;
    const Record60& record = e->record;
    draw.at = putShader(e->shaders[which], draw.at);
    if (draw.at && record.textureCount[which] != 0 && record.textureWords[which])
        draw.at = put(draw.at, record.textureWords[which], record.textureCount[which]);
    if (const EffectSystem::SlotHandler before = e->set->system->slotHandler(e))
        draw.at = before({e, draw.at});
}

// 0x003F0080. Its first argument is the handler's object from +4 on.
int32_t beginParticles(EmitterHandler* h, uint32_t* commands, EmitterSlot* e, int32_t which) {
    ParticleDraw& draw = gParticleDraw;
    const Slot288& set = *e->set;
    const EmitterData& d = *e->data;
    const Record60& record = e->record;
    draw.at = commands;
    if (!e->rate)
        originalFaults(0x003F00B4, "an emitter with no rate: read through null");
    h->b18 = set.b283 != 0 || e->rate->m0C == 0 || (d.drawsParticles | which) == 0;
    if (h->b18)
        return -1;
    h->b19 = record.b56;
    draw.waiting = 0;
    draw.which = which;

    putEmitterCommands(e, which);

    h->b1D = record.held[which];
    const float* const rows[2] = {&e->animated[11], &e->animated[19]};   // +0x194 and +0x1B4
    const int32_t constant = record.colorRows[which][0], color = record.colorRows[which][1];
    draw.constantColor = constant;
    draw.color = color;
    // FIX (A): a color past the two reads on into the stack and the particle.
    if (color < 0 || color > 1)
        originalFaults(which == 0 ? 0x003F0254 : 0x003F034C, "a particle's color past its two");
    float tint[3];
    for (int k = 0; k < 3; ++k)
        tint[k] = set.color[k] * rows[color][k];
    float alpha = e->fade * e->animated[14];   // +0x1A0
    // The first particle of the list gives the color commands their color.
    const ParticleSlot* const first = which == 0 ? e->headA : e->headB;
    float base[3];
    if (which == 0 || d.childFlags & 0x8000) {
        if (which == 0 && !first)
            originalFaults(0x003F0258, "an emitter with no particles: the first one's color read through null");
        const uint32_t* const from = first ? first->colors[color] : d.colors[color][0].words;
        std::memcpy(base, from, sizeof base);
        if (first)
            alpha = first->alpha * alpha;
    } else {
        std::memcpy(base, d.childColor, sizeof base);
    }
    uint8_t bytes[3];
    for (int k = 0; k < 3; ++k)
        bytes[k] = colorByte(base[k] * tint[k]);
    const uint8_t alphaByte = colorByte(alpha);

    if (h->b19 == 0 || which == 1) {
        if (constant < 0 || constant > 1)
            originalFaults(0x003F0578, "a particle's color past its two");
        uint32_t out[16];
        const float* const row = rows[constant];
        const float* const m32C = which == 0 ? d.m32C : d.child6A4;
        const float* const cell = which == 0 ? d.cellSize : d.childCellSize;
        // Three of the shader's registers from 0x52 on, each with its w first; `strength` is the first one's.
        const float constants[12] = {
            set.color[2] * row[2], set.color[1] * row[1], set.color[0] * row[0], which == 0 ? d.cellSize2[1] : 0.0f,
            which == 0 ? d.cellSize2[0] : 0.0f, cell[1], cell[0], 0.0f,
            which == 0 ? d.m334 : 0.0f, m32C[1], m32C[0], 0.0f};
        const float strength = (e->fade * e->animated[14]) * set.alpha;
        out[0] = 0x80000052;
        out[1] = 0x000F02C0;
        std::memcpy(&out[2], &strength, 4);
        out[3] = 0x00BF02C1;
        std::memcpy(&out[4], constants, sizeof constants);
        draw.at = put(draw.at, out, 16);
    }

    h->b1A = record.b54[which];
    h->b1C = record.b50[which];
    h->b1B = record.b52[which];
    draw.m0C = h->b1A ? 7 : 10;
    draw.at = putColors(record, draw.at, bytes[0], bytes[1], bytes[2], alphaByte, which);
    draw.drawn = h->m08;
    std::memcpy(draw.m30, set.m218, sizeof draw.m30);

    // FIX (A): the original looks this up among four words on its stack (0 to 3), and past them.
    const int32_t vertex = int8_t(h->b1B) | int32_t(uint32_t(int8_t(h->b1C)) << 1);
    if (vertex < 0 || vertex > 3)
        originalFaults(0x003F0658, "an emitter's writer past the table's four");
    int32_t writer = vertex + (h->b1D ? 4 : 0) + (h->b1A ? 0 : 8);
    if (h->b19 && which == 0)
        writer = -1;
    if (h->b1D && !e->primitives[which])
        return -1;
    return writer;
}

// 0x003EF244
uint32_t* endParticles(EmitterHandler* h) {
    ParticleDraw& draw = gParticleDraw;
    h->m08 = draw.drawn;
    if (h->b18)
        return draw.at;
    const EffectRenderer& r = renderer(0x003EF28C);
    if (draw.waiting != 0) {
        const CommandCopy& quads = r.lists[2];
        if (!quads.list)
            originalFaults(0x003EF290, "no room for the renderer's list: written through null");
        quads.list[4] = draw.waiting * 6;   // the vertices to draw, in the renderer's own list
        draw.at = putList(draw.at, quads, 0x003EF2A4);
        h->m08 += draw.waiting;
        draw.waiting = 0;
    }
    return putList(draw.at, r.lists[0], 0x003EF2E4);
}

namespace {

// 0x003F6A20: one more quad waiting; the eighth has them drawn, by the renderer's second list.
void addQuad() {
    ParticleDraw& draw = gParticleDraw;
    if (++draw.waiting != 8)
        return;
    draw.at = putList(draw.at, renderer(0x003F6A48).lists[1], 0x003F6A58);
    draw.drawn += draw.waiting;
    draw.waiting = 0;
}

// 0x003F6E1C: the primitive drawn, by the commands its emitter keeps.
void drawPrimitive(const ParticleSlot* p) {
    ParticleDraw& draw = gParticleDraw;
    draw.waiting = 0;
    const Record60& record = p->emitter->record;
    if (record.m08[draw.which] != 0 && record.buffers[draw.which])
        draw.at = put(draw.at, record.buffers[draw.which], record.m08[draw.which]);
    ++draw.drawn;
}

// 0x003F6A8C: the emitter's matrix after the particle's own 0x7C bytes, each row's last number first.
void putMatrix(const ParticleSlot* p) {
    uint32_t* const out = gParticleDraw.at;
    for (int row = 0; row < 3; ++row)
        for (int k = 0; k < 4; ++k)
            std::memcpy(&out[31 + 4 * row + k], &p->world[4 * row + 3 - k], 4);
    out[43] = 0;
    gParticleDraw.at = out + 44;
}

template <int kBits> void write(ParticleSlot* p) {
    uint32_t* const out = gParticleDraw.at;
    if (kBits & 1)
        for (int k = 0; k < 3; ++k)
            std::memcpy(&out[26 - k], &p->offset[k], 4);   // +0x68, +0x64, +0x60
    if (kBits & 2)
        out[27] = 0;
    if (kBits & 8) {
        putMatrix(p);
    } else {
        out[31] = 0;
        gParticleDraw.at = out + 32;
    }
    if (kBits & 4)
        drawPrimitive(p);
    else
        addQuad();
}

}  // namespace

const ParticleWriter gParticleWriters[kWriters] = {
    write<0>,    // 0x003EF2FC
    write<1>,    // 0x003F11B8
    write<2>,    // 0x003F1638
    write<3>,    // 0x003F1A80
    write<4>,    // 0x003F165C
    write<5>,    // 0x003F21C4
    write<6>,    // 0x003F3158
    write<7>,    // 0x003F34C8
    write<8>,    // 0x003F6A10, which runs on into 0x003F6A20
    write<9>,    // 0x003F1204
    write<10>,   // 0x003F1A5C
    write<11>,   // 0x003F218C
    write<12>,   // 0x003F6E04, which runs on into 0x003F6E1C
    write<13>,   // 0x003F21F8
    write<14>,   // 0x003F317C
    write<15>,   // 0x003F3500
};

}  // namespace effect
}  // namespace albw
