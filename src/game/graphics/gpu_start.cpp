// The GPU manager's start, decompiled by hand (gpu_start.h).
#include "game/graphics/gpu_start.h"

#include "game/common/not_ported.h"
#include "game/sdk/gx.h"

namespace albw {
namespace gpu {

namespace {

constexpr uint32_t kType = 0x10000;
constexpr uint32_t kKindNode = 0x100;
constexpr uint32_t kBaseBytes = 0x30FC;
constexpr uint32_t kScratchBytes = 0x4000;      // 0x00592430's staging buffer
constexpr uint32_t kFirstBlockId = 1;

State& st() { return State::instance(); }

class NullDriver final : public GpuDriver {
public:
    void sendRecords() override {}
    uint32_t readRegister(uint32_t) override { return 0; }
    void flush(uint32_t, uint32_t) override {}
    void lockQueue() override {}
    void unlockQueue() override {}
};

// What 0x00714820 holds when called: the allocate hook's answer, 0 with none.
uint32_t hookAllocate(uint32_t kind, uint32_t id, uint32_t size) {
    State& s = st();
    return (s.hooks && s.hooks->hasAllocate()) ? s.hooks->allocate(kType, kind, id, size) : 0;
}

void hookFree(uint32_t kind, uint32_t id, uint32_t address) {
    State& s = st();
    if (s.hooks && s.hooks->hasFree())
        s.hooks->free(kType, kind, id, address);
}

// 0x00602598, 0x006024D0 and 0x00602630: an object made in the hook's memory (null when there is none); its contents are
// the driver's (initObject), its memory-type word (+0x2C, read by 0x00106108) the 0 the game's own initializer leaves.
uint32_t makeObject(uint32_t size, uint32_t kindOfObject) {
    uint32_t a = hookAllocate(kKindNode, 0, size);
    if (a)
        driver().initObject(kindOfObject, a);
    return a;
}

// 0x005FEB58 (the object at the block + 0x878): the render-state table (0x00602630, 0x348 bytes) kept at its +0x800.
// With no room the free hook is called for the object's own address, as the original does, and -1 comes back.
int32_t makeRenderState(uint32_t objectAddress) {
    DriverObjects& o = driverObjects();
    o.renderTable = makeObject(0x348, 0x602630);
    if (o.renderTable != 0) {
        o.renderTableMade = true;
        return 0;
    }
    hookFree(kKindNode, 0, objectAddress);
    return -1;
}

// 0x005FE8B4 (the object at the block + 0x2840): the parts of 0x78 (0x00602598), 0x1CC (0x006024D0) and 0x9C bytes. With
// no room for one of them the ones made go back, each by the free hook, and the holder's free then faults (below).
int32_t makeParts() {
    DriverObjects& o = driverObjects();
    o.partA = makeObject(0x78, 0x602598);
    o.partB = makeObject(0x1CC, 0x6024D0);
    o.partC = hookAllocate(kKindNode, 0, 0x9C);
    if (o.partC)
        driver().initObject(0x5FE8B4, o.partC);
    if (o.partA) {
        if (o.partB && o.partC) {
            o.partsMade = true;
            return 0;
        }
        clearListEntries(o.partA + 0x34);
        hookFree(kKindNode, 0, o.partA);
    }
    if (o.partB) {
        for (uint32_t i = 0; i < 6; ++i)
            clearListEntries(o.partB + 0x44 * i + 0x34);
        hookFree(kKindNode, 0, o.partB);
    }
    if (o.partC)
        hookFree(kKindNode, 0, o.partC);
    // 0x005FEA40: the last free is of the holder at 0x007157D0, an address inside the 0x30FC block and no heap block of
    // its own: the heap reads a header that is not there and fails removing it from its list.
    originalFaults(0x0010F204, "a part was not made: the original frees the register shadow's address, no heap block");
    return -1;
}

// 0x005FEDF4 (the object at the block + 0x30EC): four words, the last made by the driver's start-up writes together
// with the staging buffer (0x4000 bytes) 0x00592430 asks the hook for and gives back.
int32_t makeStateWords() {
    DriverObjects& o = driverObjects();
    o.stateWords[0] = 0x1C00;   // 0x005FEA68
    driver().initShaderState();
    o.stateWords[1] = 1;        // 0x00590564
    o.stateWords[2] = 0x42;     // 0x005FEBCC
    uint32_t scratch = hookAllocate(kKindNode, 0, kScratchBytes);   // 0x00592A48
    driver().writeStartupState(scratch);
    hookFree(kKindNode, 0, scratch);                                  // 0x00592B08
    return 0;
}

// The failure ending of the start (0x0060133C): the first block's id is given back and 0 returned.
bool failStart() {
    uint32_t id = kFirstBlockId;
    release(1, &id);
    return false;
}

}  // namespace

GpuDriver& driver() {
    static NullDriver none;
    State& s = State::instance();
    return s.driver ? *s.driver : none;
}

DriverObjects& driverObjects() {
    static DriverObjects o;
    return o;
}

MemoryHooks* gHooksObject;   // 0x00714FC0

MemoryHooks* hooksObject() { return gHooksObject; }

// 0x004966A4
bool startManagerWith(MemoryHooks* object) {
    gHooksObject = object;
    return startManager(object);
}

// 0x006006B0
bool startManager(MemoryHooks* hooks) {
    State& s = st();
    if (!hooks || !hooks->hasAllocate() || !hooks->hasFree())
        return false;
    if (s.started)
        return false;
    GpuDriver* keptDriver = s.driver;
    s.reset();     // 0x00110490 over the manager's first 0x180 bytes
    s.driver = keptDriver;
    driverObjects() = DriverObjects();
    nn::gx::sDisplay.m00 = 0xF0;
    nn::gx::sDisplay.m04 = 0xF0;
    nn::gx::sDisplay.topWidth = 0x190;
    nn::gx::sDisplay.m0C = 0x140;
    s.hooks = hooks;
    s.nextBlockId = 1;
    s.nextBufferId = 1;
    nn::gx::sDisplay.mode = 0x700;
    DriverObjects& o = driverObjects();
    uint32_t base = hookAllocate(kKindNode, 0, kBaseBytes);
    s.driverBlock = base;
    o.base = base;
    if (base == 0)
        return failStart();
    // the objects: the shader constants (0x00592D0C), the record list (0x00590520), the render state (0x005FEB58), the
    // register shadow (0x00591B0C) and the three parts (0x005FE8B4)
    if (driver().initShaderObject(base) < 0)
        return failStart();
    s.shaderFlags = 0;
    if (startRecordList(&o.list) < 0)
        return failStart();
    if (makeRenderState(base + 0x878) < 0)
        return failStart();
    if (driver().initRegisterShadow(base + 0x10CC) < 0)
        return failStart();
    if (makeParts() < 0)
        return failStart();
    takeOneShot();                 // 0x005FEF14, its answer not used here
    selectBlock(kFirstBlockId);
    if (s.current)
        buildBlock(0x10000, 0x10, 0x001104A8);   // the same code, inline (0x0060081C to 0x00600894)
    if (s.current)
        s.current->mode = 0x300;
    if (takeOneShot() != 0)        // 0x005FEF14 again: not zero stops the start
        return failStart();
    if (makeStateWords() < 0)
        return failStart();
    BlockNode* cur = s.current;
    if (!cur)
        originalFaults(0x006008DC, "no current block: the original reads its base through a null pointer");
    cur->used = s.cursor - cur->base;
    s.usedAtStart = cur->used;
    GpuDriver& d = driver();
    const bool gsp = d.startGsp();
    s.gspHandle = d.gspHandle();
    for (uint32_t i = 0; i < 7; ++i)
        d.registerInterrupt(i);
    uint32_t scratch = 0;
    if (gsp) {
        d.programDisplay();
        appendRecord();
        if (!startDisplayRecord(&scratch))
            return failStart();
    } else {
        appendRecord();
    }
    // 0x00601038 to 0x0060122C: the list block is this one when nothing is being processed
    cur = s.current;
    if (cur && s.m11 == 0) {
        s.listBlock = cur;
        s.m12 = 1;
        if (int32_t(cur->recordIndex) < int32_t(cur->recordCount)) {
            s.m11 = 1;
            if (cur->mode == 0x300) {
                d.lockQueue();
                d.sendRecords();
                d.unlockQueue();
            }
        }
    }
    // 0x00601230 to 0x00601338: wait until the lists are processed
    if (s.timeoutTicks != 0)
        notPorted(0x00115F28);   // the system tick, for a wait with a time limit: not ported
    while (s.m11 != 0)
        d.waitForGpu();
    if (gsp)
        hookFree(kKindNode, 0, scratch);   // 0x006012B8
    if (s.listBlock) {
        d.lockQueue();
        if (s.m11 == 0)
            s.m12 = 0;
        else
            markListBlockRecord();
        d.unlockQueue();
    }
    selectBlock(0);
    uint32_t one = kFirstBlockId;
    release(1, &one);
    s.started = 1;
    return true;
}

}  // namespace gpu
}  // namespace albw
