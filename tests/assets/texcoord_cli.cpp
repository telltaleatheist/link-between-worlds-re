// The differential test's side of src/game/engine/texcoord_math.cpp: each line on stdin is `dirty mode blockhex` (the 0xDC-byte block); the answer is
// `supported built blockhex` after texcoord_update.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/game/engine/texcoord_math.h"

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    char line[4096];
    while (fgets(line, sizeof line, stdin)) {
        unsigned dirty, mode;
        char hex[1024];
        if (sscanf(line, "%x %x %1000s", &dirty, &mode, hex) != 3) continue;
        uint8_t block[albw::kTexBlockSize];
        for (unsigned k = 0; k < albw::kTexBlockSize; k++) { char b[3] = {hex[2 * k], hex[2 * k + 1], 0}; block[k] = (uint8_t)strtoul(b, nullptr, 16); }
        bool built = false;
        const bool ok = albw::texcoord_update(block, (uint16_t)dirty, (uint8_t)mode, &built);
        printf("%d %d ", ok, built);
        for (unsigned k = 0; k < albw::kTexBlockSize; k++) printf("%02x", block[k]);
        printf("\n");
    }
    return 0;
}
