// Prints the state table and the other statics of 0x005C88D4 as test_link_states.py prints the original's.
#include <cstdio>

#include "game/player/player_states.h"

using namespace albw::player;

int main() {
    for (int32_t i = 0; i < kStateCount; ++i) {
        const StateInfo& s = kStates[i];
        std::printf("row %d kind %u m2 %u flags 0x%X name %s\n", i, s.kind, s.m2, s.flags, s.name.cstr());
    }
    std::printf("711198 %d %d\n", kStatics711198[0], kStatics711198[1]);
    std::printf("7111A0 %d %d\n", kStatics7111A0[0], kStatics7111A0[1]);
    for (const sead::SafeString& s : kArrowPanes)
        std::printf("arrow %s\n", s.cstr());
    return 0;
}
