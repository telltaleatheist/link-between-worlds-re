// The sound entries: the +0x3C pool's entries (Entry109A64) and what hands them out, groups them, keeps them in
// records and starts them for actors, decompiled by hand (docs/sound.md, "The sound entries").
#include <cstdio>

#include "../../crt/arm_float.h"

#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/sead/safe_string.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

// The singleton as a caller reads it, faulting at `at` when there is none.
SoundSystem& system(uint32_t at) {
    SoundSystem* s = SoundSystem::sInstance;
    if (!s)
        originalFaults(at, "no sound system");
    return *s;
}

// Whether a node is in a list (its two links set), as the original tests it before putting it in one.
bool linked(const sead::ListNode& n) {
    return n.next != nullptr || n.prev != nullptr;
}

}  // namespace

// --- Entry109A64 ---

// 0x0052F210
uint32_t Entry109A64::soundId() const {
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (!handle->attached())
        return uint32_t(mE0);
    return soundLibrary().soundId(*handle->sound);
}

// 0x001E01C4
void Entry109A64::reset() {
    mE0 = -1;
    mF4 = 0x00FFFFFF;
    mE4 = -1;
    handle = &handle20;
    owner = nullptr;
    m34 = 0;
    m108 = 0;
    m109 = 0;
    m10A = 0;
    m10B = 0;
    m10C = 0;
    m10E = 0;
    m10F = 0;
    m110 = 0;
    m111 = 0;
    mE8 = 0;
    mEC = 0;
    mF8 = 0;
    mF0 = 0;
    m100 = 1.0f;
    m104 = 1.0f;
    for (int32_t i = 0; i < 5; ++i) {
        Ramp* r = i < ramps.size() ? ramps.at(i) : nullptr;
        if (!r)
            originalFaults(0x0010C7F8, "an entry with fewer than five ramps");
        r->set(0.0f, 0);
    }
    if (record) {
        record->drop();
        record = nullptr;
    }
    actor = nullptr;
    m118 = 1.0f;
    for (float& f : m11C)
        f = 0.0f;
    m134 = 1.0f;
}

// 0x001E0090, falling into 0x001E0098.
bool Entry109A64::hold(Part10C428* through, uint32_t id, SoundHandle* on) {
    m111 = uint32_t(mE0) != id ? 1 : 0;
    mE0 = int32_t(id);
    if (mE4 == -1)
        mE4 = int32_t(id);
    SoundHandle* h = on ? on : &handle20;
    if (!through && !(h->sound && soundLibrary().soundId(*h->sound) == id))
        originalFaults(0x00409170, "a hold through no actor");   // the actor's virtual read through null
    m30 = soundLibrary().holdSound(through, *h, id);   // 0x00409100
    handle = h;
    if (m108 == 0) {
        SoundSystem& sys = system(0x00379AEC);
        if (Entry10A4CC* g = sys.findGroup(id)) {
            g->add(this);
        } else {
            const uint32_t param = sys.soundUserParam(id);
            if (param & 0x40) {
                if (Entry10A4CC* made = sys.makeGroup(id, this))
                    made->mark(0x10);
            } else if (param & 0x20) {
                if (Entry10A4CC* made = sys.makeGroup(id, this))
                    made->mark(4);
            }
        }
        mFC = 0;
        m108 = 1;
        m10D = 1;
    }
    return m30 == 0;
}

// 0x001E0628
bool Entry109A64::holdKept(Part10C428* through, uint32_t id, SoundHandle* on) {
    m110 = 1;
    return hold(through, id, on);
}

// 0x001E035C, falling into 0x001E0364.
bool Entry109A64::begin(Part10C428* through, uint32_t id, SoundHandle* on) {
    if (id == 0xFFFFFFFFu)
        return false;
    mE0 = int32_t(id);
    if (mE4 == -1)
        mE4 = int32_t(id);
    SoundHandle* h = on ? on : &handle20;
    handle = h;
    SoundSystem& sys = system(0x005881A4);
    const uint32_t word = sys.soundUserWord(id);
    if (word & 0xFF) {
        mE8 = word & 0xFF;
        mEC = word & 0xFF;
    }
    bool inList44 = true;   // whether it goes in the singleton's +0x44
    if (!sys.keptSound(id)) {
        Entry10A4CC* g = sys.findGroup(id);
        if (g) {
            g->add(this);
        } else {
            const uint32_t param = sys.soundUserParam(id);
            if (param & 0x20) {
                g = sys.makeGroup(id, this);
                if (g)
                    g->mark(4);
            }
            if (param & 0x80) {
                if (!g)
                    g = sys.makeGroup(id, this);
                if (g)
                    g->mark(8);
            }
            const uint32_t count = (word & 0x3F00) >> 8;
            if (count) {
                if (!g)
                    g = sys.makeGroup(id, this);
                if (g) {
                    g->mark(1);
                    g->m2C = uint16_t(count);
                }
            }
            const uint32_t kind = (word & 0x7E0000) >> 17;
            if (kind) {
                if (!g)
                    g = sys.makeGroup(id, this);
                if (g) {
                    g->mark(2);
                    g->m2E = uint16_t(kind);
                }
            }
        }
        if (!g)
            sys.keepEntry(this);           // 0x004EB380
        else if (g->m18 & 0xB)
            inList44 = false;
    }
    if (inList44)
        sys.listEntry(this);               // 0x00297948
    mFC = 0;
    m100 = 1.0f;
    m104 = 1.0f;
    m109 = 1;
    m10D = 0;
    if (m110 != 0 && h != &handle20) {
        if (!through)
            originalFaults(0x004090E8, "a sound prepared through no actor");   // the actor's virtual
        m30 = soundLibrary().prepareSound(*through, *h, id, nullptr);   // 0x004090E0
        m10B = 1;
    }
    actor = through;
    m118 = 1.0f;
    for (float& f : m11C)
        f = 0.0f;
    m134 = 1.0f;
    return m10B == 0 || m30 == 0;
}

// 0x001E02B4
bool Entry109A64::beginNamed(Part10C428* through, const sead::SafeString& name) {
    const uint32_t id = system(0x00587FE8).itemId(name);   // 0x00587FCC
    return id != 0xFFFFFFFFu && begin(through, id);
}

// 0x001DF624
bool Entry109A64::beginNamed(Part10C428* through, const sead::SafeString& name, SoundHandle* holder) {
    m110 = 1;
    const uint32_t id = system(0x00587FE8).itemId(name);   // 0x00587FCC
    return id != 0xFFFFFFFFu && begin(through, id, holder);
}

// 0x001DFE74
void Entry109A64::keep(Part10A464* r) {
    if (record)
        record->drop();
    if (m109 == 0) {
        if (!handle)
            originalFaults(0x0057D86C, "an entry with no handle");
        if (!handle->attached()) {
            record = nullptr;
            return;
        }
    }
    record = r;
}

// 0x001DFECC
void Entry109A64::letGo(const Part10A464* r) {
    if (record == r)
        record = nullptr;
}

// 0x001DF950
void Entry109A64::command0B(int8_t value) {
    if (!handle)
        originalFaults(0x001DF954, "an entry with no handle");
    if (handle->sound)
        soundLibrary().soundCommand0B(*handle->sound, uint8_t(value));   // 0x0040D864
}

// 0x001DF8F8
void Entry109A64::alsoSound(const sead::SafeString& name) {
    if (!active())
        return;
    if (!SoundSystem::sInstance)
        originalFaults(0x00587FE8, "no sound system");
    mE4 = int32_t(SoundSystem::sInstance->itemId(name));   // 0x00587FCC
    m10F = mE4 != mE0;
}

// 0x001DF690
void Entry109A64::set128(float value) {
    m11C[3] = value;   // +0x128
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (handle->attached())
        soundLibrary().setSoundD8(*handle->sound, value);   // 0x0040D5EC
}

// 0x001DF744
void Entry109A64::set130(float value, int32_t frames) {
    m11C[5] = value;   // +0x130
    if (!handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (!handle->attached())
        return;
    Ramp* r = ramps.size() > 4 ? ramps.at(4) : nullptr;
    if (!r)
        originalFaults(0x0010C7F8, "an entry with fewer than five ramps");
    r->set(value, uint32_t(frames < 0 ? 0 : frames));
}

namespace {

// 0x001E02FC, 0x001DF984, 0x001DF5C4 and 0x001DF80C: `slot` set, then the ramp `index` moved to it when the handle holds a sound.
void setRamped(Entry109A64& e, float& slot, uint32_t index, float value, int32_t frames) {
    slot = value;
    if (!e.handle)
        originalFaults(0x0057D86C, "an entry with no handle");
    if (!e.handle->attached())
        return;
    Ramp* r = e.ramps.size() > index ? e.ramps.at(index) : nullptr;
    if (!r)
        originalFaults(0x0010C7F8, "an entry with too few ramps");
    r->set(value, uint32_t(frames < 0 ? 0 : frames));
}

}  // namespace

// 0x001E02FC
void Entry109A64::set11C(float value, int32_t frames) { setRamped(*this, m11C[0], 0, value, frames); }

// 0x001DF984
void Entry109A64::set120(float value, int32_t frames) { setRamped(*this, m11C[1], 1, value, frames); }

// 0x001DF5C4
void Entry109A64::set124(float value, int32_t frames) { setRamped(*this, m11C[2], 2, value, frames); }

// 0x001DF80C
void Entry109A64::set12C(float value, int32_t frames) { setRamped(*this, m11C[4], 3, value, frames); }

// 0x001DFEE0. `frames` above 0 is a signed compare.
void Entry109A64::setAutoStop(int32_t frames) {
    if (m109 == 0) {
        if (!handle)
            originalFaults(0x0057D86C, "an entry with no handle");
        if (!handle->attached())
            return;
    }
    if (m10D == 0 || frames <= 0)
        return;
    if (!handle)
        originalFaults(0x001DFF20, "an entry with no handle");
    if (handle->sound)
        soundLibrary().setAutoStop(*handle->sound, frames);   // 0x0040D9C8
}

// 0x001E05CC, with 0x0048BCF4.
void Entry109A64::unpause(int32_t frames) {
    if (!handle)
        originalFaults(0x0048BCF4, "an entry with no handle");
    if (handle->sound)
        soundLibrary().pauseSound(*handle->sound, false, frames);   // 0x0040DA3C
    m10C = 0;
}

// 0x001E0018
void Entry109A64::setPlayer(uint32_t player) {
    if (player > 0x04000001u && player < 0x0400000Bu) {
        m40 = player;
        m34 |= 2;
    }
}

// --- the pools and groups ---

// 0x002DEB3C
Entry109A64* Pool107AF8::take() {
    if (list14.count == 0)
        return nullptr;
    sead::ListNode* n = list14.popFront();
    if (!n)
        return nullptr;
    Entry109A64* e = Entry109A64::entryOf(n);
    list24.pushBack(&e->node);
    return e;
}

// 0x002DEAD0
void Pool107AF8::giveBack(Entry109A64* e) {
    if (linked(e->node00))
        return;
    e->reset();
    list24.erase(&e->node);
    list14.pushBack(&e->node);
}

// 0x002DF0B8
void Pool107AF8::stopByName(const sead::SafeString& name, int32_t frames) {
    const uint32_t id = system(0x002DF0CC).itemId(name);
    if (id == 0xFFFFFFFFu)
        return;
    stopById(id, frames);
}

// 0x002DF17C
void Pool107AF8::stopById(uint32_t id, int32_t frames) {
    if (list24.count == 0)
        return;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd;) {
        sead::ListNode* next = n->next;
        Entry109A64* e = Entry109A64::entryOf(n);
        if (!e->active()) {
            giveBack(e);
        } else if (e->isSound(id)) {
            e->stop(frames);
            if (frames == 0)
                giveBack(e);
        }
        n = next;
    }
}

// 0x00322274
void Entry10A4CC::add(Entry109A64* e) {
    if (linked(e->node10)) {
        e->stop(0);
        return;
    }
    list08.pushBack(&e->node10);
}

// 0x003223B8. The name is the format at 0x00322458 (read from the player's code.bin: one "%s" and no other '%') over
// the item's label, cut to 63 characters as 0x004994B0 cuts it.
void Entry10A4CC::mark(uint32_t bits) {
    if (bits == 0x10)
        m18 = 0;
    m18 |= bits;
    if (m24 != -1 || !(bits & 0x10))
        return;
    SoundSystem& sys = system(0x00588158);
    const char* label = sys.itemLabel(uint32_t(m28));
    if (!label)
        originalFaults(0x001001A6, "a group's sound with no label");   // the formatter reads the text through null
    char text[64];
    std::snprintf(text, sizeof text, gameTables().groupNameFormat, label);
    m24 = int32_t(sys.itemId(sead::SafeString(text)));
    if (m24 == -1)
        m18 = 0;
}

// 0x00379AF4
Entry10A4CC* Pool107E6C::find(uint32_t id) {
    if (list24.count == 0)
        return nullptr;
    for (sead::ListNode* n = list24.startEnd.next; n != &list24.startEnd; n = n->next) {
        Entry10A4CC* g = Entry10A4CC::entryOf(n);
        if (uint32_t(g->m28) == id)
            return g;
    }
    return nullptr;
}

// 0x00379B54
Entry10A4CC* Pool107E6C::make(uint32_t id, Entry109A64* e) {
    if (list14.count == 0)
        return nullptr;
    sead::ListNode* n = list14.popFront();
    if (!n)
        originalFaults(0x0010F1DC, "a group pool that counts entries it does not have");
    Entry10A4CC* g = Entry10A4CC::entryOf(n);
    list24.pushBack(&g->node);
    g->m28 = int32_t(id);
    g->add(e);
    return g;
}

// 0x005704A4
bool Pool107E6C::anyIsSound(uint32_t id) {
    if (!list34)
        originalFaults(0x005704AC, "no third list");
    if (list34->count == 0)
        return false;
    for (sead::ListNode* n = list34->startEnd.next; n != &list34->startEnd; n = n->next)
        if (Entry109A64::entryOf(n)->isSound(id))
            return true;
    return false;
}

// 0x00429A80
void Pool107E6C::keep(Entry109A64* e) {
    if (!list34)
        originalFaults(0x00429A84, "no third list");
    list34->pushBack(&e->node10);
}

// --- the singleton's calls ---

// 0x002DEB34
Entry109A64* SoundSystem::takeEntry() {
    if (!pool3C)
        originalFaults(0x002DEB44, "no entry pool");
    return pool3C->take();
}

// 0x002DEAC8
void SoundSystem::giveBackEntry(Entry109A64* e) {
    if (!pool3C) {   // the pool is first read once the entry is reset
        if (linked(e->node00))
            return;
        e->reset();
        originalFaults(0x002DEAF8, "no entry pool");
    }
    pool3C->giveBack(e);
}

// 0x002DF0B0
void SoundSystem::stopPoolNamed(SoundSystem* system, const sead::SafeString& name, int32_t frames) {
    if (!system)
        originalFaults(0x002DF0B0, "no sound system");
    Pool107AF8* pool = system->pool3C;
    if (!pool) {   // the pool is first read once the id is known
        if (SoundSystem::sInstance->itemId(name) == 0xFFFFFFFFu)
            return;
        originalFaults(0x002DF0DC, "no entry pool");
    }
    pool->stopByName(name, frames);
}

// 0x002DF174
void SoundSystem::stopPoolSound(uint32_t id, int32_t frames) {
    if (!pool3C)
        originalFaults(0x002DF188, "no entry pool");
    pool3C->stopById(id, frames);
}

// 0x00540304
bool SoundSystem::musicUnheld(SoundSystem* system) {
    if (!system)
        originalFaults(0x00540304, "no sound system");
    if (!system->machine2)
        originalFaults(0x0054030C, "no second music machine");
    return system->machine2->anyUnheld();
}

// 0x004E97BC
void SoundSystem::startRecordChecked(SoundSystem* system, const sead::SafeString& name, Part10A464* record) {
    if (!system)
        originalFaults(0x004E97C4, "no sound system");
    Entry109A64* e = Ring106FC4::startByName(system->ring40, name);
    if (!e || !record)
        return;
    record->take(e);
    if (!system->machine1)
        originalFaults(0x004E97E8, "no first music machine");
    record->command0B(int8_t(system->machine1->mDB));
}

// 0x00587F74
bool SoundSystem::startChecked(SoundSystem* system, const sead::SafeString& name, Part10A464* record) {
    if (!system)
        originalFaults(0x00587F78, "no sound system");
    Entry109A64* const e = Ring106FC4::startByName(system->ring40, name);
    if (e && record)
        record->take(e);
    return e != nullptr;
}

// 0x00587B50
bool SoundSystem::holdNamed(SoundSystem* system, const sead::SafeString& name, Part10A464* record) {
    if (!system)
        originalFaults(0x00587B54, "no sound system");
    Entry109A64* const e = Ring106FC4::startByIdNamed(system->ring40, name);
    if (e && record)
        record->take(e);
    return e != nullptr;
}

// 0x00587B7C. FIX (A): with no sound system or no ring the original reads through null.
bool SoundSystem::holdSound(SoundSystem* system, uint32_t id, Part10A464* record) {
    if (!system)
        originalFaults(0x00587B80, "no sound system");
    if (!system->ring40)
        originalFaults(0x0025BAF0, "no ring");
    Entry109A64* const e = system->ring40->startById(id);
    if (e && record)
        record->take(e);
    return e != nullptr;
}

// 0x00379AEC
Entry10A4CC* SoundSystem::findGroup(uint32_t id) {
    if (!pool48)
        originalFaults(0x00379AF8, "no group pool");
    return pool48->find(id);
}

// 0x00379B4C
Entry10A4CC* SoundSystem::makeGroup(uint32_t id, Entry109A64* e) {
    if (!pool48)
        originalFaults(0x00379B60, "no group pool");
    return pool48->make(id, e);
}

// 0x00588250
bool SoundSystem::keptSound(uint32_t id) {
    if (!pool48)
        originalFaults(0x0057049C, "no group pool");
    return pool48->anyIsSound(id);
}

// 0x004EB380
void SoundSystem::keepEntry(Entry109A64* e) {
    if (!pool48)
        originalFaults(0x00429A78, "no group pool");
    pool48->keep(e);
}

// 0x00297948
void SoundSystem::listEntry(Entry109A64* e) {
    if (!list44)
        originalFaults(0x00297954, "no list at +0x44");
    list44->pushBack(&e->node18);
}

// 0x00588194
uint32_t SoundSystem::soundUserWord(uint32_t id) {
    if (!part24)
        originalFaults(0x005881A8, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x005699E8, "no open sound archive");
    return library.soundUserWord(*data, id);   // 0x005699DC
}

// 0x00588224
bool SoundSystem::soundUserParamHas(uint32_t id, uint32_t mask) {
    if (!part24)
        originalFaults(0x00588234, "no archive player");
    Part10CAAC* data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056988C, "no open sound archive");
    return (library.soundUserParam(*data, id) & mask) != 0;   // 0x00569884
}

// 0x00569834, falling into 0x00569884.
uint32_t SoundSystem::userParamOf(const sead::SafeString& name) {
    return soundUserParam(itemId(name));
}

// 0x005881C8
bool SoundSystem::userParamHasNamed(const sead::SafeString& name, uint32_t mask) {
    return (userParamOf(name) & mask) != 0;
}

// 0x00297674, falling into 0x0029767C.
Entry109994* SoundSystem::takeSoundObject(Actor* actor) {
    if (!pool38)
        originalFaults(0x00297684, "no sound object pool");
    Pool1078C0& pool = *pool38;
    if (pool.list14.count == 0)
        return nullptr;
    sead::ListNode* n = pool.list14.popFront();
    if (!n)
        originalFaults(0x0010F1DC, "a sound object pool that counts objects it does not have");
    Entry109994* o = Entry109994::objectOf(n);
    pool.list24.pushBack(&o->node);
    if (!o->part)
        originalFaults(0x0019A2E0, "a sound object with no part");
    o->part->resetPosition();   // 0x0019A2DC
    if (actor)
        o->m38 = actor->m2CC;
    return o;
}

// 0x00297574, falling into 0x0029757C.
void SoundSystem::giveBackSoundObject(Entry109994* o) {
    o->stopSounds();
    if (!pool38)
        originalFaults(0x00297590, "no sound object pool");
    pool38->list24.erase(&o->node);
    pool38->list14.pushBack(&o->node);
}

// --- the actors' sound objects ---

// 0x0040789C. Players 1 to 3 get a limit of 1, player 0 none to speak of (0x7FFFFFFF).
void Part10C428::initialize(Part10B64C* player) {
    if (m54 != 0)
        return;
    archive = player;
    for (uint32_t i = 0; i < 4; ++i)
        soundLibrary().setActorPlayerLimit(parts[i], i == 0 ? 0x7FFFFFFF : 1);   // 0x00412868
    m54 = 1;
    m55 = 0;
}

// 0x004085E8
void Part10C484::setUp3D(Part10B64C* player_, Part10C51C* manager_) {
    if (m81 != 0)
        return;
    initialize(player_);   // 0x0040789C
    m81 = 1;
    manager = manager_;
    m82 = 0;
    player = player_;
}

// 0x0049105C
void Part109994::setUp3D(Part1064F8* listener) {
    const AudioMgr* mgr = AudioMgr::sInstance;
    if (!mgr)
        originalFaults(0x00491070, "no audio manager");
    // sead's DynamicCast of the manager's player (slot +0x00 against the type record 0x00727624) and of the listener
    // (slot +0x04 against 0x007275E4): both fields hold those classes here, so the casts keep them and null stays null.
    if (!listener)
        originalFaults(0x00491134, "no listener: the original reads its +0x0C through null");
    part.setUp3D(mgr->player, listener->part0C);
}

// 0x0019A6C8
void Entry109994::setUp3D() { SoundSystem::setUp3D(SoundSystem::sInstance, part); }

// 0x00297750
void Pool1078C0::setUp3D() {
    for (int32_t i = 0; i < entries.size(); ++i) {
        Entry109994* e = entries.at(i);
        if (!e)
            originalFaults(0x0019A6C8, "no entry: the original reads its +0x14 through null");
        e->setUp3D();
    }
}

// 0x00408794 (also ported over raw bytes as move_to_position, game/engine/vec_leaves.cpp)
void Part10C484::setPosition(const float (&p)[3]) {
    if (m80 == 0) {
        m68[3] = albw_f32_canon(p[0] - m68[0]);
        m68[4] = albw_f32_canon(p[1] - m68[1]);
        m68[5] = albw_f32_canon(p[2] - m68[2]);
    }
    m68[0] = p[0];
    m68[1] = p[1];
    m68[2] = p[2];
    m80 = 0;
}

// 0x004087F0
void Part10C484::resetPosition() {
    m80 = 1;
    for (float& f : m68)
        f = 0.0f;
}

// 0x004078FC
uint8_t Part10C428::setupSound(SoundLibrary& library, SoundHandle& handle, uint32_t id, const SoundStartInfo* info,
                               bool hold) {
    if (m54 == 0)
        return 0x10;
    return library.setupSound(*this, handle, id, nullptr, hold, info);   // 0x0040A7EC
}

// 0x00407970
uint8_t Part10C428::setupSoundAmbient(SoundLibrary& library, SoundHandle& handle, uint32_t id,
                                      const SoundStartInfo* info, const AmbientInfo* ambient, bool hold) {
    if (m54 == 0)
        return 0x10;
    return library.setupSound(*this, handle, id, ambient, hold, info);   // 0x0040A7EC
}

// 0x00408628
uint8_t Part10C484::setupSound(SoundLibrary& library, SoundHandle& handle, uint32_t id, const SoundStartInfo* info,
                               bool hold) {
    if (m81 == 0)
        return 0x10;
    Sound3DParam arg;   // 0x004088D0
    for (int i = 0; i < 3; ++i) {
        arg.position[i] = m68[i];
        arg.step[i] = m68[3 + i];
    }
    arg.m1C = m64;
    if (player) {
        Sound3DInfo i;
        if (library.sound3DInfo(*player, id, &i)) {   // 0x005697E0
            arg.flags = i.flags;
            arg.ratio = i.ratio;
            arg.m29 = i.m09;
            arg.curve = i.curve == 2 ? 2 : 1;
        }
        arg.userParam = library.soundUserParamOf(*player, id);   // 0x00569884
    }
    AmbientInfo ambient;
    ambient.manager = manager;
    ambient.actor = this;
    ambient.allocator = manager;   // its +0x04, or null with no manager
    ambient.arg = &arg;
    ambient.argSize = Sound3DParam::k3dsSize;
    const uint8_t r = setupSoundAmbient(library, handle, id, info, &ambient, hold);   // 0x00407970
    if (handle.sound)
        library.soundCommand0A(*handle.sound, 3);   // 0x0040D5F4
    return r;
}

// 0x00199C7C
Entry109A64* Entry109994::startSound(uint32_t id, Part10A464* record, SoundHandle* on, int32_t* out) {
    m4C = 1;
    if (m4A == 0 || id == 0xFFFFFFFFu || m49 == 0)
        return nullptr;
    if (m4B != 0) {
        const uint32_t player = system(0x005883B4).soundPlayerId(id) - 0x04000005u;
        if (player > 2)
            return nullptr;
    }
    Entry109A64* e = nullptr;
    for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd; n = n->next)
        if (Entry109A64::entryOf(n)->isSound(id))
            e = Entry109A64::entryOf(n);   // the last that is
    bool fresh = false;
    if (!e) {
        SoundSystem& sys = system(0x002DEB34);
        e = sys.takeEntry();
        if (!e)
            return nullptr;
        while (linked(e->node00)) {
            sys.giveBackEntry(e);
            e = sys.takeEntry();
            if (!e)
                return nullptr;
        }
        fresh = true;
    }
    if (record)
        record->take(e);
    Part10C428* through = part ? &part->part : nullptr;
    const bool held = on ? e->holdKept(through, id, on) : e->hold(through, id);
    if (out)
        *out = int32_t((e->m30 & 0xFF) > 0x15 ? 0x15 : e->m30 & 0xFF);
    if (!held) {
        if (fresh)
            system(0x002DEAC8).giveBackEntry(e);
        if (record)
            record->drop();
        return nullptr;
    }
    if (fresh) {
        list28.pushBack(&e->node00);
        if (!system(0x0058822C).soundUserParamHas(id, 0x40000000)) {
            e->set128(m40);
            e->set130(m44, 0);
        }
    }
    e->owner = this;
    return e;
}

// 0x0019A020
Entry109A64* Entry109994::startNamed(const sead::SafeString& name, SoundHandle* holder, int32_t* out) {
    SoundSystem& sys = system(0x002DEB34);
    Entry109A64* e = sys.takeEntry();
    if (!e)
        return nullptr;
    while (linked(e->node00)) {
        sys.giveBackEntry(e);
        e = sys.takeEntry();
        if (!e)
            return nullptr;
    }
    const uint32_t id = sys.itemId(name);
    bool may = id != 0xFFFFFFFFu && m49 != 0;
    if (may && m4B != 0)
        may = sys.soundPlayerId(id) - 0x04000005u <= 2;
    if (may) {
        Part10C428* through = part ? &part->part : nullptr;
        const bool begun = holder ? e->beginNamed(through, name, holder) : e->beginNamed(through, name);
        if (out)
            *out = int32_t((e->m30 & 0xFF) > 0x15 ? 0x15 : e->m30 & 0xFF);
        if (begun) {
            list28.pushBack(&e->node00);
            if (m48 != 0)
                e->pause(0);   // 0x001E01A8
            if (!sys.userParamHasNamed(name, 0x40000000)) {
                e->set128(m40);
                e->set130(m44, 0);
            }
            e->owner = this;
            return e;
        }
    }
    sys.giveBackEntry(e);
    return nullptr;
}

// 0x00527794
bool Entry109994::playsNamed(const sead::SafeString& name) {
    if (list28.count == 0)
        return false;
    const uint32_t id = system(0x00587FE8).itemId(name);   // 0x00587FCC
    if (id == 0xFFFFFFFFu)
        return false;
    for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd; n = n->next)
        if (Entry109A64::entryOf(n)->isSound(id))
            return true;
    return false;
}

// 0x0019A6DC. Each entry's next is read before the entry is looked at.
void Entry109994::stopSound(uint32_t id, int32_t frames) {
    if (list28.count == 0)
        return;
    for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd;) {
        sead::ListNode* next = n->next;
        Entry109A64* e = Entry109A64::entryOf(n);
        if (e->isSound(id)) {
            e->stop(frames);
            if (frames == 0)
                list28.erase(n);
        }
        n = next;
    }
}

// 0x0019A848. Each entry's next is read before the entry is looked at.
void Entry109994::stopSounds() {
    if (m48 != 0) {
        if (list28.count != 0)
            for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd; n = n->next)
                Entry109A64::entryOf(n)->unpause(5);
        m48 = 0;
        if (list28.count != 0)
            for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd;) {
                sead::ListNode* next = n->next;
                Entry109A64::entryOf(n)->stop(5);
                n = next;
            }
    } else {
        for (sead::ListNode* n = list28.startEnd.next; n != &list28.startEnd;) {
            sead::ListNode* next = n->next;
            Entry109A64* e = Entry109A64::entryOf(n);
            const uint32_t id = e->soundId();
            if (system(0x0058822C).soundUserParamHas(id, 0x08000000) || (e->m109 != 0 && e->m10A != 0)) {
                e->stop(0);
                list28.erase(n);
            }
            n = next;
        }
    }
    m3C = -1;
    m38 = 0;
    m4C = 0;
    m4D = 0;
}

// 0x001507D8
bool startActorSound(Actor* actor, const sead::SafeString& name, Part10A464* record) {
    SoundSystem& sys = system(0x00587FE8);
    const uint32_t id = sys.itemId(name);
    bool fresh = false;
    if (!actor->sound3F4) {
        actor->sound3F4 = sys.takeSoundObject(actor);
        if (!actor->sound3F4)
            return false;
        if (!actor->sound3F4->part)
            originalFaults(0x0019A4C8, "a sound object with no part");
        actor->sound3F4->part->setPosition(actor->m3D0);   // 0x0019A4C4
        fresh = true;
    }
    Entry109A64* e = actor->sound3F4->startSound(id, record);   // 0x0019AA88
    if (!e) {
        if (fresh) {
            sys.giveBackSoundObject(actor->sound3F4);
            actor->sound3F4 = nullptr;
        }
        return false;
    }
    if (fresh)
        actor->list3F8.pushBack(&actor->sound3F4->node20);
    if (record)
        record->take(e);
    return true;
}

// --- the records ---

// 0x0025B6A8
void Part10A464::take(Entry109A64* e) {
    if (entry) {
        entry->letGo(this);
        entry = nullptr;
        m14 = 0;
    }
    if (!e)
        return;
    entry = e;
    e->keep(this);
    if (m14 & 2)
        entry->setPlayer(m20);
}

// 0x0025B74C
void Part10A464::command0B(int8_t value) {
    if (entry)
        entry->command0B(value);
}

// 0x0025B738
void Part10A464::alsoSound(const sead::SafeString& name) {
    if (entry)
        entry->alsoSound(name);
}

// 0x005391D8
bool Part10A464::entryChanged() const { return entry && entry->m111 != 0; }

// 0x0025B810
void Part10A464::set11C(float value, int32_t frames) {
    if (entry)
        entry->set11C(value, frames);
}

// 0x0025B61C
void Part10A464::set124(float value, int32_t frames) {
    if (entry)
        entry->set124(value, frames);
}

// 0x0025B680
void Part10A464::set12C(float value, int32_t frames) {
    if (entry)
        entry->set12C(value, frames);
}

// 0x0025B788
void Part10A464::setAutoStop(int32_t frames) {
    if (entry)
        entry->setAutoStop(frames);
}

// 0x0025B70C
void Part10A464::drop() {
    if (!entry)
        return;
    entry->letGo(this);
    entry = nullptr;
    m14 = 0;
}

// 0x005391EC, with 0x001E007C.
const LibrarySound* Part10A464::entrySound() const {
    if (!entry)
        return nullptr;
    if (!entry->handle)
        originalFaults(0x001E0080, "an entry with no handle");
    return entry->handle->sound;
}

// 0x0025B84C (its vtable's slot 0, 0x006D68BC), then the disposer's destructor.
Part10A464::~Part10A464() {
    drop();
}

}  // namespace sound
}  // namespace albw
