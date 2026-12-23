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
constexpr int kExitNoLibrary = 95;        // noLibrary

[[noreturn]] void notPorted(uint32_t address);

// Where ported code reaches something of the game that ours has, but in a form the caller is not joined to yet: a function that
// is ported, or a global (by its address). The program stops as notPorted's does, and says which.
[[noreturn]] void notJoined(uint32_t address);

// Called by notPorted, notJoined, noLibrary and originalFaults with the address (and whether the original faults there) before
// the program ends; none by default. The tests' program reads what was made up to a stop with it
// (tests/objects/startup_cli.cpp); it must return.
using StopHook = void (*)(uint32_t address, bool faults);
void setStopHook(StopHook hook);

// Where the game calls a 3DS library or SDK function through one of our platform interfaces (the sound and input
// libraries, Play Coins, the ROM and save file systems) and no platform library is set: the stand-in each interface
// keeps for that case stops, naming the library and the function (`what`: "sound library" and the like). The
// function may well be ported or replaced; nothing was set to answer it.
[[noreturn]] void noLibrary(uint32_t address, const char* what);

// Where the original writes through a null pointer (and so the console faults): ours stops with the instruction's
// address and what was missing (FIX (A), docs/fixes.md).
[[noreturn]] void originalFaults(uint32_t address, const char* what);

// Prints `line` and a newline to stderr, flushes both streams and ends the program with `code` (std::_Exit).
[[noreturn]] void stopProgram(int code, const char* line);

}  // namespace albw

#endif
