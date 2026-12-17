// sead::IDisposer (docs/native-objects.md, "The heap tree").
#include "game/sead/disposer.h"

#include "game/sead/heap.h"

namespace sead {

// 0x0010CE7C sead::IDisposer::IDisposer
IDisposer::IDisposer(uint32_t address3ds_)
    : disposerHeap(nullptr), listNode(this), objectAddress3ds(address3ds_), destructed_(false) {
    if (!HeapMgr::sInstance)
        return;
    disposerHeap = HeapMgr::findContainHeap(objectAddress3ds);
    if (disposerHeap)
        disposerHeap->appendDisposer_(this);
}

// 0x0010DA7C sead::IDisposer::IDisposer(Heap*, HeapNullOption)
IDisposer::IDisposer(Heap* heap, HeapNullOption option, uint32_t address3ds_)
    : disposerHeap(heap), listNode(this), objectAddress3ds(address3ds_), destructed_(false) {
    if (!disposerHeap) {
        switch (option) {
        case HeapNullOption::ContainHeapToo:
        case HeapNullOption::ContainHeap:
            if (!HeapMgr::sInstance)
                return;
            disposerHeap = HeapMgr::findContainHeap(objectAddress3ds);
            break;
        case HeapNullOption::CurrentHeap:
            if (!HeapMgr::sInstance)
                return;
            disposerHeap = HeapMgr::getCurrentHeap();
            break;
        default:
            return;
        }
        if (!disposerHeap)
            return;
    }
    disposerHeap->appendDisposer_(this);
}

// 0x004A1520 sead::IDisposer::~IDisposer
IDisposer::~IDisposer() {
    if (destructed_)
        return;
    if (disposerHeap)
        disposerHeap->removeDisposer_(this);
    destructed_ = true;
}

}  // namespace sead
