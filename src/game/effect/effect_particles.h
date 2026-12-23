// What the draw of any kind of particle shares (docs/effects.md, "What every kind of particle shares"): the state an emitter's draw
// starts with, what each particle's commands end with, and the end of the draw. The names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_PARTICLES_H
#define ALBW_GAME_EFFECT_EFFECT_PARTICLES_H

#include <cstdint>

#include "game/effect/effect_system.h"

namespace albw {
namespace effect {

// 0x00716238: the emitter being drawn, from beginParticles to endParticles.
struct ParticleDraw {
    uint32_t* at = nullptr;     // +0x00: where the next command goes
    uint32_t waiting = 0;       // +0x04: particles written and not yet drawn; the GPU draws up to 8 quads at once
    uint32_t drawn = 0;         // +0x08: particles drawn
    uint32_t m0C = 0;           // +0x0C: 7 when a particle has no matrix of the emitter's, else 10
    int32_t constantColor = 0;  // +0x10: which of a particle's two colors goes in the constants
    int32_t color = 0;          // +0x14: and which in the color commands
    int32_t which = 0;          // +0x18: 0 the emitter's particles, 1 their children
    float m30[2] = {};          // +0x30: the set's +0x218
    const uint32_t* end = nullptr;   // ours: the end of the block the commands go in; null when whoever draws has not said
};
extern ParticleDraw gParticleDraw;

// `words` words for commands at `at`, for a writer whose first store is at `pc`. FIX (A): the original writes on with no place for them, or
// past the end of its block.
uint32_t* commandRoom(uint32_t* at, uint32_t words, uint32_t pc);
uint32_t* put(uint32_t* at, const void* words, uint32_t count);              // 0x0010E3C4: `count` words copied to `at`; their end
uint32_t* putList(uint32_t* at, const CommandCopy& list, uint32_t pc);       // one of the renderer's lists; `pc`: the original's read of it
const EffectRenderer& renderer(uint32_t pc);                                 // 0x00716270, which there must be

// What the commands of an emitter's particles, their children or its trails begin with, at gParticleDraw.at: its shader, its textures and
// what the system's function for it writes.
void putEmitterCommands(EmitterSlot* emitter, int32_t which);

// 0x003F0080: the emitter's shader, textures, function, constants and colors written at `commands`, for its particles
// (`which` 0) or their children (1). Answers which of the 16 writers each particle's commands end with, or -1 for none: the
// particles are then moved but not written. When nothing at all is to be written, the handler's +0x18 says so.
int32_t beginParticles(EmitterHandler* handler, uint32_t* commands, EmitterSlot* emitter, int32_t which);

// 0x003EF244: the particles waiting drawn, then the renderer's first list; the particles drawn go to the handler's +0x08. The
// commands' end, or where they began when nothing was to be written.
uint32_t* endParticles(EmitterHandler* handler);

// The table at 0x007161F4: a particle's last commands, after the handler's own. The number's bits: 1, the particle's offset; 2,
// a zero after it; 4, drawn as a primitive, not a quad; 8, the emitter's matrix.
using ParticleWriter = void (*)(ParticleSlot* particle);
constexpr int kWriters = 16;
extern const ParticleWriter gParticleWriters[kWriters];

// 0x003F6E84: a shader's binary, as commands: its words copied to `at`, and their end.
uint32_t* putShader(const EffectShader* shader, uint32_t* at);
// 0x005647D4: a color written over each of six constant colors that `record` says take it (one is always white). The end.
uint32_t* putColors(const Record60& record, uint32_t* at, uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t which);

}  // namespace effect
}  // namespace albw

#endif
