// The 0xB908-byte singleton the render task's prepare makes after its manager (0x002330F8, at 0x0070B928): two halves
// of slots and entries, each entry with its own lock, and two locks of its own (docs/render-task.md). What the halves
// hold is not known yet: these names are ours, by the addresses that make them.
#ifndef ALBW_GAME_GRAPHICS_HOLDER_2330F8_H
#define ALBW_GAME_GRAPHICS_HOLDER_2330F8_H

#include <cstdint>
#include <new>

#include "game/graphics/bch_model.h"
#include "game/sead/critical_section.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// The C library's array constructor (0x00100118) for elements that need their own 3DS address: `N` of them made in
// order, each at `address3ds` plus its place times `Stride`.
template <class T, int N, uint32_t Stride>
class AddressedArray {
public:
    explicit AddressedArray(uint32_t address3ds) {
        for (int i = 0; i < N; ++i)
            new (&storage_[i]) T(address3ds + uint32_t(i) * Stride);
    }
    AddressedArray(const AddressedArray&) = delete;
    AddressedArray& operator=(const AddressedArray&) = delete;
    T& operator[](int i) { return *reinterpret_cast<T*>(&storage_[i]); }
    const T& operator[](int i) const { return *reinterpret_cast<const T*>(&storage_[i]); }

private:
    struct alignas(T) Slot {
        unsigned char bytes[sizeof(T)];
    };
    Slot storage_[N];
};

class ModelInstance;

// 0x003FB1D0: `out`'s box and planes made the space the two eyes see together: the box round it and its six planes, each a
// unit normal and a distance. From the left and the right eye's finished projections and inverse views, and the distances
// the space starts and ends at.
void viewOfBothEyes(H3dCullView& out, const float left[16], const float right[16], const float leftInverse[12],
                    const float rightInverse[12], float nearZ, float farZ);

// 0x001B80C0 (0x70 bytes): an instance's slot for its model's culling (the init's &4 branch, 0x002335E0): seven words,
// the instance at +0x4C, a lock at +0x50 and two bytes; +0x1C to +0x4B are left as the heap's memory was until
// 0x001B8048.
struct Entry1B80C0 {
    explicit Entry1B80C0(uint32_t address3ds) : lock(address3ds + 0x50) {}
    BchCulling culling;                 // +0x00 to +0x0F (0x00522FA4)
    uint32_t visibleCount = 0;          // +0x10: a byte each, cleared
    uint32_t visibleRoom = 0;           // +0x14
    uint8_t* visible = nullptr;         // +0x18: 1 for a mesh with nothing left in the view (0x001B7D64)
    uint32_t visibleAt = 0;             // ours: its 3DS address
    float matrix[12];                   // +0x1C: the instance's (0x001B8048)
    bool matrixWritten = false;         // ours
    ModelInstance* owner = nullptr;     // +0x4C
    sead::CriticalSection lock;         // +0x50 (0x0010B830)
    uint8_t m6C = 0;                    // +0x6C: taken
    uint8_t m6D = 0;                    // +0x6D: given back (0x00232C04)
};

// 0x003A40D0 (0x38 bytes): a word at +0x30 and two bytes; the rest is left as the heap's memory was. A shadow slot:
// 0x0023328C claims it for an instance.
struct Entry3A40D0 {
    float matrix[12];                 // +0x00: the instance's (0x003A4060)
    bool matrixWritten = false;       // ours
    ModelInstance* owner = nullptr;   // +0x30
    uint8_t used = 0;                 // +0x34
    uint8_t m35 = 0;                  // +0x35: out of the view (0x00233450); left as the heap's memory was until claimed
    uint8_t m36 = 0;                  // +0x36
};

// A view as the constructors leave one: with its box and four planes, themselves left as the heap's memory was.
inline H3dCullView boxAndFourPlanes() {
    H3dCullView v;
    v.hasBox = 1;
    v.planeCount = 4;
    return v;
}

// 0x002334E0 (0x5C1C bytes, never called alone; preserved): a view with a box and four planes, the box and planes left as
// the heap's memory was, then 48 entries of 0x70 (+0x8C, counted at +0x80 to +0x88); a second view at +0x158C, then 320
// entries of 0x38 (+0x1618, counted at +0x160C to +0x1614). The bytes at +0x7C, +0x7D,
// +0x1608 and +0x1609 are written only by 0x00232CA8.
class Half2334E0 {
public:
    explicit Half2334E0(uint32_t address3ds) : entries(address3ds + 0x8C) { array = &entries[0]; }
    H3dCullView view = boxAndFourPlanes();              // +0x00: what the first array's instances are seen through
    uint8_t m7C = 0;                                    // +0x7C
    uint8_t m7D = 0;                                    // +0x7D
    uint32_t count = 0;                                 // +0x80
    uint32_t capacity = 0x30;                           // +0x84
    Entry1B80C0* array = nullptr;                       // +0x88
    AddressedArray<Entry1B80C0, 0x30, 0x70> entries;    // +0x8C
    H3dCullView view2 = boxAndFourPlanes();             // +0x158C: what the second array's are
    uint8_t m1608 = 0;                                  // +0x1608
    uint8_t m1609 = 0;                                  // +0x1609
    uint32_t count2 = 0;                                // +0x160C
    uint32_t capacity2 = 0x140;                         // +0x1610
    Entry3A40D0* array2 = entries2;                     // +0x1614
    Entry3A40D0 entries2[0x140];                        // +0x1618
    uint32_t m5C18 = 0;                                 // +0x5C18
};

class Holder2330F8 {
public:
    static constexpr uint32_t k3dsSize = 0xB908;

    static Holder2330F8* sInstance;                                    // 0x0070B928
    static sead::SingletonDisposer<Holder2330F8>* sSingletonDisposer_;   // 0x0070B92C
    // 0x002330F8: made once in `heap` (the current heap when null); with no room, null.
    static Holder2330F8* createInstance(sead::Heap* heap);
    // What the singleton disposer's destructor does past its check. Not ported, stops the program.
    static void deleteSingleton_();

    Holder2330F8(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x00232CA8: each half's pair of slots reset, with `heap` current meanwhile (when there is one).
    void reset(sead::Heap* heap);
    // 0x0023328C: in each half, the first free entry of its second array (+0x1618) taken for `instance`, else a new
    // one while there is room: the first half's number, else the second's, else -1.
    int32_t claimShadowSlot(ModelInstance* instance);
    // 0x002335E0: in each half, the first entry of its first array not taken, else one more while there is room, else
    // its last, taken for `instance` with `heap` current (when not null): given back before, it is cleared first;
    // then its culling arrays built (0x00522FA4, from the half's heap: `heap` for the first, `heap2` for the second;
    // the current heap when null) and room for a byte a run, cleared. The first half's number.
    int32_t claimSlot(ModelInstance* instance, sead::Heap* heap, sead::Heap* heap2);
    // 0x001B8048: half `half`'s entry `slot` of the first array (the first entry when past its count) taken for
    // `instance`, with its matrix: its skeleton's first inverse for a skinned instance, else its +0x104.
    void setSlotOwner(int half, ModelInstance* instance, int32_t slot);
    // 0x001B7F54: when that entry is taken by an instance, its model's meshes culled again through a view of nothing.
    void cullSlot(int half, int32_t slot);
    // What the render singleton's calc gives an instance it draws, by the kind of its slot (0x001312BC). The half its
    // calc fills is +0xB848's; the first two of these take the other one when +0xB904 is set, and do nothing when that
    // one is not made (+0x7C, +0x1608).
    void placeSlot(ModelInstance* instance, int32_t slot);         // 0x002330A4: setSlotOwner
    void placeShadowSlot(ModelInstance* instance, int32_t slot);   // 0x002333F4: setShadowSlotOwner
    // 0x002331F0: the slot given to the instance (setSlotOwner), then what the view leaves out of its meshes
    // (cullOwner).
    void cullPlacedSlot(ModelInstance* instance, int32_t slot);
    // 0x00233450: the shadow slot given to the instance (setShadowSlotOwner), then its +0x35 set to whether the view
    // leaves it out (ModelInstance::inView), unless it was given back before (+0x36).
    void cullPlacedShadowSlot(ModelInstance* instance, int32_t slot);
    // 0x003A4060: half `half`'s entry `slot` of the second array (the first when past its count) used by `instance`, with
    // its matrix as setSlotOwner's.
    void setShadowSlotOwner(int half, ModelInstance* instance, int32_t slot);
    // 0x001B7D64 past its setSlotOwner: when the slot is taken by an instance and was not given back before, under its
    // lock, the instance's meshes culled through the half's view (ModelInstance::cull) and each one's byte set to
    // whether nothing of it is left.
    void cullOwner(int half, int32_t slot);
    // 0x00232C04: in each half, entry `slot` of the first array (the first entry when past its count) given up when
    // taken (+0x6C): under its lock, +0x6D set and +0x6C cleared.
    void releaseSlot(int32_t slot);
    // 0x00233370: in each half, entry `slot` of the second array (the first when past its count) given up when used
    // (+0x34): +0x36 set and +0x34 cleared.
    void releaseShadowSlot(int32_t slot);

    // 0x00232D34, from the render singleton's calc: the space to cull against given to the half to be culled next, whose
    // entries lose their instances. `still`: the camera barely moves, so the Culling thread works on it and the half
    // it made last is drawn; false when that thread has not finished (nothing given). Otherwise the half drawn is
    // culled again in this frame.
    bool begin(const H3dCullView& space, bool still);
    // 0x00233828: that half handed over to be culled (+0x7D and +0x1609 set, +0x7C and +0x1608 cleared).
    void handOver();
    // 0x00232F40, the Culling thread's: the half not drawn, once handed over: each of its shadow slots' +0x35 set as
    // cullPlacedShadowSlot does, then its first array (cullSlots), and with +0xB904 set, the count of the calc it was done
    // in (+0x5C18), by which `begin` chooses the half to draw. docs/bch.md, "The Culling thread".
    void cullHandedOver();
    // 0x001B7E40: each entry of the half's first array culled as cullOwner does, under `lock` too (null for none), and the
    // half made (+0x7C set, +0x7D cleared).
    static void cullSlots(Half2334E0& half, sead::CriticalSection* lock);

    sead::SingletonDisposer<Holder2330F8> singletonDisposer;   // +0x00 (vtable 0x006EF67C)
    AddressedArray<Half2334E0, 2, 0x5C1C> halves;                // +0x10
    uint8_t mB848 = 1;                                         // +0xB848: the half drawn
    H3dCullView view = boxAndFourPlanes();                     // +0xB84C: the last space given
    uint32_t mB8C8 = 0;                                        // +0xB8C8
    sead::CriticalSection lockA;                               // +0xB8CC
    sead::CriticalSection lockB;                               // +0xB8E8
    uint8_t mB904 = 1;                                         // +0xB904
};

}  // namespace display
}  // namespace albw

#endif
