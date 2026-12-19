// The first music machine's field and special-place handlers: the places' own environment sounds, on the machine's
// record +0x78 (docs/sound.md, "The first machine's field handlers").
#include "crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/sead/safe_string.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

enum FieldSound : uint32_t {
    kVolcano, kMountain, kHolyPlace, kWaterFall, kZoraSpring, kForestSword, kUnderBridge, kWaterFallPre,
    kWalkwayHyrule, kWalkwayLowrule, kEpilogueExit, kEpilogueEnter,
};

sead::SafeString sound(FieldSound which) { return sead::SafeString(gameTables().fieldSounds[which]); }

// Link's +0x1C (his place, by its use here: not checked), read at `at` for the object and `at` + 4 for the part.
const Object0070FB60::Part1C& linkPlace(uint32_t at) {
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(at, "no Link object");
    if (!link->m1C)
        originalFaults(at + 4, "no part at Link's +0x1C");
    return *link->m1C;
}

// Volcano's and Mountain's volume by Link's +0x04: 1.0 above 20.0 (a signed compare of its bits), 0.5 at 0 or below
// (and for a NaN under it), else 1.0 less (20.0 less it) halved times 0.05, each step rounded (vsub, vmul, vmls).
float heightVolume(float y) {
    if (int32_t(albw_f32_bits(y)) > 0x41A00000)
        return 1.0f;
    if (!(0.0f < y))   // vcmpe 0.0 with y, then bhs: greater, equal or unordered
        return 0.5f;
    const float half = (20.0f - y) * 0.5f;
    const float drop = half * albw_f32_from_bits(0x3D4CCCCDu);   // 0.05
    return 1.0f - drop;
}

// The volumes both walkways set on their record, at once when its last hold started a new sound and otherwise over
// 60 frames when +0x44 changed (nothing when it did not). In the state 2: the record's volume 1.0 and its +0x11C,
// +0x124 and +0x12C 0; in any other: its volume 0.5, +0x124 -0.5 and +0x12C 0.8.
void walkwayVolumes(MusicMachine1& m) {
    Part10A464& r = m.part78;
    if (m.m44[0] == 2) {
        int32_t frames = 0;
        if (!r.entryChanged()) {
            if (m.m44[0] == m.m44[1])
                return;
            frames = 60;
        }
        r.setVolume(1.0f, frames);
        r.set11C(0.0f, frames);
        r.set124(0.0f, frames);
        r.set12C(0.0f, frames);
        return;
    }
    int32_t frames = 0;
    if (!r.entryChanged()) {
        if (m.m44[0] == m.m44[1])
            return;
        frames = 60;
    }
    r.setVolume(0.5f, frames);
    r.set124(-0.5f, frames);
    r.set12C(albw_f32_from_bits(0x3F4CCCCDu), frames);   // 0.8
}

}  // namespace

// 0x00259388 (Volcano)
void MusicMachine1::execute00259388() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kVolcano), &part78);
    if (!part78.started())
        return;
    part78.setVolume(heightVolume(linkPlace(0x002593D8).m04), 0);
}

// 0x00259460 (Mountain)
void MusicMachine1::execute00259460() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kMountain), &part78);
    if (!part78.started())
        return;
    part78.setAutoStop(5);
    part78.setVolume(heightVolume(linkPlace(0x002594BC).m04), 0);
}

// 0x00259800 (HolyPlace): no record.
void MusicMachine1::execute00259800() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kHolyPlace), nullptr);
}

// 0x00259C6C (ZoraSpring): no record.
void MusicMachine1::execute00259C6C() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kZoraSpring), nullptr);
}

// 0x0025A460 (UnderBridge): no record.
void MusicMachine1::execute0025A460() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kUnderBridge), nullptr);
}

// 0x00259850 (WaterFall), by Link's +0x08 with unsigned compares of its bits: 1.0 past -80.0 (0xC2A00000; and for a
// NaN with its sign set), 0.45 from -70.0 (0xC28C0000) up (all of 0 and above), between them 1.0 less (it less
// -80.0) times 0.55 times 0.1.
void MusicMachine1::execute00259850() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kWaterFall), &part78);
    if (!part78.started())
        return;
    part78.setAutoStop(5);
    const float z = linkPlace(0x002598AC).m08;
    const uint32_t bits = albw_f32_bits(z);
    float v = 1.0f;
    if (bits > 0xC2A00000u) {
    } else if (0xC28C0000u >= bits) {
        v = albw_f32_from_bits(0x3EE66666u);   // 0.45
    } else {
        const float scaled = (z - -80.0f) * albw_f32_from_bits(0x3F0CCCCDu);   // 0.55
        const float drop = scaled * albw_f32_from_bits(0x3DCCCCCDu);           // 0.1
        v = 1.0f - drop;
    }
    part78.setVolume(v, 0);
}

// 0x0025A56C (WaterFallPre), as WaterFall: 0.35 past -55.0 (0xC25C0000), 0 from -40.0 (0xC2200000) up, between them
// 0.35 less (it less -55.0) times 0.35 times 1/15 (0x3D888889).
void MusicMachine1::execute0025A56C() {
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kWaterFallPre), &part78);
    if (!part78.started())
        return;
    part78.setAutoStop(5);
    const float z = linkPlace(0x0025A5C8).m08;
    const uint32_t bits = albw_f32_bits(z);
    const float top = albw_f32_from_bits(0x3EB33333u);   // 0.35
    float v = top;
    if (bits > 0xC25C0000u) {
    } else if (0xC2200000u >= bits) {
        v = 0.0f;
    } else {
        const float scaled = (z - -55.0f) * top;
        const float drop = scaled * albw_f32_from_bits(0x3D888889u);
        v = top - drop;
    }
    part78.setVolume(v, 0);
}

// 0x0025A374 (ForestSword): the sound is started (through the ring's check) when +0x54 is clear, the save object's
// +0x44 is null and no music of the second machine's first list is unheld, and +0x54 set; with +0x54 set, a +0x44 or
// such music stops it over 120 frames and clears +0x54. Nothing with no save object.
void MusicMachine1::execute0025A374() {
    const Object0070B728* save = Object0070B728::sInstance;
    if (!save)
        return;
    SoundSystem* sys = SoundSystem::sInstance;
    if (m54 == 0) {
        if (save->m44 || SoundSystem::musicUnheld(sys))
            return;
        SoundSystem::startRecordChecked(SoundSystem::sInstance, sound(kForestSword), &part78);
        m54 = 1;
        return;
    }
    if (!save->m44 && !SoundSystem::musicUnheld(sys))
        return;
    SoundSystem::stopPoolNamed(SoundSystem::sInstance, sound(kForestSword), 120);
    m54 = 0;
}

// 0x0025AEE8 (ForestSwordEpilogue's enter): its sound started through the ring's check.
void MusicMachine1::enter0025AEE8() {
    SoundSystem::startRecordChecked(SoundSystem::sInstance, sound(kEpilogueEnter), &part78);
}

// 0x0025AE8C (ForestSwordEpilogue's exit): its sound stopped over 300 frames.
void MusicMachine1::exit0025AE8C(int32_t) {
    SoundSystem::stopPoolNamed(SoundSystem::sInstance, sound(kEpilogueExit), 300);
}

// 0x0025A878 (WalkwayHyrule). Nothing with no save object.
void MusicMachine1::execute0025A878() {
    if (!Object0070B728::sInstance)
        return;
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kWalkwayHyrule), &part78);
    walkwayVolumes(*this);
}

// 0x0025AC00 (WalkwayLowrule). In the state 2, past the volumes, while music of the second machine's first list is
// unheld: the second machine's third ramp (setMusic2Ramp3) set at once by Link's +0x00, with signed compares of its
// bits: 0 above 60.0, 1.0 at 15.0 or below, between them (60.0 less it) times 1/45 (0x3CB60B61).
void MusicMachine1::execute0025AC00() {
    if (!Object0070B728::sInstance)
        return;
    SoundSystem::startRecordNamed(SoundSystem::sInstance, sound(kWalkwayLowrule), &part78);
    walkwayVolumes(*this);
    if (m44[0] != 2)
        return;
    if (!SoundSystem::musicUnheld(SoundSystem::sInstance))
        return;
    const float x = linkPlace(0x0025AD74).m00;
    const int32_t bits = int32_t(albw_f32_bits(x));
    float v;
    if (bits > 0x42700000)
        v = 0.0f;
    else if (bits > 0x41700000)
        v = (60.0f - x) * albw_f32_from_bits(0x3CB60B61u);
    else
        v = 1.0f;
    if (!SoundSystem::sInstance)
        originalFaults(0x00294F4C, "no sound system");
    SoundSystem::sInstance->setMusic2Ramp3(v, 0);
}

}  // namespace sound
}  // namespace albw
