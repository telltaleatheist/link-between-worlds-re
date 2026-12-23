// The game's bookkeeping of GPU memory, decompiled by hand (gpu_memory.h, docs/gfx-memory.md).
#include "game/graphics/gpu_memory.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/sdk/gx.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace gpu {

namespace {

constexpr uint32_t kNodeType = 0x10000;     // the bookkeeping nodes' and the blocks' memory type
constexpr uint32_t kNodeKind = 0x100;
constexpr uint32_t kBlockKind = 0x105;
constexpr uint32_t kBufferKind = 0x104;
constexpr uint32_t kBlockNodeBytes = 0x44;
constexpr uint32_t kBufferNodeBytes = 0x1C;
constexpr uint32_t kListNodeBytes = 0x28;
constexpr uint32_t kRecordBytes = 28;

State& st() { return State::instance(); }

// The hook's answer for a bookkeeping node; the original writes into it at once and faults when there is none.
uint32_t nodeMemory(uint32_t bytes, uint32_t faultAddress) {
    State& s = st();
    uint32_t a = (s.hooks && s.hooks->hasAllocate()) ? s.hooks->allocate(kNodeType, kNodeKind, 0, bytes) : 0;
    if (a == 0)
        originalFaults(faultAddress, "no memory for a node: the original writes into it through a null pointer");
    return a;
}

uint32_t getWord(const std::vector<uint8_t>& m, uint32_t off) {
    uint32_t v;
    std::memcpy(&v, m.data() + off, 4);
    return v;
}
void putWord(std::vector<uint8_t>& m, uint32_t off, uint32_t v) { std::memcpy(m.data() + off, &v, 4); }

// The offset in the block's memory of a 3DS address and `len` bytes there; the original writes wherever.
uint32_t blockOffset(const BlockNode& b, uint32_t address, uint32_t len, uint32_t pc) {
    if (address < b.base || uint64_t(address - b.base) + len > b.memory.size())
        originalFaults(pc, "a write outside the block's memory");
    return address - b.base;
}

// Record i of the current block (0x1C bytes at recordsAddress + 28 i).
uint32_t recordOffset(const BlockNode& b, uint32_t i, uint32_t pc) {
    return blockOffset(b, b.recordsAddress + kRecordBytes * i, kRecordBytes, pc);
}

BlockNode* mustHaveBlock(uint32_t pc) {
    BlockNode* b = st().current;
    if (!b)
        originalFaults(pc, "no current block: the original reads through a null pointer");
    return b;
}

// The end of each function that fills the block's next record in: under the queue's lock it is counted, and the records
// sent when the block is the one being sent and none are on their way.
void countRecord(BlockNode* blk) {
    State& s = st();
    if (s.driver)
        s.driver->lockQueue();   // 0x003E3F00
    blk->recordCount += 1;
    if (s.listBlock == blk && s.m12 != 0 && s.m11 == 0) {
        s.m11 = 1;
        if (s.driver)
            s.driver->sendRecords();   // 0x0060226C
    }
    if (s.driver)
        s.driver->unlockQueue();   // 0x003E3F10
}

void putHalf(std::vector<uint8_t>& m, uint32_t off, uint32_t v) {
    const uint16_t h = static_cast<uint16_t>(v);
    std::memcpy(m.data() + off, &h, 2);
}

}  // namespace

State& State::instance() {
    static State s;
    return s;
}

void State::reset() {
    // The nodes and records the previous run made are not freed by the original either: its memory is the hook's.
    for (BlockNode* head : blocks)
        for (BlockNode* n = head; n;) {
            BlockNode* next = n->next;
            delete n;
            n = next;
        }
    for (BufferNode* head : buffers)
        for (BufferNode* n = head; n;) {
            BufferNode* next = n->next;
            delete n;
            n = next;
        }
    *this = State();
}

// 0x00600148
void makeBlocks(int32_t n, uint32_t* ids) {
    State& s = st();
    for (int32_t i = 0; i < n; ++i) {
        BlockNode* node = new BlockNode();
        node->address3ds = nodeMemory(kBlockNodeBytes, 0x001104A8);
        uint32_t id = s.nextBlockId;
        for (;; ++id) {
            BlockNode** slot = &s.blocks[id & 31];
            BlockNode* head = *slot;
            if (!head) {
                node->id = id;
                *slot = node;
                break;
            }
            if (head->id == id)
                continue;
            if (head->id > id) {
                node->id = id;
                node->next = head;
                *slot = node;
                break;
            }
            // Walk on: insert before the first node with a higher id, or at the end.
            BlockNode* prev = head;
            bool taken = false, placed = false;
            for (;;) {
                BlockNode* after = prev->next;
                if (!after) {
                    prev->next = node;
                    node->id = id;
                    placed = true;
                    break;
                }
                if (after->id == id) {
                    taken = true;
                    break;
                }
                if (after->id > id) {
                    node->id = id;
                    prev->next = node;
                    node->next = after;
                    placed = true;
                    break;
                }
                prev = after;
            }
            if (taken)
                continue;
            if (placed)
                break;
        }
        ids[i] = id;
        s.nextBlockId = id + 1;
    }
}

// 0x0060027C
void makeBuffers(int32_t n, uint32_t* ids) {
    State& s = st();
    for (int32_t i = 0; i < n; ++i) {
        BufferNode* node = new BufferNode();
        node->address3ds = nodeMemory(kBufferNodeBytes, 0x006002C0);
        uint32_t id = s.nextBufferId;
        for (;; ++id) {
            BufferNode** slot = &s.buffers[id & 31];
            BufferNode* head = *slot;
            if (!head) {
                node->id = id;
                *slot = node;
                break;
            }
            if (head->id == id)
                continue;
            if (head->id > id) {
                node->id = id;
                node->next = head;
                *slot = node;
                break;
            }
            BufferNode* prev = head;
            bool taken = false;
            for (;;) {
                BufferNode* after = prev->next;
                if (!after) {
                    prev->next = node;
                    node->id = id;
                    break;
                }
                if (after->id == id) {
                    taken = true;
                    break;
                }
                if (after->id > id) {
                    node->id = id;
                    prev->next = node;
                    node->next = after;
                    break;
                }
                prev = after;
            }
            if (taken)
                continue;
            break;
        }
        ids[i] = id;
        s.nextBufferId = id + 1;
    }
}

// 0x005FF418
void selectBlock(uint32_t id) {
    State& s = st();
    BlockNode** slot = &s.blocks[id & 31];
    BlockNode* node = *slot;
    while (node && node->id != id)
        node = node->next;
    if (!node && id != 0) {
        node = new BlockNode();
        node->address3ds = nodeMemory(kBlockNodeBytes, 0x001104A8);
        node->id = id;
        BlockNode* head = *slot;
        if (!head) {
            *slot = node;
        } else if (head->id > id) {
            node->next = head;
            *slot = node;
        } else {
            BlockNode* prev = head;
            for (;;) {
                BlockNode* after = prev->next;
                if (!after) {
                    prev->next = node;
                    break;
                }
                if (after->id > id) {
                    prev->next = node;
                    node->next = after;
                    break;
                }
                prev = after;
            }
        }
    }
    if (s.current)
        s.current->used = s.cursor - s.current->base;
    s.current = node;
    if (node && node->base != 0) {
        s.cursor = node->used + node->base;
        s.end = node->size + node->base;
    } else {
        s.end = 0;
        s.cursor = 0;
    }
}

// 0x005FF5DC
void selectBuffer(uint32_t id) {
    State& s = st();
    BufferNode** slot = &s.buffers[id & 31];
    BufferNode* node = *slot;
    while (node && node->id != id)
        node = node->next;
    if (id != 0 && !node) {
        node = new BufferNode();
        node->address3ds = nodeMemory(kBufferNodeBytes, 0x005FF64C);
        node->id = id;
        BufferNode* head = *slot;
        if (!head) {
            *slot = node;
        } else if (head->id > id) {
            node->next = head;
            *slot = node;
        } else {
            BufferNode* prev = head;
            for (;;) {
                BufferNode* after = prev->next;
                if (!after) {
                    prev->next = node;
                    break;
                }
                if (after->id > id) {
                    prev->next = node;
                    node->next = after;
                    break;
                }
                prev = after;
            }
        }
    }
    s.active[s.activeIndex] = node;
}

// 0x005FF850
void buildBlock(uint32_t a, uint32_t b, uint32_t faultPc) {
    State& s = st();
    BlockNode* blk = s.current;
    if (!blk)
        return;
    if (blk->base != 0 && s.hooks && s.hooks->hasFree())
        s.hooks->free(kNodeType, kBlockKind, blk->id, blk->base);
    uint32_t total = a + kRecordBytes * b;
    uint32_t base = (s.hooks && s.hooks->hasAllocate()) ? s.hooks->allocate(kNodeType, kBlockKind, blk->id, total) : 0;
    blk->size = a;
    blk->used = 0;
    blk->recordCount = 0;
    blk->m10 = 0;
    blk->recordIndex = 0;
    blk->m24 = 0;
    blk->m34 = 0;
    blk->m30 = 0;
    blk->base = base;
    blk->recordsAddress = base + a;
    blk->recordCapacity = b;
    if (base == 0 && b != 0)
        originalFaults(faultPc, "no memory for the block: the original clears its records through a null pointer");
    if (base == 0)
        blk->memory.clear();   // nothing there: the block's memory is the hook's, and none was given
    else
        blk->memory.assign(total, 0);
    s.cursor = blk->base;
    s.end = blk->base + blk->size;
}

// 0x005FF9AC
void release(int32_t n, const uint32_t* ids) {
    State& s = st();
    for (int32_t i = 0; i < n; ++i) {
        uint32_t id = ids[i];
        if (id == 0)
            continue;
        BlockNode** slot = &s.blocks[id & 31];
        BlockNode* prev = nullptr;
        BlockNode* node = *slot;
        if (!node)
            continue;
        while (node && node->id < id) {
            prev = node;
            node = node->next;
        }
        if (!node || node->id != id)
            continue;
        if (s.listBlock == node) {
            s.listBlock = nullptr;
            s.m12 = 0;
        }
        if (s.current == node) {
            s.end = 0;
            s.cursor = 0;
            s.current = nullptr;
        }
        if (node->base != 0 && s.hooks && s.hooks->hasFree())
            s.hooks->free(kNodeType, kBlockKind, node->id, node->base);
        if (id < s.nextBlockId)
            s.nextBlockId = id;
        if (prev)
            prev->next = node->next;
        else
            *slot = (*slot)->next;
        if (s.hooks && s.hooks->hasFree())
            s.hooks->free(kNodeType, kNodeKind, 0, node->address3ds);
        delete node;
    }
}

// 0x005FFAF0
void typedBuffer(uint32_t type, uint32_t count1, uint32_t count2, uint32_t memoryType) {
    State& s = st();
    uint32_t size;
    if (type == 0x8057) {
        size = 2;
    } else if (type > 0x8057) {
        if (type == 0x8058)
            size = 4;
        else if (type == 0x8D62)
            size = 2;
        else
            return;
    } else if (type == 0x8051) {
        size = 3;
    } else if (type == 0x8056) {
        size = 2;
    } else {
        return;
    }
    if (memoryType != 0x10000 && memoryType != 0x20000 && memoryType != 0x30000)
        return;
    BufferNode* rec = s.active[s.activeIndex];
    if (!rec)
        originalFaults(0x005FFB74, "no active buffer: the original reads through a null pointer");
    if (rec->address != 0 && s.hooks && s.hooks->hasFree())
        s.hooks->free(rec->memoryType, kBufferKind, rec->id, rec->address);
    uint32_t address = (s.hooks && s.hooks->hasAllocate())
                           ? s.hooks->allocate(memoryType, kBufferKind, rec->id, size * count1 * count2)
                           : 0;
    rec->memoryType = memoryType;
    rec->address = address;
    rec->type = type;
    rec->count1 = count1;
    rec->count2 = count2;
}

// 0x005FFBDC
void setRecordFlag(int32_t index) {
    BlockNode* blk = st().current;
    if (!blk)
        return;
    if (index == -1) {
        blk->m3C = 1;
        return;
    }
    // Byte 1 of record index - 1 (the original does not check the index).
    uint32_t off = blockOffset(*blk, blk->recordsAddress + kRecordBytes * uint32_t(index - 1) + 1, 1, 0x005FFC10);
    blk->memory[off] = 1;
}

// 0x005FEEAC
ListNode* makeListNode() {
    State& s = st();
    uint32_t a = (s.hooks && s.hooks->hasAllocate()) ? s.hooks->allocate(kNodeType, kNodeKind, 0, kListNodeBytes) : 0;
    if (a == 0)
        return nullptr;
    ListNode* n = new ListNode();
    n->address3ds = a;
    return n;
}

// 0x005FEF14
uint32_t takeOneShot() {
    State& s = st();
    uint32_t v = s.oneShot;
    s.oneShot = 0;
    return v;
}

// 0x005FEF2C
void selectActive(uint32_t code) {
    State& s = st();
    if (code == 0x400)
        s.activeIndex = 0;
    else if (code == 0x401)
        s.activeIndex = 1;
    else if (code == 0x410)
        s.activeIndex = 2;
}

// 0x00601378
void advanceCursor(uint32_t bytes) { st().cursor += bytes; }

uint32_t* commandSpace(uint32_t address, uint32_t words, uint32_t pc) {
    BlockNode* const b = mustHaveBlock(pc);
    return reinterpret_cast<uint32_t*>(b->memory.data() + blockOffset(*b, address, 4 * words, pc));
}

// 0x00601450
void setBlockWord38(BlockCallback value) {
    if (BlockNode* b = st().current)
        b->m38 = value;
}

// 0x00590520
int32_t startRecordList(ListHead* head) {
    State& s = st();
    s.recordList = head;
    ListNode* node = makeListNode();
    if (!node)
        return -1;
    node->m20 = 0;
    node->next = nullptr;
    head->first = node;
    head->m04 = 0;
    head->last = node;
    head->m0C = 0;
    return 0;
}

// 0x00106030
void clearListEntries(uint32_t key) {
    State& s = st();
    if (key == 0)
        return;
    ListHead* head = s.recordList;
    if (!head)
        originalFaults(0x00106044, "no list: the original reads through a null pointer");
    for (ListNode* node = head->first; node; node = node->next)
        for (int i = 0; i < 2; ++i) {
            uint32_t* e = node->entry[i];
            if (e[3] == key) {
                if (head->last == node)
                    s.shaderFlags |= 1;
                e[3] = 0;
                e[0] = 0;
                e[1] = 0;
                e[2] = 0;
            }
        }
}

// 0x00496204
uint32_t makeBlock(uint32_t commandBytes, uint32_t records) {
    uint32_t id;
    makeBlocks(1, &id);
    selectBlock(id);
    buildBlock(commandBytes, records);
    return id;
}

namespace {

// 0x00601468, and the same inlined in 0x005FFDC0 with `last`: the commands since the last record closed into one. 0x005FFF7C's,
// with `first`, says the record is that many bytes long: the first piece of a list whose pieces call each other.
void closeCommands(BlockNode* blk, bool last, const uint32_t* first = nullptr) {
    if (albw_gfx::record::told)
        albw_gfx::record::told->close();
    State& s = st();
    uint32_t cursor = s.cursor;
    uint32_t used = cursor - blk->base;
    if (used & 8) {
        blk->used = used + 0x18;
    } else {
        blk->used = used + 0x20;
        if (cursor < s.end) {
            uint32_t off = blockOffset(*blk, cursor, 8, 0x006014BC);
            putWord(blk->memory, off, 0);
            putWord(blk->memory, off + 4, 0x0008025E);
            s.cursor = cursor + 8;
        }
    }
    struct Packet {
        uint32_t first, second;
    };
    static const Packet kPackets[3] = {{1, 0x000F0111}, {1, 0x000F0110}, {0x12345678, 0x000F0010}};
    for (const Packet& p : kPackets) {
        if (s.cursor < s.end) {
            uint32_t off = blockOffset(*blk, s.cursor, 8, 0x006014E4);
            putWord(blk->memory, off, p.first);
            putWord(blk->memory, off + 4, p.second);
            s.cursor += 8;
        }
    }
    uint32_t rec = recordOffset(*blk, blk->recordCount, 0x00601540);
    blk->memory[rec] = 1;
    putWord(blk->memory, rec + 4, blk->base + blk->m14);
    putWord(blk->memory, rec + 8, blk->used - blk->m14);
    if (blk->m34 != 0 && last) {   // as closeRecord, but nothing flushed
        putWord(blk->memory, blockOffset(*blk, blk->m34 + 8, 4, 0x005FFEDC),
                (blk->base + blk->used - blk->m34 - 0x18) >> 3);
        putWord(blk->memory, rec + 8, blk->m30);
        blk->m34 = 0;
        blk->m30 = 0;
    } else if (blk->m34 != 0) {
        closeRecord(blk, blk->recordCount);
    }
    if (first)
        putWord(blk->memory, rec + 8, *first);
    uint32_t flags = (getWord(blk->memory, rec + 0xC) & ~2u) | (last ? 4 : 0);
    if (blk->m3D != 0)
        flags |= 1;
    putWord(blk->memory, rec + 0xC, flags);
    blk->m14 = blk->used;
    countRecord(blk);
}

}  // namespace

void appendRecord() { closeCommands(mustHaveBlock(0x00601480), false); }

namespace {

// 0x005FF314 and 0x005FF398 past their block.
void appendCopyRecord(BlockNode* blk, uint32_t src, uint32_t dst, uint32_t size, uint32_t pc) {
    const uint32_t rec = recordOffset(*blk, blk->recordCount, pc);
    blk->memory[rec] = 0;
    putWord(blk->memory, rec + 4, src);
    putWord(blk->memory, rec + 8, dst);
    putWord(blk->memory, rec + 0xC, size);
    putWord(blk->memory, rec + 0x10, getWord(blk->memory, rec + 0x10) | 1);
    countRecord(blk);
}

}  // namespace

// 0x005FF314
void appendCopy(uint32_t src, uint32_t dst, uint32_t size) {
    appendCopyRecord(mustHaveBlock(0x005FF324), src, dst, size, 0x005FF338);
}

// 0x005FF398
void appendCopyTo(BlockNode* block, uint32_t src, uint32_t dst, uint32_t size) {
    if (!block)
        originalFaults(0x005FF39C, "no block: its record count is read through null");
    appendCopyRecord(block, src, dst, size, 0x005FF3B0);
}

// 0x005FFC18
void splitList() {
    BlockNode* const blk = mustHaveBlock(0x005FFC2C);
    blk->used = st().cursor - blk->base;
    if (blk->m14 != blk->used)
        appendRecord();
}

// 0x005FFDC0
void endList() {
    BlockNode* const blk = mustHaveBlock(0x005FFDD4);
    blk->used = st().cursor - blk->base;
    if (blk->m14 != blk->used)
        closeCommands(blk, true);
}

// 0x005FFF7C
void endCallingList(uint32_t firstBytes) {
    BlockNode* const blk = mustHaveBlock(0x005FFF90);
    blk->used = st().cursor - blk->base;
    if (blk->m14 != blk->used)
        closeCommands(blk, true, &firstBytes);
}

// 0x005FF104. The commands since the last record are in this one, before its jump.
void appendJump(uint32_t address, uint32_t bytes) {
    State& s = st();
    BlockNode* const blk = mustHaveBlock(0x005FF124);
    const uint32_t used = s.cursor - blk->base;
    blk->used = used + (used & 8 ? 0x18 : 0x20);
    const auto packet = [&](uint32_t value, uint32_t header, uint32_t pc) {
        if (s.cursor >= s.end)
            return;
        const uint32_t off = blockOffset(*blk, s.cursor, 8, pc);
        putWord(blk->memory, off, value);
        putWord(blk->memory, off + 4, header);
        s.cursor += 8;
    };
    if (!(used & 8))
        packet(0, 0x0008025E, 0x005FF170);
    packet(uint32_t(int32_t(bytes) >> 3), 0x000F0238, 0x005FF194);
    packet(nn::gx::virtualToPhysical(address) >> 3, 0x000F023A, 0x005FF1C8);   // 0x00601918
    packet(1, 0x000F023C, 0x005FF1F0);
    if (albw_gfx::record::told) {
        albw_gfx::record::told->call(address);
        albw_gfx::record::told->close();
    }
    const uint32_t rec = recordOffset(*blk, blk->recordCount, 0x005FF1FC);
    blk->memory[rec] = 1;
    putWord(blk->memory, rec + 4, blk->base + blk->m14);
    putWord(blk->memory, rec + 8, blk->used - blk->m14);
    putWord(blk->memory, rec + 0xC, getWord(blk->memory, rec + 0xC) & ~2u);
    if (blk->m34 != 0)
        closeRecord(blk, blk->recordCount);
    blk->m14 = blk->used;
    countRecord(blk);
}

// 0x005FEF5C
void appendList(uint32_t address, uint32_t bytes) {
    BlockNode* const blk = mustHaveBlock(0x005FEF78);
    blk->used = st().cursor - blk->base;
    if (blk->m14 != blk->used)
        appendRecord();
    if (albw_gfx::record::told) {
        albw_gfx::record::told->call(address);
        albw_gfx::record::told->close();
    }
    const uint32_t rec = recordOffset(*blk, blk->recordCount, 0x005FEFB8);
    blk->memory[rec] = 1;
    putWord(blk->memory, rec + 4, address);
    putWord(blk->memory, rec + 8, bytes);
    putWord(blk->memory, rec + 0xC, getWord(blk->memory, rec + 0xC) | 6);
    countRecord(blk);
}

// 0x003CC124
CommandCursor::CommandCursor(uint32_t address) : at(address), start(address), piece(address) {}

namespace {

// The length of a piece ending at `end`, written where it was waited for: not always in the current block.
void putPieceLength(const CommandCursor& c, uint32_t end, uint32_t pc) {
    BlockNode* holder = nullptr;
    for (BlockNode* n : st().blocks)
        for (; n && !holder; n = n->next)
            if (c.lengthSlot - n->base < n->memory.size())
                holder = n;
    if (!holder)
        originalFaults(pc, "a piece's length written outside every block's memory");
    putWord(holder->memory, blockOffset(*holder, c.lengthSlot, 4, pc), (end - c.piece) >> 3);
}

}  // namespace

void CommandCursor::call(uint32_t target, uint32_t bytes) {
    albw_gfx::record::tell_call(target);
    const uint32_t padded = ((at - piece) & ~3u) + 0x18;
    if (padded & 0xF)
        for (uint32_t n = 4 - (padded >> 2 & 3); n; --n, at += 4)
            *commandSpace(at, 1, 0x003CC20C) = 0;
    uint32_t* const out = commandSpace(at, 6, 0x003CC244);
    const uint32_t after = at + 0x18;
    out[0] = bytes >> 3;
    out[1] = 0x804F0238;
    out[2] = 0;
    out[3] = nn::gx::virtualToPhysical(target) >> 3;
    out[4] = nn::gx::virtualToPhysical(after) >> 3;
    out[5] = 1;
    if (lengthSlot)
        putPieceLength(*this, after, 0x002C31C4);
    lengthSlot = at + 8;
    at = piece = after;
    if (!firstBytes)
        firstBytes = (at - start) & ~3u;
}

uint32_t CommandCursor::finish() {
    const uint32_t written = (at - start) & ~3u, first = firstBytes;
    if (!written)
        return 0;
    advanceCursor(written);
    if (first)
        endCallingList(first);
    moveTo(st().cursor);
    return first;
}

// 0x003CC054
void CommandCursor::moveTo(uint32_t address) {
    if (lengthSlot)
        putPieceLength(*this, address, 0x003CC070);
    at = start = piece = address;
    lengthSlot = 0;
    firstBytes = 0;
}

// 0x005FF064
void appendLineCopy(const LineCopy& c) {
    BlockNode* const blk = mustHaveBlock(0x005FF08C);
    const uint32_t rec = recordOffset(*blk, blk->recordCount, 0x005FF09C);
    blk->memory[rec] = 4;
    putWord(blk->memory, rec + 4, c.src);
    putWord(blk->memory, rec + 8, c.dst);
    putWord(blk->memory, rec + 0xC, c.size);
    putHalf(blk->memory, rec + 0x10, uint32_t(c.srcGap >> 4));
    putHalf(blk->memory, rec + 0x12, uint32_t(c.srcLine >> 4));
    putHalf(blk->memory, rec + 0x14, uint32_t(c.dstGap >> 4));
    putHalf(blk->memory, rec + 0x16, uint32_t(c.dstLine >> 4));
    countRecord(blk);
}

// 0x006005BC
void queryBuffer(uint32_t code, uint32_t* out) {
    const BufferNode* const buffer = st().active[st().activeIndex];
    if (!buffer)
        return;
    if (code == 0x600)
        *out = buffer->address;
    else if (code == 0x601)
        *out = buffer->type;
    else if (code == 0x602)
        *out = buffer->count1;
    else if (code == 0x603)
        *out = buffer->count2;
}

bool pictureFormat(uint32_t format, uint32_t* code, uint32_t* bytes) {
    switch (format) {
    case 0x8058: *code = 0; *bytes = 4; return true;
    case 0x8051: *code = 1; *bytes = 3; return true;
    case 0x8D62: *code = 2; *bytes = 2; return true;
    case 0x8057: *code = 3; *bytes = 2; return true;
    case 0x8056: *code = 4; *bytes = 2; return true;
    default: return false;
    }
}

// 0x005FF018, 0x00601AF0
void appendPictureCopy(const PictureCopy& c) {
    BlockNode* const blk = st().current;
    uint32_t across, down;   // the sizes in the record are the picture's before it is made smaller
    if (c.scale == 0x500)
        across = down = 1;
    else if (c.scale == 0x501)
        across = 2, down = 1;
    else if (c.scale == 0x502)
        across = down = 2;
    else
        return;
    uint32_t code, outCode, bytes, unused;
    if (!pictureFormat(c.format, &code, &unused) || !pictureFormat(c.outFormat, &outCode, &bytes))
        return;
    if (c.width == 0 || c.height == 0 || c.outWidth == 0 || c.outHeight == 0)
        return;
    if (!blk)
        originalFaults(0x00601C38, "no current block: its record count is read through null");
    const uint32_t rec = recordOffset(*blk, blk->recordCount, 0x00601C58);
    const uint32_t width = c.width & 0xFFFF, height = c.height & 0xFFFF;
    const uint32_t outWidth = c.outWidth * across & 0xFFFF, outHeight = c.outHeight * down & 0xFFFF;
    uint32_t dst = c.dst;
    uint32_t flags = (getWord(blk->memory, rec + 0x14) & ~0x3Fu) | code | outCode << 3;
    if (c.flip) {
        if (outWidth < width || outHeight < height) {   // a cut picture is written from its last line up
            uint32_t cut = width - outWidth;
            if (across == 2) {
                const uint32_t block = bytes == 3 ? 0x10 : 8;
                if (cut & block)
                    cut -= block;
                dst -= uint32_t(int32_t(cut * (c.outHeight - 1) * bytes) / 2);
            } else {
                dst -= cut * (outHeight - 1) * bytes;
            }
        }
        flags |= 0x40;
    } else {
        flags &= ~0x40u;
    }
    flags = (flags & ~0x180u) | (c.scale - 0x500) << 7;
    flags = (c.block == 0x20 ? flags | 0x200 : flags & ~0x200u) & ~0xC00u;
    blk->memory[rec] = 3;
    putWord(blk->memory, rec + 4, c.src);
    putWord(blk->memory, rec + 8, dst);
    putHalf(blk->memory, rec + 0xC, width);
    putHalf(blk->memory, rec + 0xE, height);
    putHalf(blk->memory, rec + 0x10, outWidth);
    putHalf(blk->memory, rec + 0x12, outHeight);
    putWord(blk->memory, rec + 0x14, flags);
    countRecord(blk);
    if (albw_gfx::record::told && c.dst) {
        using albw_gfx::TexFormat;
        static const TexFormat kFormats[5] = {TexFormat::RGBA8, TexFormat::RGB8, TexFormat::RGB565, TexFormat::RGB5A1, TexFormat::RGBA4};   // by code
        albw_gfx::record::Copy t;
        t.from = nn::gx::virtualToPhysical(c.src);
        t.to = nn::gx::virtualToPhysical(c.dst);
        t.from_width = uint16_t(c.width);
        t.from_height = uint16_t(c.height);
        t.to_width = uint16_t(c.outWidth);
        t.to_height = uint16_t(c.outHeight);
        t.from_format = kFormats[code];
        t.to_format = kFormats[outCode];
        t.flip = c.flip != 0;
        t.half_width = across == 2;
        t.half_height = down == 2;
        albw_gfx::record::told->copy(t);
    }
}

// 0x005FF2C8, 0x00601F38
void appendFill(const Fill& first, const Fill& second) {
    BlockNode* const blk = mustHaveBlock(0x00601F50);
    const uint32_t rec = recordOffset(*blk, blk->recordCount, 0x00601F70);
    // A piece's size and its width's code in one word, what other bits it had kept (bits 23 and 24 too for another width).
    const auto sizeWord = [&](uint32_t off, const Fill& f) {
        uint32_t word = (getWord(blk->memory, off) & 0xFF800000u) | (f.size & 0x7FFFFFu);
        if (f.width == 0x10 || f.width == 0x18 || f.width == 0x20)
            word = (word & ~0x1800000u) | (f.width - 0x10) << 20;
        putWord(blk->memory, off, word);
    };
    blk->memory[rec] = 2;
    putWord(blk->memory, rec + 4, first.address);
    putWord(blk->memory, rec + 8, first.value);
    sizeWord(rec + 0xC, first);
    putWord(blk->memory, rec + 0x10, second.address);
    putWord(blk->memory, rec + 0x14, second.value);
    sizeWord(rec + 0x18, second);
    countRecord(blk);
}

// 0x00600614
bool started() { return st().started != 0; }

// 0x00602214
void closeRecord(BlockNode* blk, uint32_t record) {
    uint32_t rec = recordOffset(*blk, record, 0x00602240);
    uint32_t address = getWord(blk->memory, rec + 4);
    uint32_t size = getWord(blk->memory, rec + 8);
    uint32_t packet = blk->m34;
    uint32_t off = blockOffset(*blk, packet + 8, 4, 0x0060223C);
    putWord(blk->memory, off, (address + size - packet - 0x18) >> 3);
    if (State::instance().driver)
        State::instance().driver->flush(address, size);
    putWord(blk->memory, rec + 0xC, getWord(blk->memory, rec + 0xC) | 4);
    putWord(blk->memory, rec + 8, blk->m30);
    blk->m34 = 0;
    blk->m30 = 0;
}

// 0x006003D8
void query(uint32_t code, uint32_t* out) {
    State& s = st();
    uint32_t c = code - 0x200;
    if (c >= 0xF)
        return;
    BlockNode* blk = s.current;
    switch (c) {
    case 0x0:
        out[0] = mustHaveBlock(0x00600430)->mode;
        break;
    case 0x1:
        out[0] = (s.listBlock == blk && s.m11 != 0) ? 1 : 0;
        break;
    case 0x2: {
        BlockNode* b = mustHaveBlock(0x00600464);
        b->used = s.cursor - b->base;
        out[0] = b->used;
        break;
    }
    case 0x3:
        out[0] = mustHaveBlock(0x0060047C)->recordCount;
        break;
    case 0x4:
        out[0] = mustHaveBlock(0x00600484)->size;
        break;
    case 0x5:
        out[0] = mustHaveBlock(0x0060048C)->recordCapacity;
        break;
    case 0x6:
        out[0] = mustHaveBlock(0x00600494)->base;
        break;
    case 0x7:
        out[0] = blk ? blk->id : 0;
        break;
    case 0x8:
        out[0] = s.cursor;
        break;
    case 0x9:
        out[0] = mustHaveBlock(0x006004B4)->m10;
        break;
    case 0xA:
        out[0] = mustHaveBlock(0x006004BC)->recordIndex;
        break;
    case 0xB:
        out[0] = mustHaveBlock(0x006004C4)->recordsAddress;
        break;
    case 0xC: {
        BlockNode* b = mustHaveBlock(0x006004CC);
        if (int32_t(b->recordCount) <= int32_t(b->recordIndex))
            return;
        uint32_t type = b->memory[recordOffset(*b, b->recordIndex, 0x006004E4)];
        if (type >= 5)
            return;
        out[0] = 0x310 + type;
        break;
    }
    case 0xD: {
        BlockNode* b = mustHaveBlock(0x00600534);
        if (int32_t(b->recordCount) <= int32_t(b->recordIndex))
            return;
        uint32_t rec = recordOffset(*b, b->recordIndex, 0x0060054C);
        if (b->memory[rec] != 1)
            return;
        out[0] = getWord(b->memory, rec + 4);
        out[1] = getWord(b->memory, rec + 8);
        break;
    }
    case 0xE:
        out[0] = s.driver ? s.driver->readRegister(0x00400058) : 0;
        break;
    }
}

void startList() {
    State& s = st();
    BlockNode* const blk = s.current;
    if (!blk || s.m11 != 0)
        return;
    s.listBlock = blk;
    s.m12 = 1;
    if (int32_t(blk->recordIndex) >= int32_t(blk->recordCount))
        return;
    s.m11 = 1;
    if (blk->mode != 0x300 || !s.driver)
        return;
    s.driver->lockQueue();     // 0x003E3F00
    s.driver->sendRecords();   // 0x0060226C
    s.driver->unlockQueue();   // 0x003E3F10
}

void GpuDriver::State_clearBusy() { State::instance().m11 = 0; }

void GpuDriver::waitForRefresh() {
    countVBlank(0);
    countVBlank(1);
}

bool startDisplayRecord(uint32_t* bufferAddress) {
    State& s = st();
    BlockNode* sl = mustHaveBlock(0x00600F88);
    uint32_t rec = recordOffset(*sl, sl->recordCount, 0x00600F98);
    sl->memory[rec] = 3;
    putWord(sl->memory, rec + 0x14, (getWord(sl->memory, rec + 0x14) & ~7u) | 4);
    putWord(sl->memory, rec + 4, nn::gx::vramAreaEnd(nn::gx::kAreaVramB) - 0x7FFF);
    if (!(s.hooks && s.hooks->hasAllocate()))
        return false;
    uint32_t r8 = s.hooks->allocate(kNodeType, kNodeKind, 0, 0x8010);
    if (!r8)
        return false;
    *bufferAddress = r8;
    putWord(sl->memory, rec + 8, r8);
    if (r8 & 0xF)
        putWord(sl->memory, rec + 8, r8 + (0x10 - (r8 & 0xF)));
    for (uint32_t k = 0; k < 4; ++k) {
        uint16_t h = 0x80;
        std::memcpy(sl->memory.data() + rec + 0xC + 2 * k, &h, 2);
    }
    uint32_t flags = getWord(sl->memory, rec + 0x14);
    flags &= ~0xC00u;
    flags &= ~0x3F8u;
    flags |= 0x20;
    putWord(sl->memory, rec + 0x14, flags);
    sl->recordCount += 1;
    return true;
}

void markListBlockRecord(uint32_t faultPc) {
    State& s = st();
    BlockNode* b = s.listBlock;
    if (!b)
        return;
    uint32_t off = blockOffset(*b, b->recordsAddress + kRecordBytes * (b->m24 - 1) + 2, 1, faultPc);
    b->memory[off] = 1;
    s.m18 = 1;
}

// 0x006020AC, 0x006020F0
void countVBlank(int screen) {
    State& s = State::instance();
    if (void (*callback)(uint32_t) = s.vblankCallbacks[screen])
        callback(screen ? 0x401 : 0x400);
    const int32_t next = static_cast<int32_t>(static_cast<uint32_t>(s.vblanks[screen]) + 1u);
    s.vblanks[screen] = next % 0x7FFFFFFF;
}

// 0x005FF6E4
int32_t vblankCount(uint32_t code) {
    const State& s = State::instance();
    const int32_t top = s.vblanks[0], bottom = s.vblanks[1];
    if (code == 0x400)
        return top;
    if (code == 0x401)
        return bottom;
    if (code != 0x402)
        return 0;
    if (top == bottom)
        return top;
    if ((top == 0x7FFFFFFE && bottom == 0) || (bottom == 0x7FFFFFFE && top == 0))
        return 0x7FFFFFFE;
    return bottom <= top ? bottom : top;
}

}  // namespace gpu
}  // namespace albw
