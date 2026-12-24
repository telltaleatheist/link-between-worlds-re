// Effects started, stepped and ended by a link's names (effect_links.h; docs/effects.md, "An effect by its name"),
// decompiled by hand.
#include <cstdarg>

#include "crt/arm_int.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/engine/mtx_math.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_system.h"
#include "game/effect/link_read.h"

namespace albw {

using links::there;

uint32_t gEffectNumber = 1;

namespace {

// The one of `count` of that name, by halves; they are in the order of their names. Null for none.
template <class T>
const T* findNamed(const std::vector<T>& all, int32_t count, const char* name) {
    int32_t low = 0, high = count - 1;
    while (low <= high) {
        const int32_t i = (low + high) / 2;
        const int32_t order = std::strcmp(name, all[std::size_t(i)].name);   // 0x0010FBAC
        if (order == 0)
            return &all[std::size_t(i)];
        if (order > 0)
            low = i + 1;
        else
            high = i - 1;
    }
    return nullptr;
}

// Inlined where an effect is told to end: its emitters fade out, while they are still its own.
void fadeOut(const PoolEntry40& entry) {
    if (entry.set && entry.id == entry.set->generation && entry.set->liveEmitters > 0)
        entry.set->fades = 1;
}

// 0x0035229C, which runs on into 0x003522A8: the sound that goes by the name of the effect started, for a thing with sounds. The
// original calls it as the virtual +0x00 of the object at the singleton's +0x24, the only one of its class.
void playSoundOf(const EffectLink& link, const EffectCall& call) {
    SoundLink* const sounds = there(link.effects, 0x003522B8).m24;
    if (!sounds)
        return;
    sead::FixedSafeString<0x40> name;
    name.append(sead::SafeString("el_"));   // 0x003524A0
    name.append(sead::SafeString(call.group->name));
    gEffectLinkParts.soundOf(*sounds, name.cstr());
}

}  // namespace

// --- a user's part of the file ---

// 0x00111008
const EffectCallGroup* EffectUserFile::findGroup(const char* name) const { return findNamed(calls->groups, calls->groupCount, name); }

// 0x001102AC
const EffectValueSlot* EffectUserFile::findSlot(const char* name) const { return findNamed(calls->slots, calls->slotCount, name); }

// 0x001113A0
const EffectCall* EffectUserFile::findCall(const EffectCallGroup& group, int32_t material, int32_t option, int32_t light) const {
    const EffectCall* best = nullptr;
    int32_t most = 0;
    for (int32_t i = group.first; i <= group.last; ++i) {
        const EffectCall& call = calls->calls[std::size_t(i)];
        if (call.material == material && call.option == option && call.light == light)
            return &call;
        const int32_t asked = (call.material != -1) + (call.option != -1) + (call.light != -1);
        const bool fits = (call.material == -1 || call.material == material) && (call.option == -1 || call.option == option) &&
                          (call.light == -1 || call.light == light);
        const int32_t worth = !fits ? 0 : asked == 0 ? 1 : asked == 1 ? 2 : 3;
        if (most < worth) {
            most = worth;
            best = &call;
        }
    }
    return best;
}

// --- a link ---

// 0x0010F958
void EffectLink::play(const char* name, int32_t frame, int32_t how) {
    // FIX (A): a list past those it has: the original takes what is there for one, or reads it through null.
    if (!lists || uint32_t(how) >= uint32_t(listCount))
        originalFaults(user->file->findSlot(name) ? 0x0010FE10 : 0x0010FFB4, "an effect link without that list: read past those it has");
    play(lists[how], name, frame);
}

// 0x0010F970
void EffectLink::play(EffectLinkList& list, const char* name, int32_t frame) { play(list, user->file->findSlot(name), frame); }

// 0x0010FD9C
void EffectLink::play(EffectLinkList& list, const EffectValueSlot* slot, int32_t frame) {
    const EffectCalls& calls = *user->file->calls;
    const EffectValueSlot* const before = list.slot;
    if (slot) {
        for (int32_t i = slot->first; i <= slot->last; ++i)
            (&there(values, (slot->last - slot->first) & 1 ? 0x0010FE00 : 0x0010FDE8))[i].started = 0;   // two at a time
        for (int32_t i = slot->first; i <= slot->last; ++i) {
            const EffectValue& value = calls.values[std::size_t(i)];
            if (value.from > frame || frame >= value.to)
                continue;
            int32_t same = -1;
            if (before && value.m04 != 0)
                for (int32_t k = before->first; k <= before->last && same < 0; ++k)
                    if (calls.values[std::size_t(k)].m04 == value.m04)
                        same = k;
            if (same >= 0) {
                // It goes on. One in a slot that is played again finds itself, and is let go of here while it goes on.
                values[i].played = values[same].played;
                values[same].played = {};
            } else {
                values[i].played.end();
                values[i].played = startValue(value, list);
            }
            values[i].started = 1;
        }
    }
    if (before)
        for (int32_t i = before->first; i <= before->last; ++i)
            if (!slot || slot->first > i || slot->last < i)
                (&there(values, 0x0010FFF8))[i].played.end();
    list = {slot, frame, frame};
}

// 0x001107D8
EffectPlayed EffectLink::startValue(const EffectValue& value, EffectLinkList& list) {
    return gEffectLinkParts.start(*this, {gEffectLinkParts.findGroup(user->file, value.slot), nullptr, &value, &list}, m24, m28, room);
}

// 0x00110DF0
EffectPlayed EffectLink::start(EffectStart what, int32_t material, int32_t option, int32_t light) {
    if (!what.group)
        return {};
    what.call = user->file->findCall(*what.group, material, option, light);
    if (!what.call && !what.group->endless)
        return {};
    PoolEntry40* const entry = pool->freeEntry();
    if (!entry) {
        pool->log(1, nullptr, "set System::constructor's arg");
        return {};
    }
    const uint32_t number = gEffectNumber;
    entry->start(*this, what, *pool, number);
    playing.pushBack(&entry->node);
    if (++gEffectNumber == 0)
        gEffectNumber = 1;
    return {entry, number};
}

// 0x004A1F20
void EffectLink::step() {
    for (int32_t i = 0; i < listCount; ++i)
        stepList((&there(lists, 0x004A1870))[i]);
    for (sead::ListNode* n = playing.front(); n != playing.end();) {
        sead::ListNode* const next = n->next;
        PoolEntry40& entry = *static_cast<sead::TListNode<PoolEntry40>*>(n)->data;
        if (gEffectLinkParts.stepEffect(entry) != 0) {
            playing.erase(n);
            entry.link = nullptr;
        }
        n = next;
    }
}

// 0x004A1860
void EffectLink::stepList(EffectLinkList& list) {
    if (list.slot) {
        if (list.frame < list.last)   // back to an earlier frame: only that one's own values start
            list.last = albw_s32_sub(list.frame, 1);
        for (int32_t i = list.slot->first; i <= list.slot->last; ++i) {
            const EffectValue& value = user->file->calls->values[std::size_t(i)];
            EffectLinkValue& mine = (&there(values, 0x004A18E8))[i];
            if (list.frame >= value.from && value.from > list.last && value.to > list.frame) {
                if (!value.once || !mine.started) {
                    mine.played.end();
                    mine.played = startValue(value, list);
                }
                mine.started = 1;
            }
            if (value.to <= list.frame && list.last < value.to)
                mine.played.fadeOut();
        }
    }
    list.last = list.frame;
}

// --- an effect ---

void EffectPlayed::end() const {
    if (entry && entry->number == id)
        gEffectLinkParts.endEffect(*entry);
}

// 0x004A3788
void EffectPlayed::fadeOut() const {
    if (!entry || entry->number != id)
        return;
    albw::fadeOut(*entry);
    entry->m3C = (entry->m3C & ~4u) | 8;
}

// 0x001112A8
PoolEntry40* Pool40::freeEntry() {
    for (int32_t i = 0; i < count; ++i) {
        PoolEntry40* const entry = &there(entries, 0x001112DC) + next;
        next = next + 1 < count ? next + 1 : 0;
        if (!entry->link)
            return entry;
    }
    return nullptr;
}

// 0x00111188
void PoolEntry40::start(EffectLink& owner, const EffectStart& start, Pool40& pool, uint32_t id_) {
    link = &owner;
    what = start;
    number = id_;
    for (float& f : m28)
        f = 1.0f;   // sead's Color4f::cWhite (0x0079DFCC)
    m3C = 0;
    if (!what.call) {
        m3C = 0x40;
        return;
    }
    const EffectCall& call = *what.call;
    if (owner.unseen != 0 && call.b37 == 1) {
        m3C = 4;
    } else if ((owner.unseen == 0 || call.b37 != 0) && call.set != 0xFFFF) {
        gEffectLinkParts.startEmitters(*this, call);   // 0x00111AA0
        m3C |= 0x80;
    }
    if (pool.m38)
        playSoundOf(owner, call);
}

// 0x00110848
void PoolEntry40::end() {
    if (what.call && what.call->endless)
        fadeOut(*this);
    m3C = (m3C & ~4u) | 8;
}

// 0x004A2F38
void PoolEntry40::putAt(const float place[3]) {
    if (what.call) {
        const EffectCall& call = *what.call;
        const float scale[3] = {call.scale, call.scale, call.scale};
        float own[12], at[12] = {1, 0, 0, place[0], 0, 1, 0, place[1], 0, 0, 1, place[2]};
        mtx34_from_srt(own, scale, call.turn, call.move);
        mtx34_multiply(at, at, own);
        if (set && id == set->generation && set->liveEmitters > 0)
            set->setMatrix(at);
    }
    m3C &= ~1u;
}

// 0x004C8AFC
void Object70A500::startCommon(const CommonArg& arg) {
    if (*arg.name.cstr() == '\0')
        return;
    static const float kOnes[3] = {1.0f, 1.0f, 1.0f};   // 0x007A9254
    CommonEffects& c = there(common, arg.position ? 0x004C8B30 : arg.scale ? 0x004C8B58 : 0x004C8B80);
    if (arg.position)
        std::memcpy(c.position, arg.position, sizeof c.position);
    std::memcpy(c.scale, arg.scale ? arg.scale : kOnes, sizeof c.scale);
    c.effects.setGround(arg.ground);
    c.effects.setOption(arg.option);
    if (!c.effects.m20)
        return;
    const EffectPlayed played = startEffect(*c.effects.m20, arg.name.cstr());
    if (played.entry && played.entry->number == played.id)
        played.entry->putAt(c.position);
}

// --- what went wrong ---

// 0x0011130C
void Pool40::log(int32_t kind, const EffectUser* user, const char* format, ...) const {
    if (!counters)
        return;
    sead::FormatFixedSafeString<0x100> text;
    va_list args;
    va_start(args, format);
    text.vformat(format, args);   // 0x00111A20
    va_end(args);
    text.assureTermination();
    counters->add(kind, user, text.cstr());
}

// 0x00111C58
void PoolCounters::add(int32_t kind, const EffectUser* user, const char* text) {
    if (!user)
        originalFaults(0x00111C6C, "something wrong with no user's effects, noted: read through null");
    if (user->m30 & (1u << kind))
        return;
    for (Counter& c : counters) {
        if (c.running == 0 || c.running != kind)
            continue;
        c.name.assureTermination();
        if (std::strcmp(c.name.cstr(), user->name) != 0)   // 0x0010FBAC
            continue;
        c.text.assureTermination();
        if (std::strcmp(c.text.cstr(), text) == 0)
            return;
    }
    for (Counter& c : counters) {
        if (c.running != 0)
            continue;
        c.running = static_cast<uint8_t>(kind);
        c.name.copy(sead::SafeString(user->name));
        c.text.copy(sead::SafeString(text));
        c.count = 0;
        if (held)
            held->added(c);
        return;
    }
}

}  // namespace albw
