// What an actor leaves behind: which thing is drawn, and the makers of the things' records (docs/enemies.md, "What is
// left").
#ifndef ALBW_GAME_ACTOR_LEFT_THINGS_H
#define ALBW_GAME_ACTOR_LEFT_THINGS_H

#include <cstdint>

#include "game/common/actors.h"

namespace albw {

struct Placement;

// The things' numbers, as a row of the table has them.
constexpr int32_t kDropThings = 13;

// "ObjRupee" (kinds 63, 106 and 107), as far as leaveRupee writes it; its maker and the rest of it are not ported.
class ActorRupee : public Actor006F64F4 {
public:
    uint8_t m425 = 0;                // +0x425
    uint8_t m426 = 0;                // +0x426
    float m530[3] = {};              // +0x530: the speed, for one made the way 7
    float m544 = 0.0f;               // +0x544: how far above that it is
};

// What leaving and dying ask of the actors' table and the sound and effect systems; the tests put their own answers in
// their place.
struct LeftThingParts {
    void (*queue)(const Placement& record);       // 0x004C43E0
    Actor* (*spawn)(const Placement& record);     // 0x004C4AF4, with 0
    void (*sound)(Actor006F64F4& actor, const char* name);    // 0x00150A84, with no record
    void (*effect)(Actor006F64F4& actor, const char* name);   // 0x0010DBBC, from the first frame
};
extern LeftThingParts gLeftThingParts;

// 0x0055C01C: the thing drawn from a row of the table, -1 for nothing.
int32_t pickDrop(const uint16_t row[kDropThings]);
// 0x004F059C: the thing left in the places of kinds 7 and 37 by an actor of kind `actorKind`, -1 for nothing.
int32_t pickDropApart(uint32_t actorKind);

// 0x0014EC00: what `actor` leaves at `place`, facing `angle`, drawn from the table's row `row`.
void leaveThing(Actor006F64F4& actor, const float place[3], uint32_t angle, int32_t row);
// 0x0014FD6C: the same `offset` from where it is, from the row its reaction names; nothing with no reaction.
void leaveByReaction(Actor006F64F4& actor, const float offset[3], uint32_t angle);
// 0x00547514: the record's entry marked so that the stage doesn't make it again; nothing with no serial.
void markTaken(const Placement& record);

// The makers. `room` below 0 is the room Link is in, where the original's code asks for that.
void leaveHeart(const float place[3], int32_t room);                        // 0x004E87D4
// 0x001D6FD0: a rupee of `type` 0 to 5 made the way `way` 0 to 11; 0 when none was.
int32_t leaveRupee(const float place[3], uint32_t type, uint32_t way, const float speed[3], int32_t room);
void leaveFairy(const float place[3], const uint32_t& angle, uint32_t type, int32_t room);   // 0x004E74E8
void leaveMagicJar(const float place[3], uint32_t angle, int32_t room);     // 0x00288224
// 0x004CBB0C: a bee; `way` 0 to 4, `golden` 0 or 1. A way 0 bee may turn out golden.
void leaveBee(const float place[3], uint32_t way, uint32_t golden, uint16_t arg);
void leaveMonsterPart(const float place[3], uint32_t type, uint16_t way, int32_t room);   // 0x001CD204

}  // namespace albw

#endif
