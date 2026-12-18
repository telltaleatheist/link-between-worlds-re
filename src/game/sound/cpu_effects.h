// The processor-side reverb and delay: nn::snd's own (FxReverb, FxDelay: the effect factory's kinds 3 and 4) and
// NintendoWare's (nw::snd's, kinds 1 and 2), their construction, their parameters checked and taken, and the reverb's
// filter values worked out from them. Never called; preserved: the game builds only the DSP's effects (kinds 5 and 6,
// game/sound/sound_effects.h), and nothing else makes one of these (docs/sound.md, "The processor-side effects").
#ifndef ALBW_GAME_SOUND_CPU_EFFECTS_H
#define ALBW_GAME_SOUND_CPU_EFFECTS_H

#include <cstdint>

namespace albw {
namespace sound {

// The reverb's default filter sizes (comb 0, comb 1, all-pass), each table filled at start-up with {0xBE0, 0xE60, 0x820}:
// nn::snd's at 0x007A0694 (by 0x005B9764), nw::snd's at 0x007A3A98 (by 0x005B9780).
extern const uint32_t kFilterSizes007A0694[3];
extern const uint32_t kFilterSizes007A3A98[3];

// A processor-side reverb's parameters (0x24 bytes), as both reverbs take them.
struct CpuReverbParameter {
    uint32_t earlyMs = 60;                          // +0x00
    uint32_t fusedMs = 4000;                        // +0x04
    uint32_t preDelayMs = 100;                      // +0x08
    float coloration = 0.5f;                        // +0x0C
    float damping = 0.4f;                           // +0x10
    const uint32_t* filterSizes = nullptr;          // +0x14: null keeps the sizes the effect has
    float earlyGain = 0.6f;                         // +0x18
    float fusedGain = 0.4f;                         // +0x1C
    uint8_t m20 = 0;                                // +0x20: nn::snd's, a high-pass damping; nw::snd's, four channels
    uint8_t m21 = 0;                                // +0x21: nw::snd's high-pass damping
    uint8_t m22 = 0, m23 = 0;                       // +0x22: padding, taken whole by nn::snd's reverb
};

// FIX (A): the bytes the original's constructors leave keep the heap's leftovers there; ours are zero (docs/fixes.md).

// What both reverbs hold from their parameters on (0x100 bytes, at +0x0C of nw::snd's and +0x04 of nn::snd's): the
// parameters, the work buffer, the filter sizes kept, and the filters' state in the mixer's integers (gains times 128).
struct CpuReverbCore {
    struct Line {
        uint32_t length = 0xA0;                     // samples
        uint32_t position = 0;
    };

    CpuReverbParameter param;                       // +0x00
    void* buffer = nullptr;                         // +0x24: cleared by the filter update
    uint32_t bufferSize = 0;                        // +0x28: left by the constructors
    uint32_t sizes[3] = {};                         // +0x2C: param.filterSizes points here once parameters are taken
    // +0x38 to +0x97 and +0xCC to +0xDB: four per channel, set where the work buffer is handed out (not ported)
    void* m38[4] = {};
    void* m48[4] = {};
    void* m58[4][2] = {};
    void* m78[4] = {};
    void* m88[4] = {};
    Line early;                                     // +0x98
    Line preDelay;                                  // +0xA0
    uint32_t combLength[2] = {0xA0, 0xA0};          // +0xA8
    uint32_t combPosition[2] = {};                  // +0xB0
    int32_t combGain[2] = {};                       // +0xB8
    Line allPass;                                   // +0xC0
    int32_t coloration = 0;                         // +0xC8
    void* mCC[4] = {};
    int32_t earlyGain = 0;                          // +0xDC
    int32_t fusedGain = 0;                          // +0xE0
    int32_t dampingIn = 0;                          // +0xE4
    int32_t dampingBack = 0;                        // +0xE8
    // +0xEC to +0x0FF: the largest parameters the work buffer allows. The constructors leave the first two; set where
    // the buffer is handed out (not ported).
    uint32_t earlyMax = 0;                          // +0xEC
    uint32_t preDelayMax = 0;                       // +0xF0
    uint32_t sizeMax[3] = {0xBE0, 0xE60, 0x820};    // +0xF4

    // 0x0040CE44 and 0x003E0500, the same code: the filter values from the parameters, then the work buffer cleared.
    // `highPass` is the parameter byte each reads (nw::snd's +0x21, nn::snd's +0x20).
    void update(uint8_t highPass);
    // The checks both parameter functions make: the levels between 0 and 1, the filter sizes each set when given, and,
    // once a work buffer is held, nothing larger than it allows.
    bool accepts(const CpuReverbParameter& p, bool holdsBuffer) const;
};

// nn::snd's processor-side reverb (vtable 0x006EFD80, 0x108 bytes).
class SndFxReverb {
public:
    SndFxReverb();                                  // 0x003E099C
    bool setParameter(const CpuReverbParameter& p); // 0x003E0828
    void update() { core.update(core.param.m20); }  // 0x003E0500

    CpuReverbCore core;                             // +0x04
    int8_t holdsBuffer = 0;                         // +0x104: 1 once a work buffer is handed out
    uint8_t m105[3] = {};                           // left by the constructor
};

// nw::snd's processor-side reverb (vtable 0x006F045C, 0x110 bytes).
class NwFxReverb {
public:
    NwFxReverb();                                   // 0x0040D2DC
    bool setParameter(const CpuReverbParameter& p); // 0x0040D150
    void update() { core.update(core.param.m21); }  // 0x0040CE44

    void* link[2] = {};                             // +0x04: nw::snd's FxBase list link
    CpuReverbCore core;                             // +0x0C
    uint8_t fourAllowed = 0;                        // +0x10C: four channels allowed; left by the constructor
    uint8_t channels = 4;                           // +0x10D
    uint8_t holdsBuffer = 0;                        // +0x10E
    uint8_t m10F = 0;                               // left by the constructor
};

// A processor-side delay's parameters (0x10 bytes).
struct CpuDelayParameter {
    uint32_t delayMs = 250;                         // +0x00
    float feedback = 0.4f;                          // +0x04
    float damping = 0.5f;                           // +0x08
    uint8_t four = 0;                               // +0x0C: four channels, not two
    uint8_t m0D = 0, m0E = 0, m0F = 0;              // padding, taken whole by nn::snd's delay
};

// What both delays hold from their parameters on (0x53 bytes, at +0x0C of nw::snd's and +0x04 of nn::snd's).
struct CpuDelayCore {
    CpuDelayParameter param;                        // +0x00
    uint32_t m10 = 0;                               // +0x10
    uint32_t m14 = 0;                               // +0x14
    void* m18[4] = {};                              // +0x18: one per channel, cleared for `channels`
    void* m28[4] = {};                              // +0x28
    uint32_t frames = 0;                            // +0x38: the delay in frames of 160 samples; left by the constructors
    uint32_t m3C = 0;                               // +0x3C
    int32_t feedback = 0;                           // +0x40: times 128
    int32_t dampingIn = 0x10000;                    // +0x44: times 128 (the constructors' value is 0x10000)
    int32_t dampingBack = 0;                        // +0x48: times 128
    uint32_t delayMax = 0;                          // +0x4C: left by the constructors; set where the buffer is handed out
    uint8_t fourAllowed = 0;                        // +0x50: left by the constructors
    uint8_t channels = 4;                           // +0x51
    uint8_t holdsBuffer = 0;                        // +0x52

    // The constructors' clearing of the per-channel words.
    void clearChannels();
    // 0x0040C8EC and 0x003DFF78 up to the copy: the checks, then the values worked out. False when refused.
    bool take(const CpuDelayParameter& p);
};

// nn::snd's processor-side delay (vtable 0x006EFD70, 0x58 bytes).
class SndFxDelay {
public:
    SndFxDelay();                                   // 0x003E00A8
    bool setParameter(const CpuDelayParameter& p);  // 0x003DFF78

    CpuDelayCore core;                              // +0x04
};

// nw::snd's processor-side delay (vtable 0x006F043C, 0x60 bytes).
class NwFxDelay {
public:
    NwFxDelay();                                    // 0x0040CA14
    bool setParameter(const CpuDelayParameter& p);  // 0x0040C8EC

    void* link[2] = {};                             // +0x04
    CpuDelayCore core;                              // +0x0C
};

}  // namespace sound
}  // namespace albw

#endif
