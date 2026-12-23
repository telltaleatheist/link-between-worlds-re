// The small singletons main makes after the resource root, and the run's arguments, decompiled by hand.
#include "game/app/main_singletons.h"

#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/streetpass.h"
#include "game/common/not_ported.h"
#include "game/graphics/gpu_memory.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"
#include "game/sdk/ctr_host.h"

namespace albw {

Singleton007125B0* Singleton007125B0::sInstance;
sead::SingletonDisposer<Singleton007125B0>* Singleton007125B0::sSingletonDisposer_;
Singleton00712588* Singleton00712588::sInstance;
sead::SingletonDisposer<Singleton00712588>* Singleton00712588::sSingletonDisposer_;
Singleton00712588* gSingleton00712588At00712470;

namespace {

// The pattern of 0x00101ED4 and 0x00101FBC: with no room the disposer pointer and the instance are left null.
template <class T>
T* createSingleton(sead::Heap* heap) {
    if (!T::sInstance) {
        void* block = sead::allocFromHeap(T::k3dsSize, heap, 4, sizeof(T));
        if (!block) {
            T::sSingletonDisposer_ = nullptr;
            return nullptr;
        }
        T* t = new (block) T(heap, sead::Heap::address3ds(block));
        T::sSingletonDisposer_ = &t->singletonDisposer;
        T::sInstance = t;
    }
    return T::sInstance;
}

}  // namespace

// 0x00101ED4
Singleton007125B0* Singleton007125B0::createInstance(sead::Heap* heap) { return createSingleton<Singleton007125B0>(heap); }

void Singleton007125B0::deleteSingleton_() {
    notPorted(0x001E2618);
}

Singleton007125B0::Singleton007125B0(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), cs(address3ds + 0x30) {}

// 0x001E26CC
void Singleton007125B0::unpark(GameThread* thread) {
    cs.lock();
    if (list10.indexOf(&thread->node90) >= 0)   // the node at the list's offset (+0x1C, 0x90)
        list10.erase(&thread->node90);
    cs.unlock();
}

// 0x002DF504
void Singleton00712588::addBusy(GameThread* thread) {
    if (array18.indexOf(thread) >= 0)
        return;
    if (array18.ptrNum < array18.ptrNumMax) {
        array18.ptrs[array18.ptrNum] = thread;
        array18.ptrNum += 1;
    }
    m14[0] = 1;
}

// 0x002DF44C
void Singleton00712588::removeBusy(GameThread* thread) {
    const int32_t i = array18.indexOf(thread);
    if (i < 0)
        return;
    array18.erase(i, 1);
    m14[0] = array18.ptrNum != 0 ? 1 : 0;
}

// 0x001E2720. A node at the list's own offset (an element at address 0) would end the loop: none is ever there.
void Singleton007125B0::wakeAll() {
    cs.lock();
    while (sead::ListNode* node = list10.popFront())
        static_cast<sead::TListNode<GameThread>*>(node)->data->eventA0.Signal();
    cs.unlock();
}

// 0x001E256C. The divisions are C's 64-bit ones (0x0011624C).
void Singleton007125B0::sleepFor(int32_t us, bool wake) {
    if (wake) {
        if (!sInstance)
            originalFaults(0x0010C0CC, "no list at 0x007125B0: its lock (+0x30) is taken through null");
        sInstance->wakeAll();
    }
    sead::Thread::sleep(static_cast<int64_t>(us) * nn::os::kTicksPerSecond / 1000 / 1000);   // 0x0049BCF4
}

// 0x00101FBC
Singleton00712588* Singleton00712588::createInstance(sead::Heap* heap) { return createSingleton<Singleton00712588>(heap); }

// 0x002DF2B4
void Singleton00712588::step(Singleton00712588* self) {
    if (!self)   // FIX (A)
        originalFaults(0x002DF2BC, "no sleep state: read through null");
    const sdk::Host& console = sdk::host();
    switch (self->m10) {
    case 1: {
        if (!console.sleepAsked()) {
            self->m10 = 3;
            return;
        }
        bool busy = self->m14[0] || self->m14[2];
        if (!busy) {
            const EngineSingleton* const engine = EngineSingleton::sInstance;
            if (!engine)   // FIX (A)
                originalFaults(0x002DF348, "no engine singleton: its Save thread read through null");
            busy = engine->save && engine->save->state != 0;
        }
        if (busy) {
            self->m34 = 0xF;
            return;
        }
        if (int32_t(self->m34) > 0) {
            --self->m34;
            return;
        }
        if (!self->m14[1] && self->m14[3]) {
            console.answerSleep(true);
            self->event38.Wait();
            self->m10 = 2;
            return;
        }
        gpu::driver().showLcds();   // 0x00104914
        self->m10 = 0;
        if (console.sleepAsked())
            console.answerSleep(false);
        return;
    }
    case 2:
        self->m10 = 3;
        return;
    case 3:
        gpu::driver().showLcds();   // 0x00104914
        self->m10 = 0;
        if (StreetPassMgr::sPlay)
            notPorted(0x004C76D4);
        return;
    default:
        return;
    }
}

void Singleton00712588::deleteSingleton_() {
    notPorted(0x002DF418);
}

Singleton00712588::Singleton00712588(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds) {
    array18.ptrNum = 0;
    array18.ptrNumMax = 0;
    array18.ptrs = nullptr;
    array18.setBuffer(4, buffer24);
    event38.Initialize(false);
}

// 0x00103C10
void* createTaskRoot(void* arg) {
    const sead::TaskFactoryArg* a = static_cast<const sead::TaskFactoryArg*>(arg);
    sead::Heap* heap = a->make->heapForIndex();
    void* block = sead::allocFromHeap(sead::TaskRoot::k3dsSize, heap, 4, sizeof(sead::TaskRoot));
    return block ? new (block) sead::TaskRoot(*a, sead::Heap::address3ds(block)) : nullptr;
}

// 0x001031B4
RunArg::RunArg(uint8_t kind, void* (*factory_)(void*)) {
    m00 = kind;
    factory = factory_;
}

ScenePartArg::ScenePartArg(uint8_t kind, void* (*factory_)(void*)) : RunArg(kind, factory_) {
    const int32_t count = sead::HeapMgr::sRootHeaps.count;
    for (int32_t i = 0; i < count; ++i)
        entries[i].adjust = 1;
    const int32_t index = heapIndex;
    if (uint32_t(index) < uint32_t(count))
        for (int32_t i = 0; i < count; ++i)
            entries[i].none = index != i;
    m78 = 0;
}

}  // namespace albw
