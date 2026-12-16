/* The ARM Compiler (armcc 4.1) keywords and intrinsics that upstream's matched sources use, for the native build.
 *
 * Force-included into every source of the native build (CMakeLists.txt, -include), and only there: nothing in the
 * matched sources includes it, so the armcc build is untouched. Mappings that only steered armcc's code generation
 * become nothing; the others do what the instruction did, written for one thread.
 *
 * The keyword mappings follow native/albw_native.h of albw-native (GPL-2.0-or-later, see THIRD-PARTY.md). */
#ifndef ALBW_ARMCC_COMPAT_H
#define ALBW_ARMCC_COMPAT_H

#if defined(__clang__) && !defined(__ARMCC_VERSION)

#include <stdint.h>

/* __svc(n): a function that is a supervisor call to the 3DS kernel. Here a plain declaration; the platform layer
 * provides each one. */
#define __svc(n)
/* __value_in_regs / __softfp: calling-convention choices of the 3DS; the host's own convention is used. */
#define __value_in_regs
#define __softfp
/* __packed: armcc accesses the member or type through unaligned loads. The host does the same for ordinary loads on
 * x86-64 and ARM64, so it is left off; the two uses are in 64-bit values read from game memory. */
#define __packed
/* __weak: a definition the linker may replace. */
#define __weak __attribute__((weak))
#ifndef _MSC_EXTENSIONS
#define __forceinline inline __attribute__((always_inline))
#endif
/* __inline: armcc's spelling of inline. (__forceinline and __declspec come from -fms-extensions.) */
#define __inline inline

/* __schedule_barrier(): keeps armcc from moving instructions across it; no code. */
#define __schedule_barrier() ((void)0)
/* __memory_changed(): tells armcc that memory has been changed behind its back; the host's equivalent. */
#define __memory_changed() __asm__ __volatile__("" ::: "memory")
/* __nop(): the NOP instruction. */
#define __nop() ((void)0)

/* __sqrtf / __sqrt: the VSQRT instruction. Correctly rounded, as the host's sqrt is, once the 3DS float mode is set
 * (src/crt/arm_float.h). */
#define __sqrtf(x) __builtin_sqrtf(x)
#define __sqrt(x) __builtin_sqrt(x)

/* __rev(x): REV, a byte swap. */
#define __rev(x) __builtin_bswap32((uint32_t)(x))

/* __usat(x, n): USAT, saturate the signed value x to an unsigned n-bit number. */
static inline uint32_t __usat(int32_t x, uint32_t n) {
    int64_t max = ((int64_t)1 << n) - 1;
    return x < 0 ? 0u : (x > max ? (uint32_t)max : (uint32_t)x);
}

/* __uqsub8(a, b): UQSUB8, four unsigned byte subtractions, each saturating at 0. */
static inline uint32_t __uqsub8(uint32_t a, uint32_t b) {
    uint32_t r = 0;
    for (int i = 0; i < 32; i += 8) {
        uint32_t x = (a >> i) & 0xFF, y = (b >> i) & 0xFF;
        r |= (x > y ? x - y : 0u) << i;
    }
    return r;
}

/* __ldrex / __strex / __clrex: exclusive load and store. The native build runs the game's code on one thread for
 * now, so the store always succeeds (STREX returns 0). */
#define __ldrex(p) (*(p))
#define __strex(v, p) ((*(p) = (v)), 0)
#define __clrex() ((void)0)

/* The 3DS's thread-local block, which the original reads from a coprocessor register (tools/native_cc.py rewrites
 * those reads into calls of this function). The platform layer provides it. */
#ifdef __cplusplus
extern "C" {
#endif
uintptr_t albw_tls(void);
#ifdef __cplusplus
}
#endif

/* __return_address(): the caller's address; used only to tag a diagnostic. */
#define __return_address() ((uint32_t)(uintptr_t)__builtin_return_address(0))
/* __current_pc(): the address of this instruction on the 3DS; used only to tag a diagnostic, which has no such
 * address here. */
#define __current_pc() ((uint32_t)0)

#endif
#endif
