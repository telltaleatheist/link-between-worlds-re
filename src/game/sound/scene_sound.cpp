// The sound told that the game goes to another scene, and the sounds a menu's buttons make where they are on the screen
// (docs/sound.md, "A scene change" and "The buttons' sounds"), decompiled by hand.
#include "game/app/engine_singleton.h"
#include "game/common/bit_flags.h"
#include "game/common/game_tables.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/layout/layout.h"
#include "game/layout/pane.h"
#include "game/sead/safe_string.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

SoundSystem& system(uint32_t at) {
    if (!SoundSystem::sInstance)
        originalFaults(at, "no sound system");
    return *SoundSystem::sInstance;
}

// 0x00588004: how far left or right a sound is heard for a pane this far from the middle of the screen. A place that is
// not a number is handed on as it is.
float panOf(const nw::lyt::Pane& pane) {
    float x = pane.translate[0];
    if (pane.parent)
        x = pane.parent->translate[0] + x;
    x *= 0.0025f;
    if (x < -0.6f)
        return -0.6f;
    return x > 0.6f ? 0.6f : x;
}

}  // namespace

// 0x004EB6BC
void SoundSystem::sceneAsked(SoundSystem* s) {
    if (!s)
        originalFaults(0x004EB6CC, "no sound system");
    s->m78[1] = 0;
    if (!s->machine2)
        originalFaults(0x00540A84, "no second music machine");
    // The staff credits' music plays on, unless +0x81 says otherwise.
    if (!s->machine2->playsName(sead::SafeString(gameTables().staffCreditName)) || s->m78[9] != 0)
        s->machine2->stopAll(60);
    s->machine2->freeListed();
    if (!s->pool3C)
        originalFaults(0x002DEBAC, "no pool of sounds");
    s->pool3C->stopForScene(30);
    if (!s->machine1)
        originalFaults(0x0025B3BC, "no first music machine");
    s->machine1->sceneAsked();
    if (!s->ring40)
        originalFaults(0x004EB748, "no ring");
    s->ring40->m84 = 0;
    s->ring40->m85 = 0;
    if (!s->pool38)
        originalFaults(0x00297648, "no sound object pool");
    s->pool38->refuseStarts();
    s->m78[9] = 0;
}

// 0x004EAC54
void SoundSystem::loadHeapLevel(int32_t depth) {
    if (uint32_t(depth) >= 4)
        return;
    if (!part24)
        originalFaults(depth == 0 ? 0x004EAC80 : 0x004EACD8, "no archive player");
    SoundLibrary& library = soundLibrary();
    int32_t from = depth;
    if (depth == 0) {
        library.loadHeapState(*part24, m10[0]);
        m10[1] = m10[2] = m10[3] = -1;
    } else {
        while (from > 0 && m10[from] <= 0)
            --from;
    }
    library.loadHeapState(*part24, m10[from]);
    for (int32_t i = depth + 1; i < 4; ++i)
        m10[i] = -1;
}

// 0x004EB9F4
void SoundSystem::loadHeapStart() {
    if (!part24)
        originalFaults(0x004EBA04, "no archive player");
    soundLibrary().loadHeapState(*part24, m10[0]);
    m10[1] = m10[2] = m10[3] = -1;
}

// 0x00296BD0
void MusicMachine2::stopAll(int32_t frames) { stopMachines(0x10000, -1, frames, 0); }

// 0x0029450C. Each machine's next is read before it is moved.
void MusicMachine2::freeListed() {
    for (uint32_t i = 1; i < 3; ++i) {
        if (lists[i].count == 0)
            continue;
        for (sead::ListNode* n = lists[i].startEnd.next; n != &lists[i].startEnd;) {
            MusicMachine3* m = reinterpret_cast<MusicMachine3*>(n);
            n = n->next;
            m->stop(0);
            m->reset();
            lists[i].erase(&m->node);
            lists[4].pushBack(&m->node);
        }
    }
}

// 0x002DEBA0. Each entry's next is read before the entry is looked at.
void Pool107AF8::stopForScene(int32_t frames) {
    if (list24.count == 0)
        return;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd;) {
        Entry109A64* e = static_cast<sead::TListNode<Entry109A64>*>(n)->data;
        n = n->next;
        if (e->active()) {
            if (system(0x005883B4).soundPlayerId(e->soundId()) == 0x04000002u)
                continue;
            e->stop(frames);
            if (frames != 0)
                continue;
        }
        giveBack(e);
    }
}

// 0x002DEFD8. Each entry's next is read before the entry is looked at.
void Pool107AF8::stopForScroll(int32_t frames) {
    if (list24.count == 0)
        return;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd;) {
        Entry109A64* const e = Entry109A64::entryOf(n);
        n = n->next;
        if (e->active()) {
            const uint32_t player = system(0x005883B4).soundPlayerId(e->soundId()) - 0x04000000u;
            if (player == 2 || player == 3 || (player >= 5 && player <= 7) || player == 10)
                continue;
            e->stop(frames);
            if (frames != 0)
                continue;
        }
        giveBack(e);
    }
}

// 0x00297648
void Pool1078C0::refuseStarts() {
    for (int32_t i = 0; i < entries.size(); ++i)
        entries.at(i)->m4A = 0;
}

// 0x0025B398
void MusicMachine1::sceneAsked() {
    const EngineSingleton* engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x0025B3AC, "no engine singleton");
    const int8_t mode = int8_t(engine->m25);
    if (mode != 2 && mode != 3)
        freeSceneSounds();
    state.changeState(0);
}

// 0x0025B398, its part between the engine's test and the change of state (from 0x0025B3BC to 0x0025B548).
void MusicMachine1::freeSceneSounds() {
    const Object00709DF8* const o = Object00709DF8::sInstance;
    if (state.current != 0) {
        for (int32_t& v : m44)
            v = -1;
        mD9 = 0;
        mDA = 0;
        if (o && o->next.kind == 0x15) {
            const Object0070B728* save = Object0070B728::sInstance;
            const char* name = gameTables().roomFieldNames[save && save->flag(0x2D2) ? 19 : 18];
            system(0x00297138).playMusic(sead::SafeString(name));
        }
    }
    const auto outside = [](const Room& r) { return r.kind == 8 || r.kind == 0x26; };
    if (!o || outside(o->next) || outside(o->room)) {
        system(0x004EB9F8).loadHeapStart();
        return;
    }
    const Object0070C8E0* map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x00582278, "no Mapdata object at 0x0070C8E0");
    const MapRow* row = map->row(o->next.kind, o->next.number);
    if (!row)   // FIX (A): docs/fixes.md
        originalFaults(0x0025B4A4, "a kind with no rows: its sound group read through null");
    if (row->group == 0xB) {
        system(0x004EAC98).loadHeapLevel(1);
    } else if (m3C == 0x1A) {
        if (system(0x0025B510).m78[9] != 0)
            system(0x004EB9F8).loadHeapStart();
    } else if (m3C != row->group) {
        system(0x004EAC98).loadHeapLevel(2);
    } else if (o->room.kind == 1 && o->room.number == 0x1E && o->room.m08 == 2) {
        system(0x004EAC98).loadHeapLevel(1);
    }
}

// 0x00587BE0
bool SoundSystem::startOn(SoundSystem* s, const sead::SafeString& name, const LayoutHolder* holder,
                          Part10A464* record) {
    if (!s)
        originalFaults(0x00587C08, "no sound system");
    const uint32_t id = s->itemId(name);
    if (id == 0xFFFFFFFFu)
        return false;
    Sound3DInfo info;
    const bool placed = !soundLibrary().sound3DInfo(*s->part24, id, &info) || (info.flags & 4) != 0;
    Part10A464 own(0x00000000);   // sp: let go of at the end
    if (!record)
        record = &own;
    Entry109A64* const e = Ring106FC4::start(s->ring40, id);
    if (!e)
        return false;
    record->take(e);
    if (placed && holder) {
        if (!holder->layout)
            originalFaults(0x00587CB4, "a holder with no layout");
        if (holder->layout->rootPane)
            record->set11C(panOf(*holder->layout->rootPane), 0);
    }
    return true;
}

// 0x005887F8
bool SoundSystem::startOwn(SoundSystem* s, const sead::SafeString& name, const LayoutHolder* holder, Part10A464* record,
                           bool plain) {
    Part10A464 own(0x00000000);   // sp+0x50: let go of at the end
    if (!record)
        record = &own;
    if (holder) {
        if (!holder->layout)
            originalFaults(0x00588840, "a holder with no layout");
        const nw::lyt::Pane* const root = holder->layout->rootPane;
        const char* const layoutName = holder->name.cstr();
        sead::FormatFixedSafeString<64> text;   // 0x00689024
        const auto there = [&](uint32_t reader) {
            if (!s)
                originalFaults(reader, "no sound system");
            return s->itemId(sead::SafeString(text.cstr())) != 0xFFFFFFFFu;
        };
        bool found = false;
        if (root) {
            text.format("%s_%s_%s", name.cstr(), layoutName, root->name);   // 0x004994B0
            found = there(0x005888A0);
            if (!found) {
                text.format("%s_%s", name.cstr(), root->name);
                found = there(0x00588914);
            }
        }
        if (!found) {
            text.format("%s_%s", name.cstr(), layoutName);
            found = there(0x005889BC);
        }
        if (found) {
            if (!startOn(s, sead::SafeString(text.cstr()), holder, record))
                return false;
            record->alsoSound(name);   // 0x0025B738
            return true;
        }
    }
    return plain && startOn(s, name, holder, record);
}

}  // namespace sound
}  // namespace albw
