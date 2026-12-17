// Where ported code reaches a function of the original that is not ported yet, and carrying on would make it behave
// differently: the program stops there and names the function's address (docs/native-objects.md lists each one).
#ifndef ALBW_GAME_COMMON_NOT_PORTED_H
#define ALBW_GAME_COMMON_NOT_PORTED_H

#include <cstdint>

namespace albw {

[[noreturn]] void notPorted(uint32_t address);

// Where the original writes through a null pointer (and so the console faults): ours stops with the instruction's
// address and what was missing (FIX (A), docs/fixes.md).
[[noreturn]] void originalFaults(uint32_t address, const char* what);

}  // namespace albw

#endif
