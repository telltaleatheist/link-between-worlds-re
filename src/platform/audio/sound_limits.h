// How many sounds may play at once, and which gives way (docs/sound.md, "Priority and the limits"): nw::snd's sound
// player and actor player limits and the archive player's pools, decompiled by hand over the library's own lists. `S`
// is the library's sound: it has `uint8_t basePriority` (+0x99), an ambient priority (+0x50: `int32_t ambientPriority`,
// or an `ambientPriorityOf(s)` beside its type), and the slots it is on (`player`, +0x10; `actorPlayer`, +0x18). A
// sound shut down (its virtual +0x10, or a stop with no fade) is handed to `shut`, which must take it off every list here
// before it returns.
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

#include "game/common/not_ported.h"

namespace albw_audio {

// The priority nw::snd compares (`usat #7`): 0 to 127.
inline int32_t clampPriority(int32_t v) { return v < 0 ? 0 : v > 127 ? 127 : v; }

// The sum of two priorities as the ARM adds them, wrapping.
inline int32_t addPriorities(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

template <class S>
int32_t ambientPriorityOf(const S& s) {
    return s.ambientPriority;
}

template <class S>
int32_t soundPriority(const S& s) {
    return clampPriority(addPriorities(int32_t(s.basePriority), ambientPriorityOf(s)));
}

// A sound player (0x5C bytes on the 3DS, its constructor 0x00407FA4).
template <class S>
struct PlayerSlots {
    std::vector<S*> sounds;       // +0x00 its count, +0x04 its list (the sounds' +0xFC), oldest first
    std::vector<S*> byPriority;   // +0x0C its count, +0x10 its list (the sounds' +0x104), lowest first
    int32_t playable = 1;         // +0x30
    int32_t most = 0x7FFFFFFF;    // +0x34
    // +0x58: whether an equal priority stays (nothing in the game sets it: docs/sound.md).
    bool equalStays = false;
};

// A full sound player always has a lowest: the sound goes on its list and its list by priority together. The original
// takes the list's first link less 0x104 for the sound without asking whether the list is empty, so on an empty one it
// would read the player's own words as a sound. FIX (A): ours stops there instead (docs/fixes.md).
template <class S>
S* playerLowest(const PlayerSlots<S>& p, uint32_t address) {
    if (p.byPriority.empty())
        albw::originalFaults(address, "a full sound player with no sound by priority: its own words read as a sound");
    return p.byPriority.front();
}

// 0x00112274: the sound in the player's priority list before the first of higher priority (or, with +0x58, before the
// first of the same or higher).
template <class S>
void insertByPriority(PlayerSlots<S>& p, S* s) {
    const int32_t mine = soundPriority(*s);
    auto at = p.byPriority.begin();
    for (; at != p.byPriority.end(); ++at) {
        const int32_t theirs = soundPriority(**at);
        if (p.equalStays ? mine <= theirs : mine < theirs)
            break;
    }
    p.byPriority.insert(at, s);
}

// 0x00407DD8 (which 0x00407D4C runs on into) for a sound player's list, 0x0040BE4C to 0x0040C094 for the pools': the list by
// priority put in order again, lowest first and equals as they were. The original deals the sounds out to 128 lists, one a
// priority, and joins those; it does so every frame, since an update can change a sound's ambient priority.
template <class S>
void sortByPriority(std::vector<S*>& byPriority) {
    std::stable_sort(byPriority.begin(), byPriority.end(),
                     [](const S* a, const S* b) { return soundPriority(*a) < soundPriority(*b); });
}

// 0x00407C04: whether a sound of `priority` may play on the player: there is room, or its lowest is of lower priority
// (or the same, unless +0x58). Never with a playable count of 0.
template <class S>
bool playerCanPlay(const PlayerSlots<S>& p, int32_t priority) {
    if (p.playable == 0)
        return false;
    if (p.playable > int32_t(p.sounds.size()))
        return true;
    const int32_t lowest = soundPriority(*playerLowest(p, 0x00407C28));
    return p.equalStays ? priority > lowest : lowest <= priority;
}

// 0x00407B44: the sound added to the player, its lowest shut down while it is full and that one gives way. False when
// it is not added.
template <class S, class Shut>
bool playerAdd(PlayerSlots<S>& p, S* s, Shut shut) {
    const int32_t mine = soundPriority(*s);
    if (p.playable == 0)
        return false;
    for (;;) {
        if (p.playable > int32_t(p.sounds.size())) {
            p.sounds.push_back(s);
            insertByPriority(p, s);
            s->player = &p;
            return true;
        }
        S* lowest = playerLowest(p, 0x00407B88);
        const int32_t theirs = soundPriority(*lowest);
        if (p.equalStays ? mine <= theirs : mine < theirs)
            return false;
        shut(lowest);
    }
}

// 0x00407C6C: the playable count set, held to 0 to +0x34, and the lowest shut down while the player holds more.
template <class S, class Shut>
void setPlayable(PlayerSlots<S>& p, int32_t n, Shut shut) {
    p.playable = p.most < n ? p.most : n < 0 ? 0 : n;
    while (int32_t(p.sounds.size()) > p.playable)
        shut(playerLowest(p, 0x00407CA4));
}

// An actor player (the actor's Part10D3B0, `A`): its count (+0x00) and limit (+0x0C) are the game's; the sounds on it
// (the sounds' +0x10C), oldest first, are kept beside it in `list`.

// 0x004128D8: the first of the lowest priority, none when it holds none.
template <class S>
S* actorLowest(const std::vector<S*>& list) {
    S* found = nullptr;
    int32_t best = 0x80;
    for (S* s : list) {
        const int32_t p = soundPriority(*s);
        if (best > p) {
            best = p;
            found = s;
        }
    }
    return found;
}

// 0x00412814: whether a sound of `priority` may play on the actor player: there is room, or its lowest is of the same
// or lower priority. Never with a limit of 0.
template <class A, class S>
bool actorCanPlay(const A& a, const std::vector<S*>& list, int32_t priority) {
    const int32_t limit = int32_t(a.m0C);
    if (limit == 0)
        return false;
    if (limit > int32_t(a.m00))
        return true;
    S* lowest = actorLowest(list);
    return lowest && soundPriority(*lowest) <= priority;
}

// 0x00412744: the sound added to the actor player, its lowest shut down while it is full and that one gives way (an
// equal one does). False when it is not added.
template <class A, class S, class Shut>
bool actorAdd(A& a, std::vector<S*>& list, S* s, Shut shut) {
    const int32_t mine = soundPriority(*s);
    if (int32_t(a.m0C) == 0)
        return false;
    for (;;) {
        if (int32_t(a.m00) < int32_t(a.m0C)) {
            list.push_back(s);
            a.m00 = uint32_t(list.size());
            s->actorPlayer = &a;
            return true;
        }
        S* lowest = actorLowest(list);
        if (!lowest || mine < soundPriority(*lowest))
            return false;
        shut(lowest);
    }
}

// 0x00412868: the limit set, and the lowest shut down while the actor player holds more.
template <class A, class S, class Shut>
void actorSetLimit(A& a, std::vector<S*>& list, int32_t limit, Shut shut) {
    a.m0C = uint32_t(limit);
    while (int32_t(a.m00) > int32_t(a.m0C)) {
        S* lowest = actorLowest(list);
        if (!lowest)
            albw::originalFaults(0x004128C0, "an actor player's count past its sounds");
        shut(lowest);
    }
}

// One of the archive player's pools of sounds of a kind (sequence +0x20, wave +0x6C, stream +0xB8; their sizes from
// the archive player info, 0x0040C38C): the sounds in use, lowest priority first (the sounds' +0xF4).
template <class S>
struct SoundPool {
    uint32_t size = 0;
    std::vector<S*> byPriority;
};

// 0x0040A9EC to 0x0040AB34 (and the same for the other two kinds): whether a sound of `priority` (already clamped) may
// be taken from the pool. With one free, yes; otherwise the lowest in use is stopped at once when it is of the same or
// lower priority, and the pool asked again. False (the start's 0xD) when the lowest is of higher priority, or the pool
// has none at all.
template <class S, class Stop>
bool poolMakeRoom(SoundPool<S>& pool, int32_t priority, Stop stop) {
    for (;;) {
        if (pool.byPriority.size() < pool.size)
            return true;
        if (pool.byPriority.empty())
            return false;
        S* lowest = pool.byPriority.front();
        if (soundPriority(*lowest) > priority)
            return false;
        stop(lowest);
    }
}

// The sound taken into the pool: before the first in use of higher priority than `priority`, the start's own (clamped
// from the sum before the base was stored as a byte), not the sound's (0x0040AA54 to 0x0040AAB0).
template <class S>
void poolInsert(SoundPool<S>& pool, S* s, int32_t priority) {
    const int32_t mine = priority;
    auto at = pool.byPriority.begin();
    while (at != pool.byPriority.end() && soundPriority(**at) <= mine)
        ++at;
    pool.byPriority.insert(at, s);
}

// 0x00111128 to 0x00111148, in a stop with a fade (0x001110BC): the sound's own priority is 0 from here on, and its
// places by priority are taken anew, after those of its own priority: on its sound player (0x0011224C, which takes it
// off and runs on into 0x00112274), then in its pool (its virtual +0x24: 0x0041DE44 a sequence's, 0x004103A8 a wave's,
// 0x0040EE8C a stream's). An actor player's list has no order by priority.
template <class S>
void sinkPriority(S* s, PlayerSlots<S>* player, SoundPool<S>* pool) {
    s->basePriority = 0;
    auto take = [s](std::vector<S*>& v) { v.erase(std::remove(v.begin(), v.end(), s), v.end()); };
    if (player) {
        take(player->byPriority);
        insertByPriority(*player, s);
    }
    if (pool) {
        take(pool->byPriority);
        poolInsert(*pool, s, soundPriority(*s));
    }
}

}  // namespace albw_audio
