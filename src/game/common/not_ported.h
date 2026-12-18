// Where ported code reaches a function of the original that is not ported yet, and carrying on would make it behave
// differently: the program stops there and names the function's address (docs/native-objects.md lists each one).
// Every deliberate stop prints one line to stderr and ends the program with its own exit code, raising no signal, so
// the operating system records no crash (docs/native-objects.md, "Stops and their exit codes").
#ifndef ALBW_GAME_COMMON_NOT_PORTED_H
#define ALBW_GAME_COMMON_NOT_PORTED_H

#include <cstdint>

namespace albw {

constexpr int kExitNotPorted = 90;        // notPorted
constexpr int kExitOriginalFaults = 91;   // originalFaults
constexpr int kExitGameStopped = 92;      // sdk::panic, the game's own fatal stop
constexpr int kExitAllThreadsWait = 94;   // sdk::kernel: every game thread waits for ever (the 3DS hangs)

[[noreturn]] void notPorted(uint32_t address);

// Where the original writes through a null pointer (and so the console faults): ours stops with the instruction's
// address and what was missing (FIX (A), docs/fixes.md).
[[noreturn]] void originalFaults(uint32_t address, const char* what);

// Prints `line` and a newline to stderr, flushes both streams and ends the program with `code` (std::_Exit).
[[noreturn]] void stopProgram(int code, const char* line);

}  // namespace albw

#endif
