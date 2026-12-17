// The host's answers to the 3DS system calls the game makes (src/game/sdk/ctr_host.h; FIX (A) rows in docs/fixes.md).
#ifndef ALBW_PLATFORM_CTR_CTR_HOST_H
#define ALBW_PLATFORM_CTR_CTR_HOST_H

#include <cstdint>

namespace albw_clock {
class GameClock;
}

namespace albw_ctr {

// Installs the host's answers: the system tick is `clock`'s game time (decision #812), which must outlive every call.
// The thread, its priority and the RomFS mount keep the stand-ins' answers: the RomFS is read from the player's dump
// by src/platform/fs, not through the game's mount.
void installHost(const albw_clock::GameClock* clock);

// The tick origin for a new game clock: the host's monotonic clock at start-up in 3DS ticks, so the generators the game
// seeds from the tick start somewhere new each run, as on a console counting since it was switched on.
uint64_t startUpTickOrigin(uint64_t monotonicNs);

}  // namespace albw_ctr

#endif
