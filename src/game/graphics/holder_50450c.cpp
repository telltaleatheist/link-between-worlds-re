// The camera holder (holder_50450c.h), decompiled by hand.
#include "game/graphics/holder_50450c.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/fog.h"
#include "game/graphics/light_buffers.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sound/sound_parts.h"

namespace albw {
namespace display {

namespace {

float bits(uint32_t b) {
    float f;
    std::memcpy(&f, &b, sizeof f);
    return f;
}

// 0x0049EE1C: whether the ray meets the plane, and then how many times its direction off (`times`): 1 when it does, 0 when it is
// beside the plane or the plane is behind (or a NaN off), and 3, with `times` left as it was, when it lies in the plane.
int32_t rayMeetsPlane(const float ray[6], const float plane[4], float* times) {
    float t;
    const int32_t how = sound::linePlane(ray, plane, &t);   // 0x0068B074
    if (how != 1)
        return how;
    if (!(t >= 0.0f))
        return 0;
    *times = t;
    return 1;
}

}  // namespace

// 0x00504804. FIX (A): with no source the original writes through null.
void Entry50450C::followHeights() {
    constexpr float kLowest = -3.40282347e+38f;   // 0x0070B9F0
    if (m10 == kLowest)
        return;
    const StereoCameraSet& set = *RenderSingleton::sInstance->stereoSets[0];
    const float* const view = set.usedCamera().view;    // 0x0051E6AC
    const float* const inverse = set.inverseView;       // 0x0051E92C
    if (m14 == kLowest) {
        const float ahead[3] = {-0.0f, -0.0f, -1.0f};   // sead's Vector3f::ez (0x007A9248), turned round
        for (int i = 0; i < 2; ++i) {
            float at[3];
            vec3_scale(at, ahead, i ? m0C : m08);
            mtx34_transform_point_copy(at, inverse, at);
            heights[i] = at[1];
        }
        m14 = 0.0f;
    }
    const float ray[6] = {inverse[3], inverse[7], inverse[11], -inverse[2], -inverse[6], -inverse[10]};
    for (int i = 0; i < 2; ++i) {
        const float plane[4] = {0.0f, 1.0f, 0.0f, heights[i]};   // sead's Vector3f::ey (0x007A923C)
        float times = 0.0f;   // kept for a line that lies at the height: met where the camera is
        if (!rayMeetsPlane(ray, plane, &times))
            continue;
        float at[3];
        vec3_scale(at, ray + 3, times);
        vec3_add(at, ray, at);
        mtx34_transform_point_copy(at, view, at);
        const float away = -at[2];
        if (!source)
            albw::originalFaults(i ? 0x00504AB0 : 0x00504A18, "a fog kept at two heights with no source: read through null");
        const uint32_t off = i ? 0x34 : 0x30;
        if (source->floatAt(off) != away) {
            source->setFloat(off, away);
            m8A = 1;
        }
    }
}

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
        e.followHeights();   // 0x00504804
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
