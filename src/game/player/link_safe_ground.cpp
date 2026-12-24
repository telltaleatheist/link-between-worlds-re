// Back to safe ground: after a hit or a fall that left him nowhere, Link is put on a place he stood well on (player_good_place.cpp
// keeps them), decompiled by hand. docs/link.md, "Back to safe ground".
#include <cstring>

#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"
#include "game/player/link_touch.h"
#include "game/player/player_step.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kSandTile = 0x19;        // the word at 0x006930C4: the actors' kind
constexpr uint32_t kNoFloor = 0xFF7FFFFF;   // -FLT_MAX, the bits
constexpr uint32_t kInWater = 0x3F;         // the state asked when the place was in deep water
constexpr uint32_t kOtherRoom = 0x29;       // with no hearts, the state asked when the place is in another room
constexpr int32_t kDownFrames = 150;

// FIX (A): docs/fixes.md
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link is put back by is not there: used through null");
    return *object;
}

// Asks his machine for a state.
void ask(StateMachine* machine, uint32_t state) {
    there(there(machine, 0x0028F7B0).slot, 0x002D55D8);
    requestState(machine->action(), state);   // 0x0028F7B0
}

}  // namespace

// 0x00341240
void PlayerPart604::markAbove() {
    const float above[3] = {0.0f, 0.5f, 0.0f};
    vec3_add(m504, there(player, 0x00115C54).m3D0, above);
}

// 0x003425C4
const PlayerPart604::Place& PlayerPart604::safePlace() {
    if (!ballMeets(good.at, false))
        return good;
    for (const Place& kept : older)
        if (!ballMeets(kept.at, false))
            return kept;

    // None will do: the floor under the newest
    std::memcpy(spare.at, good.at, sizeof spare.at);
    std::memcpy(spare.m0C, good.m0C, sizeof spare.m0C);
    spare.room = good.room;
    spare.m24 = 0;
    const float above[3] = {0.0f, 2.25f, 0.0f};
    float probe[3];
    vec3_add(probe, good.at, above);
    Object0070C8E0& map = there(Object0070C8E0::sInstance, 0x002760A4);
    // 0x002760A4
    const float floor = there(map.stage, 0x00276160).floorUnder(probe, 0xFFFFFFFF);
    if (albw_f32_bits(floor) != kNoFloor)
        spare.at[1] = floor;
    return spare;
}

// 0x001DDA48: what his line down to the sand is told of. Only a piece of the sand counts.
int32_t Player::sandUnderfoot(const LineAnswer* met) {
    if (!Object00706E20::find(Object00706E20::sInstance, met->number) || !gSandParts.tile(met->number))
        return 0;
    std::memcpy(&m720, &met->place[1], sizeof m720);
    return 1;
}

// 0x001DC4C8
void Player::backToSafeGround(uint32_t way) {
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    const int32_t room = Object0070C8E0::roomNumber(map);
    float at[3];
    std::memcpy(at, there(m604, 0x001DC4FC).good.at, sizeof at);

    // Was the newest place on the Sand Rod's sand?
    Object00706E20& actors = there(Object00706E20::sInstance, 0x001DC520);
    bool onSand = false;
    for (Actor** slot = actors.findKind(kSandTile); slot != actors.end; slot = actors.findKind(slot + 1, kSandTile)) {
        const SandTile* const tile = gSandParts.tile((*slot)->m2CC);
        if (!tile)
            continue;
        const float above[3] = {0.0f, 0.1f, 0.0f};
        float over[3];
        vec3_add(over, at, above);
        onSand |= sandTileHas(*tile, over);
    }

    // Then onto the sand as it is now
    if (onSand) {
        m720 = -9999.0f;
        LineDelegate<Player> under(this, &Player::sandUnderfoot);
        const float to[3] = {at[0], at[1], at[2]};
        const float from[3] = {at[0], at[1] + 6.0f, at[2]};
        LineQuery down;
        down.listener = &under;
        down.mask = 0xFFFFFFFF;
        down.to = to;
        down.from = from;
        if (gStepParts.line(down, 2)) {
            std::memcpy(&at[1], &m720, sizeof m720);
            if (m598 == 0 && roomAt(Object0070C8E0::sInstance, at) != room)
                ask(m614, kOtherRoom);
            putAt(at, way);
            return;
        }
    }

    const PlayerPart604::Place& place = there(m604, 0x001DC758).safePlace();
    if (place.m24)
        ask(m614, kInWater);
    if (m598 == 0 && roomAt(Object0070C8E0::sInstance, place.at) != room)
        ask(m614, kOtherRoom);
    putAt(place.at, way);
}

// 0x001DE378
void Player::putAt(const float at[3], uint32_t way) {
    std::memmove(m368, at, sizeof m368);
    std::memmove(m3D0, at, sizeof m3D0);
    m3E8 = way;
    there(m604, 0x00341248).markAbove();
    ready();   // 0x001DC9C8
    // Where the lights that follow him are (0x003879AC).
    const Object70BB18& lights = there(Object70BB18::sInstance, 0x001DE3C4);
    for (int32_t i = 0; i < lights.m90; ++i) {
        const Object70BB18Entry& entry = there(lights.m98[i], 0x001DE3E8);
        if (entry.m20)
            entry.m20->putFrom(m3D0);
        if (entry.m24)
            entry.m24->putFrom(m3D0);
    }
}

// 0x00377308
void countDown(Player* player, uint32_t& frames, uint32_t flag) {
    if (flag)
        return;
    if (there(player, 0x0052E8A0).m598 != 0) {
        frames = 0;
        return;
    }
    ++frames;
    if (static_cast<int32_t>(frames) >= kDownFrames)
        player->backToSafeGround(0);
}

}  // namespace player
}  // namespace albw
