// The links between the game's things and their sounds (sound_links.h), decompiled by hand.
#include "game/effect/sound_links.h"

#include <algorithm>
#include <cstring>

#include "game/common/object_0070a500.h"
#include "game/effect/link_read.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"

namespace albw {

using albw_ctr::le16;
using albw_ctr::le32;
using links::at;
using links::text;
using links::there;
using links::word;

namespace {

// Where a user's tables are in the file: a header of 0x3C bytes, its groups, slots, calls and slots' calls, then its own names;
// with none of those the file's, after the users' places.
struct Tables {
    Tables(const LinkFile& file, uint32_t user) {
        const uint8_t* const h = at(file, user, 0x3C, 0x004A695C);
        groups = user + 0x3C;
        slots = groups + 0xCu * le32(h + 0xC);
        calls = slots + 0xCu * le32(h + 0x10);
        slotCalls = calls + 0x44u * le32(h + 0x14);
        names = slotCalls + 0x3Cu * le32(h + 0x18);
        shared = 0x10 + 4 * word(file, 0xC, 0x005818B0);
        if (word(file, names, 0x004A699C) == 0)
            names = shared;
    }
    uint32_t groups, slots, calls, slotCalls, names, shared;
};

// `count` groups or slots from `offset`; how many calls there must be for them.
template <class T>
int32_t readRanges(std::vector<T>& made, const LinkFile& file, uint32_t offset, int32_t count, uint32_t names, uint32_t pc) {
    int32_t most = 0;
    if (count <= 0)
        return most;
    const uint8_t* p = at(file, offset, uint64_t(count) * 0xC, pc);
    made.resize(static_cast<std::size_t>(count));
    for (T& one : made) {
        one.name = text(file, names + le32(p), pc);
        one.first = static_cast<int16_t>(le16(p + 8));
        one.last = static_cast<int16_t>(le16(p + 0xA));
        if (one.first <= one.last) {
            if (one.first < 0)
                originalFaults(pc, "a range of calls that starts before the first");
            most = std::max(most, one.last + 1);
        }
        p += 0xC;
    }
    return most;
}

void readFloats(float (&to)[2], const uint8_t* from) {
    for (int i = 0; i < 2; ++i) {
        const uint32_t word_ = le32(from + 4 * i);
        std::memcpy(&to[i], &word_, 4);
    }
}

void readCalls(SoundCalls& c, const LinkFile& file, uint32_t user, const Tables& t) {
    const uint8_t* const h = file.data + user;
    c.groupCount = static_cast<int32_t>(le32(h + 0xC));
    c.slotCount = static_cast<int32_t>(le32(h + 0x10));
    c.callCount = static_cast<int32_t>(le32(h + 0x14));
    c.slotCallCount = static_cast<int32_t>(le32(h + 0x18));
    const int32_t calls = std::max(c.callCount, readRanges(c.groups, file, t.groups, c.groupCount, t.names, 0x004A69D8));
    const int32_t slotCalls = std::max(c.slotCallCount, readRanges(c.slots, file, t.slots, c.slotCount, t.names, 0x004A6AC4));
    if (calls > 0) {
        const uint8_t* p = at(file, t.calls, uint64_t(calls) * 0x44, 0x004A6A04);
        c.calls.resize(static_cast<std::size_t>(calls));
        for (SoundCall& call : c.calls) {
            call.material = static_cast<int32_t>(le32(p + 0xC));
            call.option = static_cast<int32_t>(le32(p + 0x14));
            call.sound = le32(p + 0x1C);
            sound::RangeEntry range;
            range.number = le32(p);
            range.m0C = le32(p + 0xC);
            range.m14 = le32(p + 0x14);
            readFloats(range.range20, p + 0x20);
            readFloats(range.range28, p + 0x28);
            readFloats(range.range30, p + 0x30);
            range.range38[0] = static_cast<int16_t>(le16(p + 0x38));
            range.range38[1] = static_cast<int16_t>(le16(p + 0x3A));
            range.held = p[0x40];
            range.follows = p[0x41];
            range.weighted = p[0x42];
            c.ranges.push_back(range);
            call.place = text(file, t.shared + le32(p + 0x3C), 0x004A6BE4);
            call.b42 = p[0x42];
            p += 0x44;
        }
    }
    if (slotCalls > 0) {
        const uint8_t* p = at(file, t.slotCalls, uint64_t(slotCalls) * 0x3C, 0x004A6AEC);
        c.slotCalls.resize(static_cast<std::size_t>(slotCalls));
        for (SoundSlotCall& call : c.slotCalls) {
            call.called = le32(p + 8);
            call.flags = le16(p + 0x18);
            call.start = static_cast<int32_t>(le32(p + 0x10));
            call.end = static_cast<int32_t>(le32(p + 0x14));
            sound::RangeEntryB range;
            readFloats(range.range1C, p + 0x1C);
            readFloats(range.range24, p + 0x24);
            readFloats(range.range2C, p + 0x2C);
            range.range34[0] = static_cast<int16_t>(le16(p + 0x34));
            range.range34[1] = static_cast<int16_t>(le16(p + 0x36));
            range.flags = call.flags;
            range.fade = static_cast<int16_t>(le16(p + 0x1A));
            c.slotRanges.push_back(range);
            p += 0x3C;
        }
    }
}

}  // namespace

// 0x00581924. The original asks the manager's player for its type too (sead's check against the object at 0x00727624); ours can
// be no other.
uint32_t linkedSoundId(const char* name) {
    sound::Part10B64C* const player = there(sound::AudioMgr::sInstance, 0x00581934).player;
    const sound::Part10CAAC& data = there(there(player, 0x00581994).part140, 0x0057F264);
    sound::SoundLibrary& library = sound::soundLibrary();
    return library.hasArchive(data) ? library.itemId(data, name) : 0xFFFFFFFFu;   // 0x0057F260, 0x0056D3E4
}

// --- a user ---

const SoundCalls SoundUserFile::kNone;

// 0x004A6C10
void SoundUserFile::take(SoundUserFile* self, const LinkFound& found) {
    there(self, found ? 0x004A6C18 : 0x004A6C20);
    if (!found) {
        self->calls = &kNone;
        return;
    }
    // 0x004A693C
    const LinkFile& file = *found.file;
    const Tables t(file, found.at);
    const auto [entry, first] = found.file->soundUsers.try_emplace(found.at);
    SoundCalls& c = entry->second;
    if (first)
        readCalls(c, file, found.at, t);
    self->calls = &c;
    const NameList* const materials = self->user->materials;
    const NameList* const options = self->user->options;
    const auto number = [&](const NameList* list, const uint8_t* offset) {
        return list ? list->find(text(file, t.names + le32(offset), 0x00581818), 0xFFFF) : 0xFFFF;   // 0x005817F0
    };
    c.rangeNames.clear();
    for (const SoundCallGroup& group : c.groups)
        c.rangeNames.push_back({0, group.name, group.first, group.last});
    for (SoundCallGroup& group : c.groups)
        for (int32_t i = group.first; i <= group.last; ++i) {
            SoundCall& call = c.calls[std::size_t(i)];
            const uint8_t* const p = file.data + t.calls + 0x44u * uint32_t(i);
            call.group = &group;
            if (call.b42 == 0) {
                call.material = number(materials, p + 8);
                call.option = number(options, p + 0x10);
                c.ranges[std::size_t(i)].m0C = static_cast<uint32_t>(call.material);
                c.ranges[std::size_t(i)].m14 = static_cast<uint32_t>(call.option);
            }
            if (call.sound == 0)
                call.sound = linkedSoundId(text(file, t.names + le32(p + 0x18), 0x004A6A68));
        }
    for (SoundSlot& slot : c.slots)
        for (int32_t i = slot.first; i <= slot.last; ++i) {
            SoundSlotCall& call = c.slotCalls[std::size_t(i)];
            if ((call.flags & 0x10) && call.called == 0) {
                // FIX (A): by the second time the original has written a pointer over the name's place, and reads a name where
                // there is none.
                if (call.slot)
                    originalFaults(0x0056D3E4, "a sound numbered 0 looked up again by a name that is gone");
                call.called = linkedSoundId(text(file, t.names + word(file, t.slotCalls + 0x3Cu * uint32_t(i) + 0xC, 0x004A6B08), 0x004A6B08));
            }
            call.slot = &slot;
        }
}

// 0x004A6B60
const char* SoundUserFile::placeOf(int32_t i) const {
    const char* const name = calls->calls[std::size_t(i)].place;
    return *name ? name : nullptr;
}

// 0x004A6B8C
int32_t SoundUserFile::placedCalls() const {
    int32_t n = 0;
    for (const SoundCallGroup& group : calls->groups)
        for (int32_t i = group.first; i <= group.last; ++i)
            n += placeOf(i) != nullptr;
    return n;
}

// 0x004A6D68
SoundUser::SoundUser(const char* name_, sead::Heap* heap_, Pool48* pool_)
    : name(name_), file(game_new_in<SoundUserFile>(heap_, 4, this, pool_)), heap(heap_) {}

// --- a link ---

// 0x004A6868
SoundLink::SoundLink(const SoundLinkArg& arg, Pool48* pool_, SoundUser* user_, sead::Heap* heap)
    : pool(pool_),
      user(user_),
      owner(arg.owner),
      matrix(arg.matrix ? arg.matrix : links::kIdentity),
      position(arg.position),
      lists(links::makeArray<SoundLinkList>(arg.lists, 0xC, heap)),
      listCount(arg.lists),
      b38(arg.b14) {}

// 0x004A72F4. FIX (A): with no room for a user or a link the original puts null in the list.
SoundLink* makeSoundLink(Pool48& pool, const SoundLinkArg& arg, sead::Heap* heap) {
    if (!heap)
        heap = sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
    SoundUser* user = links::findUser<SoundUser>(pool.list, arg.name, heap);
    if (!user) {
        user = game_new_in<SoundUser>(heap, 4, arg.name, heap, &pool);
        if (!user)
            originalFaults(0x0010F1E4, "no room for a sound link's user: null put in a list");
        pool.list.pushBack(&user->node);
    }
    auto* const link = game_new_in<SoundLink>(heap, 4, arg, &pool, user, heap);
    if (!link)
        originalFaults(0x0010F1E4, "no room for a sound link: null put in a list");
    user->links.pushBack(&link->node);
    return link;
}

// 0x004A6528
void SoundLink::setUp(sead::Heap* heap) {
    SoundUserFile::take(user->file, there(pool->files, 0x0058185C).findSounds(user->name));
    findPlaces(heap);
}

// 0x004A6568
void SoundLink::findPlaces(sead::Heap* heap) {
    const SoundUserFile& file = *user->file;
    const int32_t named = file.placedCalls();
    if (named > 0) {
        places = links::makeArray<SoundPlace>(named, 8, heap);
        placeCount = named;
        int32_t n = 0;
        for (int32_t i = 0; i < file.calls->callCount; ++i) {
            const char* const name = file.placeOf(i);
            if (!name)
                continue;
            there(places, 0x004A65E4);
            // FIX (A): room was asked for the groups' sounds alone; the original writes any others past the block.
            if (n >= named)
                originalFaults(0x004A65E4, "a sound in no group names a place: written past the places");
            places[n].call = i;
            places[n].place = there(owner, 0x004A65EC).placeOf(name);
            ++n;
        }
    }
    const int32_t slotCalls = file.calls->slotCallCount;
    played = links::makeArray<uint8_t>(slotCalls, 1, heap);
    if (slotCalls > 0)
        std::fill_n(&there(played, 0x004A6670), slotCalls, uint8_t(0));
}

// 0x004A7480
void SoundLink::letGo() {
    for (sead::ListNode* n = playing.front(); n != playing.end();) {
        PoolEntry48& entry = *static_cast<sead::TListNode<PoolEntry48>*>(n)->data;
        gEffectLinkParts.stopSound(entry, 1);
        n = n->next;
    }
    playing.clear();
    links::leaveUser<SoundUser>(pool->list, *this);
}

}  // namespace albw
