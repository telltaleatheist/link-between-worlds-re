// The sound system's three state machines (docs/sound.md, "The game's sound system"): the first (19 states, the
// singleton's +0x50), the second (3 states, the singleton's +0x4C), and the third (11 states), eight of which the
// second keeps. The state names are the game's own (its data); what each state does is in its handlers, which are
// ALBW-126's: here each one stops the program, naming its address, if it is ever called.
#ifndef ALBW_GAME_SOUND_MUSIC_MACHINES_H
#define ALBW_GAME_SOUND_MUSIC_MACHINES_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sound/sound_parts.h"

namespace albw {
namespace sound {

class MusicMachine2;

// The third machine (0x70 bytes; 0x00109E58, set back to its start by 0x00109DE4). States: Normal, BardSong,
// DemoFrameCheck, StaffCredit, Race, KinSta, EventZora, DungionCastle, EventTriforce, BossMediumGanon2nd,
// BossMediumGanon2ndEvent.
class MusicMachine3 {
public:
    static constexpr uint32_t k3dsSize = 0x70;
    static constexpr uint8_t kStateCount = 11;
    explicit MusicMachine3(MusicMachine2* owner_);
    void reset();   // 0x00109DE4

    // 0x00537E04: whether its handle holds the sound `id`.
    bool plays(uint32_t id) const;
    // 0x00257FC4: the archive's item `name` asked for next (+0x40, with `frames` at +0x48), unless it is the sound
    // playing already, when nothing is waiting (+0x40 -1).
    void playNext(const sead::SafeString& name, int32_t frames);
    // 0x00258E74: the archive's item `name` started on `actor` (start); false at once when the archive has no item
    // of that name.
    bool startByName(Part10C428& actor, const sead::SafeString& name, int32_t frames);
    // 0x00258F5C: the sound `id` started on `actor` and held by the handle, with a start info when `frames` is above
    // 0; then, once started, its kind found from its label (classify). False when not started or already playing.
    bool start(Part10C428& actor, uint32_t id, int32_t frames);
    // 0x0025716C: what the music `id` just started is, from its label and the archive's user parameter, as bits of
    // +0x38 (docs/sound.md, "The music's kinds"); then its stream's tracks set: those of +0x60 to full volume, the
    // rest to silence, and +0x60 back to 1.
    void classify(uint32_t id);
    // 0x00258038: the tracks of `mask` of the stream the handle holds moved to `volume` over `frames`; nothing when
    // it holds no stream.
    void setTrackVolume(uint32_t mask, float volume, int32_t frames);

    void enter00258998();
    void enter00258830();
    void enter00257E5C();
    void enter0025825C();
    void enter00258778();
    void enter00258B2C();
    void enter00258C68();
    void execute00257A3C();
    void execute00257A68();
    void execute002587A8();
    void execute002583E4();
    void execute0025915C();
    void execute00257A38();
    void execute0025808C();
    void execute002585A0();
    void execute0025862C();
    void execute00258890();
    void execute00258B6C();

    sead::ListNode node;                 // +0x00: its place in the second machine's lists
    MusicMachine2* owner;                // +0x08
    SoundHandle handle;                  // +0x0C: the music it plays
    uint8_t startResult = 0xFF;          // +0x10: the library's answer to its last start (0: started)
    StateMgr<MusicMachine3> state;       // +0x14
    uint32_t m38 = 0;                    // +0x38
    uint32_t m3C = 0;                    // +0x3C
    int32_t m40 = -1;                    // +0x40
    uint32_t m44[7] = {};                // +0x44
    uint16_t m60 = 1;                    // +0x60
    uint16_t m62 = 0x8000;               // +0x62
    uint8_t m64[9] = {};                 // +0x64
};

// The second machine (0x1AC bytes; 0x00107018). States: Normal, PlayerDown, PlayerDownResurge. It keeps the eight
// third machines (all in its fifth list at the start), four ramps and a tree of three nodes under one of its own.
class MusicMachine2 {
public:
    static constexpr uint32_t k3dsSize = 0x1AC;
    static constexpr uint8_t kStateCount = 3;
    MusicMachine2();

    void execute00293F30();
    void execute00295ABC();
    void execute00296434();
    void call002960B4();
    void call0029699C();
    void call002968E0();
    void call00296844();
    // 0x00296A40: every third machine in the first three lists marked (+0x38 |= 0x200, +0x6C = 1).
    void markListed();
    // 0x00296D70: the third machines in the first three lists that `mask` picks (all with its bit 0x10000; those with
    // a held +0x6A kept when `keepHeld`) stopped; `which` -1 for any. Ported up to the first machine it stops: the
    // calls there are not ported, and the program stops. Returns whether one was stopped.
    bool stopMachines(uint32_t mask, int32_t which, int32_t arg, int32_t keepHeld);
    // 0x00297140: the music named `name` played by a third machine: the one in the third list playing it already, or
    // the one in the second list playing it or about to; else the first free one (the fifth list) told to play it
    // and moved to the second list. Null when none is free. A free machine whose start fails stays free and is
    // still answered.
    MusicMachine3* playByName(const sead::SafeString& name);
    // 0x00540568: the machine of the third list whose handle holds the sound `id`, or null.
    MusicMachine3* findPlaying(uint32_t id);
    // 0x005405D4: the machine of the second list that plays `id` or waits to (+0x40), or null.
    MusicMachine3* findPlayingOrNext(uint32_t id);
    // 0x0054030C: whether a machine of the first list is not held (its +0x6A clear).
    bool anyUnheld();
    // 0x0029740C: the second node of the tree (+0x164's) set to 1.0, over 30 frames when a machine of the first list
    // is not held and at once otherwise.
    void raiseNode();

    sead::ObjArray<MusicMachine3> machines;        // +0x000
    sead::OffsetList lists[5];                     // +0x014 (their offsets 0)
    Part10C428 part64;                             // +0x064
    uint32_t mBC = 0;                              // +0x0BC
    uint32_t mC0 = 0;                              // +0x0C0
    StateMgr<MusicMachine2> state;                 // +0x0C4
    sead::Delegate<MusicMachine2> delegates[4];    // +0x0E8 (vtable 0x006F7710)
    uint32_t m128 = 0;                             // +0x128
    Node10B7D8 root;                               // +0x12C
    sead::ObjArray<Node10B7D8> nodes;              // +0x164
    sead::ObjArray<Ramp> ramps;                    // +0x178
    int32_t m18C[4] = {-1, -1, -1, -1};            // +0x18C
    uint16_t m19C = 0;                             // +0x19C
    uint16_t m19E = 0;                             // +0x19E
    uint32_t m1A0 = 0;                             // +0x1A0
    uint8_t m1A4 = 1;                              // +0x1A4
    uint8_t m1A5 = 0;                              // +0x1A5
    uint8_t m1A6 = 0;                              // +0x1A6
    uint32_t m1A8 = 0;                             // +0x1A8
};

// The first machine (0xDC bytes; 0x00106714). States: Exit, Normal, Demo, DungeonEast, DungeonWind, DungeonHera,
// DungeonCastle, CastleHyrule, WalkwayHyrule, WalkwayLowrule, ForestSword, ForestSwordEpilogue, HolyPlace,
// ZoraSpring, WaterFallPre, WaterFall, Mountain, Volcano, UnderBridge. Every state has a per-frame handler; only
// ForestSwordEpilogue has an enter and an exit handler too.
class MusicMachine1 {
public:
    static constexpr uint32_t k3dsSize = 0xDC;
    static constexpr uint8_t kStateCount = 19;
    explicit MusicMachine1(uint32_t address3ds);

    // 0x0025B324: the effects' heap made and the effects started, once.
    void setUpEffects();
    // 0x0025B1B4: the heap emptied, the reverb's and the delay's parameters set, each effect built and handed to its
    // bus when its work buffer fits.
    void startEffects();

    // 0x00259384: does nothing (given the name of the music the second machine was told to play).
    void playByName(const sead::SafeString& name) { (void)name; }

    void execute0025B618();
    void execute00259350();
    void execute0025B614();
    void execute00259D28();
    void execute0025A258();
    void execute00259E44();
    void execute0025A668();
    void execute0025A4B0();
    void execute0025A878();
    void execute0025AC00();
    void execute0025A374();
    void enter0025AEE8();
    void execute0025AE88();
    void exit0025AE8C(int32_t next);
    void execute00259800();
    void execute00259C6C();
    void execute0025A56C();
    void execute00259850();
    void execute00259460();
    void execute00259388();
    void execute0025A460();

    StateMgr<MusicMachine1> state;       // +0x00
    uint8_t m24 = 0;                     // +0x24
    uint32_t m28 = 0;                    // +0x28
    uint16_t m2C = 0;                    // +0x2C
    uint8_t m2E = 0;                     // +0x2E
    uint8_t m30 = 0;                     // +0x30
    uint32_t m34 = 0;                    // +0x34
    uint16_t m38 = 0;                    // +0x38
    uint8_t m3A = 0;                     // +0x3A
    uint32_t m3C = 0;                    // +0x3C
    uint32_t m40 = 0;                    // +0x40
    int32_t m44[4] = {-1, -1, -1, -1};   // +0x44
    uint32_t m54 = 0;                    // +0x54
    uint32_t m58[3] = {};                // +0x58 (0x0010BE38 each, and cleared again at the end)
    sead::Heap* fxHeap = nullptr;        // +0x64: "SoundFxHeap", the effects' work memory
    EffectHolder* reverb = nullptr;      // +0x68: on aux bus 0
    ReverbParams* reverbParams = nullptr;   // +0x6C
    EffectHolder* delay = nullptr;       // +0x70: on aux bus 1
    DelayParams* delayParams = nullptr;  // +0x74
    Part10A464 part78;                   // +0x78
    uint8_t mD8 = 0;                     // +0xD8
    uint8_t mD9 = 0;                     // +0xD9
    uint8_t mDA = 0;                     // +0xDA
    uint8_t mDB = 1;                     // +0xDB
};

}  // namespace sound
}  // namespace albw

#endif
