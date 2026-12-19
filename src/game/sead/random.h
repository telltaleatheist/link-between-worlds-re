// sead::Random (xorshift128) and the global instance the start-up makes (docs/native-objects.md, "The start-up").
#ifndef ALBW_GAME_SEAD_RANDOM_H
#define ALBW_GAME_SEAD_RANDOM_H

#include <cstdint>

#include "game/sead/singleton.h"

namespace sead {

class Heap;

class Random {
public:
    Random();                      // 0x0010FD28: seeded from the system tick's low 32 bits
    // The state as given, as a static initializer writes it (0x005A819C).
    Random(uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3) : state{s0, s1, s2, s3} {}
    void init(uint32_t seed);      // 0x0049BB30, inlined in 0x0010FD28
    // 0x0049BB88: the four words as the state, or sead's defaults when all four are 0.
    void init(uint32_t s0, uint32_t s1, uint32_t s2, uint32_t s3);
    uint32_t getU32();             // 0x00111A64: the next number (xorshift128)

    uint32_t state[4];             // +0x00
};

// The random generator made at start-up (0x00715388, 0x20 bytes, its singleton disposer at +0x10 and 0x0071538C).
// Named after what it holds: sead's own name for it is not in the binary.
class GlobalRandom : public Random {
public:
    static constexpr uint32_t k3dsSize = 0x20;

    static GlobalRandom* instance();
    static GlobalRandom* createInstance(Heap* heap);   // 0x0010D5C8

    GlobalRandom(Heap* disposerHeap, uint32_t address3ds);

    static GlobalRandom* sInstance;                                // 0x00715388
    static SingletonDisposer<GlobalRandom>* sSingletonDisposer_;   // 0x0071538C
    static void deleteSingleton_();   // 0x0048BFF4 past its check: the instance is forgotten, nothing destroyed

    SingletonDisposer<GlobalRandom> singletonDisposer;   // +0x10
};

}  // namespace sead

#endif
