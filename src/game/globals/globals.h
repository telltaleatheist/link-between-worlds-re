// The game's global variables that ported code reaches by name. Each holds no pointer and its address is never stored, so
// code reaches it the same way however objects are laid out (decision #846; tools/game_globals.py checks each one, and
// shared/game_globals.tsv lists them). Each starts at the original's load-time value (its .data bytes, or zero in the BSS)
// until its start-up initializer runs. Addresses are the USA build's; a byte array is a global whose fields nothing ported
// names yet, as large as the code that reaches it.
#ifndef ALBW_GAME_GLOBALS_GLOBALS_H
#define ALBW_GAME_GLOBALS_GLOBALS_H

#include <stdint.h>   // the C header: the Windows build of the upstream tests has no C++ standard library for this target

namespace albw {

alignas(16) extern uint8_t g_00706E38[8];     // 0x00706E38: read and written by 0x0014F0B0
alignas(16) extern uint8_t g_00708920[0x14];  // 0x00708920: four floats at +4 set at start-up (0x005EE298); +0 and +4 read by 0x0036FA1C
extern int64_t g_00708938;                    // 0x00708938: -1 once initialized
extern int64_t g_00708940;                    // 0x00708940: 0 once initialized
alignas(16) extern uint8_t g_00709D28[12];    // 0x00709D28: read by 0x00581A08
extern uint32_t g_00709A38;                   // 0x00709A38: the fading wave's angle step per frame (0x00394E74); 0x27100000 once initialized
extern int64_t g_00709A40;                    // 0x00709A40: -1 once initialized (upstream calls it an invalid id)
extern int64_t g_00709A48;                    // 0x00709A48: 0 once initialized
extern uint8_t g_0070E230;                    // 0x0070E230: a byte read by 0x001CB9B8
alignas(16) extern uint8_t g_00710DA8[24];    // 0x00710DA8: three words at +0xC set at start-up (0x005E32F8); read by 0x0054C998
extern int64_t g_00710DD0;                    // 0x00710DD0: -1 once initialized
extern int64_t g_00710DD8;                    // 0x00710DD8: 0 once initialized
alignas(16) extern uint8_t g_00714820[8];     // 0x00714820: read by 0x006003B4
alignas(16) extern uint8_t g_00714838[5];     // 0x00714838: system state; the byte at +3 is set and cleared by 0x001052FC
alignas(16) extern uint8_t g_00714858[28];    // 0x00714858: system state read and written by 41 functions from 0x0010179C on
alignas(16) extern uint8_t g_00714A30[8];     // 0x00714A30: system state (0x001022F4, 0x0010EE40)
extern uint16_t g_00714CB4;                   // 0x00714CB4: read by 0x00408458
extern uint32_t g_00715480;                   // 0x00715480: read by 0x0041F7CC and 0x00601378
alignas(16) extern uint8_t g_00715858[12];    // 0x00715858: read and written by 0x00102C00 to 0x00102DF8
alignas(16) extern uint8_t g_00715894[8];     // 0x00715894: system state (0x003D0FC8)
extern uint8_t g_0071589C;                    // 0x0071589C: a byte of system state (0x003D0FD8)
extern uint8_t g_00716118;                    // 0x00716118: a byte, 1 when loaded (0x00100E50)
alignas(16) extern uint8_t g_0071611C[8];     // 0x0071611C: system state (0x001023E8)
extern uint16_t g_0071612C;                   // 0x0071612C: sixteen system flags (0x003CD95C clears one)
extern uint32_t g_007258E8;                   // 0x007258E8: 0x100 when loaded (0x003CD750)

// The start-up initializers: armcc's code for static members, called in the original's order before the game starts.
void init_globals_005EE298();   // 0x005EE298: g_00708920's floats, g_00708938 and g_00708940
void init_globals_005E32F8();   // 0x005E32F8: g_00710DA8's three words, g_00710DD0 and g_00710DD8
void init_globals_005F3414();   // 0x005F3414: g_00709A38, g_00709A40 and g_00709A48 (upstream's Tuning_00709A38, invalid_00709A40
                                // and zero_00709A48)

}  // namespace albw

#endif
