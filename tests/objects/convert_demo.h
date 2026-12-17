// The converters of the demo classes (src/game/demo) and the sead classes they hold: each copies a class's members
// between its 3DS layout in an Image and our native object, pointers through the PtrMap. docs/native-objects.md,
// "Testing across two layouts".
#ifndef ALBW_TESTS_OBJECTS_CONVERT_DEMO_H
#define ALBW_TESTS_OBJECTS_CONVERT_DEMO_H

#include <vector>

#include "game/demo/demo.h"
#include "image.h"

namespace objtest {

// A heap standing in for the original's in both runs: blocks one after another from `next`, each at the next
// multiple of its alignment, none past `end`. The tests' Unicorn side runs the same rule (tests/objects/objects_run.py).
class BumpHeap : public sead::Heap {
public:
    struct Charge {
        uint32_t size;
        int32_t alignment;
    };
    BumpHeap(uint32_t next_, uint32_t end_) : next(next_), end(end_) {}
    uint32_t next, end;
    std::vector<Charge> charges;

protected:
    uint32_t reserve(uint32_t size, int32_t alignment) override;
    void release(uint32_t) override {}
    void releaseAll() override {}
};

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
