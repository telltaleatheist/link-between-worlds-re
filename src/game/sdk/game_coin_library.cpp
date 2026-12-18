// The Play Coin library's side as the game's code reaches it (game/sdk/game_coin_library.h).
#include "game/sdk/game_coin_library.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The library when none is set: each call stops the program at the library function it stands for.
class NoLibrary final : public GameCoinLibrary {
public:
    void open() override { notPorted(0x003CDEA4); }
    uint32_t read(uint16_t*) override { notPorted(0x003CDDC8); }
    uint32_t spend(uint16_t*, uint16_t) override { notPorted(0x003CDC80); }
    void close() override { notPorted(0x003CDDA0); }
};

NoLibrary gNoLibrary;
GameCoinLibrary* gLibrary = &gNoLibrary;

}  // namespace

GameCoinLibrary& gameCoinLibrary() { return *gLibrary; }

void setGameCoinLibrary(GameCoinLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace albw
