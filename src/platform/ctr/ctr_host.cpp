// The host's answers to the 3DS system calls (ctr_host.h).
#include "ctr_host.h"

#include "../clock/game_clock.h"
#include "game/sdk/ctr_host.h"

namespace albw_ctr {

namespace {

const albw_clock::GameClock* sClock;

uint64_t clockTick() { return sClock->tick(); }

}  // namespace

void installHost(const albw_clock::GameClock* clock) {
    sClock = clock;
    albw::sdk::Host host = albw::sdk::kStandIns;
    host.systemTick = clockTick;
    albw::sdk::installHost(host);
}

uint64_t startUpTickOrigin(uint64_t monotonicNs) {
    const uint64_t seconds = monotonicNs / albw_clock::kNsPerSecond;
    const uint64_t rest = monotonicNs % albw_clock::kNsPerSecond;
    return seconds * albw_clock::kTickRate + rest * albw_clock::kTickRate / albw_clock::kNsPerSecond;
}

}  // namespace albw_ctr
