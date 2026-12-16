// The engine's table-driven exp and log, which read their tables from the player's own code (the read-only data at 0x006C4AC8 and
// 0x006C4BD0), never from this repository. Each starts from its address (USA build); the float steps round one at a time.
#ifndef ALBW_GAME_ENGINE_FAST_MATH_H
#define ALBW_GAME_ENGINE_FAST_MATH_H

#include <cstddef>
#include <cstdint>

namespace albw {

struct FastMathTables {
    float exp_table[33][2];    // 0x006C4AC8: {value, slope} for each 1/16 of ln 2 step
    float log_table[256][2];   // 0x006C4BD0: {value, slope} for each 1/256 of the mantissa
};
// Copies the tables out of the player's code.bin (the code segment is mapped at 0x00100000); false if the file is too short.
bool load_fast_math_tables(const uint8_t* code, size_t size, FastMathTables* out);

// 0x00490628: e^x by table: x = k ln 2 + r, the table gives 2^(r / ln 2) from r's step and the remainder, and k is added to the
// exponent bits (the sign bit cleared). FIX (A): the original indexes its table by a 16-bit value that is 0 to 32 for any ordinary
// argument; for an argument that puts it above 32 (an infinity, a huge value) it reads whatever follows the table, and here that
// entry reads as zeros.
float fast_exp(const FastMathTables& t, float x);

// 0x004906A8: ln x by table: the exponent times ln 2 plus the table's value for the mantissa's top eight bits and a linear step
// for the rest. The index is always 0 to 255.
float fast_log(const FastMathTables& t, float x);

}  // namespace albw

#endif
