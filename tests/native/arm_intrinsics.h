/* Stand-ins for the ARM compiler's intrinsics, for building the example sources on the host. */
#ifndef ALBW_ARM_INTRINSICS_H
#define ALBW_ARM_INTRINSICS_H

/* UQSUB8: four unsigned byte subtractions, each saturating at 0. */
static inline unsigned __uqsub8(unsigned a, unsigned b) {
    unsigned r = 0;
    for (int i = 0; i < 32; i += 8) {
        unsigned x = (a >> i) & 0xFF, y = (b >> i) & 0xFF;
        r |= (x > y ? x - y : 0u) << i;
    }
    return r;
}

#endif
