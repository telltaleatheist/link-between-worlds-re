// Our side of links_read.py's operations, run from startup_cli.cpp.
#include "links_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "effect_ops.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_resource.h"
#include "platform/ctr/le_bytes.h"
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
using Writer = BlockImage::Writer;

constexpr uint32_t kAt = 0x203E0000, kSound = kAt + 0xA00, kClips = kAt + 0x1000, kStates = kAt + 0x2000, kTexts = kAt + 0x3000, kNone = 0x007161D8;   // links_read.py's

std::string gLog;
std::map<std::string, uint32_t> gPlaces;
float gPlaceMemory[16][0x10];
std::map<std::string, uint32_t> gNames;                   // each name's own place, which a user keeps
std::vector<const albw::CommonEffects*> gCommons;         // each one there has been
std::vector<std::unique_ptr<LinkFile>> gFiles;
std::vector<const LinkFile*> gSeen;                       // each effects' file there has been: a user keeps its part when it is let go
alignas(albw::PoolCounters) unsigned char gCounters[sizeof(albw::PoolCounters)];
albw::Object00709DF8 gWorld;

struct Thing final : albw::EffectOwner {
    const float* placeOf(const char* name) override {
        gLog += (gLog.empty() ? "?" : " ?") + std::string(name);
        const auto found = gPlaces.find(name);
        return found == gPlaces.end() ? nullptr : gPlaceMemory[found->second];
    }
} gThing;

// What links_read.py keeps for each ActorEffects.
struct Own {
    ActorEffects* effects = nullptr;
    albw::SoundLink sound;
    std::string clip;
    ActorEffects::Clips::Playing playing;
    ActorEffects::Clips clips;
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

const albw::EffectLinkParts kAnswers = {
    [](ActorEffects&, const albw::EffectLinkArg&) { note("sounds"); },
    [](albw::EffectLinkList* list, EffectLink& link) {
        const uint32_t at = link.lists ? a3(link.lists) + 0xC * uint32_t(list - link.lists) : 0xC * uint32_t(list ? 1 : 0);
        note("4a19ec," + hex(at) + "," + hex(a3(&link)));
    },
    [](EffectLink* link, const char* name, int32_t frame, int32_t how) {
        note("10f958," + hex(a3(link)) + "," + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
    },
    [](albw::SoundLink* sound, const char* name, int32_t frame, int32_t how) {
        uint32_t at = 0;
        for (const auto& [k, t] : gThings)
            if (&t.sound == sound)
                at = kSound + 0x100 * k;
        note("10f9ac," + hex(at) + "," + name + "," + hex(uint32_t(frame)) + "," + hex(uint32_t(how)));
    },
    [](const ActorEffects::Clips&, const void* clip) -> const char* {
        note("5229e8");
        return static_cast<const std::string*>(clip)->c_str();
    },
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
    for (const auto& [k, t] : gThings)
        if (t.effects == &o) {
            w.u32(0x24, o.m24 == &t.sound ? kSound + 0x100 * k : 0);
            w.u32(0x2C, o.m2C == &t.clips ? kClips + 0x200 * k : 0);
            w.u32(0x30, o.m30 == &t.states ? kStates + 0x200 * k : 0);
        }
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
    w.u8(0x42, o.m42);
    w.u32(0x44, w.address() + 0x44);   // nothing puts anything in it
    w.u32(0x48, w.address() + 0x44);
    w.u32(0x4C, uint32_t(o.playing.count));
    w.u32(0x50, uint32_t(o.m50));
    w.u32(0x54, a3(o.places));
    w.u32(0x58, a3(o.values));
    if (o.lists && o.listCount > 0)
        for (int32_t i = 0; i < o.listCount; ++i)
            cleared(img, a3(o.lists), 0xC * uint32_t(o.listCount)).u32(0xC * uint32_t(i), o.lists[i].m00);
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
            p.u32(0x10 * uint32_t(i) + 4, o.values[i].m04);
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
    w.u32(0x18, s->m28);
    w.u32(0x1C, a3(s->common));
    w.u32(0x20, a3(s->pool48));
    w.u32(0x24, a3(s->materialsByNumber));
    w.u32(0x28, a3(s->optionsByNumber));
    ring<ActorEffects>(w, 0x2C, &s->list.startEnd, s->list, me + 0x3C, effectsNode);
    w.u32(0x34, uint32_t(s->list.count));
    const albw::Pool40* const pool = s->pool40;
    if (pool && pool->files && pool->files->files)
        for (int32_t i = 0; i < 16; ++i)
            if (const LinkFile* const file = pool->files->files[i]; file && std::find(gSeen.begin(), gSeen.end(), file) == gSeen.end())
                gSeen.push_back(file);
    if (pool) {
        const Writer p = cleared(img, a3(pool), 0x40);
        p.u32(0, 0x006F7E40);
        ring<EffectUser>(p, 4, &pool->users.startEnd, pool->users, p.address() + 4, a3);
        p.u32(0xC, uint32_t(pool->users.count));
        p.u32(0x10, uint32_t(pool->m10));
        p.u32(0x14, pool->entries ? a3(pool->entries) + 8 : 0);
        p.u32(0x18, uint32_t(pool->count));
        p.u32(0x1C, pool->m1C);
        p.u32(0x20, a3(pool->system));
        p.u32(0x24, pool->counters ? kAt + 0x700 : 0);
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
        p.u32(4, p.address() + 4);
        p.u32(8, p.address() + 4);
        p.u32(0xC, uint32_t(second->list.count));
        p.u32(0x10, second->m10);
        p.u32(0x14, second->entries ? a3(second->entries) + 8 : 0);
        p.u32(0x18, uint32_t(second->count));
        p.u32(0x1C, second->m1C);
        p.u32(0x20, a3(second->files));
        p.u32(0x24, second->m24);
        files(img, second->files);
    }
    for (const albw::CommonEffects* c : gCommons) {
        const Writer p = cleared(img, a3(c), 0x5C);
        p.u32(0, 0x006F8080);
        image(p.sub(4), c->effects);
    }
    for (const auto& [k, t] : gThings) {
        image(cleared(img, a3(t.effects), 0x40), *t.effects);
        const Writer sound = img.at(kSound + 0x100 * k + 0x1C);
        sound.u32(0, t.effects->m24 ? uint32_t(t.sound.m1C) : 0);
        sound.u32(4, t.effects->m24 ? uint32_t(t.sound.m20) : 0);
        img.at(kClips + 0x200 * k + 0xA4).u32(0, effectsAt(t.clips.effects));
        img.at(kStates + 0x200 * k + 0x10).u32(0, effectsAt(t.states.effects));
    }
    if (pool)
        for (const sead::ListNode* n = pool->users.front(); n != pool->users.end(); n = n->next)
            image(img, *static_cast<const sead::TListNode<EffectUser>*>(n)->data, *pool);
}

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
        albw::NameList*& list = w[0] == "m" ? s->materials : w[0] == "o" ? s->options : w[0] == "l" ? s->lights : s->groups;
        if (w.size() > 1)
            list->count = int32_t(x(1));
        else
            list = nullptr;
        if (w[0] == "g" && !list)
            pool->groups = nullptr;
    } else if (op == "lncount") {
        pool->counters = reinterpret_cast<albw::PoolCounters*>(gCounters);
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
            t.effects->m24 = &t.sound;
            t.sound = {5, 5};
        } else if (w[1] == "c") {
            t.effects->m2C = &t.clips;
            t.clip = w[3];
            const uint32_t bits = x(4);
            std::memcpy(&t.playing.frame, &bits, 4);
            t.playing.clip = &t.clip;
            t.clips.count = int32_t(x(2));
            t.clips.playing = &t.playing;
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
            gThings.at(x(0)).effects->start(a, x(2) != 0);
        }
        shown();
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
