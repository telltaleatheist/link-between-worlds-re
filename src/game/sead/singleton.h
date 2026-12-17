// sead's singletons (SEAD_SINGLETON_DISPOSER): an instance made once in a heap, with a disposer inside it that the
// heap destroys when it is emptied or destroyed, and that then lets the instance go.
#ifndef ALBW_GAME_SEAD_SINGLETON_H
#define ALBW_GAME_SEAD_SINGLETON_H

#include <cstdint>

#include "game/sead/disposer.h"

namespace sead {

// Made with the heap the instance is made in, or the current heap when that is null (IDisposer's option 3). Its
// destructor lets the instance go only when it is the class's own (T::sSingletonDisposer_), as each original does.
template <class T>
class SingletonDisposer : public IDisposer {
public:
    SingletonDisposer(Heap* heap, uint32_t address3ds) : IDisposer(heap, HeapNullOption::CurrentHeap, address3ds) {}
    // One in no heap, for an instance the tests make outside any heap.
    SingletonDisposer() : IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}
    ~SingletonDisposer() override {
        if (this == T::sSingletonDisposer_) {
            T::sSingletonDisposer_ = nullptr;
            T::deleteSingleton_();
        }
    }
};

}  // namespace sead

#endif
