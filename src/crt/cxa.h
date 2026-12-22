// The C++ runtime's helpers the game's code calls (armcc's, in Thumb): the guard of a function's static object and the
// array constructor.
#ifndef ALBW_CRT_CXA_H
#define ALBW_CRT_CXA_H

#include <cstdint>

namespace albw_crt {

// 0x00100174: the guard word `guard` taken when it is still 0 (set to 1, true); false when it was taken before.
inline bool guardAcquire(uint32_t& guard) {
    if (guard != 0)
        return false;
    guard = 1;
    return true;
}

// 0x00100118: `ctor` run on each of the `count` objects from `array`, in order (nothing when there is no constructor);
// returns `array`.
template <class T>
T* vecCtor(T* array, void (*ctor)(T*), uint32_t count) {
    if (ctor)
        for (uint32_t i = 0; i < count; ++i)
            ctor(array + i);
    return array;
}

}  // namespace albw_crt

#endif
