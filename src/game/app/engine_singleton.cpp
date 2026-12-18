// The engine singleton's start-up, decompiled by hand.
#include "game/app/engine_singleton.h"

#include <new>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"

namespace albw {

EngineSingleton* EngineSingleton::sInstance;
sead::SingletonDisposer<EngineSingleton>* EngineSingleton::sSingletonDisposer_;
sead::ListImpl EngineSingleton::sListeners;

// 0x0014A834
EngineSingleton* EngineSingleton::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(EngineSingleton));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        EngineSingleton* engine = new (block) EngineSingleton(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = engine;
        sInstance = engine;
    }
    return sInstance;
}

// What 0x0014A898 does once it has the instance: the listeners (members) are destroyed, then the instance forgotten.
void EngineSingleton::deleteSingleton_() {
    sInstance = nullptr;
}

// 0x00297C44: the two names are copies of the literals at 0x00297E04 and 0x00297E18.
BootLocale::BootLocale() {
    region.copy(sead::SafeString("JP"));
    language.copy(sead::SafeString("JP_Japanese"));
    mem_clear(zeros, sizeof(zeros));
}

// 0x0014AE80. The first listener's delegate is the singleton's setM28 (0x0014A9B4), the second's its 0x0014A830; the
// second is registered at the end (0x00048BD40), after a block of 0x10000 bytes is taken from the current heap.
EngineSingleton::EngineSingleton(sead::Heap* disposerHeap, uint32_t address3ds)
    : sead::SingletonDisposer<EngineSingleton>(disposerHeap, address3ds),
      listenerA(address3ds + 0x10B0,
                sead::Delegate1<EngineSingleton, uint32_t>(this, &EngineSingleton::setM28)),
      listenerB(address3ds + 0x10EC, sead::Delegate<EngineSingleton>(this, &EngineSingleton::nothing)) {
    block = sead::allocFromCurrentHeap(0x10000, 0x10000);
    // 0x0048BD40
    listenerB.release();
    sListeners.pushBackMember(&listenerB.node);
    listenerB.registered = true;
}

// 0x0014A9B4, with 0x0049F76C: the task is given back and nothing reads it.
void EngineSingleton::setM28(uint32_t value) {
    m28 = value;
    sead::TaskBase* task = sead::TaskRender::sInstance;
    if (!task)
        originalFaults(0x0049F774, "no render task: its vtable is read");
    task->detachCalc();
}

// 0x0014A830
void EngineSingleton::nothing() {}

}  // namespace albw
