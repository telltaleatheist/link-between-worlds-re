// The host's answers to the 3DS system calls (ctr_host.h).
#include "ctr_host.h"

#include <string>

#include "../clock/game_clock.h"
#include "../system/float_mode.h"
#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/kernel.h"

namespace albw_ctr {

namespace {

const albw_clock::GameClock* sClock;

uint64_t clockTick() { return sClock->tick(); }

// Each game thread the kernel starts runs the game's code: the 3DS's float mode first, as main's thread does.
void enterGameThread() {
    std::string why;
    if (!albw::enter_game_float_mode(&why))
        albw::stopProgram(1, why.c_str());
}

}  // namespace

void installHost(const albw_clock::GameClock* clock) {
    sClock = clock;
    albw::sdk::Host host = albw::sdk::kStandIns;
    host.systemTick = clockTick;
    albw::sdk::installHost(host);
    albw::sdk::kernel::setThreadSetup(enterGameThread);
}

uint64_t startUpTickOrigin(uint64_t monotonicNs) {
    const uint64_t seconds = monotonicNs / albw_clock::kNsPerSecond;
    const uint64_t rest = monotonicNs % albw_clock::kNsPerSecond;
    return seconds * albw_clock::kTickRate + rest * albw_clock::kTickRate / albw_clock::kNsPerSecond;
}

}  // namespace albw_ctr
