// An emitter's data read from its effect file (effect_data.h). The original reads each number from the file as it needs it.
#include "game/effect/effect_data.h"

#include "crt/arm_float.h"
#include "game/effect/effect_resource.h"

namespace albw {
namespace effect {

namespace {

// FIX (A): what lies past the file's end, which the original reads all the same, is 0.
struct Reader {
    const uint8_t* from;
    uint32_t room;
    PulseData& pulseAt;
    TrailData& trailAt;

    uint8_t byte(uint32_t off) const { return off < room ? from[off] : 0; }
    uint32_t word(uint32_t off) const {
        return uint32_t(byte(off)) | uint32_t(byte(off + 1)) << 8 | uint32_t(byte(off + 2)) << 16 | uint32_t(byte(off + 3)) << 24;
    }
    float real(uint32_t off) const { return albw_f32_from_bits(word(off)); }

    void u8(uint32_t off, uint8_t& x) { x = byte(off); }
    void u16(uint32_t off, uint16_t& x) { x = uint16_t(byte(off) | byte(off + 1) << 8); }
    void s16(uint32_t off, int16_t& x) { x = int16_t(byte(off) | byte(off + 1) << 8); }
    void u32(uint32_t off, uint32_t& x) { x = word(off); }
    void s32(uint32_t off, int32_t& x) { x = int32_t(word(off)); }
    void f32(uint32_t off, float& x) { x = real(off); }
    void u32s(uint32_t off, uint32_t* x, int n) {
        for (int i = 0; i < n; ++i)
            x[i] = word(off + 4 * uint32_t(i));
    }
    void f32s(uint32_t off, float* x, int n) {
        for (int i = 0; i < n; ++i)
            x[i] = real(off + 4 * uint32_t(i));
    }
    uint32_t far(uint32_t off) const { return uint32_t(byte(off) | byte(off + 1) << 8); }
    void on(uint32_t off, const void*& p) { p = far(off) < room ? from + far(off) : nullptr; }
    void pulse(uint32_t off, const PulseData*& p) {
        const uint32_t at = far(off);
        pulseAt = {real(at), real(at + 4), int32_t(word(at + 8))};
        p = &pulseAt;
    }
    void trail(uint32_t off, const TrailData*& p) {
        const uint32_t at = far(off);
        const auto whole = [&](uint32_t o) { return int32_t(word(at + o)); };
        trailAt = {whole(0), whole(4), whole(8), whole(0xC), whole(0x10), real(at + 0x14), real(at + 0x18), whole(0x1C), real(at + 0x20), real(at + 0x24)};
        p = &trailAt;
    }
};

struct Kept {
    EmitterData data;
    PulseData pulse;
    TrailData trail;
};

}  // namespace

const EmitterData* EffectEmitter::read(const EffectResource& resource) {
    if (!data) {
        auto kept = std::make_shared<Kept>();
        const uint32_t room = offset < resource.size ? resource.size - offset : 0;
        Reader reader{resource.data + (resource.size - room), room, kept->pulse, kept->trail};
        visitData(reader, kept->data);
        kept->data.animation = static_cast<const EffectAnimation*>(static_cast<const void*>(m138.host));
        data = std::shared_ptr<const EmitterData>(kept, &kept->data);
    }
    return data.get();
}

}  // namespace effect
}  // namespace albw
