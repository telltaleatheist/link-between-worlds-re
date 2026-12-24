// The links between the game's things and their effects and sounds (effect_links.h), decompiled by hand.
#include "game/effect/effect_links.h"

#include <algorithm>
#include <cstring>

#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/effect/link_read.h"
#include "game/effect/sound_play.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sound/sound_system.h"

namespace albw {

using albw_ctr::le16;
using albw_ctr::le32;
using links::at;
using links::makeArray;
using links::same;
using links::text;
using links::there;
using links::word;

EffectLinkParts gEffectLinkParts = {
    [](EffectLink* link, const char* name, int32_t frame, int32_t how) { link->play(name, frame, how); },
    playLinkSounds,
    [](const display::ModelAnimator& clips, int32_t clip) { return clips.nameOf(uint32_t(clip)); },
    [](EffectUserFile* file, const char* name) { return there(file, 0x00111014).findGroup(name); },
    [](EffectLink& link, const EffectStart& what, int32_t material, int32_t option, int32_t light) {
        return link.start(what, material, option, light);
    },
    [](EffectLink* link) { link->step(); },
    stepLinkSounds,
    [](PoolEntry40& entry) { entry.end(); },
    [](effect::Slot288& set) { there(set.system, 0x003F8074).endSet(set); },
    releaseSoundEntry,
    [](display::ModelInstance& model, const sead::SafeString& name) { return model.joint(name); },
    [](PoolEntry40& entry, const EffectCall& call) { entry.startEmitters(call); },
    [](PoolEntry40& entry) -> int32_t { return entry.step(); },
    [](PoolEntry40&) { notPorted(0x0020029C); },
    [](PoolEntry40&) { notPorted(0x001FFE2C); },
    playLinkSoundOf,
};

namespace {

constexpr float kOnes[3] = {1.0f, 1.0f, 1.0f};   // 0x007A9254

constexpr char kVersions[] = "current:%d data:%d";

// A user's part of the file as it is before anything is looked up: a header of 0x1C bytes, then its calls, as many words as
// the header says for each, its groups, its values and their slots.
void readCalls(EffectCalls& c, const LinkFile& file, uint32_t header) {
    const uint8_t* const h = at(file, header, 0x1C, 0x004A2218);
    c.callCount = static_cast<int32_t>(le32(h + 4));
    c.valueCount = static_cast<int32_t>(le32(h + 8));
    c.groupCount = static_cast<int32_t>(le32(h + 0xC));
    c.slotCount = static_cast<int32_t>(le32(h + 0x10));
    if (le32(h) != 9)
        return;
    const uint32_t calls = header + 0x1C;
    const uint32_t words = calls + 0x68u * le32(h + 4);
    const uint32_t groups = words + 4 * (le32(h + 4) * le32(h + 0x18));
    const uint32_t values = groups + 0x14u * le32(h + 0xC);
    const uint32_t slots = values + 0x3Cu * le32(h + 8);
    const uint32_t names = header + le32(h + 0x14);
    const auto name = [&](const uint8_t* offset, uint32_t pc) { return text(file, names + le32(offset), pc); };
    const auto real = [](const uint8_t* p) { return albw_f32_from_bits(le32(p)); };
    const auto table = [&](uint32_t offset, int32_t count, uint32_t unit, uint32_t pc) {
        return count > 0 ? at(file, offset, uint64_t(count) * unit, pc) : nullptr;
    };

    if (const uint8_t* p = table(calls, c.callCount, 0x68, 0x004A1DAC)) {
        c.calls.resize(static_cast<std::size_t>(c.callCount));
        for (EffectCall& call : c.calls) {
            call.index = le32(p);
            call.material = static_cast<int32_t>(le32(p + 0xC));
            call.option = static_cast<int32_t>(le32(p + 0x14));
            call.light = static_cast<int32_t>(le32(p + 0x1C));
            call.resource = static_cast<int16_t>(le16(p + 0x24));
            call.set = le16(p + 0x26);
            call.place = name(p + 0x28, 0x004A1DB8);
            call.b30 = p[0x30];
            call.b31 = p[0x31];
            call.b32 = p[0x32];
            call.pauseGroup = p[0x33];
            call.endless = p[0x34];
            call.b37 = p[0x37];
            call.ahead = static_cast<int16_t>(le16(p + 0x38));
            call.scale = real(p + 0x3C);
            call.alpha = real(p + 0x64);
            for (int k = 0; k < 3; ++k) {
                call.move[k] = real(p + 0x40 + 4 * k);
                call.turn[k] = real(p + 0x4C + 4 * k);
                call.color[k] = real(p + 0x58 + 4 * k);
            }
            p += 0x68;
        }
    }
    if (const uint8_t* p = table(groups, c.groupCount, 0x14, 0x004A22FC)) {
        c.groups.resize(static_cast<std::size_t>(c.groupCount));
        for (EffectCallGroup& group : c.groups) {
            group.name = name(p, 0x004A22FC);
            group.first = static_cast<int16_t>(le16(p + 0x10));
            group.last = static_cast<int16_t>(le16(p + 0x12));
            p += 0x14;
        }
    }
    if (const uint8_t* p = table(values, c.valueCount, 0x3C, 0x004A1EA4)) {
        c.values.resize(static_cast<std::size_t>(c.valueCount));
        for (EffectValue& value : c.values) {
            value.index = le32(p);
            value.m04 = le32(p + 4);
            value.from = static_cast<int32_t>(le32(p + 0x10));
            value.to = static_cast<int32_t>(le32(p + 0x14));
            value.flags = le16(p + 0x18);
            value.once = p[0x1A];
            value.scale = real(p + 0x20);
            for (int k = 0; k < 3; ++k) {
                value.move[k] = real(p + 0x24 + 4 * k);
                value.turn[k] = real(p + 0x30 + 4 * k);
            }
            value.value = name(p + 0x1C, 0x004A1EB0);
            p += 0x3C;
        }
    }
    if (const uint8_t* p = table(slots, c.slotCount, 0xC, 0x004A2544)) {
        c.slots.resize(static_cast<std::size_t>(c.slotCount));
        for (EffectValueSlot& slot : c.slots) {
            slot.name = name(p, 0x004A2544);
            slot.first = static_cast<int16_t>(le16(p + 8));
            slot.last = static_cast<int16_t>(le16(p + 0xA));
            for (int32_t i = slot.first; i <= slot.last; ++i) {
                if (i < 0 || i >= c.valueCount)
                    originalFaults(0x004A2574, "a slot of a value its user does not have");
                const uint8_t* const v = at(file, values + 0x3Cu * uint32_t(i), 0x3C, 0x004A2574);
                c.values[std::size_t(i)].slot = name(v + 8, 0x004A2574);
            }
            p += 0xC;
        }
    }
}

}  // namespace

// --- the files ---

LinkFile* LinkFile::of(sead::LoadedResource& resource) {
    if (!resource.data)
        return nullptr;
    if (!resource.beside)
        resource.beside = std::make_shared<LinkFile>(resource.data, resource.dataSize);
    return static_cast<LinkFile*>(resource.beside.get());
}

// 0x004A2704 (0x004A6D24). FIX (A): with no room for the places the original clears from null.
LinkFiles::LinkFiles(uint32_t vtable_, const void* owner_, sead::Heap* heap, int32_t count_)
    : vtable(vtable_), count(count_), owner(owner_) {
    const uint32_t n = uint32_t(count_);
    files = static_cast<LinkFile**>(sead::allocFromHeap(n << 2, heap, 4, sizeof(LinkFile*) * std::size_t(n)));   // 0x0010CEE0
    if (!files)
        originalFaults(0x001104A8, "no room for a set's files: they are cleared at null (0x001164F4)");
    std::fill_n(files, n, nullptr);   // 0x001164F4
}

// 0x004A26B0. FIX (A): a place past the set, which the original clears all the same, is left alone.
void LinkFiles::clear(int32_t i) {
    if (i < 0)
        std::fill_n(files, count > 0 ? count : 0, nullptr);
    else if (i < count)
        files[i] = nullptr;
}

// 0x004A2658
int32_t LinkFiles::add(LinkFile* file) {
    for (int32_t i = 0; i < count; ++i)
        if (!files[i]) {
            files[i] = file;
            return i;
        }
    return -1;
}

// 0x005810A4
LinkFound LinkFiles::findEffects(const Pool40& pool, const char* name) const {
    for (int32_t i = 0; i < count; ++i) {
        LinkFile* const file = files[i];
        if (!file)
            continue;
        if (std::memcmp(at(*file, 0, 0x10, 0x005810D8), "eflk", 4) != 0) {
            pool.log(6, nullptr, "magic code must be 'eflk'");
            continue;
        }
        if (const uint32_t version = word(*file, 4, 0x00581114); version != 9) {
            pool.log(7, nullptr, kVersions, 9, int(version));
            continue;
        }
        const uint32_t names = word(*file, 0xC, 0x00581140);
        const int32_t users = static_cast<int32_t>(word(*file, 8, 0x00581150));
        for (int32_t k = 0; k < users; ++k) {
            const uint8_t* const user = at(*file, 0x10 + 8 * uint32_t(k), 8, 0x00581164);
            if (same(text(*file, names + le32(user + 4), 0x0058116C), name))
                return {file, le32(user)};
        }
    }
    return {};
}

// 0x00581850
LinkFound LinkFiles::findSounds(const char* name) const {
    for (int32_t i = 0; i < count; ++i) {
        if (!files)
            originalFaults(0x00581870, "a set of link files without its places: read through null");
        LinkFile* const file = files[i];
        if (!file || std::memcmp(at(*file, 0, 0x10, 0x0058187C), "SLNK", 4) != 0 || word(*file, 8, 0x005818A4) != 0x32)
            continue;
        const uint32_t users = word(*file, 0xC, 0x005818B0);
        const uint32_t names = 0x10 + 4 * users;
        for (uint32_t k = 0; k < users; ++k) {
            const uint32_t user = word(*file, 0x10 + 4 * k, 0x005818D0);
            if (same(text(*file, names + word(*file, user + 8, 0x005818DC), 0x005818E4), name))
                return {file, user};
        }
    }
    return {};
}

// --- a user ---

const EffectCalls EffectUserFile::kNone;

// 0x004A21EC, 0x004A21F8
void EffectUserFile::take(const LinkFound& found) {
    if (pool->counters)
        pool->counters->stop(user->name);   // 0x004A3954
    const auto [entry, first] = found.file->users.try_emplace(found.at);
    EffectCalls& c = entry->second;
    if (first)
        readCalls(c, *found.file, found.at);
    calls = taken = &c;
    if (const uint32_t version = word(*found.file, found.at, 0x004A2218); version != 9) {
        pool->log(7, nullptr, kVersions, 9, int(version));
        calls = &kNone;
        return;
    }
    const uint32_t names = found.at + word(*found.file, found.at + 0x14, 0x004A22A0);
    const auto number = [&](const NameList* list, const uint8_t* offset) {
        return list ? list->find(text(*found.file, names + le32(offset), 0x00581074)) : -1;
    };
    for (EffectCallGroup& group : c.groups) {
        group.endless = false;
        group.m08 = 0;
        for (int32_t i = group.first; i <= group.last; ++i) {
            if (i < 0 || i >= c.callCount)
                originalFaults(0x004A233C, "a group of a call its user does not have");
            EffectCall& call = c.calls[std::size_t(i)];
            const uint8_t* const p = at(*found.file, found.at + 0x1C + 0x68u * uint32_t(i), 0x68, 0x004A2348);
            call.group = &group;
            call.material = number(user->materials, p + 8);
            call.option = number(user->options, p + 0x10);
            call.light = number(user->lights, p + 0x18);
            call.pauseGroup = 0xFF;
            const int32_t pause = number(pool->groups, p + 0x2C);
            if (pause != -1)
                call.pauseGroup = static_cast<uint8_t>(pause);
            call.set = 0xFFFF;
            const effect::EffectSystem& system = there(pool->system, 0x004A23EC);
            const char* const setName = text(*found.file, names + le32(p + 0x20), 0x0056493C);
            const int32_t resources = std::min(system.words + 8, static_cast<int32_t>(system.resources.size()));
            for (int32_t r = 0; r < resources; ++r) {
                const int32_t set = effect::EffectResource::setNumber(system, setName, r);
                if (set < 0)
                    continue;
                call.set = static_cast<uint16_t>(set);
                call.resource = static_cast<int16_t>(r);
                call.endless = system.resources[std::size_t(r)]->isEndless(call.set);
                group.endless |= call.endless != 0;
                break;
            }
            if (p[0x3A] != 0) {
                call.endless = 1;
                group.endless = true;
            }
            if (call.set == 0xFFFF)
                pool->log(2, user, "eset:%s", setName);
        }
    }
}

// 0x004A27A4
EffectUser::EffectUser(const char* name_, sead::Heap* heap_, Pool40* pool_)
    : name(name_), file(game_new_in<EffectUserFile>(heap_, 4, this, pool_)), heap(heap_) {}

// 0x004A2754
void EffectUser::read(const LinkFiles* files) {
    if (there(file, 0x004A2768).calls != &EffectUserFile::kNone)
        return;
    if (const LinkFound found = there(files, 0x005810B8).findEffects(*file->pool, name))
        file->take(found);
}

// --- a link ---

// 0x004A210C
EffectLink::EffectLink(const EffectLinkArg& arg, Pool40* pool_, EffectUser* user_, sead::Heap* heap)
    : pool(pool_),
      user(user_),
      owner(arg.owner),
      matrix(arg.matrix),
      ownMatrix(arg.matrix),
      position(arg.position),
      scale(arg.scale ? arg.scale : kOnes),
      listCount(arg.lists) {
    if (arg.lists > 0)
        lists = makeArray<EffectLinkList>(arg.lists, 0xC, heap);
}

// 0x004A3968. FIX (A): with no room for a user or a link the original puts null in the list.
EffectLink* makeEffectLink(Pool40& pool, const EffectLinkArg& arg, sead::Heap* heap) {
    if (!heap)
        heap = sead::HeapMgr::getCurrentHeap();   // 0x0010DB90
    EffectUser* user = links::findUser<EffectUser>(pool.users, arg.name, heap);
    if (!user) {
        user = game_new_in<EffectUser>(heap, 4, arg.name, heap, &pool);
        if (!user)
            originalFaults(0x0010F1E4, "no room for an effect link's user: null put in a list");
        pool.users.pushBack(&user->node);
    }
    auto* const link = game_new_in<EffectLink>(heap, 4, arg, &pool, user, heap);
    if (!link)
        originalFaults(0x0010F1E4, "no room for an effect link: null put in a list");
    user->links.pushBack(&link->node);
    return link;
}

// 0x004A1BFC
void EffectLink::setUp(sead::Heap* heap) {
    for (int32_t i = 0; i < listCount; ++i)
        closeList(lists ? &lists[i] : nullptr);
    user->read(pool->files);
    const EffectCalls& calls = *user->file->calls;
    places = makeArray<EffectPlace>(calls.callCount, 8, heap);
    values = makeArray<EffectLinkValue>(calls.valueCount, 0x10, heap);
    findPlaces();
}

// 0x004A1D58
void EffectLink::findPlaces() {
    if (!matrix)
        matrix = links::kIdentity;
    const EffectCalls& calls = *user->file->calls;
    bool needsOwn = false;
    for (int32_t i = 0; i < calls.callCount; ++i) {
        const EffectCall& call = calls.calls[std::size_t(i)];
        const bool named = *call.place != '\0';
        EffectPlace place{matrix, position};
        if (!named) {
            needsOwn |= call.b30 != 0;
        } else if (const float* const found = there(owner, 0x004A1DC8).placeOf(call.place)) {
            place = {found, nullptr};
        } else {
            pool->log(3, user, "bone:%s", call.place);
        }
        there(places, named ? 0x004A1DD8 : 0x004A1E14);
        places[i] = place;
        needsOwn |= call.b32 == 1;
    }
    if (needsOwn && !ownMatrix && !position)
        pool->log(5, user, "%s", "");
    for (int32_t i = 0; i < calls.valueCount; ++i) {
        const char* const name = calls.values[std::size_t(i)].value;
        const bool named = *name != '\0';
        const float* const found = named ? there(owner, 0x004A1EC4).placeOf(name) : nullptr;
        there(values, named ? 0x004A1ED8 : 0x004A1EB8);
        values[i].value = found;
        if (named && !found)
            pool->log(3, user, "bone:%s", name);
    }
}

// 0x004A19EC
void EffectLink::closeList(EffectLinkList* list) {
    for (sead::ListNode* n = playing.front(); n != playing.end();) {
        sead::ListNode* const next = n->next;
        PoolEntry40& entry = *static_cast<sead::TListNode<PoolEntry40>*>(n)->data;
        if (entry.what.list == list) {
            entry.letGo();
            playing.erase(n);
        }
        n = next;
    }
    const EffectValueSlot* const slot = there(list, 0x004A1A7C).slot;
    if (!slot)
        return;
    if (values)
        for (int32_t i = slot->first; i <= slot->last; ++i)
            values[i].played = {};
    list->slot = nullptr;
}

// 0x004A1B00
void EffectLink::reset() {
    for (sead::ListNode* n = playing.front(); n != playing.end(); n = n->next)
        static_cast<sead::TListNode<PoolEntry40>*>(n)->data->letGo();
    playing.clear();
    emptyLists();
}

// 0x004A1AD4 on each of its lists
void EffectLink::emptyLists() {
    for (int32_t i = 0; i < listCount; ++i)
        (&there(lists, 0x004A1AD8))[i].slot = nullptr;
}

// 0x004A1FCC, which runs on into 0x004A3AC4
void EffectLink::letGo() {
    for (sead::ListNode* n = playing.front(); n != playing.end(); n = n->next)
        gEffectLinkParts.endEffect(*static_cast<sead::TListNode<PoolEntry40>*>(n)->data);
    emptyLists();
    for (sead::ListNode* n = playing.front(); n != playing.end(); n = n->next)
        static_cast<sead::TListNode<PoolEntry40>*>(n)->data->link = nullptr;
    playing.clear();
    links::leaveUser<EffectUser>(pool->users, *this);
}

// 0x004A1B9C
EffectPlayed startEffect(EffectLink& link, const char* name) {
    EffectLinkParts::Start what;
    what.group = gEffectLinkParts.findGroup(link.user->file, name);
    return gEffectLinkParts.start(link, what, link.m24, link.m28, link.room);
}

// --- a thing's effects ---

// 0x00352A28
ActorEffects::~ActorEffects() {
    if (!m20)
        return;
    if (there(Object70A500::sInstance, 0x00352A54).m298 == 0) {
        m20->reset();
    } else if (m3A != 0) {
        play("onFinish", 0.0f, kNow);
        gEffectLinkParts.stepEffects(m20);
        if (m24)
            gEffectLinkParts.stepSounds(m24);
    }
    m20->letGo();
    if (m24)
        m24->letGo();
    if (sead::ListImpl* const in = node.list) {
        node.list = nullptr;
        in->erase(&node);
    }
}

// 0x00352600 to 0x0035268C
void ActorEffects::startSounds(const EffectLinkArg& arg, SoundOwner* owner) {
    Object70A500& parts = there(Object70A500::sInstance, 0x00352608);
    SoundLinkArg own(arg.name, owner);
    own.matrix = arg.matrix;
    own.position = arg.position;
    own.lists = arg.lists;
    Pool48& pool = there(parts.pool48, 0x0035262C);
    const LinkFound found = there(pool.files, 0x0058185C).findSounds(arg.name);
    playsSounds = found && word(*found.file, found.at + 0x10, 0x0035263C) != 0;
    if (!playsSounds)
        own.lists = 0;
    m24 = makeSoundLink(pool, own, nullptr);
    m24->user->materials = parts.materialsByNumber;
    m24->user->options = parts.optionsByNumber;
    m24->setUp(nullptr);
}

// 0x003525AC
void ActorEffects::start(const EffectLinkArg& arg, SoundOwner* sounds) {
    if (m20)
        return;
    EffectLinkArg own(arg.name, arg.owner);
    own.matrix = arg.matrix;
    own.position = arg.position;
    own.scale = arg.scale;
    own.lists = 3;
    if (sounds)
        startSounds(own, sounds);
    Object70A500& parts = there(Object70A500::sInstance, 0x00352698);
    Pool40& pool = there(parts.pool40, 0x0035269C);
    const LinkFound found = there(pool.files, 0x005810B8).findEffects(pool, arg.name);
    const uint8_t* const user = found ? at(*found.file, found.at, 0x1C, 0x003526B0) : nullptr;
    if (!m24 && (!user || le32(user + 0xC) == 0)) {
        m20 = nullptr;
        return;
    }
    playsEffects = user && le32(user + 0xC) != 0 && le32(user + 0x10) != 0;
    if (!playsEffects)
        own.lists = 0;
    m20 = makeEffectLink(pool, own, nullptr);
    m20->effects = this;
    m20->user->materials = parts.materials;
    m20->user->options = parts.options;
    m20->user->lights = parts.lights;
    m20->setUp(nullptr);
    m3A = 1;
    parts.list.pushBackMember(&node);
    if (arg.m18 != -1) {
        m20->m28 = arg.m18;
        if (m24)
            m24->m20 = arg.m18;
    }
    if (arg.m1C != -1) {
        m20->m24 = arg.m1C;
        if (m24)
            m24->m1C = arg.m1C;
    }
    if (const Object00709DF8* const world = Object00709DF8::sInstance)
        m20->room = world->room.kind;
    if (m2C)
        m2C->effects = this;
    if (m30)
        m30->effects = this;
    play("onInitialize", 0.0f, kNow);
    if (m30 && m30->now >= 0) {
        const uint32_t now = static_cast<uint32_t>(m30->now);
        play(m30->states[now < m30->count ? now : 0].name, 0.0f, kState);
    }
    if (m2C && m2C->plays0.num > 0) {
        const display::AnimatorPlay& clip = there(m2C->plays0.ptr, 0x00352874);
        play(gEffectLinkParts.clipName(*m2C, clip.m00), clip.m08, kFrom);
    }
}

// 0x0010DBBC
void ActorEffects::play(const sead::SafeString& name, float frame, How how) {
    if (*name.cstr() == '\0')
        return;
    if (m20 && playsEffects)
        gEffectLinkParts.play(m20, name.cstr(), albw_f32_to_s32(frame), how);
    if (m24 && playsSounds)
        gEffectLinkParts.playSounds(m24, name.cstr(), albw_f32_to_s32(frame), how);
}

// 0x003524B0
void ActorEffects::step() {
    if (!m20)
        return;
    if (m2C && m2C->plays0.num > 0)
        logFrame(0, there(m2C->plays0.ptr, 0x003524E4).m08);
    if (model)
        m20->unseen = model->bits.filled == 0 || (model->m168 & 1) == 0;
    gEffectLinkParts.stepEffects(m20);
    if (!m24)
        return;
    const sound::SoundSystem& sounds = there(sound::SoundSystem::sInstance, 0x0035257C);
    if (sounds.m78[1] == 0 && sounds.m78[2] == 0)
        gEffectLinkParts.stepSounds(m24);
}

// 0x0035227C
void ActorEffects::setGround(int32_t kind) {
    if (!m20)
        return;
    m20->m24 = kind;
    if (m24)
        m24->m1C = kind;
}

// 0x003521F0
void ActorEffects::setOption(int32_t option) {
    if (!m20)
        return;
    m20->m28 = option;
    if (m24)
        m24->m20 = option;
}

// 0x00352210
void ActorEffects::logFrame(int32_t line, float frame) {
    const int32_t at = albw_f32_to_s32(frame);
    if (m20 && playsEffects) {   // 0x004A1CC8
        if (!m20->lists || line >= m20->listCount)
            originalFaults(0x004A1CD4, "a link without that list of effects: written past those it has");
        m20->lists[line].frame = at;
    }
    if (m24 && playsSounds) {   // 0x004A66FC
        if (!m24->lists || line >= m24->listCount)
            originalFaults(0x004A6708, "a link without that list of sounds: written past those it has");
        m24->lists[line].m04 = at;
    }
}

}  // namespace albw
