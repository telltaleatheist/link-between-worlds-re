// The actors the music code asks about and the object at 0x00706E20 (actors.h).
#include "game/common/actors.h"

#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/model_instance.h"

namespace albw {

Object00706E20* Object00706E20::sInstance = nullptr;

// 0x00588BE4
uint32_t Actor::kind() const {
    if (!profile)
        originalFaults(0x00588BE8, "an actor with no +0x2D0");
    return profile->id;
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

// 0x00584150
bool Object00706E20::showsModelOf(const display::WorldPair* pair) const {
    if (!pair || !pair->object)
        return true;
    const Actor* const actor = find(this, pair->m04);
    return actor && actor->m2D6;
}

}  // namespace albw
