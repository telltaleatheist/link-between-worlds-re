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

// 0x0010E3C4 (with 0x0010E524, 0x0010E5D0 and 0x0010E66C), the C library's memcpy: `count` bytes from any address to any
// address, forward. Eight bytes or fewer are copied by size (a word, a halfword, a byte, with loads and stores
// interleaved as the original has them); more first bring `src` to a word boundary a byte and a halfword at a time, then
// copy words in blocks of 32 bytes read whole before they are written. A `dst` that is then not word aligned is
// written in whole words from the word boundary below it: the bytes before `dst` in that first word are read at the
// start and written back as they were, and each source word is shifted into place. A copy whose ranges overlap gives
// what that order gives (docs/arm-arithmetic.md has no rule for it: this is the only reference).
void mem_cpy(void* dst, const void* src, uint32_t count);

// 0x001163A0, the copy the effect file's set-up calls, given a null `dst`: the pc of its first store, where the original
// faults, for `count` bytes from the 3DS address `src` (a word at a time from a word-aligned `src` through 0x00110D44's
// blocks, else two words, one, then bytes); 0 when it stores nothing.
uint32_t memcpy_null_store_pc(uint32_t src, uint32_t count);

}  // namespace albw

#endif
