// The sound system's own work at the end of each sound frame (0x0025BF64) and the four parts it steps: the music's
// machines, the sound entries, the actors' sound objects and the ring (docs/sound.md, "The end of the sound's frame").
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/sound/actor_sounds.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw::sound {

namespace {

SoundSystem& system(uint32_t at) {
    if (!SoundSystem::sInstance)
        originalFaults(at, "no sound system");
    return *SoundSystem::sInstance;
}

// Over `list` from its front, each node's next one read before `visit`, which may take the node off. The original looks
// at the list's count first and walks nothing when it is 0.
template <class Visit>
void walk(sead::ListImpl& list, Visit visit) {
    if (list.count == 0)
        return;
    sead::ListNode* n = list.startEnd.next;
    sead::ListNode* next = n->next;
    while (n != &list.startEnd) {
        visit(n);
        n = next;
        next = next->next;
    }
}

// The entries of `list` (by their node00) no longer in use taken off it.
void dropEnded(sead::ListImpl& list) {
    walk(list, [&](sead::ListNode* n) {
        if (!Entry109A64::entryOf(n)->active())
            list.erase(n);
    });
}

void move(sead::ListImpl& from, sead::ListImpl& to, sead::ListNode* n) {
    from.erase(n);
    to.pushBack(n);
}

MusicMachine3& machineOf(sead::ListNode* n) { return *reinterpret_cast<MusicMachine3*>(n); }

bool soundParamHas(uint32_t id, uint32_t mask) { return system(0x0058822C).soundUserParamHas(id, mask); }

}  // namespace

// --- the actors' sound objects ---

// 0x0019A2EC
void Entry109994::calc() { dropEnded(list28); }

// 0x00199F84
void Entry109994::sendAll128(float value) {
    if (list28.count != 0)
        for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd; n = n->next) {
            Entry109A64& e = *Entry109A64::entryOf(n);
            if (!soundParamHas(e.soundId(), 0x40000000))
                e.set128(value);
        }
    m40 = value;
}

// 0x0019A248
void Entry109994::sendAll130(float value) {
    if (list28.count != 0)
        for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd; n = n->next) {
            Entry109A64& e = *Entry109A64::entryOf(n);
            if (!soundParamHas(e.soundId(), 0x40000000))
                e.set130(value, 0);
        }
    m44 = value;
}

// 0x002974F0
void Pool1078C0Hook::call002974F0(float value) {
    for (int32_t i = 0; i < pool->entries.size(); ++i)
        pool->entries.at(i)->sendAll128(value);
}

// 0x002975CC
void Pool1078C0Hook::call002975CC(float value) {
    for (int32_t i = 0; i < pool->entries.size(); ++i)
        pool->entries.at(i)->sendAll130(value);
}

// 0x002977C8
void Pool1078C0::calc() {
    ramp74.step1();
    m90 = ramp74.value;
    walk(list24, [&](sead::ListNode* n) {
        Entry109994& o = *Entry109994::objectOf(n);
        o.calc();
        if (o.m4D == 0 && !hasSounds(o) && o.m38 == 0)
            move(list24, list14, n);
    });
}

// --- the sound entries ---

// 0x001DFA10, running on into 0x001DFB30
void Entry109A64::step() {
    constexpr uint32_t kNoStop = 0x00FFFFFF;
    if (m10C != 0)
        return;
    if (!handle)
        originalFaults(0x001DFA2C, "an entry with no handle");
    if (handle->sound && soundLibrary().soundPaused(*handle->sound))
        return;
    if (m108 != 0) {
        if (mF4 != kNoStop && int32_t(--mF4) <= 0) {
            const int32_t frames = int32_t(mF8);
            m109 = 0;
            mF4 = kNoStop;
            mF8 = 0;
            stopHandle(*handle, frames);
        }
        for (int32_t i = 0; i < 5; ++i) {
            Ramp* r = ramps.size() > i ? ramps.at(i) : nullptr;
            if (!r)
                originalFaults(0x001DFAAC, "an entry with fewer than five ramps");
            r->step1();
        }
        ++mFC;
        return;
    }
    if (m109 == 0 || m10A != 0)
        return;
    if (int32_t(mF0) > 0) {
        if (--mF0 != 0 || mE8 != 0)
            return;
    } else if (int32_t(--mE8) > 0) {
        return;
    }
    start();
}

// 0x002DF220
void Pool107AF8::calc() {
    const bool paused = list24.count != 0 && system(0x002DF240).m78[1] != 0;
    walk(list24, [&](sead::ListNode* n) {
        Entry109A64* e = Entry109A64::entryOf(n);
        if (!e->active())
            giveBack(e);
        else if (!paused)
            e->step();
    });
}

// --- the ring ---

// 0x0025BF90
void Ring106FC4::calc() {
    dropEnded(list58);
    for (int i = 0; i < 2; ++i)
        if (int32_t(m68[i]) > 0 && --m68[i] == 0)
            m68[2 + i] = 0;
    if (m78 != -1)
        startById(uint32_t(m78));
    m78 = -1;
    m80 = 0x00FFFFFF;
}

// --- the music ---

// 0x004EC178
bool SoundSystem::darkFieldWaits() {
    if (m78[5] == 0)
        return false;
    const Object00709DF8* scene = Object00709DF8::sInstance;
    if (!scene)
        originalFaults(0x004EC198, "no scene");
    switch (scene->room.kind) {
    case 1: case 3: case 5: case 13: case 14: case 15: case 16: case 17: case 19: case 20: case 21: case 23: case 24: case 25: case 26:
        if (darkFieldRoom(scene->room))
            return true;
        break;
    default:
        break;
    }
    m78[5] = 0;
    return false;
}

// 0x0054050C
bool MusicMachine2::anyHeld() {
    if (lists[0].count == 0)
        return false;
    for (sead::ListNode* n = lists[0].startEnd.next; n != &lists[0].startEnd; n = n->next)
        if (machineOf(n).m64[6] != 0)
            return true;
    return false;
}

// 0x00540504, running on into 0x0054050C
bool SoundSystem::musicHeld() {
    if (!machine2)
        originalFaults(0x0054050C, "no second music machine");
    return machine2->anyHeld();
}

// 0x00257EA0
void MusicMachine3::calc() {
    state.executeState(0x00257EE0);
    if (m64[1] != 0 && (!handle.sound || soundLibrary().pauseFramesLeft(*handle.sound) == 0))
        return;
    ++m44[2];
}

// 0x0025828C
bool MusicMachine3::stepWait() {
    if (m64[0] != 0 || m64[1] != 0 || m64[2] != 0)
        return false;
    if (!handle.attached() && m40 == -1)
        return false;
    if (int32_t(m44[0]) <= 0)
        return false;
    if (m64[4] != 0 && system(0x00540504).musicHeld())
        return false;
    if (m64[5] != 0) {
        const Object0070B728* save = Object0070B728::sInstance;
        if ((save && save->m44) || system(0x004EC180).darkFieldWaits())
            return false;
    }
    if (--m44[0] != 0)
        return false;
    if (handle.attached()) {   // 0x0057D86C
        SoundLibrary& library = soundLibrary();
        library.startPrepared(*handle.sound);   // 0x0040D80C
        chooseState(handle.sound ? library.soundId(*handle.sound) : 0xFFFFFFFFu);
    }
    return true;
}

// 0x00258244
void MusicMachine3::startNext(Part10C428& actor) {
    if (m40 != -1)
        start(actor, uint32_t(m40), int32_t(m44[1]));
}

// 0x00294644
void MusicMachine2::step() {
    sead::OffsetList &playing = lists[0], &next = lists[1], &ready = lists[2], &ending = lists[3], &free = lists[4];
    const bool paused = system(0x0029465C).m78[1] != 0;
    auto begins = [&](MusicMachine3& m) { return m1A4 != 0 && !paused && m.stepWait(); };
    auto release = [&](sead::OffsetList& from, sead::ListNode* n) {
        machineOf(n).reset();
        move(from, free, n);
    };

    walk(ending, [&](sead::ListNode* n) {
        if (!machineOf(n).handle.attached())
            release(ending, n);
    });

    // Of the machines that wait, the first is seen to; the one behind it is started in the frame the first moves on.
    bool first = true, startNow = false;
    walk(next, [&](sead::ListNode* n) {
        MusicMachine3& m = machineOf(n);
        const bool begun = begins(m);
        if (!first) {
            if (begun)
                move(next, playing, n);
            else if (startNow)
                m.startNext(part64);
            startNow = false;
            return;
        }
        first = false;
        if (begun) {
            move(next, playing, n);
        } else if (m.m40 != -1) {
            if (playing.count == 0 || ending.count == 0)
                m.startNext(part64);
        } else if (m.handle.sound && soundLibrary().soundVirtual14(*m.handle.sound)) {
            move(next, ready, n);
            startNow = true;
        } else if (!m.handle.attached()) {
            release(next, n);
            startNow = true;
        }
    });

    walk(ready, [&](sead::ListNode* n) {
        if (!machineOf(n).handle.attached())
            release(ready, n);
        else if (begins(machineOf(n)))
            move(ready, playing, n);
    });

    walk(playing, [&](sead::ListNode* n) {
        // A machine's handler can stop the one after it, which then is in another list: the walk goes on there.
        for (sead::OffsetList& l : lists)
            if (n == &l.startEnd)
                originalFaults(0x0010CFA0, "a music list's own head stepped as a machine");
        if (machineOf(n).handle.attached())
            machineOf(n).calc();
        else
            release(playing, n);
    });
}

// 0x0025BF64, running on into 0x0025BF90
void SoundSystem::endFrame() {
    if (!machine2)
        originalFaults(0x0029466C, "no second music machine");
    machine2->step();
    if (!pool3C)
        originalFaults(0x002DF228, "no entry pool");
    pool3C->calc();
    if (!pool38)
        originalFaults(0x00489AD8, "no sound object pool");
    pool38->calc();
    if (!ring40)
        originalFaults(0x0025BF98, "no ring");
    ring40->calc();
}

}  // namespace albw::sound
