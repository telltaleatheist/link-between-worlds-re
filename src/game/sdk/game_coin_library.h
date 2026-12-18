// The console's Play Coin library as the game's code reaches it: the four calls the GameCoin thread's work makes
// (0x0034B1DC). On the 3DS they mount the console's shared extra data "$coin" and read and write its 20-byte file,
// earning coins from the pedometer (docs/play-coins.md). The platform layer answers them (FIX (A), docs/fixes.md).
#ifndef ALBW_GAME_SDK_GAME_COIN_LIBRARY_H
#define ALBW_GAME_SDK_GAME_COIN_LIBRARY_H

#include <cstdint>

namespace albw {

class GameCoinLibrary {
public:
    // What 0x003CDDC8 and 0x003CDC80 return: 0, or 0x00011464 when the file's open or read reported something (the
    // count is still given), or, from a spend, 0xC8A11465 when the count is below the amount (no count given).
    static constexpr uint32_t kResultOk = 0;
    static constexpr uint32_t kResultReadNote = 0x00011464;
    static constexpr uint32_t kResultNotEnough = 0xC8A11465;

    // 0x003CDEA4: once (while the flag at 0x00714A3D is clear), the coin file mounted and made when it is missing.
    virtual void open() = 0;
    // 0x003CDDC8: the count, after the library's own update, into `count`.
    virtual uint32_t read(uint16_t* count) = 0;
    // 0x003CDC80: `amount` coins spent; the count left into `count` unless there were too few.
    virtual uint32_t spend(uint16_t* count, uint16_t amount) = 0;
    // 0x003CDDA0: unmounted, when open.
    virtual void close() = 0;

protected:
    ~GameCoinLibrary() = default;
};

// The library the game's code reaches, set by the platform layer (or a test). With none set, a call stops the program
// as not ported at the library function it stands for.
GameCoinLibrary& gameCoinLibrary();
void setGameCoinLibrary(GameCoinLibrary* library);

}  // namespace albw

#endif
