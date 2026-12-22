// The game's bookkeeping of GPU memory (docs/gfx-memory.md): numbered blocks (a command buffer and a list of 28-byte
// records, made by 0x00600148 and made current by 0x005FF418), numbered typed buffers (0x0060027C, 0x005FF5DC), the
// bump cursor and end of the current block, and the answers game code reads back (0x006003D8). The 3DS addresses the
// memory hooks give are bookkeeping numbers (decision #848); the memory itself is ours. The binary has no type names:
// these names are ours.
#ifndef ALBW_GAME_GRAPHICS_GPU_MEMORY_H
#define ALBW_GAME_GRAPHICS_GPU_MEMORY_H

#include <cstdint>
#include <vector>

namespace albw {
namespace gpu {

// The two callbacks the manager is started with (0x00714820 and 0x00714824 hold them; 0x004966A4 sets them to
// 0x00496074 and 0x0049663C, which call the graphics allocator). `type` is 0x10000, 0x20000 or 0x30000 for a buffer's
// memory and 0x10000 for the bookkeeping nodes; `kind` is 0x100 for a node, 0x105 for a block's memory and 0x104 for a
// typed buffer's; `id` is the block's or buffer's id (0 for a node). allocate answers a 3DS address, 0 when there is none.
class MemoryHooks {
public:
    virtual bool hasAllocate() const = 0;
    virtual bool hasFree() const = 0;
    virtual uint32_t allocate(uint32_t type, uint32_t kind, uint32_t id, uint32_t size) = 0;
    virtual void free(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) = 0;

protected:
    ~MemoryHooks() = default;
};

// A function the block's processing calls with the block's id (0x0049AD24 is the only one the game sets).
using BlockCallback = void (*)(uint32_t);

}  // namespace gpu
}  // namespace albw

namespace sead {
struct ScreenSetup;
}
namespace albw {
namespace display {
struct RenderStateObject;
}
namespace gpu {

// What the GPU service answers or does for the manager (the renderer's side, FIX (A) in docs/fixes.md).
class GpuDriver {
public:
    virtual void sendRecords() = 0;                 // 0x0060226C: the finished records, to the GSP wrappers
    virtual uint32_t readRegister(uint32_t reg) = 0;   // 0x0060191C
    virtual void flush(uint32_t address, uint32_t size) = 0;   // 0x00601914
    virtual void lockQueue() = 0;     // 0x003E3F00: the GSP request queue's mutex
    virtual void unlockQueue() = 0;   // 0x003E3F10

    // What the manager's start (0x006006B0, startManager) asks of the GPU service and the register layer. The defaults
    // answer as a working GPU would; the renderer replaces them.
    virtual bool startGsp() { return true; }                    // 0x003E31E4 and 0x003E3B9C: the service is up
    virtual uint32_t gspHandle() { return 0; }                  // 0x003E3C74: kept at the manager's +0x14
    virtual void registerInterrupt(uint32_t index) { (void)index; }   // 0x003E3C28: the seven handlers 0x0060213C ...
    virtual void programDisplay() {}                            // 0x003E3B68 and 0x006019B4: the LCDs' registers
    virtual void waitForGpu() { State_clearBusy(); }            // 0x003E336C: until the lists are processed
    // 0x003E336C again, where a screen's refresh is waited for (0x006018FC): returns once at least one has been counted
    // (countVBlank). The default counts both screens' at once, as a program with no clock.
    virtual void waitForRefresh();
    // 0x003E34D8 (the GSP's shared memory): a screen's next picture, by the 3DS addresses the game keeps its buffers at.
    struct Picture {
        uint32_t screen;        // 0 the top, 1 the bottom
        uint32_t buffer;        // which of the screen's two registers takes it: 0 or 1, in turn
        uint32_t left, right;   // the picture, and the right eye's (0: none)
        uint32_t stride;        // the bytes in a line
        uint32_t format;        // bits 0 to 2 the pixel's (pictureFormat); 0x20 with a right eye's, 0x40 without; 0x100, 0x300
    };
    virtual void showPicture(const Picture& picture) { (void)picture; }
    // The contents of the objects the start makes (their sizes and the allocations are the game's, in startManager).
    virtual int32_t initShaderObject(uint32_t address) { (void)address; return 0; }       // 0x00592D0C
    virtual int32_t initRegisterShadow(uint32_t address) { (void)address; return 0; }     // 0x00591B0C
    virtual void initShaderState() {}                                                     // 0x005FEA68
    virtual void writeStartupState(uint32_t scratchAddress) { (void)scratchAddress; }     // 0x00592354 and 0x00592430
    virtual void initObject(uint32_t kind, uint32_t address) { (void)kind; (void)address; }   // 0x00602598 ...
    // The commands the game writes for a screen's buffers (0x0057E870, through 0x00561B30 into the command space) and for
    // the default render state (0x0057EAC0, through 0x00561C34). Their contents are the renderer's; the command space is
    // not advanced (FIX (A), docs/fixes.md).
    virtual void applyScreen(const sead::ScreenSetup& screen) { (void)screen; }
    virtual void applyRenderState(const display::RenderStateObject& state) { (void)state; }
    // `size` bytes at `data` (the 3DS address `address`) flushed from the CPU's cache for the GPU to read (0x003E35DC,
    // the GSP's FlushDataCache): the renderer gets the bytes a copy record names (FIX (A), docs/fixes.md).
    virtual void flushDataCache(const void* data, uint32_t address, uint32_t size) {
        (void)data;
        (void)address;
        (void)size;
    }
    // The LCDs shown again after the start-up's black (0x00104918, through 0x00108AA4: the GSP's SetLcdForceBlack with
    // 0, once its library runs): the game's frame asks once, on its third (FIX (A), docs/fixes.md).
    virtual void showLcds() {}
    // `size` bytes for VRAM at the 3DS address `dst`: what 0x00504ED0 has the GPU copy there (FIX (A), docs/fixes.md).
    virtual void uploadToVram(const void* src, uint32_t dst, uint32_t size) { (void)src; (void)dst; (void)size; }

protected:
    ~GpuDriver() = default;
    static void State_clearBusy();
};

// A 28-byte record of a block's list (type byte, flag byte at +1, address +4, size +8, flags +0xC), kept in the block's own
// memory after its command space, as the original does.
struct RecordRef;

// 0x44 bytes on the 3DS, from the hook: id, memory, size, used, record list, state. Native here; `address3ds` is what the
// hook gave for the node itself.
struct BlockNode {
    uint32_t address3ds = 0;
    uint32_t id = 0;                 // +0x00
    uint32_t base = 0;               // +0x04: the hook's address of the block's memory
    uint32_t size = 0;               // +0x08: bytes of command space
    uint32_t used = 0;               // +0x0C
    uint32_t m10 = 0;                // +0x10
    uint32_t m14 = 0;                // +0x14: `used` when the last record was appended
    uint32_t recordsAddress = 0;     // +0x18: base + size
    uint32_t recordCapacity = 0;     // +0x1C
    uint32_t recordCount = 0;        // +0x20
    uint32_t m24 = 0;                // +0x24
    uint32_t recordIndex = 0;        // +0x28: the record the queries read
    uint32_t mode = 0x300;           // +0x2C
    uint32_t m30 = 0;                // +0x30: a 3DS address in the command space
    uint32_t m34 = 0;                // +0x34: likewise; the packet 0x00602214 closes
    BlockCallback m38 = nullptr;     // +0x38: set by 0x00601450 (a function the block's processing calls)
    uint8_t m3C = 0;                 // +0x3C
    uint8_t m3D = 0;                 // +0x3D
    BlockNode* next = nullptr;       // +0x40
    std::vector<uint8_t> memory;     // size + 28 * recordCapacity bytes: command space, then the records
};

// 0x1C bytes: a typed buffer.
struct BufferNode {
    uint32_t address3ds = 0;
    uint32_t id = 0;                 // +0x00
    uint32_t address = 0;            // +0x04: the hook's address of its storage
    uint32_t type = 0;               // +0x08
    uint32_t count1 = 0;             // +0x0C
    uint32_t count2 = 0;             // +0x10
    uint32_t memoryType = 0;         // +0x14: 0x10000, 0x20000 or 0x30000
    BufferNode* next = nullptr;      // +0x18
};

// 0x28 bytes (0x005FEEAC): a node of the list at 0x0071548C, two entries of 16 bytes (the word at +0xC is what
// 0x00106030 looks for), a count and the next node.
struct ListNode {
    uint32_t address3ds = 0;
    uint32_t entry[2][4] = {};       // +0x00, +0x10
    uint32_t m20 = 0;
    ListNode* next = nullptr;        // +0x24
};
// The 16-byte struct 0x00590520 makes.
struct ListHead {
    ListNode* first = nullptr;       // +0x00
    uint32_t m04 = 0;
    ListNode* last = nullptr;        // +0x08
    uint32_t m0C = 0;
};

// The manager's object (0x0079CAB8) and the globals around it.
class State {
public:
    static State& instance();
    void reset();   // the state at start-up before anything is made: all zero

    // 0x00714820 .. 0x0071482C
    MemoryHooks* hooks = nullptr;
    uint32_t nextBlockId = 0;        // 0x00714828: the lowest id not taken (released ids pull it back)
    uint32_t nextBufferId = 0;       // 0x0071482C
    GpuDriver* driver = nullptr;
    // 0x00715480 / 0x00715484: the current block's cursor and end, 3DS addresses
    uint32_t cursor = 0;
    uint32_t end = 0;
    uint32_t oneShot = 0;            // 0x00715488
    ListHead* recordList = nullptr;  // 0x0071548C
    uint32_t shaderFlags = 0;        // the first word of the object at 0x007157A4

    // the manager, 0x0079CAB8
    uint8_t started = 0;             // +0x10: set once the start (0x006006B0) has run
    uint8_t m11 = 0;                 // +0x11
    uint8_t m12 = 0;                 // +0x12
    uint32_t gspHandle = 0;          // +0x14
    uint8_t m18 = 0;                 // +0x18
    // +0x154, +0x158: the top and bottom screens' vblanks counted, each modulo 0x7FFFFFFF (0x006020AC, 0x006020F0);
    // +0x15C, +0x160: a function each calls first with 0x400 or 0x401, when set
    int32_t vblanks[2] = {0, 0};
    void (*vblankCallbacks[2])(uint32_t) = {nullptr, nullptr};
    void (*timeoutCallback)() = nullptr;   // +0x170
    uint64_t timeoutTicks = 0;       // +0x178
    uint32_t driverBlock = 0;        // 0x00714830: the 3DS address of the 0x30FC bytes the driver's objects are in
    uint32_t usedAtStart = 0;        // 0x00714834
    BlockNode* blocks[32] = {};      // +0x1C
    BlockNode* current = nullptr;    // +0x9C
    BlockNode* listBlock = nullptr;  // +0xA0
    BufferNode* buffers[32] = {};    // +0xA4
    uint32_t activeIndex = 0;        // +0x124
    BufferNode* active[3] = {};      // +0x128, +0x12C, +0x130: the buffer each active index (0x400, 0x401, 0x410) works on
    // +0x134 and +0x140: where in its buffer each picture starts, in pixels: the top's, the bottom's, the right eye's. No
    // writer of either was found: they stay 0.
    uint32_t pictureX[3] = {}, pictureY[3] = {};
    uint32_t nextPicture[2] = {};    // +0x14C, +0x150: which of a screen's two registers its next picture goes to
};

// Each function of the original, on the global state.
void makeBlocks(int32_t n, uint32_t* ids);                  // 0x00600148
void makeBuffers(int32_t n, uint32_t* ids);                 // 0x0060027C
void selectBlock(uint32_t id);                              // 0x005FF418: finds or makes it, and makes it current
void selectBuffer(uint32_t id);                             // 0x005FF5DC
// 0x005FF850 (0x006006B0 has the same code inline, where the memory missing faults in 0x00110490: `faultPc`)
void buildBlock(uint32_t commandBytes, uint32_t records, uint32_t faultPc = 0x001104A8);
void release(int32_t n, const uint32_t* ids);               // 0x005FF9AC
void typedBuffer(uint32_t type, uint32_t count1, uint32_t count2, uint32_t memoryType);   // 0x005FFAF0
void setRecordFlag(int32_t index);                          // 0x005FFBDC (-1: the block's byte at +0x3C)
ListNode* makeListNode();                                   // 0x005FEEAC
uint32_t takeOneShot();                                     // 0x005FEF14
void selectActive(uint32_t code);                           // 0x005FEF2C: 0x400, 0x401 and 0x410 pick an index
void advanceCursor(uint32_t bytes);                         // 0x00601378
// `words` of the current block's commands at `address`, for a writer whose first store is at `pc`. FIX (A): the original
// writes wherever its cursor points, with no block or past its end.
uint32_t* commandSpace(uint32_t address, uint32_t words, uint32_t pc);
void setBlockWord38(BlockCallback value);                   // 0x00601450
int32_t startRecordList(ListHead* head);                    // 0x00590520: 0, or -1 with no room for a node
void clearListEntries(uint32_t key);                        // 0x00106030
uint32_t makeBlock(uint32_t commandBytes, uint32_t records);   // 0x00496204: the new block's id, made current and built
void appendRecord();                                        // 0x00601468
void splitList();   // 0x005FFC18: appendRecord, when commands have been written since the last record
void endList();     // 0x005FFDC0: the same, the record marked as the last of a run (its flag 4)
// 0x005FFF7C: endList for commands in pieces that call each other: the record is `firstBytes` long, the first piece alone.
void endCallingList(uint32_t firstBytes);
// 0x005FF104: a record that ends in a jump to the `bytes` of commands at `address`: the GPU ends the record there.
void appendJump(uint32_t address, uint32_t bytes);
// 0x005FEF5C: a record of its own for the `bytes` of commands at `address`, after one for what was written before it.
void appendList(uint32_t address, uint32_t bytes);

// 0x14 bytes: where a list's commands are being written, all 3DS addresses in a block's memory. A list may be in pieces: each
// ends in a call of commands elsewhere (nn::gx::callList), which also says how long the piece after the call is. That
// length is known only once the piece is written, so its place is kept until then.
struct CommandCursor {
    CommandCursor() = default;
    explicit CommandCursor(uint32_t address);   // 0x003CC124
    // 0x003CC054: the piece's length written where it was waited for, and the cursor begun again at `address`.
    void moveTo(uint32_t address);
    // Inline in 0x002C30E8 and its like: zero words up to a multiple of 16 bytes (0x003CC1E4), then a call of the `bytes` of
    // commands at the 3DS address `target` (0x003CC230), which ends the piece.
    void call(uint32_t target, uint32_t bytes);
    // Inline in 0x002C30E8 and 0x002FE86C: what was written taken into the current block, closed into a
    // record when it is in pieces, and the cursor begun again after it. Answers the first piece's bytes when it was closed.
    uint32_t finish();

    uint32_t at = 0;           // +0x00
    uint32_t start = 0;        // +0x04
    uint32_t piece = 0;        // +0x08: where the piece being written began
    uint32_t lengthSlot = 0;   // +0x0C: where its length goes, 0 for the first piece
    uint32_t firstBytes = 0;   // +0x10: the first piece's bytes, once it has ended
};
// 0x005FF064, a copy within the GPU's memory of pieces with gaps between them (a type-4 record): `size` bytes from `src` to
// `dst`, read `srcLine` at a time with `srcGap` left out after each, and written the same way. Every length is kept in
// units of 16 bytes, as the low 16 bits.
struct LineCopy {
    uint32_t src;
    int32_t srcLine, srcGap;
    uint32_t dst;
    int32_t dstLine, dstGap;
    uint32_t size;
};
void appendLineCopy(const LineCopy& copy);
void queryBuffer(uint32_t code, uint32_t* out);   // 0x006005BC: the active buffer's address, type, count1, count2 (0x600 on)
// 0x005FF018 (over 0x00601AF0), a copy of a picture out of the GPU's tiled memory (a type-3 record): `width` by `height`
// at `src`, of the format `format`, to `dst` as `outWidth` by `outHeight` of `outFormat`. `scale` 0x500 as it is, 0x501
// half as wide, 0x502 half as wide and high; `flip` upside down; `block` 0x20 the picture in 32-pixel blocks. A format or
// a scale it has no code for, or a side of 0, and there is no record.
struct PictureCopy {
    uint32_t src, width, height, format;
    uint32_t dst, outWidth, outHeight, outFormat;
    uint32_t scale, flip, block;
};
void appendPictureCopy(const PictureCopy& copy);
// 0x005FF2C8 (over 0x00601F38), memory filled by the GPU (a type-2 record), two pieces: `size` bytes at `address` with
// `value`, `width` bits (0x10, 0x18, 0x20) at a time; an address of 0 is no piece.
struct Fill {
    uint32_t address = 0, size = 0, value = 0, width = 0;
};
void appendFill(const Fill& first, const Fill& second);
// 0x005FF314 and 0x005FF398: a copy of `size` bytes from `src` to `dst` (3DS addresses) put in the current block's
// next record (type 0), or in `block`'s, and the records sent when that block is the one being sent.
void appendCopy(uint32_t src, uint32_t dst, uint32_t size);
void appendCopyTo(BlockNode* block, uint32_t src, uint32_t dst, uint32_t size);
bool started();                                             // 0x00600614: the manager's +0x10
void closeRecord(BlockNode* block, uint32_t record);        // 0x00602214
void query(uint32_t code, uint32_t* out);                   // 0x006003D8
// 0x00601390: the current block becomes the list block, marked (+0x12) for its records to be sent as they come, unless
// there is none or records are being sent (+0x11); with a record not yet sent it is busy, and in mode 0x300 the records
// are sent now, under the queue's lock.
void startList();
// 0x006020AC (screen 0, the top) and 0x006020F0 (1): a screen's vblank counted, its callback told first.
void countVBlank(int screen);
// 0x005FF6E4: 0x400 and 0x401 the top's and the bottom's count, 0x402 the smaller (0x7FFFFFFE against 0, the count
// that has not wrapped yet), anything else 0.
int32_t vblankCount(uint32_t code);
// 0x00600F80 to 0x0060102C, in the manager's start: the next record of the current block made a type-3 record over a
// buffer of 0x8010 bytes the hook gives (`bufferAddress`, as the hook gave it). False when there was none.
bool startDisplayRecord(uint32_t* bufferAddress);
// 0x006012D0 to 0x006012F8, the start's last use of the list block: its record before the next marked.
void markListBlockRecord(uint32_t faultPc = 0x006012F4);
// A picture format's code, and its bytes a pixel as the copies count them: 2 for 0x8D62, 0x8057 and 0x8056, 3 for 0x8051,
// 4 for 0x8058. False for any other, and neither set.
bool pictureFormat(uint32_t format, uint32_t* code, uint32_t* bytes);
GpuDriver& driver();   // the driver set, or one that does nothing (gpu_start.cpp)

}  // namespace gpu
}  // namespace albw

#endif
