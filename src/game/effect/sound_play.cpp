// A link's sounds started, stepped and stopped (sound_play.h), decompiled by hand.
#include "game/effect/sound_play.h"

#include <cstring>

#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/crt/c_string.h"
#include "game/effect/sound_links.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

using sound::RangeEntry;
using sound::RangeEntryB;
using sound::RangePair;

enum State : uint8_t { kFree = 0, kWaiting = 1, kPrepared = 2, kStarted = 3, kOver = 4 };
constexpr uint32_t kNoSound = 0xFFFFFFFFu;

const SoundCalls& callsOf(const SoundLink& link) { return *link.user->file->calls; }

// 0x001118B8: whether what it starts is held.
bool isHeld(const RangePair& pair) {
    if (pair.mode == 1)
        return pair.a->held != 0;
    if (pair.mode == 2 || pair.mode == 3)
        return (pair.b->flags & 8) != 0;
    return false;
}

// 0x005819C8: whether its place follows its owner.
bool follows(const RangePair& pair) {
    if (pair.mode == 1)
        return pair.a->follows != 0;
    if (pair.mode == 2 || pair.mode == 3)
        return (pair.b->flags & 4) != 0;
    return false;
}

// 0x00110FA0: the next free entry, looking once round from where the last look ended; null with all taken.
PoolEntry48* takeEntry(Pool48& pool) {
    for (int32_t tried = 0; tried < pool.count; ++tried) {
        const int32_t at = static_cast<int32_t>(pool.m1C);
        pool.m1C = pool.m1C + 1;
        if (static_cast<int32_t>(pool.m1C) >= pool.count)
            pool.m1C = 0;
        if (!pool.entries)
            originalFaults(0x00110FD8, "a sound pool with no entries");
        if (!pool.entries[at].link)
            return &pool.entries[at];
    }
    return nullptr;
}

// 0x00110EE8
void setUpEntry(PoolEntry48& entry, SoundLink& link, const RangePair& start) {
    entry.link = &link;
    entry.start = start;
    entry.m30 = 0.0f;
    entry.serial = gSoundSerial;
    entry.hold = 0;
    entry.volume = 1.0f;
    entry.pitch = 1.0f;
    entry.delay = 0;
    entry.m40 = 0;
    entry.volume = sound::drawRange20(entry.start, nullptr);
    entry.pitch = sound::drawRange28(entry.start, nullptr);
    entry.m30 = sound::drawRange30(entry.start, nullptr);
    entry.delay = sound::drawRange38(entry.start, nullptr);
    if (isHeld(entry.start))
        entry.hold = 1;
    entry.state = kWaiting;
}

// What a link made with its b14 set does in place of an entry: it takes a sound object from its owner and asks it
// for something that answers with nothing. Every link the game makes has b14 clear (0x004A6848).
void askObject(const SoundLink& link, uint32_t at) {
    if (!link.owner->takeObject())
        originalFaults(at, "no sound object to ask");
}

}  // namespace

// 0x00110AEC
void fillLinkStart(RangePair& start, uint32_t callSound, uint32_t slotSound) {
    start.m0C = kNoSound;
    start.mode = 0;
    if (start.a) {
        start.m0C = callSound;
        start.mode = start.b ? 3 : 1;
    } else if (start.b) {
        start.m0C = slotSound;
        start.mode = 2;
    }
}

// 0x00110988
PoolEntry48* addLinkSound(SoundLink& link, const RangePair& start) {
    if (SoundFilter* const filter = link.pool->m24)
        if (filter->refuses({&start, &link, nullptr, nullptr}))
            return nullptr;
    if (link.b38) {   // its virtual +0x0C answers 0 (0x004A6C58)
        askObject(link, 0x00110A04);
        return nullptr;
    }
    if (!start.a && !start.b)
        return nullptr;
    PoolEntry48* const entry = takeEntry(*link.pool);
    if (!entry)
        return nullptr;
    setUpEntry(*entry, link, start);
    link.playing.pushBack(&entry->node);
    if (++gSoundSerial == 0)
        gSoundSerial = 1;
    return entry;
}

// 0x001108B0, running on into 0x00110988
PoolEntry48* holdLinkSound(SoundLink& link, const RangePair& start) {
    if (link.b38) {   // its virtual +0x10 answers 0 (0x004A6C50)
        askObject(link, 0x001108E0);
        return nullptr;
    }
    if (!start.a && !start.b)
        return nullptr;
    for (sead::ListNode* n = link.playing.front(); n != link.playing.end(); n = n->next) {
        PoolEntry48& entry = *static_cast<sead::TListNode<PoolEntry48>*>(n)->data;
        if (entry.start.a == start.a && entry.start.b == start.b) {
            entry.hold = 1;
            return &entry;
        }
    }
    return addLinkSound(link, start);
}

namespace {

RangePair startOf(const RangeEntry* call, uint32_t callSound, const RangeEntryB* slot, uint32_t slotSound) {
    RangePair pair;
    pair.a = call;
    pair.b = slot;
    fillLinkStart(pair, callSound, slotSound);
    return pair;
}

// The call the user's group of that name has for the link's two numbers (0x00110B44), with its sound; null for none.
const RangeEntry* groupCall(const SoundLink& link, const char* group, uint32_t& callSound) {
    const SoundCalls& calls = callsOf(link);
    const sound::RangeTableHeader header{calls.groupCount};
    const sound::RangeTable table{&header, 0, calls.rangeNames.data(), 0, calls.ranges.data()};
    const RangeEntry* const found =
        sound::findRange(table, group, static_cast<uint32_t>(link.m1C), static_cast<uint32_t>(link.m20));
    callSound = found ? calls.calls[std::size_t(found - calls.ranges.data())].sound : 0;
    return found;
}

// A slot's call started: by its own sound number (0x001100CC; held, 0x00110080) or by the call its group's name
// finds for the link's two numbers (0x00110244; held, 0x001101DC).
void startSlotCall(SoundLink& link, std::size_t at) {
    const SoundCalls& calls = callsOf(link);
    const SoundSlotCall& slot = calls.slotCalls[at];
    const RangeEntryB* const record = &calls.slotRanges[at];
    const bool held = (slot.flags & 8) != 0;
    RangePair start;
    if (slot.flags & 0x10) {
        start = startOf(nullptr, 0, record, slot.called);
    } else {
        // FIX (A): a group past the user's own is read as whatever lies there, and its name (compared at 0x0010FC34)
        // is no place in memory.
        if (slot.called >= calls.groups.size())
            originalFaults(0x0010FC34, "a slot's call of a group there is not");
        uint32_t sound = 0;
        const RangeEntry* const found = groupCall(link, calls.groups[slot.called].name, sound);
        start = startOf(found, sound, record, slot.called);
    }
    if (held)
        holdLinkSound(link, start);
    else
        addLinkSound(link, start);
}

// 0x00110AC0
void stopEntry(PoolEntry48& entry, const RangeEntryB* record) {
    if (entry.start.b != record)
        return;
    sound::stopHandle(entry.handle, record->fade);
    entry.state = kOver;
}

// 0x00110118: every sound the slot's call made stopped over its frames.
void stopSlotCall(SoundLink& link, std::size_t at) {
    if (link.b38) {
        // A sound object taken and asked to stop (0x0019A414) a start that has no number: it does nothing.
        askObject(link, 0x00110190);
        return;
    }
    const RangeEntryB* const record = &callsOf(link).slotRanges[at];
    for (sead::ListNode* n = link.playing.front(); n != link.playing.end(); n = n->next)
        stopEntry(*static_cast<sead::TListNode<PoolEntry48>*>(n)->data, record);
}

// 0x00110318: the slot of that name among the user's, sorted by it; null with none.
const SoundSlot* findSlot(const SoundCalls& calls, const char* name) {
    int32_t low = 0;
    int32_t high = calls.slotCount - 1;
    while (low <= high) {
        const int32_t mid = (low + high) / 2;
        const SoundSlot& slot = calls.slots[std::size_t(mid)];
        const int c = gameStrcmp(name, slot.name);
        if (c > 0)
            low = mid + 1;
        if (c < 0)
            high = mid - 1;
        if (c == 0)
            return &slot;
    }
    return nullptr;
}

// 0x004A6354: the calls of the list's slot that the frames since the last step reached.
void stepList(SoundLinkList& list, SoundLink& link) {
    if (list.m00) {
        const SoundCalls& calls = callsOf(link);
        if (list.m08 > list.m04)
            list.m08 = static_cast<int32_t>(static_cast<uint32_t>(list.m04) - 1u);
        for (int32_t i = list.m00->first; i <= list.m00->last; ++i) {
            const std::size_t at = static_cast<std::size_t>(i);
            const SoundSlotCall& call = calls.slotCalls[at];
            const int32_t now = list.m04;
            if (call.start <= now && !(call.end >= 0 && now >= call.end)) {
                bool due = true;
                if (!(call.flags & 8))
                    due = list.m08 < call.start && !((call.flags & 1) && link.played[i]);
                if (due) {
                    startSlotCall(link, at);
                    link.played[i] = 1;
                }
            } else if ((call.flags & 8) && link.played[i]) {
                startSlotCall(link, at);
            }
            if (list.m08 < call.end && list.m04 >= call.end)
                stopSlotCall(link, at);
        }
    }
    list.m08 = list.m04;
}

// The place of the entry's sound given to its sound object: the named place its call has, else the link's position,
// else where its matrix is (0x004A71C4).
void placeEntry(PoolEntry48& entry) {
    sound::Entry109994* const object = entry.object;
    if (!object)
        return;
    if (!object->part)
        originalFaults(0x0019A6B0, "a sound object with no part");   // its virtual +0x08 (0x0019A6AC)
    const SoundLink& link = *entry.link;
    const float* matrix = nullptr;
    if (const RangeEntry* const call = entry.start.a; call && link.places) {
        for (int32_t i = 0; i < link.placeCount; ++i)
            if (static_cast<uint32_t>(link.places[i].call) == call->number) {
                matrix = link.places[i].place;
                if (!matrix)
                    originalFaults(0x004A7220, "a named place that is not there");
                break;
            }
    }
    if (!matrix && link.position) {
        const float at[3] = {link.position[0], link.position[1], link.position[2]};
        object->part->setPosition(at);
        return;
    }
    if (!matrix)
        matrix = link.matrix;
    const float at[3] = {matrix[3], matrix[7], matrix[11]};
    object->part->setPosition(at);
}

// The entry's three values given to the sound its handle holds, one by one.
void applyValues(PoolEntry48& entry) {
    sound::SoundLibrary& library = sound::soundLibrary();
    if (entry.handle.attached())
        library.setVolume(*entry.handle.sound, entry.volume, 0);   // 0x0040E1BC
    if (entry.handle.attached())
        library.setSoundCC(*entry.handle.sound, entry.pitch);      // its +0xCC
    if (entry.handle.attached())
        library.setSoundD0(*entry.handle.sound, entry.m30);        // its +0xD0
}

// 0x004A7058: the entry's sound started on a sound object; the state it is in then.
State startEntry(PoolEntry48& entry) {
    int32_t code = 0x15;
    if (entry.object)
        sound::stopHandle(entry.handle, 0);
    else
        entry.object = entry.link->owner->takeObject();
    sound::Entry109994* const object = entry.object;
    const uint32_t id = entry.start.m0C;
    if (!object || id == kNoSound)
        return kOver;
    const bool ok = entry.hold > 0 ? object->holdById(entry.handle, id, &code) : object->startById(entry.handle, id, &code);
    if (!ok)
        return kOver;
    if (code != 0 && entry.hold <= 0)
        return kPrepared;
    placeEntry(entry);
    applyValues(entry);
    if (SoundFilter* const filter = entry.link->pool->m24)
        filter->started({&entry.start, entry.link, &entry.handle, &entry});
    return kStarted;
}

// 0x004A6E40: one step of an entry; the state it is in after.
uint8_t stepEntry(PoolEntry48& entry) {
    switch (entry.state) {
    case kWaiting:
        if (entry.delay <= 0)
            entry.state = startEntry(entry);
        entry.delay = static_cast<int32_t>(static_cast<uint32_t>(entry.delay) - 1u);
        break;
    case kPrepared:
        if (!entry.handle.attached()) {
            entry.state = kOver;
            break;
        }
        placeEntry(entry);
        applyValues(entry);
        entry.state = kStarted;
        break;
    case kStarted:
        if (entry.hold > 0) {
            if (!entry.object)
                originalFaults(0x004A6F24, "a held sound with no sound object");
            entry.object->holdById(entry.handle, entry.start.m0C, nullptr);
            placeEntry(entry);
            applyValues(entry);
            --entry.hold;
        } else if (!entry.handle.attached()) {
            entry.state = kOver;
        } else if (follows(entry.start)) {
            placeEntry(entry);
        }
        break;
    default:
        break;
    }
    if (SoundFilter* const filter = entry.link->pool->m24)
        filter->stepped({&entry.start, entry.link, &entry.handle, &entry});
    return entry.state;
}

}  // namespace

// 0x0010F9AC
void playLinkSounds(SoundLink* link, const char* name, int32_t frame, int32_t how) {
    // FIX (A): its +0x24 is read before the original asks whether there is a link.
    if (!link)
        originalFaults(0x0010F9AC, "no sound link");
    SoundLinkList& list = link->lists[how];
    const SoundCalls& calls = callsOf(*link);
    const SoundSlot* const slot = findSlot(calls, name);
    // FIX (A): the lists are as many as the link was made with.
    if (static_cast<uint32_t>(how) >= static_cast<uint32_t>(link->listCount))
        originalFaults(0x0010F9F4, "a list the link does not have");
    if (list.m00) {
        for (int32_t i = list.m00->first; i <= list.m00->last; ++i)
            if (calls.slotRanges[std::size_t(i)].fade >= 0)
                stopSlotCall(*link, static_cast<std::size_t>(i));
    }
    list.m04 = frame;
    list.m00 = slot;
    list.m08 = frame;
    if (!slot)
        return;
    for (int32_t i = slot->first; i <= slot->last; ++i) {
        link->played[i] = 0;
        const SoundSlotCall& call = callsOf(*link).slotCalls[std::size_t(i)];
        const int32_t now = list.m04;
        if (call.start > now || (call.end >= 0 && now >= call.end))
            continue;
        startSlotCall(*link, static_cast<std::size_t>(i));
        link->played[i] = 1;
    }
}

// 0x004A6694
void playLinkSoundOf(SoundLink& link, const char* name) {
    uint32_t sound = 0;
    const RangeEntry* const found = groupCall(link, name, sound);
    addLinkSound(link, startOf(found, sound, nullptr, 0));
}

// 0x004A6784, running on into 0x004A67CC
void stepLinkSounds(SoundLink* link) {
    for (int32_t i = 0; i < link->listCount; ++i)
        stepList(link->lists[i], *link);
    for (sead::ListNode* n = link->playing.front(); n != link->playing.end();) {
        sead::ListNode* const next = n->next;
        PoolEntry48& entry = *static_cast<sead::TListNode<PoolEntry48>*>(n)->data;
        if (stepEntry(entry) == kOver) {
            link->playing.erase(&entry.node);
            releaseSoundEntry(entry, 0);
        }
        n = next;
    }
}

// 0x004A6DE0
void releaseSoundEntry(PoolEntry48& entry, int32_t how) {
    if (how != 0 && isHeld(entry.start))
        sound::stopHandle(entry.handle, 0);
    if (entry.object) {
        if (!entry.link)
            originalFaults(0x004A6E20, "an entry with a sound object and no link");
        entry.link->owner->giveBack(entry.object);
        entry.object = nullptr;
    }
    entry.link = nullptr;
    entry.state = kFree;
}

// 0x0029788C
sound::Entry109994* takeActorSoundObject(Actor* actor) {
    sound::SoundSystem* const system = sound::SoundSystem::sInstance;
    if (!system)
        originalFaults(0x00297684, "no sound system");
    sound::Entry109994* const object = system->takeSoundObject(actor);
    if (!object)
        return nullptr;
    if (actor)
        actor->list3F8.pushBack(&object->node20);   // 0x0014E640
    object->m4D = 1;
    return object;
}

// 0x002978EC
void releaseActorSoundObject(sound::Entry109994* object) {
    if (object)
        object->m4D = 0;
}

sound::Entry109994* ActorSounds::takeObject() { return takeActorSoundObject(actor); }
void ActorSounds::giveBack(sound::Entry109994* object) { releaseActorSoundObject(object); }

// 0x0019A4D4
bool sound::Entry109994::startById(SoundHandle& handle, uint32_t id, int32_t* out) {
    sound::SoundSystem* const system = sound::SoundSystem::sInstance;
    if (!system)
        originalFaults(0x00588154, "no sound system");
    const char* const label = system->itemLabel(id);
    if (!label)
        originalFaults(0x0019A544, "a sound with no name in the archive");
    sead::FixedSafeString<64> name;
    name.copy(sead::SafeString(label));
    bool renamed = false;
    if (auto* const actor = dynamic_cast<Actor006F64F4*>(Object00706E20::find(Object00706E20::sInstance, m38))) {
        sead::BufferedSafeString buffered(name);
        if (!actor->readySound(buffered, renamed))
            return false;
    }
    Entry109A64* const entry = startNamed(sead::SafeString(name.cstr()), &handle, out);
    if (!entry)
        return false;
    if (renamed)
        entry->alsoSound(sead::SafeString(label));
    return true;
}

}  // namespace albw
