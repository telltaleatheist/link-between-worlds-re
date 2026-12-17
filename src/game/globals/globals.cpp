#include "globals.h"

#include <string.h>

#include "../../crt/arm_float.h"

namespace albw {

alignas(16) uint8_t g_00706E38[8] = {};
alignas(16) uint8_t g_00708920[0x14] = {};
int64_t g_00708938 = 0;
int64_t g_00708940 = 0;
alignas(16) uint8_t g_00709D28[12] = {};
uint32_t g_00709A38 = 0;
int64_t g_00709A40 = 0;
int64_t g_00709A48 = 0;
uint8_t g_0070E230 = 0;
alignas(16) uint8_t g_00710DA8[24] = {};
int64_t g_00710DD0 = 0;
int64_t g_00710DD8 = 0;
alignas(16) uint8_t g_00714820[8] = {};
alignas(16) uint8_t g_00714838[5] = {};
alignas(16) uint8_t g_00714858[28] = {};
alignas(16) uint8_t g_00714A30[8] = {};
uint16_t g_00714CB4 = 0;
uint32_t g_00715480 = 0;
alignas(16) uint8_t g_00715858[12] = {};
alignas(16) uint8_t g_00715894[8] = {};
uint8_t g_0071589C = 0;
uint8_t g_00716118 = 1;
alignas(16) uint8_t g_0071611C[8] = {};
uint16_t g_0071612C = 0;
uint32_t g_007258E8 = 0x100;

static void put_f32(uint8_t* p, uint32_t offset, uint32_t bits) { memcpy(p + offset, &bits, 4); }
static void put_u32(uint8_t* p, uint32_t offset, uint32_t v) { memcpy(p + offset, &v, 4); }

void init_globals_005EE298() {   // 0x005EE298
    g_00708938 = -1;
    g_00708940 = 0;
    put_f32(g_00708920, 0x4, 0x3D274140u);   // 0.0408...
    put_f32(g_00708920, 0x8, 0x3C4E1880u);   // 0.0126...
    put_f32(g_00708920, 0xC, 0x3CCF6D20u);   // 0.0253...
    put_f32(g_00708920, 0x10, 0x3DD83690u);  // 0.1055...
}

void init_globals_005E32F8() {   // 0x005E32F8
    g_00710DD0 = -1;
    g_00710DD8 = 0;
    // each the low word of the runtime's float to 64-bit integer conversion (0x00114608) of a constant: whole numbers well
    // inside its range, so the plain conversion gives the same
    put_u32(g_00710DA8, 0xC, (uint32_t)(int64_t)albw_f32_from_bits(0x4E555556u));    // 894,784,896
    put_u32(g_00710DA8, 0x10, (uint32_t)(int64_t)albw_f32_from_bits(0x4E000000u));   // 2^29
    put_u32(g_00710DA8, 0x14, (uint32_t)(int64_t)albw_f32_from_bits(0x4C638E39u));   // 59,652,324
}

void init_globals_005F3414() {   // 0x005F3414
    g_00709A40 = -1;
    g_00709A48 = 0;
    g_00709A38 = 0x27100000u;
}

}  // namespace albw
