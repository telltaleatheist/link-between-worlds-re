// The camera holder (holder_50450c.h), decompiled by hand.
#include "game/graphics/holder_50450c.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/fog.h"
#include "game/graphics/light_buffers.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"

namespace albw {
namespace display {

namespace {

float bits(uint32_t b) {
    float f;
    std::memcpy(&f, &b, sizeof f);
    return f;
}

}  // namespace

Holder50450C* Holder50450C::sInstance;
sead::SingletonDisposer<Holder50450C>* Holder50450C::sSingletonDisposer_;

// 0x0050450C
Holder50450C* Holder50450C::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder50450C));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder50450C* h = new (block) Holder50450C(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x00504574
void Holder50450C::deleteSingleton_() { sInstance = nullptr; }

// 0x00504698. The projection is made as 0x00498624 makes it, then given the fields of one 0x00498564 makes on the
// stack: near 0.2, far 5000, a field of view of 20 degrees and an aspect of 5/3. Its two matrices (+0x08, +0x48) are
// copied from that one's, which no constructor writes: whatever the stack held (render_cameras.h keeps neither).
Holder50450C::Holder50450C(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    perspective = PerspectiveProjection(bits(0x3E4CCCCD), bits(0x459C4000), bits(0x3EB2B8C2), bits(0x3FD55555));
}

// 0x00503F50. FIX (A): with no holder or light buffers the original reads through null; an entry whose number is past
// the environments (four) has it write past them.
void Holder50450C::calc(Holder50450C* self) {
    if (!self)
        albw::originalFaults(0x00503F68, "no camera holder: read through null");
    const float* const inverse = RenderSingleton::sInstance->stereoSets[0]->inverseProjection;   // 0x0051E918
    const bool turned = !(self->inverseProjection[14] == inverse[14] && self->inverseProjection[15] == inverse[15] &&
                          self->inverseProjection[10] == inverse[10] && self->inverseProjection[11] == inverse[11]);
    LightBuffers* const buffers = self->m10;
    if (!buffers)
        albw::originalFaults(0x00503FD0, "a camera holder with no light buffers: read through null");
    constexpr uint32_t kEnvBytes = 0x218;
    buffers->envs[0] = 0;
    buffers->envs[kEnvBytes] = 0;
    for (int32_t i = 0; i < self->entries.ptrNum; ++i) {
        Entry50450C& e = *static_cast<Entry50450C*>(self->entries.ptrs[i]);
        if (turned)
            e.m8A = 1;
        gCalcParts.stepEntry(&e);   // 0x00504804
        if (e.m70 >= buffers->envCount)
            albw::originalFaults(0x00504074, "an entry's environment past the light buffers': written past them");
        uint8_t* const env = buffers->envs + kEnvBytes * e.m70;
        env[0] = e.m88;
        if (e.m88) {
            EnvironmentSource* const source = e.source;
            const auto needSource = [source](uint32_t at) {
                if (!source)
                    albw::originalFaults(at, "an entry in use with no source: read through null");
            };
            if (e.m7C < e.m80) {
                ++e.m7C;
                e.m8A = 1;
                needSource(0x005040EC);
                const float now = source->floatAt(0x38);
                source->setFloat(0x38, albw_vfp_mla(now, e.m78 - now, fadeShare(e.m7C, e.m80, e.m84)));
            }
            env[0] = 1;
            if (e.m8A) {
                writeEnvironment(source, *buffers, e.m70, inverse);   // 0x00564B90
            } else if (e.m89) {
                needSource(0x00504134);
                for (int k = 0; k < 3; ++k)
                    env[2 + k] = source->bytes[0x2C + k];
                env[1] = source->bytes[0x29] & 1;
            }
        }
        e.m89 = 0;
        e.m8A = 0;
    }
    std::memcpy(self->inverseProjection, inverse, sizeof self->inverseProjection);   // 0x00115224
}

}  // namespace display
}  // namespace albw
