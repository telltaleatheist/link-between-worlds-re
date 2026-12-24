// Our side of links_read.py's operations, run from startup_cli.cpp.
#include "links_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <memory>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "effect_ops.h"
#include "game/common/actors.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/action_scene.h"
#include "game/sound/sound_system.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "platform/ctr/le_bytes.h"
#include "quiet_actor.h"
#include "renew.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::ActorEffects;
using albw::EffectCalls;
using albw::EffectLink;
using albw::EffectUser;
using albw::LinkFile;
using albw::Object70A500;
using albw_ctr::le32;
using albw::SoundCalls;
using albw::SoundLink;
using albw::SoundUser;
using Writer = BlockImage::Writer;

constexpr uint32_t kAt = 0x203E0000, kClips = kAt + 0x1000, kStates = kAt + 0x2000, kTexts = kAt + 0x3000, kNone = 0x007161D8, kNoSounds = 0x00716538;   // links_read.py's
constexpr uint32_t kCounters = kAt + 0x8000, kSets = 0x203B9000, kSetSize = 0x300, kNumber = 0x00714AB0;

std::string gLog;
std::map<std::string, uint32_t> gPlaces;
float gPlaceMemory[16][0x10];
std::map<std::string, uint32_t> gNames;                   // each name's own place, which a user keeps
std::vector<const albw::CommonEffects*> gCommons;         // each one there has been
std::vector<std::unique_ptr<LinkFile>> gFiles;
bool gPlaced = false, gSized = false;                     // 'lncommon' has given it a place, and a size
std::vector<const LinkFile*> gSeen;                       // each file there has been: a user keeps its part when it is let go
albw::PoolCounters gCounters;
bool gReal = false;         // 'lnreal'
std::optional<albw::EffectLinkParts> gPorted;   // the parts as they were before 'lnanswer'
std::vector<uint32_t> gOver;
albw::effect::Slot288 gSets[4];
std::map<const albw::EffectLinkList*, uint32_t> gLists;   // the lists a test has put an entry in
std::vector<const albw::PoolEntry40*> gEffectEntries;     // the entries it has put in one
std::map<const albw::PoolEntry40*, const EffectLink*> gOf;   // whose each entry started was last
std::vector<const albw::PoolEntry48*> gSoundEntries;
uint32_t gJoint = 0xFFFF;
albw::Object00709DF8 gWorld;

struct Thing final : albw::EffectOwner {
    const float* placeOf(const char* name) override {
        gLog += (gLog.empty() ? "?" : " ?") + std::string(name);
        const auto found = gPlaces.find(name);
        return found == gPlaces.end() ? nullptr : gPlaceMemory[found->second];
    }
} gThing;

struct SoundThing final : albw::SoundOwner {
    // never asked: the original's made-up thing has no such virtuals
    albw::sound::Entry109994* takeObject() override { return nullptr; }
    void giveBack(albw::sound::Entry109994*) override {}
    const float* placeOf(const char* name) override {
        const float* const at = gThing.placeOf(name);
        gLog[gLog.rfind('?')] = '!';
        return at;
    }
} gSoundThing;

// The sound archive's answers.
struct Archive final : albw::sound::NotPortedLibrary {
    bool hasArchive(const albw::sound::Part10CAAC&) override { return open; }
    uint32_t itemId(const albw::sound::Part10CAAC&, const char* name) override {
        gLog += (gLog.empty() ? "=" : " =") + std::string(name);
        if (const auto found = numbers.find(name); found != numbers.end())
            return found->second;
        uint32_t n = 0x01000000;
        for (const char* c = name; *c; ++c)
            n = ((n * 31 + uint8_t(*c)) & 0xFFFFFF) | 0x01000000;
        return n;
    }
    // For who asks a sound of the ring: a player the ring takes some of its sounds from, and nothing against it.
    uint32_t soundPlayerId(const albw::sound::Part10CAAC&, uint32_t id) override { return asked("pl", id, 0x04000002); }
    uint32_t soundUserParam(const albw::sound::Part10CAAC&, uint32_t id) override { return asked("up", id, 0); }
    static uint32_t asked(const char* what, uint32_t id, uint32_t answer) {
        char b[16];
        std::snprintf(b, sizeof b, "%s%x", what, unsigned(id));
        gLog += (gLog.empty() ? "" : " ") + std::string(b);
        return answer;
    }
    bool open = false;
    std::map<std::string, uint32_t> numbers;
} gArchive;

// What links_read.py keeps for each ActorEffects.
struct Own {
    ActorEffects* effects = nullptr;
    std::string clip;
    albw::display::AnimatorPlay playing;
    albw::display::ModelAnimator clips;
    ActorEffects::States states;
    std::string names[4];
    ActorEffects::States::State state[4];
};
std::map<uint32_t, Own> gThings;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

void note(const std::string& what) { gLog += (gLog.empty() ? "" : " ") + what; }

uint32_t entryAt(const albw::PoolEntry40* e) {
    const albw::PoolEntry40* const all = Object70A500::sInstance->pool40->entries;
    return a3(all) + 8 + 0x40 * uint32_t(e - all);
}
uint32_t entryAt(const albw::PoolEntry48* e) {
    const albw::PoolEntry48* const all = Object70A500::sInstance->pool48->entries;
    return a3(all) + 8 + 0x48 * uint32_t(e - all);
}

// Where a link's user has its calls and its groups in the file.
uint32_t callsAt(const EffectLink& link, bool groups = false) {
    for (const LinkFile* const file : gSeen)
        for (const auto& [offset, c] : file->users)
            if (&c == link.user->file->calls)
                return a3(file->data) + offset + 0x1C + (groups ? (0x68 + 4 * le32(file->data + offset + 0x18)) * uint32_t(c.callCount) : 0);
    return 1;
}
uint32_t groupsAt(const EffectLink& link) { return callsAt(link, true); }
uint32_t callAt(const EffectLink& link, const albw::EffectCall* call) {
    return call ? callsAt(link) + 0x68 * uint32_t(call - link.user->file->calls->calls.data()) : 0;
}

struct Told final : albw::PoolCounters::Told {
    void added(albw::PoolCounters::Counter& counter) override { gLog += (gLog.empty() ? "told" : " told") + std::to_string(&counter - gCounters.counters); }
} gTold;

const albw::EffectLinkParts kAnswers = {
    [](EffectLink* link, const char* name, int32_t frame, int32_t how) {
        note("10f958," + hex(a3(link)) + "," + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
    },
    [](albw::SoundLink* sound, const char* name, int32_t frame, int32_t how) {
        note("10f9ac," + hex(a3(sound)) + "," + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
    },
    [](const albw::display::ModelAnimator& clips, int32_t) -> const char* {
        note("5229e8");
        for (const auto& [k, t] : gThings)
            if (&t.clips == &clips)
                return t.clip.c_str();
        return nullptr;
    },
    [](albw::EffectUserFile* file, const char* name) -> const albw::EffectCallGroup* {
        note("111008," + hex(a3(file)) + "," + name);
        return !file->calls->groups.empty() && std::string(file->calls->groups[0].name) == name ? file->calls->groups.data() : nullptr;
    },
    [](EffectLink& link, const albw::EffectLinkParts::Start& what, int32_t m24, int32_t m28, int32_t room) {
        note("110df0," + hex(a3(&link)) + "," + hex(what.group ? groupsAt(link) : 0) + "." + hex(what.call != nullptr) + "." + hex(what.value != nullptr) + "." + hex(what.list != nullptr) + "," +
             hex(uint32_t(m24)) + "," + hex(uint32_t(m28)) + "," + hex(uint32_t(room)));
        return albw::EffectPlayed{Object70A500::sInstance->pool40->entries, 0x1234};
    },
    [](EffectLink* link) { note("4a1f20," + hex(a3(link))); },
    [](SoundLink* link) { note("4a6784," + hex(a3(link))); },
    [](albw::PoolEntry40& entry) { note("110848," + hex(entryAt(&entry))); },
    [](albw::effect::Slot288& set) { note("3f7fa0," + hex(kSets + kSetSize * uint32_t(&set - gSets))); },
    [](albw::PoolEntry48& entry, int32_t how) { note("4a6de0," + hex(entryAt(&entry)) + "," + hex(uint32_t(how))); },
    [](albw::display::ModelInstance&, const sead::SafeString& name) {
        note("564a78," + std::string(name.cstr()));
        return gJoint;
    },
    [](albw::PoolEntry40& entry, const albw::EffectCall& call) {
        note("111aa0," + hex(entryAt(&entry)) + "," + hex(callAt(*entry.link, &call)));
        entry.set = &gSets[call.set & 3];
        entry.id = entry.set->generation;
    },
    [](albw::PoolEntry40& entry) -> int32_t {
        note("4a2934," + hex(entryAt(&entry)));
        return std::count(gOver.begin(), gOver.end(), uint32_t(&entry - Object70A500::sInstance->pool40->entries)) != 0;
    },
    [](albw::PoolEntry40& entry) { note("20029c," + hex(entryAt(&entry))); },
    [](albw::PoolEntry40& entry) { note("1ffe2c," + hex(entryAt(&entry))); },
    [](SoundLink& link, const char* name) { note("4a6694," + hex(a3(&link)) + "," + name); },
};

// --- what is compared ---

Writer cleared(BlockImage& img, uint32_t at, uint32_t size) {
    const Writer w = img.at(at);
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
    return w;
}

// A place a link names: one of the test's, the CommonEffects', the identity or the three ones.
uint32_t placeAt(const float* p) {
    if (!p)
        return 0;
    for (uint32_t i = 0; i < 16; ++i)
        if (p == gPlaceMemory[i])
            return kAt + 0x400 + 0x40 * i;
    for (const albw::CommonEffects* c : gCommons) {
        if (p == c->position)
            return a3(c) + 0x44;
        if (p == c->scale)
            return a3(c) + 0x50;
    }
    static const float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};
    return std::memcmp(p, kIdentity, sizeof kIdentity) == 0 ? 0x007A96F0 : p[0] == 1.0f && p[1] == 1.0f && p[2] == 1.0f ? 0x007A9254 : 1;
}

uint32_t effectsAt(const ActorEffects* e) {
    for (const albw::CommonEffects* c : gCommons)
        if (e == &c->effects)
            return a3(c) + 4;
    return a3(e);
}

// A list's node or end, by the objects there are; the list at `at`, its elements' nodes at their starts plus `off`.
template <class T, class At>
void ring(const Writer& w, uint32_t off, const sead::ListNode* n, const sead::ListImpl& list, uint32_t at, At nodeAt) {
    const auto place = [&](const sead::ListNode* p) {
        return !p ? 0 : p == list.end() ? at : nodeAt(static_cast<const sead::TListNode<T>*>(p)->data);
    };
    w.u32(off, place(n->prev));
    w.u32(off + 4, place(n->next));
}

uint32_t effectsNode(const ActorEffects* e) { return effectsAt(e) + 0x10; }

void image(const Writer& w, const ActorEffects& o) {
    const Object70A500& s = *Object70A500::sInstance;
    sound_image::disposer(w, 0x006E34E8, o);
    ring<ActorEffects>(w, 0x10, &o.node, s.list, a3(&s) + 0x3C, effectsNode);
    w.u32(0x18, w.address());
    w.u32(0x1C, o.node.list == &s.list ? a3(&s) + 0x3C : 0);
    w.u32(0x20, a3(o.m20));
    w.u32(0x24, a3(o.m24));
    for (const auto& [k, t] : gThings)
        if (t.effects == &o) {
            w.u32(0x2C, o.m2C == &t.clips ? kClips + 0x200 * k : 0);
            w.u32(0x30, o.m30 == &t.states ? kStates + 0x200 * k : 0);
        }
    w.u32(0x28, o.model ? kAt + 0x8F00 : 0);
    w.u16(0x34, o.m34);
    w.u16(0x36, o.m36);
    w.u16(0x38, o.m38);
    const uint8_t bytes[] = {o.m3A, o.playsEffects, o.playsSounds, o.m3D};
    w.bytes(0x3A, bytes, 4);
}

// The part of the file `calls` were read from, with what the original writes over it; its 3DS address.
uint32_t image(BlockImage& img, const EffectCalls& calls) {
    if (&calls == &albw::EffectUserFile::kNone)
        return kNone;
    for (const LinkFile* const file : gSeen) {
        for (const auto& [offset, c] : file->users) {
            if (&c != &calls)
                continue;
            const uint8_t* const h = file->data + offset;
            const uint32_t at = a3(file->data) + offset;
            if (le32(h) != 9)
                return at;
            const Writer w = img.at(at);
            w.bytes(0, h, le32(h + 0x14));
            const auto text = [&](const char* s) { return a3(file->data) + uint32_t(static_cast<const uint8_t*>(static_cast<const void*>(s)) - file->data); };
            uint32_t p = 0x1C;
            const uint32_t groups = p + 0x68 * le32(h + 4) + 4 * le32(h + 4) * le32(h + 0x18);
            for (const albw::EffectCall& call : c.calls) {
                if (call.group)
                    w.u32(p + 4, at + groups + 0x14 * uint32_t(call.group - c.groups.data()));
                w.u32(p + 0xC, uint32_t(call.material));
                w.u32(p + 0x14, uint32_t(call.option));
                w.u32(p + 0x1C, uint32_t(call.light));
                w.u16(p + 0x24, uint16_t(call.resource));
                w.u16(p + 0x26, call.set);
                w.u8(p + 0x33, call.pauseGroup);
                w.u8(p + 0x34, call.endless);
                p += 0x68;
            }
            p = groups;
            for (const albw::EffectCallGroup& group : c.groups) {
                w.u32(p + 4, text(group.name));
                w.u32(p + 8, group.m08);
                w.u8(p + 0xC, group.endless);
                p += 0x14;
            }
            for (const albw::EffectValue& value : c.values) {
                if (*value.slot)
                    w.u32(p + 0xC, text(value.slot));
                p += 0x3C;
            }
            for (const albw::EffectValueSlot& slot : c.slots) {
                w.u32(p + 4, text(slot.name));
                p += 0xC;
            }
            return at;
        }
    }
    return 1;   // no file's
}

uint32_t entryOf40(const albw::PoolEntry40* e) { return entryAt(e); }
uint32_t entryOf48(const albw::PoolEntry48* e) { return entryAt(e); }

// A slot of a link's user, in the file.
uint32_t slotAt(const EffectLink& link, const albw::EffectValueSlot* slot) {
    if (!slot)
        return 0;
    const EffectCalls& c = *link.user->file->calls;
    return groupsAt(link) + 0x14 * uint32_t(c.groupCount) + 0x3C * uint32_t(c.valueCount) + 0xC * uint32_t(slot - c.slots.data());
}

void image(BlockImage& img, const EffectLink& o, const EffectUser& user, int32_t calls, int32_t values) {
    const Writer w = cleared(img, a3(&o), 0x5C);
    ring<EffectLink>(w, 0, &o.node, user.links, a3(&user) + 0x10, a3);
    w.u32(8, a3(o.pool));
    w.u32(0xC, a3(o.user));
    w.u32(0x10, o.owner == &gThing ? kAt : 1);
    for (const albw::CommonEffects* c : gCommons)
        if (o.owner == c)
            w.u32(0x10, a3(c));
    w.u32(0x14, placeAt(o.matrix));
    w.u32(0x18, placeAt(o.ownMatrix));
    w.u32(0x1C, placeAt(o.position));
    w.u32(0x20, placeAt(o.scale));
    w.u32(0x24, uint32_t(o.m24));
    w.u32(0x28, uint32_t(o.m28));
    w.u32(0x2C, uint32_t(o.room));
    w.u32(0x30, effectsAt(o.effects));
    w.u8(0x34, o.m34);
    w.u32(0x38, a3(o.lists));
    w.u32(0x3C, uint32_t(o.listCount));
    w.u8(0x42, o.unseen);
    ring<albw::PoolEntry40>(w, 0x44, &o.playing.startEnd, o.playing, w.address() + 0x44, entryOf40);
    w.u32(0x4C, uint32_t(o.playing.count));
    w.u32(0x50, uint32_t(o.m50));
    w.u32(0x54, a3(o.places));
    w.u32(0x58, a3(o.values));
    if (o.lists && o.listCount > 0) {
        const Writer l = cleared(img, a3(o.lists), 0xC * uint32_t(o.listCount));
        for (int32_t i = 0; i < o.listCount; ++i) {
            l.u32(0xC * uint32_t(i), slotAt(o, o.lists[i].slot));
            if (!gReal)
                continue;
            l.u32(0xC * uint32_t(i) + 4, uint32_t(o.lists[i].frame));
            l.u32(0xC * uint32_t(i) + 8, uint32_t(o.lists[i].last));
        }
    }
    if (o.places && calls > 0) {
        const Writer p = cleared(img, a3(o.places), 8 * uint32_t(calls));
        for (int32_t i = 0; i < calls; ++i) {
            p.u32(8 * uint32_t(i), placeAt(o.places[i].matrix));
            p.u32(8 * uint32_t(i) + 4, placeAt(o.places[i].position));
        }
    }
    if (o.values && values > 0) {
        const Writer p = cleared(img, a3(o.values), 0x10 * uint32_t(values));
        for (int32_t i = 0; i < values; ++i) {
            p.u32(0x10 * uint32_t(i), placeAt(o.values[i].value));
            p.u32(0x10 * uint32_t(i) + 4, o.values[i].played.entry ? entryAt(o.values[i].played.entry) : 0);
            p.u32(0x10 * uint32_t(i) + 8, o.values[i].played.id);
            p.u8(0x10 * uint32_t(i) + 0xC, o.values[i].started);
        }
    }
}

void image(BlockImage& img, const EffectUser& o, const albw::Pool40& pool) {
    const Writer w = cleared(img, a3(&o), 0x34);
    ring<EffectUser>(w, 0, &o.node, pool.users, a3(&pool) + 4, a3);
    w.u32(8, 0);
    const auto own = gNames.find(o.name);
    w.u32(8, own != gNames.end() && own->first.c_str() == o.name ? kTexts + 0x20 * own->second : a3(o.name) ? a3(o.name) : 0x00694FAC);
    w.u32(0xC, a3(o.file));
    const auto linkAt = [&](const sead::ListNode* n) {
        return n == o.links.end() ? w.address() + 0x10 : a3(static_cast<const sead::TListNode<EffectLink>*>(n)->data);
    };
    w.u32(0x10, linkAt(o.links.startEnd.prev));
    w.u32(0x14, linkAt(o.links.startEnd.next));
    w.u32(0x18, uint32_t(o.links.count));
    w.u32(0x1C, uint32_t(o.m1C));
    w.u32(0x20, a3(o.materials));
    w.u32(0x24, a3(o.options));
    w.u32(0x28, a3(o.lights));
    w.u32(0x2C, o.heap->objectAddress3ds);
    w.u32(0x30, o.m30);
    int32_t calls = 0, values = 0;
    if (o.file) {
        const Writer f = cleared(img, a3(o.file), 0x28);
        const uint32_t at = image(img, *o.file->calls), taken = image(img, *o.file->taken);
        f.u32(0, at);
        f.u32(4, taken);
        if (at != kNone) {
            const EffectCalls& c = *o.file->calls;
            calls = c.callCount;
            values = c.valueCount;
            const uint8_t* h = nullptr;
            for (const LinkFile* const file : gSeen)
                if (file->users.count(at - a3(file->data)))
                    h = file->data + (at - a3(file->data));
            if (!h)
                return;
            const uint32_t words = at + 0x1C + 0x68 * uint32_t(calls), groups = words + 4 * uint32_t(calls) * le32(h + 0x18);
            const uint32_t given[] = {at + 0x1C, words, groups + 0x14 * uint32_t(c.groupCount), groups,
                                      groups + 0x14 * uint32_t(c.groupCount) + 0x3C * uint32_t(values), at + le32(h + 0x14)};
            for (uint32_t i = 0; i < 6; ++i)
                f.u32(8 + 4 * i, given[i]);
        }
        f.u32(0x20, o.file->user == &o ? w.address() : 0);
        f.u32(0x24, a3(o.file->pool));
    }
    for (const sead::ListNode* n = o.links.front(); n != o.links.end(); n = n->next)
        image(img, *static_cast<const sead::TListNode<EffectLink>*>(n)->data, o, calls, values);
}

// A sounds' user's part of the file, with what the original writes over it; its 3DS address.
uint32_t image(BlockImage& img, const SoundCalls& calls, uint32_t (&tables)[6]) {
    if (&calls == &albw::SoundUserFile::kNone)
        return kNoSounds;
    for (const LinkFile* const file : gSeen) {
        for (const auto& [offset, c] : file->soundUsers) {
            if (&c != &calls)
                continue;
            const uint8_t* const h = file->data + offset;
            const uint32_t base = a3(file->data), at = base + offset;
            const auto n = [](int32_t count) { return uint32_t(std::max(count, 0)); };
            const uint32_t groups = 0x3C, slots = groups + 0xC * n(c.groupCount), sounds = slots + 0xC * n(c.slotCount),
                           made = sounds + 0x44 * n(c.callCount), end = made + 0x3C * n(c.slotCallCount);
            const Writer w = img.at(at);
            w.bytes(0, h, std::max(end, sounds + 0x44 * uint32_t(c.calls.size())));
            const auto text = [&](const char* s) { return base + uint32_t(static_cast<const uint8_t*>(static_cast<const void*>(s)) - file->data); };
            const uint32_t names = base + 0x10 + 4 * le32(file->data + 0xC);
            w.u32(0x1C, names);
            const uint32_t given[] = {at + 0x20, at + groups, at + groups + 0xC * uint32_t(c.groupCount), 0, 0, 0};
            std::copy_n(given, 6, tables);
            tables[3] = tables[2] + 0xC * uint32_t(c.slotCount);
            tables[4] = tables[3] + 0x44 * uint32_t(c.callCount);
            tables[5] = tables[4] + 0x3C * uint32_t(c.slotCallCount);
            if (le32(file->data + (tables[5] - base)) == 0)
                tables[5] = names;
            uint32_t p = groups;
            for (const albw::SoundCallGroup& one : c.groups) {
                w.u32(p + 4, text(one.name));
                p += 0xC;
            }
            p = slots;
            for (const albw::SoundSlot& one : c.slots) {
                w.u32(p + 4, text(one.name));
                p += 0xC;
            }
            p = sounds;
            for (const albw::SoundCall& one : c.calls) {
                if (one.group)
                    w.u32(p + 4, at + groups + 0xC * uint32_t(one.group - c.groups.data()));
                w.u32(p + 0xC, uint32_t(one.material));
                w.u32(p + 0x14, uint32_t(one.option));
                w.u32(p + 0x1C, one.sound);
                p += 0x44;
            }
            p = made;
            for (const albw::SoundSlotCall& one : c.slotCalls) {
                if (one.slot) {
                    w.u32(p + 4, at + slots + 0xC * uint32_t(one.slot - c.slots.data()));
                    w.u32(p + 0xC, at + groups + 0xC * one.called);
                }
                w.u32(p + 8, one.called);
                p += 0x3C;
            }
            return at;
        }
    }
    return 1;   // no file's
}

void image(BlockImage& img, const SoundLink& o, const SoundUser& user) {
    const Writer w = cleared(img, a3(&o), 0x4C);
    ring<SoundLink>(w, 0, &o.node, user.links, a3(&user) + 0x10, a3);
    w.u32(8, a3(o.pool));
    w.u32(0xC, a3(o.user));
    w.u32(0x10, o.owner == &gSoundThing ? kAt + 0x20 : 1);
    w.u32(0x14, placeAt(o.matrix));
    w.u32(0x18, placeAt(o.position));
    w.u32(0x1C, uint32_t(o.m1C));
    w.u32(0x20, uint32_t(o.m20));
    w.u32(0x24, a3(o.lists));
    w.u32(0x28, uint32_t(o.listCount));
    w.u32(0x2C, a3(o.places));
    w.u32(0x30, uint32_t(o.placeCount));
    w.u32(0x34, a3(o.played));
    w.u8(0x38, o.b38);
    ring<albw::PoolEntry48>(w, 0x3C, &o.playing.startEnd, o.playing, w.address() + 0x3C, entryOf48);
    w.u32(0x44, uint32_t(o.playing.count));
    w.u32(0x48, uint32_t(o.m48));
    if (o.lists && o.listCount > 0) {
        const Writer l = cleared(img, a3(o.lists), 0xC * uint32_t(o.listCount));
        for (int32_t i = 0; i < o.listCount; ++i) {
            l.u32(0xC * uint32_t(i), o.lists[i].m00 ? 1u : 0u);   // no list is going
            l.u32(0xC * uint32_t(i) + 4, uint32_t(o.lists[i].m04));
            l.u32(0xC * uint32_t(i) + 8, uint32_t(o.lists[i].m08));
        }
    }
    if (o.places) {
        const Writer p = cleared(img, a3(o.places), 8 * uint32_t(o.placeCount));
        // a sound two groups have counts twice and fills one place: what is past the filled ones is as the heap's memory was
        int32_t filled = 0;
        for (int32_t i = 0; i < user.file->calls->callCount; ++i)
            filled += user.file->placeOf(i) != nullptr;
        for (int32_t i = 0; i < std::min(filled, o.placeCount); ++i) {
            p.u32(8 * uint32_t(i), uint32_t(o.places[i].call));
            p.u32(8 * uint32_t(i) + 4, placeAt(o.places[i].place));
        }
    }
    if (o.played && user.file && user.file->calls->slotCallCount > 0)
        img.at(a3(o.played)).bytes(0, o.played, uint32_t(user.file->calls->slotCallCount));
}

void image(BlockImage& img, const SoundUser& o, const albw::Pool48& pool) {
    const Writer w = cleared(img, a3(&o), 0x2C);
    ring<SoundUser>(w, 0, &o.node, pool.list, a3(&pool) + 4, a3);
    const auto own = gNames.find(o.name);
    w.u32(8, own != gNames.end() && own->first.c_str() == o.name ? kTexts + 0x20 * own->second : a3(o.name));
    w.u32(0xC, a3(o.file));
    const auto linkAt = [&](const sead::ListNode* n) {
        return n == o.links.end() ? w.address() + 0x10 : a3(static_cast<const sead::TListNode<SoundLink>*>(n)->data);
    };
    w.u32(0x10, linkAt(o.links.startEnd.prev));
    w.u32(0x14, linkAt(o.links.startEnd.next));
    w.u32(0x18, uint32_t(o.links.count));
    w.u32(0x1C, uint32_t(o.m1C));
    w.u32(0x20, a3(o.materials));
    w.u32(0x24, a3(o.options));
    w.u32(0x28, o.heap->objectAddress3ds);
    if (o.file) {
        const Writer f = cleared(img, a3(o.file), 0x24);
        uint32_t tables[6] = {};
        f.u32(0, image(img, *o.file->calls, tables));
        for (uint32_t i = 0; i < 6; ++i)
            f.u32(4 + 4 * i, tables[i]);
        f.u32(0x1C, o.file->user == &o ? w.address() : 0);
        f.u32(0x20, a3(o.file->pool));
    }
    for (const sead::ListNode* n = o.links.front(); n != o.links.end(); n = n->next)
        image(img, *static_cast<const sead::TListNode<SoundLink>*>(n)->data, o);
}

template <class T, class F>
void each(const sead::ListImpl& list, F f) {
    for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next)
        f(*static_cast<const sead::TListNode<T>*>(n)->data);
}

// The entries a test has put in a link: each one's place among what the link has going, wherever that is.
void entries(BlockImage& img, const Object70A500& s) {
    std::map<const sead::ListNode*, uint32_t> at{{nullptr, 0}};
    for (const sead::ListNode* n = s.pool40->users.front(); n != s.pool40->users.end(); n = n->next)
        each<EffectLink>(static_cast<const sead::TListNode<EffectUser>*>(n)->data->links,
                         [&](const EffectLink& link) { at[link.playing.end()] = a3(&link) + 0x44; });
    for (const sead::ListNode* n = s.pool48->list.front(); n != s.pool48->list.end(); n = n->next)
        each<SoundLink>(static_cast<const sead::TListNode<SoundUser>*>(n)->data->links,
                        [&](const SoundLink& link) { at[link.playing.end()] = a3(&link) + 0x3C; });
    for (const albw::PoolEntry40* e : gEffectEntries)
        at[&e->node] = entryAt(e);
    for (const albw::PoolEntry48* e : gSoundEntries)
        at[&e->node] = entryAt(e);
    for (const albw::PoolEntry40* e : gEffectEntries) {
        const Writer w = cleared(img, entryAt(e), 0x40);
        w.u32(0, at.at(e->node.prev));
        w.u32(4, at.at(e->node.next));
        if (gReal && e->link)
            gOf[e] = e->link;
        if (const auto of = gOf.find(e); of != gOf.end()) {   // started: with what, as it still is when it is nobody's again
            const EffectLink& link = *of->second;
            const EffectCalls& c = *link.user->file->calls;
            w.u32(8, e->what.group ? groupsAt(link) + 0x14 * uint32_t(e->what.group - c.groups.data()) : 0);
            w.u32(0xC, callAt(link, e->what.call));
            w.u32(0x10, e->what.value ? groupsAt(link) + 0x14 * uint32_t(c.groupCount) + 0x3C * uint32_t(e->what.value - c.values.data()) : 0);
            if (e->what.list)
                gLists[e->what.list] = a3(link.lists) + 0xC * uint32_t(e->what.list - link.lists);
        }
        w.u32(0x14, e->what.list ? gLists.at(e->what.list) : 0);
        w.u32(0x18, a3(e->link));
        w.u32(0x1C, e->number);
        w.u32(0x20, e->set ? kSets + kSetSize * uint32_t(e->set - gSets) : 0);
        w.u32(0x24, e->set ? uint32_t(e->id) : 0);
        for (uint32_t i = 0; i < 4; ++i)
            w.f32(0x28 + 4 * i, e->m28[i]);
        w.u32(0x38, e->m38);
        w.u32(0x3C, e->m3C);
    }
    for (const albw::PoolEntry48* e : gSoundEntries) {
        const Writer w = cleared(img, entryAt(e), 0x48);
        w.u32(0, at.at(e->node.prev));
        w.u32(4, at.at(e->node.next));
        w.u32(0x14, e->start.m0C);
    }
}

void files(BlockImage& img, const albw::LinkFiles* f) {
    if (!f)
        return;
    const Writer w = img.at(a3(f->files));
    for (int32_t i = 0; i < 16; ++i)
        w.u32(4 * uint32_t(i), f->files[i] ? a3(f->files[i]->data) : 0);
}

}  // namespace

void linksImage(BlockImage& img) {
    const Object70A500* const s = Object70A500::sInstance;
    if (!s)
        return;
    if (!s->common)   // let go of, with the world
        gCommons.clear();
    if (s->common && std::find(gCommons.begin(), gCommons.end(), s->common) == gCommons.end())
        gCommons.push_back(s->common);
    const uint32_t me = a3(s);
    const Writer w = img.at(me + 0x10);
    const void* const words[] = {s->pool40, s->groups, s->materials, s->options, s->lights, s->m24};
    for (uint32_t i = 0; i < 6; ++i)
        w.u32(4 * i, a3(words[i]));
    w.u32(0x18, 0x006E36FC);
    w.u32(0x1C, a3(s->common));
    w.u32(0x20, a3(s->pool48));
    w.u32(0x24, a3(s->materialsByNumber));
    w.u32(0x28, a3(s->optionsByNumber));
    ring<ActorEffects>(w, 0x2C, &s->list.startEnd, s->list, me + 0x3C, effectsNode);
    w.u32(0x34, uint32_t(s->list.count));
    const albw::Pool40* const pool = s->pool40;
    for (const albw::LinkFiles* const all : {pool ? pool->files : nullptr, s->pool48 ? s->pool48->files : nullptr})
        for (int32_t i = 0; all && all->files && i < 16; ++i)
            if (const LinkFile* const file = all->files[i]; file && std::find(gSeen.begin(), gSeen.end(), file) == gSeen.end())
                gSeen.push_back(file);
    if (pool) {
        const Writer p = cleared(img, a3(pool), 0x40);
        p.u32(0, 0x006F7E40);
        ring<EffectUser>(p, 4, &pool->users.startEnd, pool->users, p.address() + 4, a3);
        p.u32(0xC, uint32_t(pool->users.count));
        p.u32(0x10, uint32_t(pool->m10));
        p.u32(0x14, pool->entries ? a3(pool->entries) + 8 : 0);
        p.u32(0x18, uint32_t(pool->count));
        p.u32(0x1C, uint32_t(pool->next));
        p.u32(0x20, a3(pool->system));
        p.u32(0x24, pool->counters ? kCounters : 0);
        p.u32(0x28, a3(pool->groups));
        p.u32(0x2C, a3(pool->files));
        p.u32(0x30, pool->m30);
        p.u32(0x38, a3(pool->m38));
        p.u8(0x3C, pool->m3C);
        files(img, pool->files);
    }
    if (const albw::Pool48* const second = s->pool48) {
        const Writer p = cleared(img, a3(second), 0x28);
        p.u32(0, 0x006F7FE4);
        ring<SoundUser>(p, 4, &second->list.startEnd, second->list, p.address() + 4, a3);
        p.u32(0xC, uint32_t(second->list.count));
        p.u32(0x10, second->m10);
        p.u32(0x14, second->entries ? a3(second->entries) + 8 : 0);
        p.u32(0x18, uint32_t(second->count));
        p.u32(0x1C, second->m1C);
        p.u32(0x20, a3(second->files));
        p.u32(0x24, second->m24 ? 1u : 0u);
        files(img, second->files);
    }
    for (const albw::CommonEffects* c : gCommons) {
        const Writer p = cleared(img, a3(c), 0x5C);
        p.u32(0, 0x006F8080);
        image(p.sub(4), c->effects);
        for (uint32_t i = 0; i < 3; ++i) {   // each as the heap's memory was until it is given
            p.f32(0x44 + 4 * i, gPlaced && c == s->common ? c->position[i] : 0.0f);
            p.f32(0x50 + 4 * i, gSized && c == s->common ? c->scale[i] : 0.0f);
        }
    }
    for (const auto& [k, t] : gThings) {
        image(cleared(img, a3(t.effects), 0x40), *t.effects);
        img.at(kClips + 0x200 * k + 0xA4).u32(0, effectsAt(t.clips.effects));
        img.at(kStates + 0x200 * k + 0x10).u32(0, effectsAt(t.states.effects));
    }
    if (pool)
        for (const sead::ListNode* n = pool->users.front(); n != pool->users.end(); n = n->next)
            image(img, *static_cast<const sead::TListNode<EffectUser>*>(n)->data, *pool);
    if (const albw::Pool48* const second = s->pool48)
        for (const sead::ListNode* n = second->list.front(); n != second->list.end(); n = n->next)
            image(img, *static_cast<const sead::TListNode<SoundUser>*>(n)->data, *second);
    if (gReal && pool) {
        for (int32_t i = 0; pool->entries && i < 0x12C; ++i)
            if (const albw::PoolEntry40* const e = &pool->entries[i]; e->link && std::find(gEffectEntries.begin(), gEffectEntries.end(), e) == gEffectEntries.end())
                gEffectEntries.push_back(e);
        img.at(kNumber).u32(0, albw::gEffectNumber);
        for (uint32_t i = 0; i < 4; ++i) {
            const uint32_t at = kSets + kSetSize * i;
            const Writer one = cleared(img, at, 0x10), more = cleared(img, at + 0x19C, 0x84);
            const albw::effect::Slot288& set = gSets[i];
            for (uint32_t k = 0; k < 12; ++k) {
                more.f32(4 * k, set.matrixScaled[k]);
                more.f32(0x30 + 4 * k, set.matrix[k]);
            }
            for (uint32_t k = 0; k < 3; ++k)
                more.f32(0x60 + 4 * k, set.axisLength[k]);
            for (uint32_t k = 0; k < 2; ++k) {
                more.f32(0x6C + 4 * k, set.ownScale[k]);
                more.f32(0x7C + 4 * k, set.m218[k]);
            }
            one.u32(4, uint32_t(gSets[i].liveEmitters));
            one.u32(0xC, uint32_t(gSets[i].generation));
            img.at(at + 0x280).u8(0, set.fades);
        }
    }
    if (!gEffectEntries.empty() || !gSoundEntries.empty())
        entries(img, *s);
    if (pool && pool->counters) {
        const Writer all = cleared(img, kCounters, 0x3C0);
        for (uint32_t i = 0; i < 6; ++i) {
            const albw::PoolCounters::Counter& c = gCounters.counters[i];
            const Writer one = all.sub(0xA0 * i);
            one.u8(0, c.running);
            const std::pair<uint32_t, const sead::FixedSafeString<0x40>&> texts[] = {{4, c.name}, {0x50, c.text}};
            for (const auto& [off, text] : texts) {
                one.u32(off, 0x006F5BF8);
                one.u32(off + 4, one.address() + off + 0xC);
                one.u32(off + 8, 0x40);
                one.bytes(off + 0xC, text.buffer, 0x40);
            }
            one.u32(0x9C, uint32_t(c.count));
        }
    }
}

std::string& linksLog() { return gLog; }
albw::effect::Slot288& linksSet(uint32_t i) { return gSets[i]; }

bool linksOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "ln") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    if (op == "lnasked") {
        answer = gLog.empty() ? "-" : gLog;
        gLog.clear();
        return true;
    }
    gLog.clear();
    answer = "-";
    Object70A500* const s = Object70A500::sInstance;
    albw::Pool40* const pool = s ? s->pool40 : nullptr;
    const auto shown = [&] {
        BlockImage img;
        linksImage(img);
        std::ostringstream out;
        img.print(out);
        blocks = out.str();
        answer += ";" + gLog;
        heaps.push_back(courseHeap());
    };
    // A name that outlives the operation, as the original's scratch text does: a user keeps it.
    const auto named = [&](const std::string& name) -> const char* {
        if (name[0] == '#') {
            const uint8_t* const d = pool->files->files[0]->data;
            const uint32_t i = uint32_t(std::stoul(name.substr(1), nullptr, 16));
            return static_cast<const char*>(static_cast<const void*>(d + le32(d + 0xC) + le32(d + 0x14 + 8 * i)));
        }
        if (name[0] == '$') {
            const uint8_t* const d = s->pool48->files->files[0]->data;
            const uint32_t i = uint32_t(std::stoul(name.substr(1), nullptr, 16));
            return static_cast<const char*>(static_cast<const void*>(d + 0x10 + 4 * le32(d + 0xC) + le32(d + le32(d + 0x10 + 4 * i) + 8)));
        }
        return gNames.try_emplace(name, uint32_t(gNames.size())).first->first.c_str();
    };

    if (op == "lnread") {
        const std::string how = w.empty() ? "" : w[0];
        if (how == "pool1")
            s->pool40 = nullptr;
        else if (how == "pool2")
            s->pool48 = nullptr;
        else if (how == "room1")
            pool->files = nullptr;
        else if (how == "room2")
            s->pool48->files = nullptr;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            Object70A500::readLinks(how == "none" ? nullptr : s);
        }
        shown();
    } else if (op == "lnwhole") {
        shown();
        heaps.clear();
    } else if (op == "lnsys") {
        pool->system = x(0) ? effectSystem() : nullptr;
        if (x(0) == 2)
            effectSystem()->resources[1]->sets = nullptr;
        if (x(0) == 3)
            effectSystem()->words = -8;
    } else if (op == "lnlist") {
        albw::NameList*& list = w[0] == "m" ? s->materials : w[0] == "o" ? s->options : w[0] == "l" ? s->lights : w[0] == "M" ? s->materialsByNumber : w[0] == "O" ? s->optionsByNumber : s->groups;
        if (w.size() > 1)
            list->count = int32_t(x(1));
        else
            list = nullptr;
        if (w[0] == "g" && !list)
            pool->groups = nullptr;
    } else if (op == "lncount") {
        pool->counters = &gCounters;
        gCounters.held = x(0) ? &gTold : nullptr;
        for (size_t i = 0; i < 6; ++i) {
            const bool given = w.size() > 2 * i + 2;
            albw::PoolCounters::Counter& c = gCounters.counters[i];
            c.running = given ? uint8_t(x(2 * i + 1)) : 0;
            c.count = int32_t(i) + 7;
            std::memset(c.name.buffer, 0, sizeof c.name.buffer);
            std::memset(c.text.buffer, 0, sizeof c.text.buffer);
            c.name.copy(sead::SafeString(given ? w[2 * i + 2].c_str() : ""));
        }
    } else if (op == "lnaudio") {
        static albw::sound::AudioMgr manager;
        static albw::sound::Part10B64C player(0x203E8900);
        static albw::sound::Part10CAAC data;
        albw::sound::AudioMgr::sInstance = w[0] == "no" ? nullptr : &manager;
        manager.player = w[0] == "noplayer" ? nullptr : &player;
        player.part140 = w[0] == "nodata" ? nullptr : &data;
        gArchive.open = w[0] != "none";
        gArchive.numbers.clear();
        for (size_t i = 1; i + 1 < w.size(); i += 2)
            gArchive.numbers[w[i]] = x(i + 1);
        albw::sound::setSoundLibrary(&gArchive);
    } else if (op == "lnslink") {
        albw::SoundLinkArg a(named(w[0]), &gSoundThing);
        a.lists = int32_t(x(2));
        a.b14 = uint8_t(x(3));
        for (size_t i = 4; i + 1 < w.size(); i += 2)
            (w[i] == "m" ? a.matrix : a.position) = gPlaceMemory[x(i + 1)];
        sead::ScopedCurrentHeapSetter current(courseHeap());
        answer = hex(a3(albw::makeSoundLink(*s->pool48, a, x(1) ? courseHeap() : nullptr)));
        shown();
    } else if (op == "lnemit") {
        albw::effect::Slot288& set = gSets[x(0)];
        set.generation = int32_t(x(1));
        set.liveEmitters = int32_t(x(2));
        set.fades = 0;
        std::fill_n(set.matrixScaled, 12, 0.0f);
        std::fill_n(set.matrix, 12, 0.0f);
        std::fill_n(set.axisLength, 3, 0.0f);
        for (size_t k = 0; k < 2; ++k) {
            set.ownScale[k] = albw_f32_from_bits(w.size() > 3 ? x(3 + k) : 0);
            set.m218[k] = 0.0f;
        }
    } else if (op == "lnreal") {
        gReal = true;
        albw::EffectLinkParts parts = gPorted.value_or(albw::gEffectLinkParts);   // all that is ported as it is
        parts.playSounds = kAnswers.playSounds;
        parts.clipName = kAnswers.clipName;
        parts.stepSounds = kAnswers.stepSounds;
        parts.endSet = kAnswers.endSet;
        parts.stopSound = kAnswers.stopSound;
        parts.startEmitters = kAnswers.startEmitters;
        parts.stepEffect = kAnswers.stepEffect;
        parts.soundOf = kAnswers.soundOf;
        albw::gEffectLinkParts = parts;
    } else if (op == "lnover") {
        gOver.clear();
        for (size_t i = 0; i < w.size(); ++i)
            gOver.push_back(x(i));
    } else if (op == "lnnumber") {
        albw::gEffectNumber = x(0);
    } else if (op == "lnpool") {
        if (w[0] == "t") {
            pool->m38 = nullptr;
        } else if (w[0] == "x") {
            pool->entries = nullptr;
        } else {
            pool->count = int32_t(x(0));
            pool->next = int32_t(x(1));
        }
    } else if (op == "lndone") {
        albw::gEffectLinkParts.endEffect(pool->entries[x(0)]);
        shown();
    } else if (op == "lnfade") {
        const albw::EffectPlayed played{w[0] == "n" ? nullptr : &pool->entries[x(0)], x(1)};
        played.fadeOut();
        shown();
    } else if (op == "lnoption") {
        gThings.at(x(0)).effects->setOption(int32_t(x(1)));
        shown();
    } else if (op == "lnmove") {
        const float place[3] = {albw_f32_from_bits(x(1)), albw_f32_from_bits(x(2)), albw_f32_from_bits(x(3))};
        if (w.size() > 4)
            pool->entries[x(0)].m3C = x(4);
        pool->entries[x(0)].putAt(place);
        shown();
    } else if (op == "lnbare") {
        if (w[0] == "c")
            s->common = nullptr;
        else
            s->common->effects.m20 = nullptr;
    } else if (op == "lncommon") {
        float given[2][3];
        Object70A500::CommonArg arg;
        arg.name = sead::SafeString(w[0] == "-" ? "" : w[0].c_str());
        arg.ground = int32_t(x(1));
        arg.option = int32_t(x(2));
        for (size_t i = 3; i < w.size(); i += 4) {
            float (&v)[3] = given[w[i] == "s"];
            for (size_t k = 0; k < 3; ++k)
                v[k] = albw_f32_from_bits(x(i + 1 + k));
            (w[i] == "s" ? arg.scale : arg.position) = v;
        }
        Object70A500::sInstance->startCommon(arg);
        gSized = gSized || w[0] != "-";
        gPlaced = gPlaced || (w[0] != "-" && arg.position);
        shown();
    } else if (op == "lnstep") {
        albw::gEffectLinkParts.stepEffects(gThings.at(x(0)).effects->m20);
        shown();
    } else if (op == "lngo") {
        gThings.at(x(0)).effects->step();
        shown();
    } else if (op == "lnseen") {
        alignas(albw::display::ModelInstance) static unsigned char bytes[sizeof(albw::display::ModelInstance)];
        auto* const model = reinterpret_cast<albw::display::ModelInstance*>(bytes);
        gThings.at(x(0)).effects->model = w[1] == "n" ? nullptr : model;
        if (w[1] != "n") {
            model->bits.filled = uint8_t(x(1));
            model->m168 = uint8_t(x(2));
        }
    } else if (op == "lnpause") {
        if (w[0] == "none") {
            albw::sound::SoundSystem::sInstance = nullptr;
        } else {
            albw::sound::SoundSystem::sInstance->m78[1] = uint8_t(x(0));
            albw::sound::SoundSystem::sInstance->m78[2] = uint8_t(x(1));
        }
    } else if (op == "lnat") {
        gThings.at(x(0)).effects->m20->lists[x(1)].frame = int32_t(x(2));
    } else if (op == "lnunseen") {
        gThings.at(x(0)).effects->m20->unseen = uint8_t(x(1));
    } else if (op == "lnwhere") {
        EffectLink& link = *gThings.at(x(0)).effects->m20;
        link.m24 = int32_t(x(1));
        link.m28 = int32_t(x(2));
        link.room = int32_t(x(3));
    } else if (op == "lnkinds") {
        gThings.at(x(0)).effects->m20->user->m30 = x(1);
    } else if (op == "lnby") {
        gThings.at(x(0)).effects->m20->effects = nullptr;
    } else if (op == "lnrun") {
        if (w[0] == "none")
            Object70A500::sInstance = nullptr;
        else
            s->m298 = uint8_t(x(0));
    } else if (op == "lnjoint") {
        static auto* const actor = new albw::Actor006F64F4;   // never ended: its model is no whole one
        alignas(albw::display::ModelInstance) static unsigned char bytes[sizeof(albw::display::ModelInstance)];
        static float matrices[8][12];
        static albw::display::BchSkeleton skeleton;
        auto* const model = reinterpret_cast<albw::display::ModelInstance*>(bytes);
        actor->effects.model = w[0] == "none" ? nullptr : model;
        model->skinned = w[0] == "skin" || w[0] == "bare";
        model->skeleton = w[0] == "bare" ? nullptr : &skeleton;
        skeleton.inverses = matrices;
        gJoint = w.size() > 2 ? x(2) : 0xFFFF;
        const float* const at = static_cast<albw::EffectOwner*>(actor)->placeOf(named(w[1]));
        answer = (!at ? "0" : at == model->matrix104 ? "own" : "j" + hex(uint32_t(at - matrices[0]) * 4)) + ";" + gLog;
    } else if (op == "lnplays") {
        ActorEffects& e = *gThings.at(x(0)).effects;
        if (w[1] == "s") {
            albw::PoolEntry48& entry = s->pool48->entries[x(2)];
            e.m24->playing.pushBack(&entry.node);
            if (std::find(gSoundEntries.begin(), gSoundEntries.end(), &entry) == gSoundEntries.end())
                gSoundEntries.push_back(&entry);
        } else {
            albw::PoolEntry40& entry = pool->entries[x(2)];
            entry.what.list = w[3] == "n" ? nullptr : &e.m20->lists[x(3)];
            if (entry.what.list)
                gLists[entry.what.list] = a3(e.m20->lists) + 0xC * x(3);
            entry.link = e.m20;
            entry.number = 6;
            entry.set = w[4] == "n" ? nullptr : &gSets[x(4)];
            entry.id = int32_t(x(5));
            entry.m3C = 0xFFFFFFF7;
            e.m20->playing.pushBack(&entry.node);
            if (std::find(gEffectEntries.begin(), gEffectEntries.end(), &entry) == gEffectEntries.end())
                gEffectEntries.push_back(&entry);
        }
        shown();
    } else if (op == "lnslot") {
        EffectLink& link = *gThings.at(x(0)).effects->m20;
        link.lists[x(1)].slot = &link.user->file->calls->slots.at(x(2));
        for (int32_t i = 0; link.values && i < link.user->file->calls->valueCount; ++i) {
            link.values[i].played = {&pool->entries[7], 9};
        }
        shown();
    } else if (op == "lnclose") {
        EffectLink& link = *gThings.at(x(0)).effects->m20;
        link.closeList(w[1] == "n" ? nullptr : &link.lists[x(1)]);
        shown();
    } else if (op == "lnreset") {
        gThings.at(x(0)).effects->m20->reset();
        shown();
    } else if (op == "lnend") {
        gThings.at(x(0)).effects->~ActorEffects();
        gThings.erase(x(0));
        shown();
    } else if (op == "lnbegin") {
        const albw::EffectPlayed made = albw::startEffect(*gThings.at(x(0)).effects->m20, named(w[1]));
        answer = made.entry ? hex(uint32_t(made.entry - pool->entries) * 0x40) + "," + hex(made.id) : "none";
        shown();
    } else if (op == "lnfloor") {
        auto& actor = *::new QuietActor<albw::Actor006F64F4>;
        actor.effects.m20 = gThings.at(x(0)).effects->m20;
        albw::player::startGo(actor);
        actor.effects.m20 = nullptr;
        shown();
    } else if (op == "lnworld") {
        renew(gWorld);
        albw::Object00709DF8::sInstance = w[0] == "none" ? nullptr : &gWorld;
        if (w[0] != "none")
            gWorld.room.kind = int8_t(x(0));
    } else if (op == "lnplaces") {
        gPlaces.clear();
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            gPlaces[w[i]] = x(i + 1);
    } else if (op == "lnanswer") {
        if (!gPorted)
            gPorted = albw::gEffectLinkParts;
        albw::gEffectLinkParts = kAnswers;
    } else if (op == "lnback") {
        const albw::EffectLinkArg a(named("Name"), &gThing);
        const auto le = [](uint32_t v) {
            char b[9];
            std::snprintf(b, sizeof b, "%02x%02x%02x%02x", v & 0xFF, v >> 8 & 0xFF, v >> 16 & 0xFF, v >> 24);
            return std::string(b);
        };
        answer = le(kTexts + 0x20 * gNames.at("Name")) + le(kAt) + le(placeAt(a.matrix)) + le(placeAt(a.position)) + le(placeAt(a.scale)) + le(uint32_t(a.lists)) +
                 le(uint32_t(a.m18)) + le(uint32_t(a.m1C)) + le(a.m20);
    } else if (op == "lnfind") {
        const albw::LinkFound found = w[0] == "e" ? pool->files->findEffects(*pool, named(w[1])) : s->pool48->files->findSounds(named(w[1]));
        answer = hex(found ? a3(found.file->data) + found.at : 0);
    } else if (op == "lnput") {
        std::string bytes;
        for (size_t i = 0; i + 1 < w[1].size(); i += 2)
            bytes.push_back(char(std::stoul(w[1].substr(i, 2), nullptr, 16)));
        uint8_t* block;
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            block = static_cast<uint8_t*>(sead::allocFromCurrentHeap(uint32_t(bytes.size()), bytes.size()));
        }
        std::memcpy(block, bytes.data(), bytes.size());
        gFiles.push_back(std::make_unique<LinkFile>(block, uint32_t(bytes.size())));
        if (!pool->files->files[0] && !s->pool48->files->files[0])
            s->common = nullptr;   // as the heap's memory was until the links are read, and shown below
        answer = hex(uint32_t((w[0] == "e" ? pool->files : s->pool48->files)->add(gFiles.back().get())));
        shown();
    } else if (op == "lnfiles") {
        (w[0] == "e" ? pool->files : s->pool48->files)->count = int32_t(x(1));
    } else if (op == "lnset2") {
        const std::string name = text.substr(7, text.rfind(' ') - 7);
        answer = hex(uint32_t(albw::effect::EffectResource::setNumber(*effectSystem(), name.c_str(), int32_t(x(w.size() - 1)))));
    } else if (op == "lnlink") {
        const albw::EffectLinkArg a(named(w[0]), &gThing);
        sead::ScopedCurrentHeapSetter current(courseHeap());
        answer = hex(a3(albw::makeEffectLink(*pool, a, x(1) ? courseHeap() : nullptr)));
        shown();
    } else if (op == "lnagain") {
        gThings.at(x(0)).effects->m20 = nullptr;
    } else if (op == "lnmake") {
        Own& t = gThings[x(0)];
        sead::ScopedCurrentHeapSetter current(courseHeap());
        void* const block = sead::allocFromCurrentHeap(ActorEffects::k3dsSize, sizeof(ActorEffects));
        t.effects = new (block) ActorEffects(sead::Heap::address3ds(block));
        answer = hex(a3(t.effects));
        shown();
    } else if (op == "lngive") {
        Own& t = gThings.at(x(0));
        if (w[1] == "s") {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            t.effects->m24 = albw::makeSoundLink(*s->pool48, albw::SoundLinkArg(named("Quiet"), &gSoundThing), nullptr);
            t.effects->m24->m1C = t.effects->m24->m20 = 5;
        } else if (w[1] == "e") {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            t.effects->m20 = albw::makeEffectLink(*pool, albw::EffectLinkArg(named(w[2]), &gThing), nullptr);
        } else if (w[1] == "c") {
            t.effects->m2C = &t.clips;
            t.clip = w[3];
            const uint32_t bits = x(4);
            std::memcpy(&t.playing.m08, &bits, 4);
            t.clips.plays0.num = int32_t(x(2));
            t.clips.plays0.ptr = &t.playing;
        } else {
            t.effects->m30 = &t.states;
            t.states.now = int8_t(x(2));
            t.states.count = x(3);
            t.states.states = t.state;
            for (size_t i = 4; i < w.size(); ++i) {
                t.names[i - 4] = w[i];
                t.state[i - 4].name = sead::SafeString(t.names[i - 4].c_str());
            }
        }
        shown();
    } else if (op == "lnset") {
        ActorEffects& e = *gThings.at(x(0)).effects;
        const uint32_t at = x(1);
        (at == 0x3A ? e.m3A : at == 0x3B ? e.playsEffects : at == 0x3C ? e.playsSounds : e.m3D) = uint8_t(x(2));
    } else if (op == "lnplay") {
        const uint32_t bits = x(2);
        float frame;
        std::memcpy(&frame, &bits, 4);
        gThings.at(x(0)).effects->play(sead::SafeString(w[1] == "-" ? "" : w[1].c_str()), frame, ActorEffects::How(x(3)));
        shown();
    } else if (op == "lnstart") {
        albw::EffectLinkArg a(named(w[1]), &gThing);
        for (size_t i = 3; i + 1 < w.size(); i += 2) {
            if (w[i] == "m")
                a.matrix = gPlaceMemory[x(i + 1)];
            else if (w[i] == "p")
                a.position = gPlaceMemory[x(i + 1)];
            else if (w[i] == "s")
                a.scale = gPlaceMemory[x(i + 1)];
            else
                (w[i] == "18" ? a.m18 : a.m1C) = int32_t(x(i + 1));
        }
        {
            sead::ScopedCurrentHeapSetter current(courseHeap());
            gThings.at(x(0)).effects->start(a, x(2) ? &gSoundThing : nullptr);
        }
        shown();
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
