#include "game/common/not_ported.h"

#include <cstdio>
#include <cstdlib>

namespace albw {

void stopProgram(int code, const char* line) {
    std::fflush(stdout);   // what the program answered before the stop stays readable
    std::fprintf(stderr, "%s\n", line);
    std::fflush(stderr);
    std::_Exit(code);
}

void notPorted(uint32_t address) {
    char line[80];
    std::snprintf(line, sizeof line, "the original's function at 0x%08X is not ported yet", static_cast<unsigned>(address));
    stopProgram(kExitNotPorted, line);
}

void originalFaults(uint32_t address, const char* what) {
    std::fprintf(stderr, "the original faults at 0x%08X here: ", static_cast<unsigned>(address));
    stopProgram(kExitOriginalFaults, what);
}

}  // namespace albw
