// The actors the music code asks about and the object at 0x00706E20 (actors.h).
#include "game/common/actors.h"

#include "game/common/not_ported.h"

namespace albw {

Object00706E20* Object00706E20::sInstance = nullptr;

// 0x00588BE4
uint32_t Actor::kind() const {
    if (!profile)
        originalFaults(0x00588BE8, "an actor with no +0x2D0");
    return profile->id;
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

// 0x005841A8
Actor** Object00706E20::findKind(uint32_t kind) { return findIf(begin, ActorKindIs(kind)); }

}  // namespace albw
