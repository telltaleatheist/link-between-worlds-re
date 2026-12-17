// sead::CriticalSection over the host's mutex. It is recursive: the original takes a heap's lock again while
// holding it (0x0049CB68 holds it and calls 0x0010CBE8, which takes it). It is a disposer too: a heap's lock joins
// the parent heap's list (docs/native-objects.md, "The heap tree").
#ifndef ALBW_GAME_SEAD_CRITICAL_SECTION_H
#define ALBW_GAME_SEAD_CRITICAL_SECTION_H

#include <cstdint>
#include <mutex>

#include "game/sead/disposer.h"

namespace sead {

class CriticalSection : public IDisposer {
public:
    // 0x0010B830: given no heap (the heap tree's lock, made before there is a heap manager).
    explicit CriticalSection(uint32_t address3ds_) : IDisposer(address3ds_) {}
    // 0x0010EEE8: in `heap`'s list, or, given none, in the heap holding it.
    CriticalSection(Heap* heap, uint32_t address3ds_) : IDisposer(heap, HeapNullOption::ContainHeap, address3ds_) {}
    ~CriticalSection() override {}      // 0x0049116C

    void lock() { mutex_.lock(); }      // 0x0010C0B8
    void unlock() { mutex_.unlock(); }  // 0x0010EEE0

private:
    std::recursive_mutex mutex_;        // the nn::os critical section at +0x10 (set up by 0x0010DEB0)
};

}  // namespace sead

#endif
