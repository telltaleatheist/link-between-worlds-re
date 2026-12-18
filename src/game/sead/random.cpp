// sead::Random and the start-up's global instance, decompiled by hand.
#include "game/sead/random.h"

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/heap.h"

namespace sead {

GlobalRandom* GlobalRandom::sInstance;
SingletonDisposer<GlobalRandom>* GlobalRandom::sSingletonDisposer_;

// 0x0010FD28 sead::Random::Random
Random::Random() {
    init(static_cast<uint32_t>(nn::os::GetSystemTick()));
}

void Random::init(uint32_t seed) {
    constexpr uint32_t kMultiplier = 0x6C078965;
    state[0] = kMultiplier * (seed ^ (seed >> 30)) + 1;
    state[1] = kMultiplier * (state[0] ^ (state[0] >> 30)) + 2;
    state[2] = kMultiplier * (state[1] ^ (state[1] >> 30)) + 3;
    state[3] = kMultiplier * (state[2] ^ (state[2] >> 30)) + 4;
}

void Random::init(uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3) {
    if ((s0 | s1 | s2 | s3) == 0) {
        s0 = 1;
        s1 = 0x6C078967;
        s2 = 0x714ACB41;
        s3 = 0x48077044;
    }
    state[0] = s0;
    state[1] = s1;
    state[2] = s2;
    state[3] = s3;
}

// 0x00111A64 sead::Random::getU32
uint32_t Random::getU32() {
    uint32_t t = state[0] ^ (state[0] << 11);
    t ^= t >> 8;
    t ^= state[3] ^ (state[3] >> 19);
    state[0] = state[1];
    state[1] = state[2];
    state[2] = state[3];
    state[3] = t;
    return t;
}

GlobalRandom::GlobalRandom(Heap* disposerHeap, uint32_t address3ds)
    : Random(), singletonDisposer(disposerHeap, address3ds + 0x10) {}

GlobalRandom* GlobalRandom::instance() { return sInstance; }

// 0x0010D5C8. The original makes the disposer, then seeds the generator; the two touch nothing in common.
GlobalRandom* GlobalRandom::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(GlobalRandom));
        if (!block)
            albw::originalFaults(0x0010DA88, "no room for the random generator: its disposer at 0x10 (0x0010DA7C)");
        sInstance = new (block) GlobalRandom(heap, Heap::address3ds(block));
        sSingletonDisposer_ = &sInstance->singletonDisposer;
    }
    return sInstance;
}

// 0x0048BFF4
void GlobalRandom::deleteSingleton_() {
    sInstance = nullptr;
}

}  // namespace sead
