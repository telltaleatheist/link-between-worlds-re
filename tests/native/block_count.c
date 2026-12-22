/* The limit on a run of the original (tests/differential/arm_original.py, Emulator): a block hook that adds up the
 * instructions of the blocks Unicorn runs and stops it when they pass the limit. It is C, called by Unicorn itself, so
 * that it costs next to nothing: Unicorn's own count calls a helper on every instruction, and a Python hook on every
 * block is slower still. */
#include <stdint.h>

typedef struct {
    int64_t left;               /* instructions the run may still take */
    uint64_t address;           /* the block running: its address and its size in bytes */
    uint32_t size;
    uint32_t over;              /* 1 once the limit stopped the run */
    int (*stop)(void* uc);      /* uc_emu_stop */
} albw_run;

#ifdef _WIN32
__declspec(dllexport)
#endif
void albw_count_block(void* uc, uint64_t address, uint32_t size, void* user) {
    albw_run* run = (albw_run*)user;
    run->address = address;
    run->size = size;
    run->left -= size > 4 ? size / 4 : 1;
    if (run->left < 0 && !run->over) {
        run->over = 1;
        run->stop(uc);
    }
}
