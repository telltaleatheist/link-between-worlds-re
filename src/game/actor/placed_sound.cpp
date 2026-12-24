// The sounds a placed actor asks for by name, decompiled by hand (docs/sound.md, "A placed actor's sounds").
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/player/player.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

// The singleton as a caller reads it, faulting at `at` when there is none.
sound::SoundSystem& soundSystem(uint32_t at) {
    sound::SoundSystem* s = sound::SoundSystem::sInstance;
    if (!s)
        originalFaults(at, "no sound system");
    return *s;
}

// 0x004B070C's answer for the actor's byte. FIX (A): the original reads past its 25 names (docs/fixes.md).
const char* materialName(uint8_t material) {
    if (material >= 25)
        originalFaults(0x004B0710, "a material past the table's names");
    return groundMaterialName(material);
}

// `name` started by the sound object in `held`, one taken and put at `at` when it has none: it joins the actor's
// list once a sound of its has started, and is given back when that first one does not. The body of 0x0014E670, of
// 0x00150A84 from 0x00150B98 and of 0x0014DBF4 from 0x0014DCD0.
bool startHeld(Actor006F64F4& actor, sound::Entry109994*& held, const sead::SafeString& name,
               const sead::SafeString& alsoName, bool also, sound::Part10A464* record, const float (&at)[3]) {
    bool fresh = false;
    if (!held) {
        held = soundSystem(0x00297684).takeSoundObject(&actor);
        if (!held)
            return false;
        held->part->setPosition(at);   // 0x0019A4C4; takeSoundObject saw that it has a part
        fresh = true;
    }
    sound::Entry109A64* const e = held->startNamed(name);   // 0x0019A014
    if (!e) {
        if (fresh) {
            soundSystem(0x00297590).giveBackSoundObject(held);
            held = nullptr;
        }
        return false;
    }
    if (fresh)
        actor.list3F8.pushBack(&held->node20);
    if (also)
        e->alsoSound(alsoName);
    if (record)
        record->take(e);
    return true;
}

}  // namespace

// 0x0014F0F8
bool Actor006F64F4::readySound(sead::BufferedSafeString& name, bool& renamed) {
    sound::SoundSystem& sys = soundSystem(0x00569850);
    const sead::SafeString text(name.cstr());
    name.assureTermination();
    uint32_t marks = sys.userParamOf(text);
    // "<name>_<word>" takes the name's place when the archive has it, and brings its own marks.
    auto rename = [&](const char* word) {
        sead::FixedSafeString<64> other;
        name.assureTermination();
        sead::BufferedSafeString(other).format("%s_%s", name.cstr(), word);
        if (!sys.hasItem(sead::SafeString(other.cstr())))   // 0x00588354
            return;
        other.assureTermination();
        name.format(other.cstr());
        name.assureTermination();
        marks = sys.userParamOf(text);
        renamed = true;
    };
    if (marks & 0x8000)
        rename(effectsName());
    if (marks & 0x4000)
        rename(materialName(m390[2]));   // +0x392
    else if (marks & 0x2000)
        rename(materialName(m390[3]));   // +0x393
    bool playing = false;
    for (sead::ListNode* n = list3F8.front(); n != list3F8.end() && !playing; n = n->next)
        playing = sound::Entry109994::objectOf(n)->playsNamed(text);
    if (marks & 4) {   // not while the game plays it anywhere
        if (sys.soundPlays(text))
            return false;
    } else if ((marks & 1) && playing) {   // not while the actor plays it
        return false;
    }
    if (marks & 8) {   // every one playing stopped first
        sound::SoundSystem::stopPoolNamed(&sys, text, 0);
    } else if (marks & 2) {   // the actor's own stopped first
        const uint32_t id = sys.itemId(text);
        if (id != 0xFFFFFFFFu && list3F8.count != 0)
            for (sead::ListNode* n = list3F8.front(); n != list3F8.end(); n = n->next)
                sound::Entry109994::objectOf(n)->stopSound(id, 0);
    }
    return true;
}

// 0x0014E670
bool Actor006F64F4::startFollowingSound(const sead::SafeString& name, const sead::SafeString& alsoName, bool also,
                                        sound::Part10A464* record) {
    return startHeld(*this, sound3F4, name, alsoName, also, record, m3D0);
}

// 0x0014E500
bool Actor006F64F4::playFollowingSound(const sead::SafeString& name, sound::Part10A464* record) {
    sead::FixedSafeString<64> copy;
    copy.copy(name);
    bool renamed = false;
    sead::BufferedSafeString buffered(copy);
    return readySound(buffered, renamed) && startFollowingSound(sead::SafeString(copy.cstr()), name, renamed, record);
}

// 0x00150A84
bool Actor006F64F4::playSound(const sead::SafeString& name, sound::Part10A464* record) {
    sead::FixedSafeString<64> copy;
    copy.copy(name);
    bool renamed = false;
    sead::BufferedSafeString buffered(copy);
    if (!readySound(buffered, renamed))
        return false;
    const sead::SafeString started(copy.cstr());
    if (soundSystem(0x005881E8).userParamHasNamed(started, 0x10000000))   // one that goes with the actor
        return startFollowingSound(started, name, renamed, record);
    return startHeld(*this, sound3F0, started, name, renamed, record, m3D0);   // one placed where it is heard
}

// 0x0014DBF4
bool Actor006F64F4::playSoundAt(const sead::SafeString& name, const float (&at)[3], sound::Part10A464* record) {
    sead::FixedSafeString<64> copy;
    copy.copy(name);
    bool renamed = false;
    sead::BufferedSafeString buffered(copy);
    sound::Entry109994* own = nullptr;
    return readySound(buffered, renamed) && startHeld(*this, own, sead::SafeString(copy.cstr()), name, renamed, record, at);
}

// 0x00150C80
void Actor006F64F4::playNumberedSound(uint32_t id, sound::Part10A464* record) {
    if (const char* const name = soundSystem(0x00588158).itemLabel(id))
        playSound(sead::SafeString(name), record);
}

namespace sound {

// 0x004EA104
bool SoundSystem::playAtLink(SoundSystem* s, const sead::SafeString& name, Part10A464* record) {
    if (!s)
        originalFaults(0x004EA104, "no sound system");   // FIX (A): docs/fixes.md
    return s->player && s->player->playSound(name, record);
}

}  // namespace sound
}  // namespace albw
