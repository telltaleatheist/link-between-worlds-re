#include "game/common/not_ported.h"

#include <cstdio>
#include <cstdlib>

namespace albw {

namespace {
StopHook sStopHook = nullptr;
}  // namespace

void setStopHook(StopHook hook) { sStopHook = hook; }

void stopProgram(int code, const char* line) {
    std::fflush(stdout);   // what the program answered before the stop stays readable
    std::fprintf(stderr, "%s\n", line);
    std::fflush(stderr);
    std::_Exit(code);
}

void notPorted(uint32_t address) {
    if (sStopHook)
        sStopHook(address, false);
    char line[80];
    std::snprintf(line, sizeof line, "the original's function at 0x%08X is not ported yet", static_cast<unsigned>(address));
    stopProgram(kExitNotPorted, line);
}

void notJoined(uint32_t address) {
    if (sStopHook)
        sStopHook(address, false);
    char line[100];
    std::snprintf(line, sizeof line, "what is at 0x%08X is there, but what asks for it is not joined to it yet",
                  static_cast<unsigned>(address));
    stopProgram(kExitNotPorted, line);
}

void noLibrary(uint32_t address, const char* what) {
    if (sStopHook)
        sStopHook(address, false);
    char line[120];
    std::snprintf(line, sizeof line, "no %s set: the game's call to 0x%08X has nothing to answer it", what,
                  static_cast<unsigned>(address));
    stopProgram(kExitNoLibrary, line);
}

void originalFaults(uint32_t address, const char* what) {
    if (sStopHook)
        sStopHook(address, true);
    std::fprintf(stderr, "the original faults at 0x%08X here: ", static_cast<unsigned>(address));
    stopProgram(kExitOriginalFaults, what);
}

}  // namespace albw
