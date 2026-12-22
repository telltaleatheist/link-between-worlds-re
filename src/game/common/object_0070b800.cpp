#include "game/common/object_0070b800.h"

#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/engine/camera_math.h"
#include "game/graphics/light_buffers.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace albw {

namespace {

// The capture's states' names (texts after 0x00231EE4's code).
const char* const kStateNames[3] = {"cState_Sleep", "cState_Capture", "cState_Ready"};

// The table at 0x0069C488: each state's enter and per-frame handlers. A virtual one is stored as its vtable slot's
// offset with the adjustment's low bit set ({4, 1} is slot +0x04); C++'s pointer to a virtual member is the same.
struct Row {
    StateMgr<ScreenCapture>::Func enter, execute;
};
const Row kRows[3] = {
    {&ScreenCapture::enterSleep, &ScreenCapture::executeSleep},   // {4, 1}, {8, 1}
    {nullptr, &ScreenCapture::executeCapture},                     // {0, 0}, {0x002319D0, 0}
    {&ScreenCapture::enterReady, &ScreenCapture::executeReady},   // {0xC, 1}, {0x10, 1}
};

// Where 0x00231EE4's inlined copy of each name reads the name's text pointer.
constexpr uint32_t kNameFaults[3] = {0x00232098, 0x00232154, 0x00232224};

constexpr uint32_t kRecordBytes = 28;

}  // namespace

uint32_t gIdentity44Guard = 0;
float gIdentity44[16];

const float* identityMatrix44() {
    if (!(gIdentity44Guard & 1) && gIdentity44Guard == 0) {   // 0x00100174: the guard taken
        gIdentity44Guard = 1;
        static const float kIdentity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
        for (int i = 0; i < 16; ++i)
            gIdentity44[i] = kIdentity[i];
    }
    return gIdentity44;
}

// 0x00405F20: the 3x4 identity's guard is taken twice; the second finds it set.
Object70B800Matrices::Object70B800Matrices() {
    std::memcpy(m04, identityMatrix44(), sizeof m04);   // 0x001150B8
    mtx34_copy(m44, display::identityMatrix());        // 0x001119F4
    mtx34_copy(m74, display::identityMatrix());
}

// 0x00232540
UiNode232540::UiNode232540() { m18 |= 4; }

// 0x004B9A10
UiNode4B9A10::UiNode4B9A10(uint8_t m70_, uint32_t address3ds)
    : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds + 0x38), m70(m70_) {
    m48.offset = 4;
    m58.offset = 0x18;
    m10 = this;
    m18 |= 0x180;
}

// 0x0026E134: the capture from the current heap (0x0010BAB4), not made when there is no room.
CaptureNode::CaptureNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    void* const block = sead::allocFromCurrentHeap(ScreenCapture::k3dsSize, sizeof(ScreenCapture));
    capture = block ? new (block) ScreenCapture() : nullptr;
    m0F = 0;
    m18 |= 4;
}

// 0x00231EE4
ScreenCapture::ScreenCapture() {
    state.owner = this;
    // the command list: 0x80 bytes and four records, each from the current heap at 0x10 (0x0058FAAC)
    const uint32_t recordBytes = 4 * kRecordBytes;   // 0x006005B0
    void* const buffer = sead::tryAllocFromCurrentHeap(0x80, 0x10, 0x80);
    void* const records = sead::tryAllocFromCurrentHeap(recordBytes, 0x10, recordBytes);
    commands.init(0x80, buffer, 4, records);   // 0x005FF938
    commands.clear();                         // 0x005FF7F0
    state.allocTables(3, nullptr, nullptr, 0x00231FAC, 0x00231FE8);   // 0x0010BA78, filled from +0x18 and +0x10
    state.allocNames(3);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < 3; ++i) {
        state.setStateName(i, sead::SafeString(kStateNames[i]), kNameFaults[i]);
        state.enter[i] = kRows[i].enter;
        state.execute[i] = kRows[i].execute;
        state.exit[i] = nullptr;
    }
    state.changeState(0);   // 0x0065EDC8
}

ScreenCapture::~ScreenCapture() { notPorted(0x00231A04); }

void ScreenCapture::enterSleep() {}
void ScreenCapture::executeSleep() {}
void ScreenCapture::enterReady() {}
void ScreenCapture::executeReady() {}
void ScreenCapture::executeCapture() { notPorted(0x002319D0); }

Object70B800* Object70B800::sInstance = nullptr;
sead::SingletonDisposer<Object70B800>* Object70B800::sSingletonDisposer_ = nullptr;

// 0x0012DF9C. FIX (A): with no room, the original makes the disposer at 0x10, through null.
Object70B800* Object70B800::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object70B800));   // 0x0010CEE0
        if (!block)
            originalFaults(0x0010DA88, "no room for the singleton at 0x0070B800: its disposer made through null");
        Object70B800* const s = new (block) Object70B800(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        sInstance = s;
    }
    return sInstance;
}

void Object70B800::deleteSingleton_() { notPorted(0x0012E744); }

void Object70B800::setUp() { notPorted(0x0012D18C); }

// 0x0012EEE8. The arrays at +0x143C (two of 0x30 bytes), +0x149C (two of 0x40) and +0x169C (three of 0x80) are made by
// constructors that do nothing (0x0068B188, 0x0068B18C, 0x0068C550), so they are not kept here.
Object70B800::Object70B800(sead::Heap* heap, uint32_t address3ds)
    : singletonDisposer(heap, address3ds + 0x10),
      disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds) {
    void* const block = sead::allocFromCurrentHeap(CaptureNode::k3dsSize, sizeof(CaptureNode));   // 0x0010BAB4
    capture = block ? new (block) CaptureNode(sead::Heap::address3ds(block)) : nullptr;
}

}  // namespace albw
