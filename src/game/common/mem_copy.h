// The game's own memory clear and copy (the runtime's routines that nearly every object's code calls).
#ifndef ALBW_GAME_COMMON_MEM_COPY_H
#define ALBW_GAME_COMMON_MEM_COPY_H

#include <cstdint>

namespace albw {

// 0x00110490: stores zero in `count` bytes from `dst`, which is word aligned.
void mem_clear(void* dst, uint32_t count);
// 0x001164F4, the C library's clear: the same zeros from any address (the bytes before a word boundary one or two at
// a time, then 0x00110494, mem_clear's body).
void mem_clr(void* dst, uint32_t count);

// 0x00110D44: copies `count` bytes, forward, in blocks of 32 bytes that are each read whole before they are written, then 16, 8, 4, 2 and 1 bytes
// for what is left (each read before it is written). `dst` and `src` are word aligned. A copy whose ranges overlap gives what that order gives.
void mem_copy(void* dst, const void* src, uint32_t count);

}  // namespace albw

#endif
