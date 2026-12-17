#include "game/common/not_ported.h"

#include <cstdio>
#include <cstdlib>

namespace albw {

void notPorted(uint32_t address) {
    std::fprintf(stderr, "the original's function at 0x%08X is not ported yet\n", static_cast<unsigned>(address));
    std::abort();
}

void originalFaults(uint32_t address, const char* what) {
    std::fprintf(stderr, "the original faults at 0x%08X here: %s\n", static_cast<unsigned>(address), what);
    std::abort();
}

}  // namespace albw
