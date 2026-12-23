// The singleton at 0x0070B850 (object_0070b850.h), decompiled by hand.
#include "game/common/object_0070b850.h"

#include <new>

#include "game/sead/heap.h"

namespace albw {

Object70B850* Object70B850::sInstance;
sead::SingletonDisposer<Object70B850>* Object70B850::sSingletonDisposer_;

// 0x001664CC
Object70B850* Object70B850::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B850));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Object70B850* o = new (block) Object70B850(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &o->singletonDisposer;
        sInstance = o;
    }
    return sInstance;
}

// 0x001666EC
void Object70B850::deleteSingleton_() { sInstance = nullptr; }

// 0x00166620
void Object70B850::remove(const UiNode4B9A10* node) {
    const int32_t at = m18.indexOf(node);
    if (at < 0)
        return;
    if (m18.ptrs[m18.ptrNum - 1] == node)
        mA5 = 1;
    m18.erase(at, 1);   // 0x0048C320
}

// 0x0016656C
void Object70B850::push(UiNode4B9A10* node) {
    if (m18.indexOf(node) < 0)
        m18.pushBack(node);
}

// 0x005228A4
bool Object70B850::isTop(const UiNode4B9A10* node) const { return node && m18.ptrNum != 0 && m18.ptrs[m18.ptrNum - 1] == node; }

// 0x00166C00
void Object70B850::takeInput(bool on) {
    if (!mA4 && on)
        mA5 = 1;
    mA4 = on;
}

// 0x00166510 to 0x00166550: sead's Vector2f::zero copied, the array emptied and given the 32 pointers (0x0010B3EC).
Object70B850::Object70B850(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), m10{0.0f, 0.0f} {
    m18.ptrNum = 0;
    m18.ptrNumMax = 0;
    m18.ptrs = nullptr;
    m18.setBuffer(32, m24);
}

}  // namespace albw
