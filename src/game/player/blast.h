// The blast of the purple potion, and of another it has not been found out whose (0x00397D48): every enemy near is told, and he may be hurt by it.
#ifndef ALBW_GAME_PLAYER_BLAST_H
#define ALBW_GAME_PLAYER_BLAST_H

#include <cstdint>

namespace albw {
class Actor;

namespace player {

class StateMachineHost;

// 0x004CD1D8. `by`: whose it is, whom it does not hurt; null for Link's own, about where he stands. `strength`: how strong, in hearts' quarters four times
// over; 0 or below: as strong as Link's sword is good.
void blast(StateMachineHost& host, const Actor* by, int32_t strength);

}  // namespace player
}  // namespace albw

#endif
