// The converters of the demo classes (src/game/demo) and the sead classes they hold: each copies a class's members
// between its 3DS layout in an Image and our native object, pointers through the PtrMap. docs/native-objects.md,
// "Testing across two layouts".
#ifndef ALBW_TESTS_OBJECTS_CONVERT_DEMO_H
#define ALBW_TESTS_OBJECTS_CONVERT_DEMO_H

#include <vector>

#include "game/demo/demo.h"
#include "game/sead/exp_heap.h"
#include "image.h"

namespace objtest {

// A command class only the tests have, under a vtable address they make up: run() writes the order it ran in (+0x0C,
// counted from 1 in each case) and the demo it was given (+0x10).
class TestCommand : public albw::DemoCommand {
public:
    static uint32_t vtable3ds;
    static uint32_t runs;
    TestCommand() : DemoCommand(0, 0), order(0), demo(nullptr) {}
    void run(albw::Demo& d) override {
        order = ++runs;
        demo = &d;
    }
    uint32_t order;        // +0x0C
    albw::Demo* demo;      // +0x10
};

// An element of a pointer array whose class the test does not care about: it stands for its 3DS word.
struct Opaque {
    uint32_t word;
};

// sead::ExpHeap with its object at `object`: allocMode +0x74, the free list +0x78 and the used list +0x88 (each its own
// node's prev and next, its count, and the node offset 0), and each block's header in the heap's memory (prev +0x00 and
// next +0x04, a list's own node being the heap's +0x78 or +0x88; size +0x08; offset +0x0C), with the header's address
// plus 1 in the word before the data of a block that has an offset. Every byte the original's allocator writes into
// the heap's memory is a live header, as long as no block has been freed into a neighbor (the tests free none).
void store_exp_heap(Image& img, uint32_t object, const sead::ExpHeap* heap);

sead::Thread* load_thread(Image& img, PtrMap& map, uint32_t addr);
void store_thread(Image& img, const PtrMap& map, const sead::Thread* t);

void load_ptr_array_opaque(Image& img, PtrMap& map, uint32_t addr, sead::PtrArrayImpl* a);
void store_ptr_array_opaque(Image& img, const PtrMap& map, uint32_t addr, const sead::PtrArrayImpl* a);
void* opaque(PtrMap& map, uint32_t word);

// Every command loaded, so all are stored after the call, those that left the queue included.
extern std::vector<albw::DemoCommand*> commands_loaded;
albw::DemoCommand* load_command(Image& img, PtrMap& map, uint32_t addr);
void store_command(Image& img, const PtrMap& map, const albw::DemoCommand* c);

albw::Demo* load_demo(Image& img, PtrMap& map, uint32_t addr);
void store_demo(Image& img, const PtrMap& map, const albw::Demo* d);

albw::DemoTimeSource* load_time_source(Image& img, PtrMap& map, uint32_t addr);

}  // namespace objtest

#endif
