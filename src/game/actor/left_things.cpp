// What an actor leaves behind (left_things.h).
#include "game/actor/left_things.h"

#include "game/actor/actor_profile.h"
#include "game/app/game_input.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/common/world_objects.h"
#include "game/engine/vec_math.h"

namespace albw {

namespace {

// The kinds of the things' actors.
constexpr uint32_t kHeart = 45;              // 0x00693114
constexpr uint32_t kMagicJar = 64;           // 0x00693160
constexpr uint32_t kFairy = 66;              // 0x00693168
constexpr uint32_t kBee = 585;               // 0x00693984
constexpr uint32_t kMonsterParts[3] = {129, 131, 130};      // 0x007844E4
constexpr uint32_t kRupees[6] = {63, 63, 63, 63, 107, 106};   // 0x00790A24

constexpr uint32_t kMassLawnLight = 319;     // 0x0069355C
constexpr uint32_t kTilted = 0xEE38E380u;    // 0x0070F3C8: -25 degrees, as 0x005B7FB0 sets it

uint32_t draw(uint32_t of) {
    if (!GameInput::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x00111A64, "no input object: its generator read through null");
    return uint32_t(uint64_t(GameInput::sInstance->random.getU32()) * of >> 32);
}

bool saveFlag(uint32_t id) {
    if (!Object0070B728::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x00584B94, "no save: its flags read through null");
    return Object0070B728::sInstance->flag(id);
}

int32_t roomLinkIsIn() { return Object0070C8E0::roomNumber(Object0070C8E0::sInstance); }

Placement record(uint32_t kind, const float place[3]) {
    Placement p;
    p.profile = actorProfile(kind);
    for (int i = 0; i < 3; ++i)
        p.position[i] = place[i];
    return p;
}

void queue(const Placement& p) { gLeftThingParts.queue(p); }

}  // namespace

LeftThingParts gLeftThingParts = {
    [](const Placement& p) { Object00706E20::queueRecord(Object00706E20::sInstance, p); },
    [](const Placement& p) { return Object00706E20::spawnActor(Object00706E20::sInstance, p, 0); },
    [](Actor006F64F4& actor, const char* name) { actor.playSound(sead::SafeString(name), nullptr); },
    [](Actor006F64F4& actor, const char* name) {
        actor.effects.play(sead::SafeString(name), 0.0f, ActorEffects::kNow);
    },
};

// 0x0055C01C
int32_t pickDrop(const uint16_t row[kDropThings]) {
    if (row[0] >= 1000) {   // no chance: a heart, or a green rupee with a full life
        const Object0070FB60* link = Object0070FB60::sInstance;
        const uint8_t most = Object0070FB60::maxLife(link);
        return most == link->part10Byte598() ? 1 : 0;
    }
    const uint32_t n = draw(1000);
    int32_t thing = -1;
    uint32_t sum = 0;
    for (int32_t i = 0; i < kDropThings; ++i) {
        sum += row[i];
        if (n < sum) {
            thing = i;
            break;
        }
    }
    if (thing == 11 || thing == 12)
        return saveFlag(0x1FE) ? thing : -1;
    if (thing == 10)
        return saveFlag(0x136) ? thing : -1;
    return thing;
}

// 0x004F059C
int32_t pickDropApart(uint32_t actorKind) {
    const uint32_t n = draw(100);
    if (actorKind == kMassLawnLight) {
        if (n < 10)
            return 0;
        if (n < 15)
            return 7;
        return n < 23 ? 9 : -1;
    }
    if (n < 20)
        return 0;
    return n < 30 ? 7 : -1;
}

// 0x0014EC00
void leaveThing(Actor006F64F4& actor, const float place[3], uint32_t angle, int32_t row) {
    if (!Object00709DF8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0014EC18, "no world: the room's kind read through null");
    const int8_t kind = Object00709DF8::sInstance->room.kind;
    const int32_t thing = kind == 7 || kind == 37 ? pickDropApart(actor.kind())
                                                  : pickDrop(gameTables().dropRows[uint8_t(row + 128)]);
    const int32_t room = actor.record.room;
    static constexpr float kStill[3] = {0.0f, 0.0f, 0.0f};   // 0x007A9260
    switch (thing) {
    case 0:
        leaveHeart(place, room);
        break;
    case 1: case 2: case 3: case 4: case 5: case 6:
        leaveRupee(place, uint32_t(thing - 1), 1, kStill, room);
        break;
    case 7:
        leaveFairy(place, angle, 4, -1);
        break;
    case 8:
        leaveMagicJar(place, angle, room);
        break;
    case 9:
        leaveBee(place, 0, 0, 0);
        break;
    case 10: case 11: case 12:
        leaveMonsterPart(place, uint32_t(thing - 10), 1, room);
        break;
    default:
        break;
    }
}

// 0x0014FD6C
void leaveByReaction(Actor006F64F4& actor, const float offset[3], uint32_t angle) {
    float place[3];
    vec3_add(place, actor.m3D0, offset);
    if (actor.m3A0)
        leaveThing(actor, place, angle, int8_t(actor.m3A0->drops));
}

// 0x00547514
void markTaken(const Placement& record) {
    if (record.serial < 0)
        return;
    if (!Object0070C8E0::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004AB6C0, "no map object: its state rows read through null");
    Object0070C8E0::sInstance->setSerialTaken(uint32_t(record.serial), true);
}

// 0x004E87D4
void leaveHeart(const float place[3], int32_t room) {
    Placement p = record(kHeart, place);
    p.room = int16_t(room);
    p.arg1 = 1;
    queue(p);
}

// 0x001D6FD0
int32_t leaveRupee(const float place[3], uint32_t type, uint32_t way, const float speed[3], int32_t room) {
    if (type >= 6)
        return 0;
    Placement p = record(kRupees[type], place);
    p.room = int16_t(room >= 0 ? room : roomLinkIsIn());
    p.arg0 = uint16_t(way);
    p.arg1 = uint16_t(type);
    if (way >= 12)
        return 0;
    if (way == 1 || way == 3 || way == 5) {
        queue(p);
        return 1;
    }
    ActorRupee* const rupee = dynamic_cast<ActorRupee*>(gLeftThingParts.spawn(p));
    if (!rupee)
        return 0;
    if (way == 0 || way == 10) {
        rupee->m425 = 0;
        rupee->m426 = 1;
    } else if (way == 7) {
        for (int i = 0; i < 3; ++i)
            rupee->m530[i] = speed[i];
        rupee->m544 = rupee->m3D0[1] - rupee->m530[1];
    } else {
        for (int i = 0; i < 3; ++i)
            rupee->m3DC[i] = speed[i];
    }
    return 1;
}

// 0x004E74E8
void leaveFairy(const float place[3], const uint32_t& angle, uint32_t type, int32_t room) {
    Placement p = record(kFairy, place);
    p.room = int16_t(room >= 0 ? room : roomLinkIsIn());
    p.arg1 = uint16_t(type);
    p.arg3 = 0xFFFF;
    p.angles[1] = angle;
    queue(p);
}

// 0x00288224
void leaveMagicJar(const float place[3], uint32_t angle, int32_t room) {
    Placement p = record(kMagicJar, place);
    p.room = int16_t(room);
    p.arg0 = 1;
    p.angles[1] = angle;
    queue(p);
}

// 0x004CBB0C
void leaveBee(const float place[3], uint32_t way, uint32_t golden, uint16_t arg) {
    if (way > 4 || golden > 1)
        return;
    if (way == 0 && saveFlag(0x38F) && draw(100) < 3)
        golden = 1;
    Placement p = record(kBee, place);
    p.room = int16_t(roomLinkIsIn());
    p.arg2 = uint16_t(way);
    p.arg1 = uint16_t(golden);
    p.arg3 = arg;
    queue(p);
}

// 0x001CD204
void leaveMonsterPart(const float place[3], uint32_t type, uint16_t way, int32_t room) {
    if (type >= 3)
        return;
    Placement p = record(kMonsterParts[type], place);
    p.room = int16_t(room >= 0 ? room : roomLinkIsIn());
    p.arg0 = way;
    p.arg1 = uint16_t(type);
    if (!Object0070D858::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001CD2A0, "no race object: its flags read through null");
    if (Object0070D858::sInstance->m2B4 & 8)
        p.angles[0] = kTilted;
    queue(p);
}

}  // namespace albw
