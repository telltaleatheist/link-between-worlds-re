// The Play Coin library's four calls (src/game/sdk/game_coin_library.h) answered by Play Coins (play_coins.h): FIX (A),
// docs/fixes.md. The 3DS's library mounts the console's shared extra data, brings its record up to date from the pedometer
// and reads or rewrites it; here the record is PlayCoins' own, whose step total already matches, so the update earns
// nothing and is left out. Nothing is mounted, so opening and closing do nothing.
#pragma once
#include <cstdint>

#include "../../game/sdk/game_coin_library.h"
#include "play_coins.h"

namespace albw_system {

class GameCoins final : public albw::GameCoinLibrary {
public:
    // `coins` must outlive this object.
    explicit GameCoins(PlayCoins* coins) : coins_(coins) {}

    void open() override {}
    // The count in the record, and 0: the record is always there to read.
    uint32_t read(uint16_t* count) override;
    // With fewer coins than `amount`, 0xC8A11465 and no count, as the original's 0x003CDC80; else the record written
    // back with the count less `amount` (PlayCoins takes it as spending and saves it), that count, and 0.
    uint32_t spend(uint16_t* count, uint16_t amount) override;
    void close() override {}

private:
    PlayCoins* coins_;
};

}  // namespace albw_system
