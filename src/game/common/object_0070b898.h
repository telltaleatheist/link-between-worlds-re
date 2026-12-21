// The 0x170-byte singleton the render task's prepare makes at 0x0070B898 (0x00503BE4, constructor 0x00503E54), which
// 0x00503A8C is given next (docs/startup-world.md, "Start-up E"). What its parts are for is read from their vtables'
// code: a ring of up to 17 entries naming objects in a table of 17 (each asked in turn by three slots, 0x00359344,
// 0x003593D4 and 0x003592C4), a pair of small records, a resource factory and an allocator's interface. The binary has
// no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070B898_H
#define ALBW_GAME_COMMON_OBJECT_0070B898_H

#include <cstdint>

#include "game/sead/resource_mgr.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// The part at +0x54 (vtable 0x006E36D4 over its base's 0x006EFE98, 0x003FE194): a ring of indices into the 17 entries
// after it (sead's RingBuffer layout: the buffer, its size, the head and the count).
struct Ring0070B898 {
    static constexpr int32_t kEntries = 0x11;
    // 0x003FE194, then the rest of 0x00503E54 from 0x00503E60.
    Ring0070B898();

    int32_t* ringBuffer;      // +0x04: the indices at +0x14
    int32_t ringSize;         // +0x08: 17
    int32_t ringHead = 0;     // +0x0C
    int32_t ringCount = 0;    // +0x10
    int32_t ring[kEntries];   // +0x14: left as the heap's memory was
    void* entries[kEntries];  // +0x58: what the ring's indices name, all null
};

// A pair of records (0x003E6A90: three words and a byte, cleared) as 0x003FE044 makes it, at +0xF0.
struct Pair0070B898 {
    struct Record {
        uint32_t words[3] = {};   // +0x00
        uint8_t m0C = 0;          // +0x0C
    };
    uint32_t m00 = 0;      // +0x00
    Record records[2];     // +0x04, +0x14
    uint8_t m28 = 0;       // +0x28
    uint8_t m29 = 0;       // +0x29
    uint8_t m2C = 0;       // +0x2C
};

// The resource factory at +0x120 (vtable 0x006F6E94): not in the resource manager's list when made. Its slot +0x1C
// (0x006892D0) makes a 0x9744-byte resource; not ported.
class Factory0070B898 : public sead::ResourceFactory {
public:
    explicit Factory0070B898(uint32_t address3ds) : ResourceFactory(address3ds) {}
    sead::LoadedResource* newResource_(sead::Heap* heap, int32_t alignment) override;
};

// The interface at +0x16C (vtable 0x006F8128): its slot +0x08 is 0x0058FAA0 (a block from a heap), +0x0C 0x00503BDC
// (a block given back, 0x0058FA5C).
struct Allocator0070B898 {
    virtual ~Allocator0070B898() = default;
};

class Object70B898 {
public:
    static constexpr uint32_t k3dsSize = 0x170;

    static Object70B898* sInstance;                                    // 0x0070B898
    static sead::SingletonDisposer<Object70B898>* sSingletonDisposer_;   // 0x0070B89C
    // 0x00503BE4: made once in `heap` (the current heap when null); with no room, null.
    static Object70B898* createInstance(sead::Heap* heap);
    // What the disposer's destructor (vtable 0x006F8144, 0x00503C48) does past its check: the parts at +0x120 and +0xF0
    // destroyed, the instance let go. Not ported, stops the program.
    static void deleteSingleton_();

    // 0x00503E54, after the disposer.
    Object70B898(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<Object70B898> singletonDisposer;   // +0x000
    uint8_t m010[0x44];   // +0x010 to +0x053: not traced; 0x00503A8C fills them, the constructor leaves them
    Ring0070B898 ring;                                         // +0x054
    Pair0070B898 pair;                                         // +0x0F0
    Factory0070B898 factory;                                   // +0x120
    Allocator0070B898 allocator;                               // +0x16C
};

}  // namespace albw

#endif
