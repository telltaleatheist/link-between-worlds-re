// A link's sounds started, stepped and stopped (docs/effects.md, "The sounds that go"; sound_links.h has the links
// and their file), decompiled by hand. The entries are Pool48's (object_0070a500.h).
#ifndef ALBW_GAME_EFFECT_SOUND_PLAY_H
#define ALBW_GAME_EFFECT_SOUND_PLAY_H

#include <cstdint>

namespace albw {

class Actor;
struct PoolEntry48;
struct SoundLink;

namespace sound {
class Entry109994;
struct RangePair;
}  // namespace sound

// 0x0010F9AC: the thing says `name` at `frame` for the link's list `how`: what the slot before would stop is
// stopped, and the new slot's calls that are due at this frame started. No link is a fault.
void playLinkSounds(SoundLink* link, const char* name, int32_t frame, int32_t how);
// 0x004A6694: the sound of an effect's name, by the call the user's group of that name has for the link's two
// numbers, in no list.
void playLinkSoundOf(SoundLink& link, const char* name);
// 0x004A6784, running on into 0x004A67CC: each list's slot's calls that are due since the last step, then each
// sound that goes, the ones that are over let go.
void stepLinkSounds(SoundLink* link);
// 0x004A6DE0: the entry freed, its sound object given back to the link's owner; a held sound stopped at once when
// `how` is not 0.
void releaseSoundEntry(PoolEntry48& entry, int32_t how);

// 0x00110AEC: a start whose records are set, given its mode and its sound's number: the call's sound when it has a
// call, else the slot's.
void fillLinkStart(sound::RangePair& start, uint32_t callSound, uint32_t slotSound);
// 0x00110988: a new entry for the start, or null.
PoolEntry48* addLinkSound(SoundLink& link, const sound::RangePair& start);
// 0x001108B0, running on into 0x00110988: the entry going with the same records asked for one more step, or a new one.
PoolEntry48* holdLinkSound(SoundLink& link, const sound::RangePair& start);

// An actor's sound object for its links' sounds (0x0029788C): taken from the sound system and kept in the actor's
// list, or with no actor one that is only marked. Null when there is none to take.
sound::Entry109994* takeActorSoundObject(Actor* actor);
// 0x002978EC: the mark taken off it.
void releaseActorSoundObject(sound::Entry109994* object);

}  // namespace albw

#endif
