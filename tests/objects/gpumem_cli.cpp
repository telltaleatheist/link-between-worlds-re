// Ours, for the differential tests of the GPU memory bookkeeping (tests/objects/gpumem_run.py): operations in on stdin, one
// line out for each: the answer, then the state and the calls the hooks and the driver saw, as the original's side prints them.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "game/graphics/gpu_memory.h"

using namespace albw::gpu;

namespace {

std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

constexpr uint32_t kFirst = 0x20010000;   // where the stand-in allocator starts (gpumem_run.py's ALLOC_FROM)
constexpr uint32_t kFailAt = 0x8000;      // a request this big is refused
constexpr uint32_t kRegister = 0xA5A50000;

std::string gLog;

// The stand-in hooks: the same bump allocator as the original's side has in Unicorn.
class Hooks final : public MemoryHooks {
public:
    bool allocOn = true, freeOn = true, refuse = false;
    uint32_t next = kFirst;
    bool hasAllocate() const override { return allocOn; }
    bool hasFree() const override { return freeOn; }
    uint32_t allocate(uint32_t type, uint32_t kind, uint32_t id, uint32_t size) override {
        uint32_t a = 0;
        if (size < kFailAt && !refuse) {
            a = next;
            next += ((size + 0xFF) & ~0xFFu) + 0x100;
        }
        gLog += " A(" + hex(type) + "," + hex(kind) + "," + hex(id) + "," + hex(size) + ")=" + hex(a);
        return a;
    }
    void free(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) override {
        gLog += " F(" + hex(type) + "," + hex(kind) + "," + hex(id) + "," + hex(address) + ")";
    }
} gHooks;

class Driver final : public GpuDriver {
public:
    void sendRecords() override { gLog += " S"; }
    uint32_t readRegister(uint32_t reg) override {
        gLog += " R(" + hex(reg) + ")";
        return kRegister | (reg & 0xFFFF);
    }
    void flush(uint32_t address, uint32_t size) override { gLog += " G(" + hex(address) + "," + hex(size) + ")"; }
    void lockQueue() override { gLog += " K"; }
    void unlockQueue() override { gLog += " U"; }
} gDriver;

ListHead gHead;

BlockNode* blockById(uint32_t id) {
    State& s = State::instance();
    for (BlockNode* n = s.blocks[id & 31]; n; n = n->next)
        if (n->id == id)
            return n;
    return nullptr;
}

std::string state() {
    State& s = State::instance();
    std::string o;
    o += "cur=" + hex(s.current ? s.current->id : 0) + " cursor=" + hex(s.cursor) + " end=" + hex(s.end) +
         " one=" + hex(s.oneShot) + " nb=" + hex(s.nextBlockId) + " nk=" + hex(s.nextBufferId) + " idx=" +
         hex(s.activeIndex) + " lb=" + hex(s.listBlock ? s.listBlock->id : 0) + " m11=" + hex(s.m11) + " m12=" + hex(s.m12) +
         " act=" + hex(s.active[0] ? s.active[0]->id : 0) + "," + hex(s.active[1] ? s.active[1]->id : 0) + "," +
         hex(s.active[2] ? s.active[2]->id : 0) + " sf=" + hex(s.shaderFlags);
    for (int i = 0; i < 32; ++i)
        for (BlockNode* n = s.blocks[i]; n; n = n->next) {
            o += " B" + hex(n->id) + "@" + hex(n->address3ds) + ":" + hex(n->base) + "," + hex(n->size) + "," + hex(n->used) +
                 "," + hex(n->m10) + "," + hex(n->m14) + "," + hex(n->recordsAddress) + "," + hex(n->recordCapacity) + "," +
                 hex(n->recordCount) + "," + hex(n->m24) + "," + hex(n->recordIndex) + "," + hex(n->mode) + "," +
                 hex(n->m30) + "," + hex(n->m34) + "," + hex(n->m38) + "," + hex(n->m3C) + "," + hex(n->m3D) + ",";
            static const char* digits = "0123456789abcdef";
            for (uint8_t b : n->memory) {
                o += digits[b >> 4];
                o += digits[b & 15];
            }
        }
    for (int i = 0; i < 32; ++i)
        for (BufferNode* n = s.buffers[i]; n; n = n->next)
            o += " K" + hex(n->id) + "@" + hex(n->address3ds) + ":" + hex(n->address) + "," + hex(n->type) + "," +
                 hex(n->count1) + "," + hex(n->count2) + "," + hex(n->memoryType);
    if (s.recordList) {
        const ListHead* h = s.recordList;
        o += " L" + hex(h->first ? h->first->address3ds : 0) + "," + hex(h->m04) + "," + hex(h->last ? h->last->address3ds : 0) +
             "," + hex(h->m0C);
        for (const ListNode* n = h->first; n; n = n->next) {
            o += " N" + hex(n->address3ds) + ":";
            for (int e = 0; e < 2; ++e)
                for (int k = 0; k < 4; ++k)
                    o += hex(n->entry[e][k]) + ",";
            o += hex(n->m20) + "," + hex(n->next ? n->next->address3ds : 0);
        }
    }
    return o;
}

}  // namespace

int main() {
    State& s = State::instance();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op;
        gLog.clear();
        std::string answer = "-";
        auto num = [&in]() {
            std::string t;
            in >> t;
            return uint32_t(std::strtoul(t.c_str(), nullptr, 16));
        };
        if (op == "reset") {   // reset <alloc 0|1> <free 0|1> <next block id> <next buffer id>
            s.reset();
            gHooks = Hooks();
            gHooks.allocOn = num() != 0;
            gHooks.freeOn = num() != 0;
            s.hooks = &gHooks;
            s.driver = &gDriver;
            s.nextBlockId = num();
            s.nextBufferId = num();
            gHead = ListHead();
        } else if (op == "hk") {   // hk <alloc> <free> <refuse>: the hooks as they are from here on
            gHooks.allocOn = num() != 0;
            gHooks.freeOn = num() != 0;
            gHooks.refuse = num() != 0;
        } else if (op == "rc") {   // rc: release the current block's id
            if (s.current) {
                uint32_t id = s.current->id;
                release(1, &id);
            }
        } else if (op == "mb" || op == "mk") {
            uint32_t n = num();
            std::vector<uint32_t> ids(n ? n : 1);
            if (op == "mb")
                makeBlocks(int32_t(n), ids.data());
            else
                makeBuffers(int32_t(n), ids.data());
            answer.clear();
            for (uint32_t i = 0; i < n; ++i)
                answer += (i ? "," : "") + hex(ids[i]);
            if (answer.empty())
                answer = "-";
        } else if (op == "sb") {
            selectBlock(num());
        } else if (op == "sk") {
            selectBuffer(num());
        } else if (op == "bb") {
            uint32_t a = num();
            buildBlock(a, num());
        } else if (op == "rl") {
            std::vector<uint32_t> ids;
            std::string t;
            while (in >> t)
                ids.push_back(uint32_t(std::strtoul(t.c_str(), nullptr, 16)));
            release(int32_t(ids.size()), ids.data());
        } else if (op == "tb") {
            uint32_t t = num(), c1 = num(), c2 = num();
            typedBuffer(t, c1, c2, num());
        } else if (op == "rf") {
            setRecordFlag(int32_t(num()));
        } else if (op == "ln") {
            ListNode* n = makeListNode();
            answer = hex(n ? n->address3ds : 0);
            delete n;
        } else if (op == "os") {
            answer = hex(takeOneShot());
        } else if (op == "sa") {
            selectActive(num());
        } else if (op == "ac") {
            advanceCursor(num());
        } else if (op == "w38") {
            setBlockWord38(num());
        } else if (op == "sl") {
            answer = hex(uint32_t(startRecordList(&gHead)));
        } else if (op == "cl") {
            clearListEntries(num());
        } else if (op == "mkb") {
            uint32_t a = num();
            answer = hex(makeBlock(a, num()));
        } else if (op == "ap") {
            appendRecord();
        } else if (op == "cr") {
            closeRecord(s.current, num());
        } else if (op == "q") {
            uint32_t out[2] = {0xDEAD0001, 0xDEAD0002};
            query(num(), out);
            answer = hex(out[0]) + "," + hex(out[1]);
        } else if (op == "set") {   // set <name> <value>: a field the game's other code sets
            std::string name;
            in >> name;
            uint32_t v = num();
            BlockNode* b = s.current;
            if (name == "lb" && v == 0xFFFFFFFFu)   // ffffffff: the current block
                v = b ? b->id : 0;
            if (name == "m11") s.m11 = uint8_t(v);
            else if (name == "m12") s.m12 = uint8_t(v);
            else if (name == "lb") s.listBlock = v ? blockById(v) : nullptr;
            else if (name == "one") s.oneShot = v;
            else if (name == "sf") s.shaderFlags = v;
            else if (name == "cursor") s.cursor = v;
            else if (name == "m30" && b) b->m30 = v;
            else if (name == "m34" && b) b->m34 = v;
            else if (name == "m3c" && b) b->m3C = uint8_t(v);
            else if (name == "m3d" && b) b->m3D = uint8_t(v);
            else if (name == "m10" && b) b->m10 = v;
            else if (name == "ri" && b) b->recordIndex = v;
            else if (name == "mode" && b) b->mode = v;
            else if (name == "rtype" && b) {   // rtype <i> <type>: record i's type byte
                uint32_t t = num();
                uint32_t off = b->recordsAddress - b->base + 28 * v;
                if (off < b->memory.size())
                    b->memory[off] = uint8_t(t);
            }
            else if (name == "cmd" && b) {   // cmd <offset> <value>: a word in the current block's memory
                uint32_t val = num();
                if (v + 4 <= b->memory.size())
                    std::memcpy(b->memory.data() + v, &val, 4);
            }
        } else if (op == "lset") {   // lset <node index> <entry> <word> <value>
            uint32_t idx = num(), e = num(), w = num(), v = num();
            ListNode* n = gHead.first;
            for (uint32_t i = 0; i < idx && n; ++i)
                n = n->next;
            if (n)
                n->entry[e & 1][w & 3] = v;
        } else if (op == "lnode") {   // lnode: make a list node and put it last in the list
            ListNode* n = makeListNode();
            if (n && gHead.last) {
                gHead.last->next = n;
                gHead.last = n;
            }
        }
        std::cout << answer << " |" << gLog << " | " << state() << "\n" << std::flush;
    }
    return 0;
}
