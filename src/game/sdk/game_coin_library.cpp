// The Play Coin library's side as the game's code reaches it (game/sdk/game_coin_library.h).
#include "game/sdk/game_coin_library.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The library when none is set: each call stops the program (noLibrary) at the library function it stands for.
class NoLibrary final : public GameCoinLibrary {
public:
    void open() override { noLibrary(0x003CDEA4, "Play Coin library"); }
    uint32_t read(uint16_t*) override { noLibrary(0x003CDDC8, "Play Coin library"); }
    uint32_t spend(uint16_t*, uint16_t) override { noLibrary(0x003CDC80, "Play Coin library"); }
    void close() override { noLibrary(0x003CDDA0, "Play Coin library"); }
};

NoLibrary gNoLibrary;
GameCoinLibrary* gLibrary = &gNoLibrary;

}  // namespace

GameCoinLibrary& gameCoinLibrary() { return *gLibrary; }

void setGameCoinLibrary(GameCoinLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace albw
