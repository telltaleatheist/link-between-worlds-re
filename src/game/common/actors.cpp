// The actors the music code asks about and the object at 0x00706E20 (actors.h).
#include "game/common/actors.h"

#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/graphics/model_instance.h"

namespace albw {

Object00706E20* Object00706E20::sInstance = nullptr;

// 0x00588BE4
uint32_t Actor::kind() const {
    if (!profile)
        originalFaults(0x00588BE8, "an actor with no +0x2D0");
    return profile->id;
}

// 0x00588BF0, a tail call of 0x005822A0. FIX (A): with no object at 0x0070C8E0 the original reads through null, but for no
// flag and for the save's, which it does not ask that object for.
bool Actor::flagOn(uint32_t i) const {
    const FlagWaits w = waits();
    const uint32_t id = w.ids[i], bank = w.banks[i];
    if (const Object0070C8E0* const map = Object0070C8E0::sInstance)
        return map->flagOf(id, bank);
    if (id == 0 || bank >= 5)
        return false;
    if (bank < 4)
        originalFaults(bank ? 0x005822EC + 8 * (bank - 1) : 0x005822D4, "no object at 0x0070C8E0: a flag read through null");
    const Object0070B728* const save = Object0070B728::sInstance;
    return save && save->flag(id);
}

// 0x00712818; its angles are written at start-up (0x005CA92C)
TowerCameraRow* TowerCameraTag::rows() {
    static TowerCameraRow rows[2] = {
        {entryAngle(30.0f), 28.0f, {0.0f, 0.0f}, 0.2f, int32_t(entryAngle(1.5f)), 0.03f, 1.0f, 3.0f, 0.05f,
         int32_t(entryAngle(100.0f)), 0, 0, -100.0f, 0.0f, 0},
        {entryAngle(30.0f), 28.0f, {-3.4f, -0.5f}, 0.2f, int32_t(entryAngle(5.0f)), 0.02f, 1.0f, 3.0f, 0.3f,
         int32_t(entryAngle(100.0f)), 0, 0x80000000u, -0.499f, 2.5f, 0xA38E38E3u},
    };
    return rows;
}

// 0x00541190
const TowerCameraRow* TowerCameraTag::row() const {
    if ((waits().ids[0] != 0 && !flagOn(0)) || flagOn(1))
        return nullptr;
    return uint32_t(int32_t(m40C)) < 2 ? rows() + m40C : nullptr;
}

// 0x00588C58. The lights are read first, but only what reads them faults with none.
uint32_t Actor::lightsNumber(display::ModelInstance*) {
    const Object70BB18* const lights = Object70BB18::sInstance;
    if (!profile)
        return Object70BB18::colorSetNumber(lights);
    const int32_t room = record.m52 < 0 ? record.room : record.m52;
    return profile->m22 == 1 ? Object70BB18::firstNumberOf(lights, room) : Object70BB18::secondNumberOf(lights, room);
}

// 0x0037C550
bool ActorKindIs::test(const Actor& actor) const { return actor.kind() == kind; }

// 0x0052FCA4. The bounds are compared unsigned, as the original's addresses are.
Actor** Object00706E20::findIf(Actor** from, const ActorPredicate& pred) {
    if (from < begin || end < from)
        return end;
    for (Actor** slot = from; slot != end; ++slot) {
        Actor* actor = *slot;
        if (actor && actor->m2D7 == 0 && pred.test(*actor))
            return slot;
    }
    return end;
}

// 0x0052FBA0. A number's place is one of the table's: the original reads on past it.
Actor* Object00706E20::find(const Object00706E20* actors, uint32_t number) {
    if (number == 0)
        return nullptr;
    const uint32_t place = number >> 22;
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x0052FBA8, "no object at 0x00706E20: its table read through null");
    if (!actors->begin || place >= actors->slotCount)   // FIX (A): docs/fixes.md
        originalFaults(0x0052FBB0, "a place outside the actors' table");
    Actor* const actor = actors->begin[place];
    return actor && actor->m2D7 == 0 && actor->m2CC == number ? actor : nullptr;
}

// 0x005841A8
Actor** Object00706E20::findKind(uint32_t kind) { return findIf(begin, ActorKindIs(kind)); }
Actor** Object00706E20::findKind(Actor** from, uint32_t kind) { return findIf(from, ActorKindIs(kind)); }

// 0x00584150
bool Object00706E20::showsModelOf(const display::WorldPair* pair) const {
    if (!pair || !pair->object)
        return true;
    const Actor* const actor = find(this, pair->m04);
    return actor && actor->m2D6;
}

}  // namespace albw
