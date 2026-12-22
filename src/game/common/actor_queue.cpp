// The actors made, set up, run and deleted by the object at 0x00706E20 (actors.h), decompiled by hand. docs/stages.md, "What
// is in a room now" (the queue's way in) and "The actors made, ported".
#include "game/actor/actor_profile.h"
#include "game/app/engine_singleton.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/stage_file.h"
#include "game/common/world_objects.h"
#include "game/sead/frame_heap.h"

namespace albw {

namespace {

constexpr uint32_t kPlayerObject = 32;       // the word at 0x006930E0
constexpr uint32_t kLastSerial = 0x3FFFFF;   // the word at 0x001E5A48
constexpr uint32_t kPlaceShift = 22;         // an actor's place in its number

// The predicate 0x001E5884 builds (vtable 0x006E9130): an actor whose number has the serial.
class ActorSerialIs final : public ActorPredicate {
public:
    explicit ActorSerialIs(uint32_t serial_) : serial(serial_) {}
    bool test(const Actor& actor) const override { return (actor.m2CC & kLastSerial) == serial; }   // 0x003AF224

    uint32_t serial;   // +0x04
};

// 0x004C43F0 to 0x004C4418, 0x004C4B08 to 0x004C4B74: the actor's model files loaded when one of them is not.
void loadMissingModels(ActorProfile& profile) {
    const uint32_t files = profile.id < kActorIds ? gameTables().actorModelCounts[profile.id] : 0;   // 0x002E01AC
    for (uint32_t i = 0; i < files; ++i)
        if (!profile.models[i]) {
            loadActorModels(profile, false, nullptr);
            break;
        }
}

const EngineSingleton& engine() {
    if (!EngineSingleton::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004C51B4, "no engine singleton at 0x00712468");
    return *EngineSingleton::sInstance;
}

}  // namespace

// 0x00547AE8
bool Placement::isMass() const { return serial >= 0 && type == 9; }

// 0x00547904
bool Placement::isSmall() const {
    switch (profile->id) {
    case 638:   // the word at 0x00693A58: AreaGroundColor
    case 488:   // 0x00693800: NpcAttention1
    case 489:   // 0x00693804: NpcAttention2
    case 490:   // 0x00693808: NpcAttention3
        return true;
    case 31:    // 0x006930DC: AreaNoCalcWallNrm
        return false;
    default:
        return serial >= 0 && (type == 5 || type == 6);
    }
}

// 0x004C43E0
void Object00706E20::queueRecord(Object00706E20* actors, const Placement& record) {
    ActorProfile* const profile = record.profile;
    if (!profile)   // FIX (A): docs/fixes.md
        originalFaults(0x004C43F0, "a record with no profile: its actor's number read through null");
    loadMissingModels(*profile);
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x004C4420, "no object at 0x00706E20: its queue read through null");
    if (actors->queueCount >= actors->queueRoom)
        return;
    int32_t at = actors->queueCount + actors->queueFirst;
    actors->queueCount += 1;
    if (at >= actors->queueRoom)
        at -= actors->queueRoom;
    if (!actors->queue)   // FIX (A): docs/fixes.md
        originalFaults(0x004C445C, "no memory for the queue: a record written through null");
    actors->queue[at] = record;
}

// 0x004C4AF4
Actor* Object00706E20::spawnActor(Object00706E20* actors, const Placement& record, int32_t how) {
    if (!record.profile)   // FIX (A): docs/fixes.md
        originalFaults(0x004C4B08, "a record with no profile: its actor's number read through null");
    loadMissingModels(*record.profile);
    Actor* const actor = makeActor(actors, record, 1);
    if (!actor)
        return nullptr;
    if (actor->m2D6 == 0)
        actors->setUpNow(*actor);
    if (actor->m2D7 != 0) {
        actors->gone.pushBack(&actor->node);
        return nullptr;
    }
    if (how == 0)
        actors->fresh.pushBack(&actor->node);
    else if (how == 1)
        actors->insertLiving(*actor);
    return actor;
}

// 0x004C4884
Actor* Object00706E20::makeActor(Object00706E20* actors, const Placement& record, uint8_t atOnce) {
    if (!record.profile)   // FIX (A): docs/fixes.md
        originalFaults(0x004C48A4, "a record with no profile: its actor's number read through null");
    auto from = [actors](uint32_t faultsAt) -> const Object00706E20& {
        if (!actors)   // FIX (A): docs/fixes.md
            originalFaults(faultsAt, "no object at 0x00706E20: its heaps read through null");
        return *actors;
    };
    sead::Heap* heap;
    if (record.profile->id == kPlayerObject) {
        heap = sead::FrameHeap::create(0, "PlayerHeap", from(0x004C48CC).playerHeaps, 1, false);
    } else if (record.isMass()) {
        const Object00706E20& a = from(0x004C4908);
        if (a.massUnits) {
            heap = sead::FrameHeap::create(0, "MassHeap", a.massUnits, 1, false);
        } else {
            if (!a.massHeaps)
                return nullptr;
            const uint32_t size = record.profile->m28 * record.linkCount * 0x400 + 0x1000;
            heap = sead::FrameHeap::create(size, "MassHeap", a.massHeaps, a.m3DBEC == 0 ? 1 : -1, false);
            if (!heap)   // the original then asks the parent for its largest free block and drops the answer (0x004C4994)
                return nullptr;
        }
    } else if (record.isSmall()) {
        heap = sead::FrameHeap::create(0, "SmallHeap", from(0x004C49C0).smallHeaps, 1, false);
    } else {
        heap = sead::FrameHeap::create(0, "ActorHeap", from(0x004C49EC).actorHeaps, 1, false);
    }
    if (!heap)
        return nullptr;
    heap->flag |= 2;
    actors->nextNumber = actors->firstFree << kPlaceShift | actors->serial;
    actors->nextAtOnce = atOnce;

    sead::ScopedCurrentHeapSetter current(heap);
    actors->m3DBDC = record.profile;
    actors->m3DBE0 = actors->nextNumber;
    if (!record.profile->make)
        notPorted(0x004C4A70);   // the call of the actor's own maker
    Actor* const actor = record.profile->make(record);
    actors->takeSlot(actor);
    actors->m3DBDC = nullptr;
    actors->m3DBE0 = 0;
    return actor;
}

// 0x001E5884. A place past the table gives the first, whoever has it. With no actor the place stays free, but a number is used
// up all the same.
void Object00706E20::takeSlot(Actor* actor) {
    if (!begin)   // FIX (A): docs/fixes.md
        originalFaults(0x001E58A4, "no memory for the actors' table: written through null");
    Actor** slot = firstFree < slotCount ? begin + firstFree : begin;
    *slot = actor;
    for (; slot < begin + slotCount && *slot; ++slot)
        ++firstFree;
    if (end < slot)
        end = slot;

    if (serial == kLastSerial) {
        serial = 1;
        serialsWrapped = true;
    } else {
        ++serial;
    }
    if (!serialsWrapped)
        return;
    while (findIf(begin, ActorSerialIs(serial)) != end)
        if (++serial == kLastSerial) {   // not looked for
            serial = 1;
            return;
        }
}

// 0x001E5810
void Object00706E20::leaveSlot(const Actor& actor) {
    const uint32_t place = actor.m2CC >> kPlaceShift;
    if (!begin)   // FIX (A): docs/fixes.md
        originalFaults(0x001E582C, "no memory for the actors' table: written through null");
    *(place < slotCount ? begin + place : begin) = nullptr;
    if (place < firstFree)
        firstFree = place;
    if (end - begin != std::ptrdiff_t(place) + 1)
        return;
    while (end != begin && !end[-1])
        --end;
}

// 0x004C4C80
void Object00706E20::insertLiving(Actor& actor) {
    const int32_t kind = int32_t(actor.kind());
    sead::ListNode* before = living.front();
    while (before != living.end() && int32_t(static_cast<sead::TListNode<Actor>*>(before)->data->kind()) < kind)
        before = before->next;
    before->insertFront_(&actor.node);
    ++living.count;
}

// 0x004C4B84 to 0x004C4BF0, 0x004C5678 to 0x004C56E8
void Object00706E20::setUpNow(Actor& actor) {
    sead::ScopedCurrentHeapSetter current(actor.heap);
    m3DBDC = actor.record.profile;
    m3DBE0 = actor.m2CC;
    actor.setUp();
    m3DBDC = nullptr;
    m3DBE0 = 0;
    actor.endSetUp();
}

// 0x004C4674
void Object00706E20::deleteGone() {
    for (sead::ListNode *node = gone.front(), *next; node != gone.end(); node = next) {
        next = node->next;
        Actor* const actor = static_cast<sead::TListNode<Actor>*>(node)->data;
        gone.erase(node);
        leaveSlot(*actor);
        sead::Heap* const heap = actor->heap;
        actor->~Actor();
        if (!heap)   // FIX (A): docs/fixes.md
            originalFaults(0x004C46E4, "an actor with no heap: destroyed through null");
        heap->destroy();
    }
}

// The queue's record at the place `i` from its first.
Placement& Object00706E20::queued(int32_t i, uint32_t faultsAt) {
    if (!queue)   // FIX (A): docs/fixes.md
        originalFaults(faultsAt, "no memory for the queue: a record read through null");
    const int32_t at = queueFirst + i;
    return queue[at >= queueRoom ? at - queueRoom : at];
}

void Object00706E20::makeQueued(int32_t i) {
    if (Actor* const actor = makeActor(this, queued(i, 0x004C4894), 0))
        fresh.pushBack(&actor->node);
}

// 0x004C51C8 to 0x004C556C: a few of the queue's. `massFirst`: those of "TYP" 9 all at once, and no others when there are any.
void Object00706E20::makeSome(bool massFirst) {
    const int32_t waiting = queueCount;
    if (waiting <= 0)
        return;
    if (massFirst) {
        int32_t at = 0;
        for (int32_t i = 0; i < waiting; ++i) {
            if (!queued(at, 0x00547AE8).isMass()) {
                ++at;
                continue;
            }
            makeQueued(at);
            if (at < queueCount) {   // it is taken out, those after it moved up
                for (int32_t k = at; k < queueCount - 1; ++k)
                    queued(k, 0x004C531C) = queued(k + 1, 0x004C531C);
                --queueCount;
            }
        }
        if (at < waiting)
            return;
    }
    const int32_t most = engine().m25 == 3 ? 3 : 8;
    for (int32_t i = 0; i < most && i < waiting; ++i) {
        makeQueued(0);
        if (queueCount > 0) {
            --queueCount;
            if (++queueFirst >= queueRoom)
                queueFirst = 0;
        }
    }
}

// 0x004C5570 to 0x004C5604: all of the queue's, those a maker adds meanwhile with them.
void Object00706E20::makeAll() {
    if (queueCount != 0) {
        int32_t i = 0;
        do {
            makeQueued(i);
            ++i;
        } while (i != queueCount);
    }
    queueCount = 0;
    queueFirst = 0;
}

// 0x004C5608 to 0x004C57E8. One made while the last is set up waits for the next frame.
void Object00706E20::setUpFresh() {
    for (sead::ListNode *node = fresh.front(), *next; node != fresh.end(); node = next) {
        next = node->next;
        Actor& actor = *static_cast<sead::TListNode<Actor>*>(node)->data;
        if (actor.m2D6 == 0)
            setUpNow(actor);
        fresh.erase(node);
        if (actor.m2D7 != 0)
            gone.pushBack(node);
        else
            insertLiving(actor);
    }
}

// 0x004C57EC to 0x004C58CC
void Object00706E20::calcLiving() {
    for (sead::ListNode *node = living.front(), *next; node != living.end(); node = next) {
        next = node->next;
        Actor& actor = *static_cast<sead::TListNode<Actor>*>(node)->data;
        if (actor.m2D7 == 0) {
            int32_t how = 0;
            if (actor.mayCalc()) {
                actor.calc();
                how = actor.m2D7 != 0 ? 1 : 2;
            }
            actor.afterCalc(how);
        }
        if (actor.m2D7 != 0) {
            living.erase(node);
            gone.pushBack(node);
        }
    }
}

// 0x004C5100
void Object00706E20::frame(Object00706E20* actors) {
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x004C4680, "no object at 0x00706E20: its actors read through null");
    actors->deleteGone();
    uint8_t asked = 0;
    if (const Object0070B728* const live = Object0070B728::sInstance)
        if (const auto* const part = dynamic_cast<const Object006F650C*>(live->m44))   // the type check, its slot +0x08
            asked = part->m7C;
    if (engine().m25 == 3 || asked == 2 || asked == 3)
        actors->makeSome(asked == 3);
    else
        actors->makeAll();
    actors->setUpFresh();
    actors->calcLiving();
}

}  // namespace albw
