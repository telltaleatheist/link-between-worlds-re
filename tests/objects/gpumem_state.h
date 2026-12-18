// The GPU manager's whole state as one line, as tests/objects/gpumem_run.py's state() prints the original's: the manager's words,
// every block (its node, and its memory when `memory` is true), every typed buffer and the list of 0x28-byte nodes.
#ifndef ALBW_TESTS_OBJECTS_GPUMEM_STATE_H
#define ALBW_TESTS_OBJECTS_GPUMEM_STATE_H

#include <cstdint>
#include <cstdio>
#include <string>

#include "game/graphics/gpu_memory.h"

namespace gpumem_state {

inline std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

inline std::string state(bool memory) {
    using namespace albw::gpu;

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
                 hex(n->m30) + "," + hex(n->m34) + "," + hex(n->m38 ? 1 : 0) + "," + hex(n->m3C) + "," + hex(n->m3D) + ",";
            static const char* digits = "0123456789abcdef";
            if (memory)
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

}  // namespace gpumem_state

#endif
