/* Which of the original's code a run passed (tools/test_answers.py, Passed): a block hook that sets a bit for every word
 * of each block Unicorn enters. It is C, called by Unicorn itself, so that it costs next to nothing. */
#include <stdint.h>
#include <stdlib.h>

enum { PAGE_WORDS = 1024, PAGES = 1 << 20, SEEN = 1 << 16 };
static uint8_t* pages[PAGES];
static uint64_t seen[SEEN];   /* blocks noted before, so that a loop's costs one compare */

#ifdef _WIN32
#define SHOWN __declspec(dllexport)
#else
#define SHOWN
#endif

SHOWN void albw_block_passed(void* uc, uint64_t address, uint32_t size, void* user) {
    uint64_t key = address << 32 | size;
    uint32_t at = (uint32_t)(address >> 1) & (SEEN - 1);
    uint32_t word = (uint32_t)address >> 2, last = ((uint32_t)address + (size ? size - 1 : 0)) >> 2;
    (void)uc, (void)user;
    if (seen[at] == key && size)
        return;
    seen[at] = key;
    for (; word <= last; word++) {
        uint8_t** page = &pages[word / PAGE_WORDS];
        if (!*page && !(*page = (uint8_t*)calloc(PAGE_WORDS / 8, 1)))
            abort();
        (*page)[word % PAGE_WORDS / 8] |= (uint8_t)(1 << word % 8);
    }
}

/* The ranges passed, as pairs of a first word and the one after the last; returns how many numbers, and writes them when
 * there is room. */
SHOWN uint32_t albw_ranges_passed(uint32_t* out, uint32_t room) {
    uint32_t n = 0, inside = 0;
    for (uint32_t word = 0; word < (uint32_t)PAGES * PAGE_WORDS; word++) {
        const uint8_t* page = pages[word / PAGE_WORDS];
        uint32_t is = page && page[word % PAGE_WORDS / 8] >> word % 8 & 1;
        if (is != inside) {
            if (n < room)
                out[n] = word;
            n++;
            inside = is;
        }
        if (!page)
            word |= PAGE_WORDS - 1;
    }
    if (inside) {
        if (n < room)
            out[n] = (uint32_t)PAGES * PAGE_WORDS;
        n++;
    }
    return n;
}
