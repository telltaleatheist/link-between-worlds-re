// The sound system's own work at the start of each sound frame (0x004E9A08) and the five parts it steps: the music's
// volume, the room's own sound, the sounds waiting to start, the groups of sounds and the 3D engine's ramp
// (docs/sound.md, "The start of the sound's frame").
#include <cstddef>
#include <cstdio>

#include "../../crt/arm_arith.h"
#include "../../crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/fast_math.h"
#include "game/sead/safe_string.h"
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

constexpr uint32_t kOne = 0x3F800000;     // 1.0
constexpr uint32_t kMost = 0x3FA66666;    // 1.3

// Whether a sound of a group counts in its sums: not started yet, or past its first frame.
bool counts(const Entry109A64& e) { return e.m108 == 0 || e.mFC != 0; }

// The loudness several sounds together are given: their sum up to 1.0, then ln(sum) + 1, at most 1.3. The original
// compares the bits as signed words.
float loudness(float sum) {
    if (albw_f32_bits_s(sum) <= int32_t(kOne))
        return sum;
    const float v = albw_f32_canon(fast_log(gameTables().fastMath, sum) + 1.0f);
    return albw_f32_bits_s(v) > int32_t(kMost) ? albw_f32_from_bits(kMost) : v;
}

// The sums over a group's sounds: the volumes, and each other value times its sound's volume.
struct Sums {
    float volume = 0.0f, pan = 0.0f, span = 0.0f, send = 0.0f, m14 = 0.0f;
    void add(float v, float pan_, float span_, float send_, float m14_) {
        volume = albw_f32_canon(v + volume);
        pan = albw_f32_canon(albw_vfp_mla(pan, pan_, v));
        span = albw_f32_canon(albw_vfp_mla(span, span_, v));
        send = albw_f32_canon(albw_vfp_mla(send, send_, v));
        m14 = albw_f32_canon(albw_vfp_mla(m14, m14_, v));
    }
    bool heard() const { return !albw_fcmp_le(volume, 0.0f); }   // not for a NaN
};

// The node whose place in its parent's children `n` is.
Node10B7D8* nodeOf(const sead::ListNode* n) {
    return reinterpret_cast<Node10B7D8*>(const_cast<char*>(reinterpret_cast<const char*>(n)) -
                                         offsetof(Node10B7D8, childNode));
}

// Node10B7D8::combined's step of the result `so far` with the next node's: an unordered compare keeps `next` between
// nodes, as the original's two branches do.
float joined(float soFar, float next, uint32_t mode) {
    switch (mode) {
    case 0: return albw_f32_canon(soFar * next);
    case 1: return albw_f32_canon(soFar + next);
    case 2: return albw_fcmp_hs(soFar, next) ? next : soFar;
    case 3: return albw_fcmp_le(soFar, next) ? next : soFar;
    default: return soFar;
    }
}

}  // namespace

// --- the music's volume ---

// 0x0048F288. Its own part is Ramp::step1's; each child's next is read after the child.
void Node10B7D8::stepAll() {
    step1();
    if (children.count == 0)
        return;
    for (sead::ListNode* n = children.front(); n != children.end(); n = n->next)
        nodeOf(n)->stepAll();
}

// 0x0057E558
float Node10B7D8::combined(uint32_t mode) const {
    float v = mode == 0 ? 1.0f : mode == 2 ? albw_f32_from_bits(0x7F7FFFFF) : mode == 3 ? albw_f32_from_bits(0xFF7FFFFF) : 0.0f;
    if (parent && parent->m18 == 1)
        v = joined(v, parent->combined(mode), mode);
    if (children.count != 0)
        for (const sead::ListNode* n = children.front(); n != children.end(); n = n->next)
            if (nodeOf(n)->m18 == 2)
                v = joined(v, nodeOf(n)->combined(mode), mode);
    switch (mode) {
    case 0: return albw_f32_canon(v * value);
    case 1: return albw_f32_canon(v + value);
    case 2: return albw_fcmp_lo(v, value) ? v : value;
    case 3: return albw_fcmp_gt(v, value) ? v : value;
    default: return v;
    }
}

// 0x00407F04, falling into 0x00407F88.
void MusicMachine2::calc() {
    root.stepAll();
    float volume = root.combined(2);
    for (uint32_t i = 0; i < 4; ++i) {
        Ramp* const r = uint32_t(ramps.size()) > i ? ramps.at(int32_t(i)) : nullptr;
        if (!r)
            originalFaults(0x00407F40, "fewer than four ramps");
        r->step1();
        volume = albw_f32_canon(r->value * volume);
    }
    if (!player0)
        originalFaults(0x00407F98, "no sound player");
    player0->setVolume(volume);
}

// --- the room's own sound ---

// 0x0025AF44
void MusicMachine1::calc() {
    if (state.current == 0)
        return;
    const bool first = m44[1] == -1;
    m44[1] = m44[0];
    m44[3] = m44[2];
    const uint8_t before = mD9;
    if (!Object0070C8E0::sInstance)
        originalFaults(0x00581C5C, "no Mapdata object at 0x0070C8E0");
    if (const StageRoom* room = Object0070C8E0::sInstance->currentRoom()) {
        m44[0] = int16_t(room->entry.arg3);   // +0x4A
        m44[2] = int16_t(room->entry.arg1);   // +0x46
        mD9 = room->entry.arg11 == 0;         // +0x5C
    } else {
        m44[0] = -1;
        mD9 = 0;
        m44[2] = -1;
    }
    mDA = mD9 != before;
    state.executeState(0x0025B01C);

    float volume;
    bool start = true;
    if (m44[0] == 4) {
        const Object00709DF8* const scene = Object00709DF8::sInstance;
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (scene && (scene->room.kind == 7 || scene->room.kind == 0x25) && link && link->part14Has44())
            start = false;
        volume = 1.0f;
    } else if (m44[0] == 5) {
        volume = 0.75f;
    } else if (m44[0] == 6) {
        volume = 0.5f;
    } else {
        return;
    }
    if (start)
        SoundSystem::startRecordNamed(SoundSystem::sInstance, sead::SafeString(gameTables().roomSound), &part78);
    if (m44[1] != m44[0])
        part78.setVolume(volume, first ? 0 : 60);
}

// --- the sounds waiting to start ---

// 0x0049F5A8, falling into 0x0049F5FC.
void List107AE0::startAll() {
    if (count != 0)
        for (sead::ListNode* n = front(); n != end(); n = n->next)
            Entry109A64::entryOf(n)->startIfReady();
    clear();
}

// 0x001DFE4C
bool Entry109A64::startIfReady() { return m10A == 0 && mF0 == 0 && mE8 == 0 && start(); }

// 0x001DFB30. FIX (A): the handle, read again at each use, is asked for once (docs/fixes.md).
bool Entry109A64::start() {
    mFC = 0;
    if (m109 == 0)
        return false;
    m108 = 1;
    m109 = 0;
    if (!actor)
        return false;
    SoundLibrary& library = soundLibrary();
    if (m110 != 0) {   // begin prepared it
        if (!handle)
            originalFaults(0x001DFB80, "an entry with no handle");
        if (handle->sound)
            library.startPrepared(*handle->sound);   // 0x0040D80C
        const float v = handle->attached() ? library.soundVolume(*handle->sound) : m104;   // 0x0056A138
        m100 = albw_f32_canon(v * m100);
        setVolumeThrough(*handle, m100, 0);
    } else {
        if (!handle)
            originalFaults(0x004090A0, "an entry with no handle");
        SoundStartInfo info;
        info.m00 = m34;
        info.m04 = m38;
        info.m08 = m3C;
        info.m0C[0] = m40;
        info.m0C[1] = m44;
        info.m0C[2] = m48;
        info.m18 = m4C;
        info.m1C = m50;
        info.m20 = m54;
        info.m24 = m58;
        info.m28 = m5C;
        info.m2C = m60;
        info.m30 = m64;
        info.m34 = m68;
        info.m38 = m6C;
        info.m3C = m70;
        info.m3D = m71;
        info.m44 = m78;
        m30 = library.startSound(*actor, *handle, uint32_t(mE0), m34 ? &info : nullptr);   // 0x004090A0
        if (m30 != 0)
            return false;
        m104 = m100;
        if (handle->attached())
            setVolumeThrough(*handle, m104, 0);
        if (handle->attached())
            library.setSoundCC(*handle->sound, m118);   // 0x0040E1A8
    }
    const auto ramp = [this](uint32_t i, float to) {
        if (!handle->attached())
            return;
        Ramp* const r = uint32_t(ramps.size()) > i ? ramps.at(int32_t(i)) : nullptr;
        if (!r)
            originalFaults(0x0010C7F8, "an entry with fewer than five ramps");
        r->set(to, 0);
    };
    ramp(0, m11C[0]);
    ramp(1, m11C[1]);
    ramp(2, m11C[2]);
    if (handle->attached())
        library.setSoundD8(*handle->sound, m11C[3]);
    ramp(3, m11C[4]);
    ramp(4, m11C[5]);
    if (handle->attached())
        library.setSequenceTempo(*handle->sound, m134);   // 0x00410260
    mE8 = 0;
    mEC = 0;
    mF0 = 0;
    return true;
}

// 0x001E0040
void Entry109A64::startIn(uint32_t delay) {
    if (m108 != 0)
        return;
    if (delay >= 0x1000000)
        delay = 0;
    mF0 = delay;
    if (delay == 0 && mE8 == 0)
        start();
}

// 0x001DFFA8
void Entry109A64::scaleStart(float by) {
    if (m108 == 0)
        m100 = albw_f32_canon(m100 * by);
}

// 0x001DF9E4
void Entry109A64::scaleVolume(float by) {
    const float v = albw_f32_canon(m100 * by);
    if (m108 == 0) {
        m100 = v;
        return;
    }
    m104 = v;
    if (!handle)
        originalFaults(0x0048BD2C, "an entry with no handle");
    setVolumeThrough(*handle, v, 0);
}

// --- the groups ---

// 0x00429AA4, falling into 0x0049F5FC on its third list. Each group's next is read before the group's step.
void Pool107E6C::calc() {
    if (list24.count != 0) {
        for (sead::ListNode* n = list24.front(); n != list24.end();) {
            sead::ListNode* const next = n->next;
            Entry10A4CC* const g = Entry10A4CC::entryOf(n);
            if (g->list08.count != 0) {   // 0x0054D254
                g->step();
            } else {
                g->reset();
                list24.erase(n);
                list14.pushBack(n);
            }
            n = next;
        }
    }
    if (!list34)
        originalFaults(0x0049F5FC, "no list of the sounds in no group");
    list34->clear();   // 0x0049F5FC
}

// 0x003221DC
void Entry10A4CC::reset() {
    m18 = 0;
    m1C = 0;
    m20 = 0;
    m24 = -1;
    m28 = -1;
    m2C = 0;
    m2E = 0;
    ramps[0].set(1.0f, 0);
    for (int i = 1; i < 5; ++i)
        ramps[i].set(0.0f, 0);
    mA8 = 0;
}

// 0x003222C4
void Entry10A4CC::step() {
    if (list08.count == 0)
        return;
    uint32_t n = 0;
    for (sead::ListNode* at = list08.front(); at != list08.end();) {
        sead::ListNode* const next = at->next;
        const Entry109A64* const e = Entry109A64::entryOf(at);
        if (!e->active())
            list08.erase(at);
        else if (counts(*e))
            ++n;
        at = next;
    }
    m20 = m1C;
    m1C = n;
    if (list08.count == 0)
        return;
    if (m18 & 0x10) {
        playAsOne();
        return;
    }
    if (m18 & 0xB)
        startWaiting();
    if (m18 & 4)
        shareVolume();
}

// 0x00321900
void Entry10A4CC::shareVolume() {
    if (!(m18 & 4))
        return;
    float sum = 0.0f;
    for (sead::ListNode* n = list08.front(); n != list08.end(); n = n->next) {
        const Entry109A64* const e = Entry109A64::entryOf(n);
        if (!counts(*e))
            continue;
        if (!e->handle)
            originalFaults(0x001E0080, "an entry with no handle");
        if (e->handle->sound)
            sum = albw_f32_canon(soundLibrary().soundPart30(*e->handle->sound, 0) + sum);
    }
    float share = 1.0f;
    if (albw_f32_bits_s(sum) > int32_t(kOne))
        share = albw_f32_canon(1.0f / albw_f32_canon(fast_log(gameTables().fastMath, sum) + 1.0f));
    if (m20 != 0)
        ramps[0].setBySteps(share, 0.05f);
    else
        ramps[0].set(share, 0);
    ramps[0].step1();
    for (sead::ListNode* n = list08.front(); n != list08.end(); n = n->next)
        Entry109A64::entryOf(n)->scaleVolume(ramps[0].value);
}

namespace {

// The archive's item `text` names, or `otherwise` when it has none.
int32_t itemOr(const char* text, int32_t otherwise) {
    const sead::SafeString name(text);
    return system(0x00588370).hasItem(name) ? int32_t(system(0x00587FE8).itemId(name)) : otherwise;
}

}  // namespace

// 0x00321D9C, its part up to 0x00322058. The two names are formats read from the player's code.bin, cut to 63 characters
// as 0x004994B0 cuts them.
void Entry10A4CC::joinStarts() {
    int32_t waiting = 0;
    for (sead::ListNode* n = list08.front(); n != list08.end(); n = n->next)
        if (Entry109A64::entryOf(n)->m10E == 0)
            ++waiting;
    if (waiting <= 1)
        return;
    const char* const label = system(0x00588158).itemLabel(uint32_t(m28));
    if (!label)
        originalFaults(0x001001A6, "a group's sound with no label");   // the formatter reads the text through null
    char text[64];
    std::snprintf(text, sizeof text, gameTables().groupCountFormat, label, int(waiting));
    m24 = itemOr(text, m24);
    if (m24 == -1) {
        std::snprintf(text, sizeof text, gameTables().groupBindFormat, label);
        m24 = itemOr(text, m24);
        if (m24 == -1)
            return;
    }

    Sums sums;
    for (sead::ListNode* n = list08.front(); n != list08.end();) {
        sead::ListNode* const next = n->next;
        Entry109A64* const e = Entry109A64::entryOf(n);
        if (e->m10E == 0) {
            if (!e->owner) {
                sums.volume = albw_f32_canon(sums.volume + 1.0f);
            } else {
                AmbientParam a;
                system(0x004EA174).ambientFor(uint32_t(m28), *e->owner, a);
                sums.add(a.volume, a.pan, a.span, a.send, a.m14);
            }
            e->stop(0);
            list08.erase(n);
        }
        n = next;
    }
    Entry109A64* const one = Ring106FC4::start(system(0x00321FB0).ring40, uint32_t(m24));   // 0x0025BE98
    if (!one)
        return;
    if (sums.heard()) {
        sums.pan = albw_f32_canon(sums.pan / sums.volume);
        sums.span = albw_f32_canon(sums.span / sums.volume);
    }
    one->setVolume(loudness(sums.volume), 0);
    one->set11C(sums.pan, 0);
    one->set120(sums.span, 0);
    one->set12C(sums.send, 0);
    one->set124(sums.m14, 0);
}

// 0x00321D9C
void Entry10A4CC::startWaiting() {
    if (m18 & 8)
        joinStarts();
    int32_t before = 0;   // the sounds of the group already under way
    int32_t delay = 0;
    for (sead::ListNode* n = list08.front(); n != list08.end(); n = n->next) {
        Entry109A64* const e = Entry109A64::entryOf(n);
        if (e->m109 != 0 && e->m10A != 0)
            continue;
        if (e->m10E == 0) {
            e->m10E = 1;
            if ((m18 & 1) && before > 0) {
                const float by = albw_vfp_mls(0.9f, float(before), 0.2f);
                e->scaleStart(albw_f32_bits_s(by) < albw_f32_bits_s(0.3f) ? 0.3f : by);
            }
            e->startIn((m18 & 2) ? uint32_t(delay) : 0);
        }
        if (e->m109 != 0) {
            const int32_t after = int32_t(e->mF0 + 2u);
            if (e->mF0 == 0 || delay <= after)
                delay = after;
        } else {
            if (!e->active())
                continue;
            if (e->mFC == 0)
                delay = 2;
            else if (e->mFC < 2 && delay <= 1)
                delay = 1;
            if (m2C <= e->mFC)
                continue;
        }
        ++before;
    }
}

// 0x00321A24
void Entry10A4CC::playAsOne() {
    const SoundSystem& sys = system(0x00321A38);
    if (sys.m78[1] == 0 && sys.m78[2] == 0)
        mA8 = 0;
    else if (mA8 == 0)
        mA8 = 1;
    else
        return;
    SoundLibrary& library = soundLibrary();
    Sums sums;
    int32_t paused = 0;
    for (sead::ListNode* n = list08.front(); n != list08.end(); n = n->next) {
        const Entry109A64* const e = Entry109A64::entryOf(n);
        if (!counts(*e))
            continue;
        if (e->m10C != 0) {
            ++paused;
            continue;
        }
        if (!e->handle)
            originalFaults(0x00321AC8, "an entry with no handle");
        const LibrarySound* const sound = e->handle->sound;
        if (!sound)
            originalFaults(0x00321B00, "an entry with no sound: its part read through null");
        if (library.soundPaused(*sound)) {   // 0x0056A120
            ++paused;
            continue;
        }
        const auto part = [&](uint32_t offset) { return library.soundPart30(*sound, offset); };
        const float volume = part(0);
        sums.add(volume, part(8), part(0xC), part(0x10), part(0x14));
    }
    Ring106FC4* const ring = system(0x00321B44).ring40;
    if (!ring)
        originalFaults(0x0025BAF0, "no ring");
    Entry109A64* const one = ring->startById(uint32_t(m24));   // 0x0025BAE4
    if (!one)
        return;
    if (list08.count == paused)
        one->pause(1);
    else
        one->unpause(5);
    const auto aim = [this](int i, float to) {
        if (m20 != 0)
            ramps[i].setBySteps(to, 0.05f);
        else
            ramps[i].set(to, 0);
    };
    if (sums.heard()) {
        aim(1, albw_f32_canon(sums.pan / sums.volume));
        aim(2, albw_f32_canon(sums.span / sums.volume));
        aim(3, sums.send);
        aim(4, sums.m14);
    }
    aim(0, loudness(sums.volume));
    for (int i : {1, 2, 3, 4, 0})
        ramps[i].step1();
    one->setVolume(ramps[0].value, 0);
    one->set11C(ramps[1].value, 0);
    one->set120(ramps[2].value, 0);
    one->set12C(ramps[3].value, 0);
    one->set124(ramps[4].value, 0);
    if (mA8 != 0)
        one->setAutoStop(3);
}

// --- the 3D engine ---

// 0x00257130
void Part109D78::calc() {
    ramp.step1();
    m44 = ramp.value;
    if (const PlayCamera* camera = PlayCamera::sInstance) {
        if (!camera->view)
            originalFaults(0x0025715C, "a play camera with no view");
        m1C = camera->view->poseEye[1];   // 0x00588F14 answers the eye
    }
}

// 0x00257128, falling into 0x00257130.
void Part1064F8::stepEngine() {
    if (!part18)
        originalFaults(0x00489AD8, "no 3D engine");
    part18->calc();
}

// 0x002568B4, falling into 0x002568BC.
void Part1064F8::ambientFor(uint32_t id, const Entry109994& object, AmbientParam& out) {
    if (!object.part)
        originalFaults(0x002568E4, "a sound object with no part");
    const Part10C484& from = object.part->part;
    Sound3DParam arg;   // 0x004088D0
    for (int i = 0; i < 3; ++i) {
        arg.position[i] = from.m68[i];      // 0x00199F6C
        arg.step[i] = from.m68[3 + i];      // 0x00199F78
    }
    arg.m1C = from.m64;                     // 0x0019A23C
    SoundSystem& sys = system(0x005697C0);
    Sound3DInfo info;
    if (sys.sound3DInfo(id, &info)) {
        arg.flags = info.flags;
        arg.ratio = info.ratio;
        arg.m29 = info.m09;
        arg.curve = info.curve == 2 ? 2 : 1;
    }
    arg.userParam = sys.soundUserParam(id);
    if (!part18)
        originalFaults(0x002569B4, "no 3D engine");
    // part0C is never null: the sound system's start stops without it (0x001064E0)
    part18->updateAmbientParam(*part0C, arg, id, 0x40000000u | (arg.flags & (1 | 4 | 8)), out);   // its slot +0x10
}

// --- the singleton's ---

// 0x004EA174
void SoundSystem::ambientFor(uint32_t id, const Entry109994& object, AmbientParam& out) {
    if (!part34)
        originalFaults(0x002568B4, "no 3D sound part");
    part34->ambientFor(id, object, out);
}

// 0x00588354
bool SoundSystem::hasItem(const sead::SafeString& name) {
    name.assureTermination();
    if (!part24)
        originalFaults(0x00588378, "no archive player");
    Part10CAAC* const data = part24->part140;
    if (!data)
        originalFaults(0x0057F264, "no sound data manager");
    SoundLibrary& library = soundLibrary();
    if (!library.hasArchive(*data))   // 0x0057F260
        originalFaults(0x0056D3E4, "no open sound archive");
    return library.itemId(*data, name.cstr()) != 0xFFFFFFFFu;   // 0x0056D3E4
}

// 0x005697B8, falling into 0x005697E0.
bool SoundSystem::sound3DInfo(uint32_t id, Sound3DInfo* out) {
    if (!part24)
        originalFaults(0x005697C8, "no archive player");
    if (!part24->part140)
        originalFaults(0x0057F264, "no sound data manager");
    return soundLibrary().sound3DInfo(*part24, id, out);   // with its own look for the archive (0x0057F260)
}

// 0x004E9A08
void SoundSystem::startFrame() {
    if (m78[11] != 0) {
        startPlaceMusic(false);
        m78[11] = 0;
    }
    if (!machine2)
        originalFaults(0x0048F290, "no second music machine");
    machine2->calc();
    if (!machine1)
        originalFaults(0x0025AF50, "no first music machine");
    machine1->calc();
    if (!list44)
        originalFaults(0x0049F5B0, "no list of the sounds waiting to start");
    list44->startAll();
    if (!pool48)
        originalFaults(0x00429AAC, "no group pool");
    pool48->calc();
    if (!part34)
        originalFaults(0x00257128, "no 3D sound part");
    part34->stepEngine();
}

}  // namespace albw::sound
