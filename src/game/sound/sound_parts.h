// The parts the sound system's start makes (docs/sound.md, "The game's sound system"). What most of them are for is not
// known yet: they are named by their constructor's address and their members by offset, until the code that uses them
// is ported. Each class's comment gives its vtable on the 3DS; nothing reads a vtable word, so none is kept here.
#ifndef ALBW_GAME_SOUND_SOUND_PARTS_H
#define ALBW_GAME_SOUND_SOUND_PARTS_H

#include <cstddef>
#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_effects.h"
#include "game/sound/sound_library.h"

namespace albw {
namespace player {
class Player;
}
class Actor;
namespace sound {

class Entry109A64;
class Part10A464;

class AudioMgr;
class EffectHolder;
class Part10B64C;
class Part10C51C;
class Part1064F8;

// nw::snd's SoundSystemParam as the framework part keeps it (0x24 bytes, at its +0x30): what nw::snd's sound system is
// sized and started with. What each member means is nw::snd's business and not checked: they are named by offset.
struct SystemParams {
    uint32_t m00 = 4;          // +0x00
    uint32_t m04 = 0;          // +0x04
    uint32_t m08 = 0x4000;     // +0x08
    uint32_t m0C = 0x20000;    // +0x0C
    uint32_t m10 = 3;          // +0x10
    uint32_t m14 = 0x4000;     // +0x14
    uint32_t m18 = 0x2000;     // +0x18
    uint8_t m1C = 1;           // +0x1C
    uint8_t m1D = 0;           // +0x1D
    uint8_t m1E = 1;           // +0x1E
    uint8_t m1F = 0;           // +0x1F: padding, copied with the rest
    int32_t m20 = -1;          // +0x20
};

// A member of the audio manager's list (the sound system's +0x30 and +0x34): its place in the list (+0x04) and the
// slots the manager calls.
class AudioMember {
public:
    // Slot +0x14: started by the manager, with the heap it was given.
    virtual void start(AudioMgr* mgr, sead::Heap* heap) = 0;
    // Slot +0x18: stopped by the manager's stop.
    virtual void stop() = 0;
    // Slot +0x1C: once a frame, from the manager's calc.
    virtual void calc() = 0;
    // Slot +0x2C: 0x0057EAB8 in both members: false. 0x0057E050 asks it of each member.
    virtual bool slot2C() const { return false; }

    sead::TListNode<AudioMember> node{this};   // +0x04

protected:
    ~AudioMember() = default;
};

// A value that moves to a target over a number of frames (0x18 bytes, vtable 0x006F43D0; 0x0010C864). When it gets
// there it calls its delegate, if it has one, with the new value (left in s0 by 0x0010C7F8).
class Ramp {
public:
    static constexpr uint32_t k3dsSize = 0x18;
    explicit Ramp(float v) : value(v), target(v) {}   // 0x0010C864
    // 0x0010C7F8: nothing to do when it is there already; with no frames it gets there at once.
    void set(float to, uint32_t frameCount);
    // Slot +0x08: 0x00489AD8, one frame of the move: at the last the value is the target. The delegate gets each value.
    void step1();
    // 0x00489A8C: on its way to `to` by `by` each frame, or by the rest on the last; nothing left to do when there.
    void setBySteps(float to, float by);

    float value;                           // +0x04
    float target;                          // +0x08
    float step = 0.0f;                     // +0x0C: taken off the value each frame
    uint32_t frames = 0;                   // +0x10: frames left
    sead::IDelegate1<float>* onDone = nullptr;   // +0x14
};

// A ring head whose prev and next are itself (8 bytes), as several constructors here leave it.
struct Ring {
    Ring() : prev(this), next(this) {}
    // A link that joins a ring later: both words zero.
    explicit Ring(std::nullptr_t) : prev(nullptr), next(nullptr) {}
    Ring(const Ring&) = delete;
    Ring& operator=(const Ring&) = delete;
    // 0x00112364's link: `link` goes just after this one, and `count` goes up by one.
    void insertAfter(Ring* link, uint32_t& count) {
        link->prev = this;
        link->next = next;
        next = link;
        link->next->prev = link;
        count += 1;
    }
    Ring* prev;   // +0x00
    Ring* next;   // +0x04
};

class Part10C51C;
class Part10C484;

// A 3D sound's parameters as the 3D actor's start fills them on its stack (0x2C bytes, the size at 0x006A8A68;
// 0x004088D0 makes them), its ambient argument (docs/sound.md, "A 3D sound's start priority").
struct Sound3DParam {
    static constexpr uint32_t k3dsSize = 0x2C;
    float position[3] = {};   // +0x00: the actor's +0x68
    float step[3] = {};       // +0x0C: the actor's +0x74
    uint32_t flags = 0;       // +0x18: the sound's 3D information's flags
    uint32_t m1C = 0;         // +0x1C: the actor's +0x64
    uint32_t userParam = 0;   // +0x20: the sound's user parameter
    float ratio = 0.5f;       // +0x24
    uint8_t curve = 1;        // +0x28
    uint8_t m29 = 0;          // +0x29
};

// What a 3D engine fills for a sound (0x28 bytes; 0x00408BD8 starts it so on its stack). Only the priority (+0x20)
// is read back at a start. Named by what the engines' update (0x00408C50, 0x002569FC) puts in each, by flag.
struct AmbientParam {
    float volume = 1.0f;       // +0x00: flag 1, by distance (0x00409940)
    float pitch = 1.0f;        // +0x04: flag 0x20, the Doppler ratio (0x00409A64)
    float pan = 0.0f;          // +0x08: flag 4
    float span = 0.0f;         // +0x0C: flag 8, the second pan value
    float send = 0.0f;         // +0x10: the game's engine's distance ramp (0x002569FC's end)
    float m14 = 0.0f;          // +0x14
    float filter = 0.0f;       // +0x18: flag 0x10, by distance (0x004098FC)
    int32_t filterKind = 0;    // +0x1C: flag 0x10, the manager's +0x28
    int32_t priority = 0;      // +0x20: flag 2, by distance (0x00409940)
    int32_t updated = 0;       // +0x24: set by the game's engine's first update
};

// nw::snd's ambient information for a start (0x14 bytes, on the 3D actor's start's stack): the manager whose slot
// +0x0C gives the priority, the actor (its second part, +0x58), the manager's second part (+0x04, or none) that holds
// the argument for the sound's updates, the argument and its size.
struct AmbientInfo {
    Part10C51C* manager = nullptr;      // +0x00
    Part10C484* actor = nullptr;        // +0x04: the actor's +0x58
    Part10C51C* allocator = nullptr;    // +0x08: the manager's +0x04, null with no manager
    const Sound3DParam* arg = nullptr;  // +0x0C
    uint32_t argSize = 0;               // +0x10
    // 0x0040D9A0: the manager's priority for the sound `id` (its slot +0x0C, 0x00408F94), 0 with no manager.
    int32_t requiredPriority(uint32_t id) const;
};

// Four angles (0x14 bytes, vtable 0x006F02C0; 0x0010C4E4): pi/4, pi/6, 2pi/3 and 0. nw::snd's 3D engine by its
// vtable's place (the 3D manager's +0x18 calls its slots): its slot +0x0C gives a sound's start priority.
struct Angles10C4E4 {
    Angles10C4E4();
    // Slot +0x0C, 0x00408BD8: a sound's start priority. An AmbientParam made as above, the flags 0x1000000 (with
    // 0x1000002 when `arg`'s flags have bit 1), slot +0x10 called, and the AmbientParam's priority given back.
    int32_t ambientPriority(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id);
    // Slot +0x08, 0x00408E40 (the game's engine's too): slot +0x10 with the flags `arg` asks for (its flags' bits 0 to
    // 4, and 0x20 when its +0x29 is set), for a sound's update.
    void updateForSound(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id, AmbientParam& out);
    // Slot +0x10, 0x00408C50 here (docs/sound.md, "The 3D update"): for each listener, the volume (flag 1) and
    // priority (2) by distance kept at their largest; the pan (4) and span (8); the pitch (0x20); the filter (0x10)
    // kept at its largest. With more than one listener, no pan, span or pitch. Flag 1 starts the volume at 0, flag 2
    // the priority at minus the manager's +0x1C, flag 0x10 the filter at 0.
    virtual void updateAmbientParam(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id, uint32_t flags,
                                    AmbientParam& out);
    float a04;   // +0x04
    float a08;   // +0x08
    float a0C;   // +0x0C
    float a10;   // +0x10
};

// The static instance at 0x0079D15C (the static initializer 0x005EDF1C makes it), what 0x0010C51C points at first.
extern Angles10C4E4 gAngles0079D15C;

// 0x10 bytes (0x0010D3B0): one of an actor's four actor players (docs/sound.md, "Priority and the limits"): how many of
// the actor's sounds play on it, their ring, and how many may.
struct Part10D3B0 {
    uint32_t m00 = 0;   // +0x00: the sounds on it (the library keeps the count)
    Ring ring;          // +0x04: their ring on the 3DS; the library on the PC keeps its own list
    uint32_t m0C = 1;   // +0x0C: how many may play at once (0x00412868 sets it)
};

// 0x58 bytes (vtable 0x006F0248; 0x0010C428): a sound actor, which a sound is started through. A start through an actor
// not set up (+0x54 clear) is refused with 0x10 (0x004078FC).
class Part10C428 {
public:
    static constexpr uint32_t k3dsSize = 0x58;
    // Slot +0x10, 0x004078FC: the set-up of the sound `id` on `library` (0x0040A7EC) with no ambient information; 0x10
    // when the actor is not set up. Reached through slot +0x08 (0x0040793C), which the library's prepare stands for.
    virtual uint8_t setupSound(SoundLibrary& library, SoundHandle& handle, uint32_t id, const SoundStartInfo* info,
                               bool hold);
    // Slot +0x14, 0x00407970: the same with `ambient`.
    uint8_t setupSoundAmbient(SoundLibrary& library, SoundHandle& handle, uint32_t id, const SoundStartInfo* info,
                              const AmbientInfo* ambient, bool hold);
    // 0x0040789C (nw::snd's SoundActor::Initialize by its shape: not checked): once, the archive player kept and the
    // actor players' limits set, the first's to 0x7FFFFFFF and the others' to 1 (0x00412868 each).
    void initialize(Part10B64C* archive);

    Part10B64C* archive = nullptr;   // +0x04: nw::snd's archive player, the holder's +0x04 (held here as the holder)
    Part10D3B0 parts[4];             // +0x08
    float m48 = 1.0f;                // +0x48
    float m4C = 1.0f;                // +0x4C
    float m50 = 0.0f;                // +0x50
    uint8_t m54 = 0;                 // +0x54: set up
    uint8_t m55 = 1;                 // +0x55
};

// 0x84 bytes (vtable 0x006F0268, a second at +0x58; 0x0010C484), over Part10C428.
class Part10C484 : public Part10C428 {
public:
    // 0x00408794 (nw::snd's Sound3DActor::SetPosition by its shape: not checked): +0x74 to +0x7C become the step
    // from the last position (unless +0x80 is set), the position (+0x68 to +0x70) becomes `p`, and +0x80 is cleared.
    void setPosition(const float (&p)[3]);
    // 0x004087F0: the position and step set to 0, and +0x80 set.
    void resetPosition();
    // 0x004085E8 (nw::snd's Sound3DActor::Initialize by its shape: not checked): once (+0x81), set up as an actor with
    // `player` (0x0040789C), with the 3D manager `manager` (+0x5C) and the player again (+0x60), +0x82 cleared.
    void setUp3D(Part10B64C* player, Part10C51C* manager);
    // Slot +0x10, 0x00408628 (docs/sound.md, "A 3D sound's start priority"): 0x10 unless set up as a 3D actor (+0x81).
    // The sound's 3D parameters from the actor and, with an archive player, from the sound's 3D information and user
    // parameter; the set-up with the manager's ambient information (0x00407970); and, when the handle then holds a
    // sound, command 0x0A with 3 for it (0x0040D5F4).
    uint8_t setupSound(SoundLibrary& library, SoundHandle& handle, uint32_t id, const SoundStartInfo* info,
                       bool hold) override;
    // Its second part's slot +0x08, 0x0058F414: a sound's copy of the 3D parameters takes the actor's position (+0x68),
    // step (+0x74) and +0x64; the rest of the copy stays.
    void updateArg(Sound3DParam& arg) const;

    Part10C51C* manager = nullptr;   // +0x5C: the 3D manager
    Part10B64C* player = nullptr;    // +0x60: the archive player (its +0x04, as at +0x04)
    uint32_t m64 = 0;      // +0x64
    float m68[6] = {};     // +0x68
    uint8_t m80 = 1;       // +0x80
    uint8_t m81 = 0;       // +0x81
    uint8_t m82 = 1;       // +0x82
};

// A sound's 3D part (nw::snd's BasicSound +0x1C to +0x60; docs/sound.md, "A 3D sound each frame"): what its set-up
// keeps of the ambient information, the AmbientParam its updates fill, and its actor's volume, pitch and pan.
struct SoundAmbient3D {
    // 0x0040D440's values: the AmbientParam's, but the filter's kind -1.
    static AmbientParam initialParam() {
        AmbientParam p;
        p.filterKind = -1;
        return p;
    }
    // 0x0040D818: the manager, the actor and the allocator kept, with a copy of the argument from the allocator's pool
    // (its slot +0x08, 0x0058E99C, which gives one only for an argument of 0x2C bytes); nothing kept without one.
    void setInfo(const AmbientInfo& info);
    // 0x0040DD34 to 0x0040DE7C, in the sound's update: the copy refreshed by the actor, the AmbientParam updated through
    // the manager (from what it holds: the update's count is past 0 here), and the sound actor's +0x48 to +0x50 taken.
    void update(uint32_t id, const Part10C428* soundActor);

    Part10C51C* manager = nullptr;     // +0x1C
    Part10C484* actor = nullptr;       // +0x20: the actor (on the 3DS its second part, +0x58)
    Part10C51C* allocator = nullptr;   // +0x24
    bool hasArg = false;               // +0x28: the copy's slot, or none
    Sound3DParam arg;
    uint32_t argSize = 0;              // +0x2C
    AmbientParam param = initialParam();   // +0x30 to +0x54
    float actorVolume = 1.0f;          // +0x58: the sound actor's +0x48
    float actorPitch = 1.0f;           // +0x5C: its +0x4C
    float actorPan = 0.0f;             // +0x60: its +0x50
};

// What each Entry109994 makes for itself (0x88 bytes, vtable 0x006F59B0; its Part10C484 at +0x04 with the vtables
// 0x006F59F8 and 0x006F5A1C).
class Part109994 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    // Its virtual slot +0x10, 0x0049105C: its part set up as a 3D actor (setUp3D) with the audio manager's archive
    // player and `listener`'s 3D manager. The original's type checks of the two (sead's) always pass here: the player
    // is an archive player and the listener the sound system's +0x34.
    void setUp3D(Part1064F8* listener);
    // Its virtual slots +0x18 (0x0040878C) and +0x1C (0x004087E8): its part's setPosition and resetPosition.
    void setPosition(const float (&p)[3]) { part.setPosition(p); }
    void resetPosition() { part.resetPosition(); }

    Part10C484 part;       // +0x04
};

// One of the 96 entries of Pool1078C0 (0x50 bytes, vtable 0x006CE070; 0x00109994), a disposer in the current heap
// (vtable 0x006CE0A4, at +0x04).
class Entry109994 {
public:
    static constexpr uint32_t k3dsSize = 0x50;
    explicit Entry109994(uint32_t address3ds);
    ~Entry109994();

    // 0x00199C7C: the sound `id` started for its actor (docs/sound.md, "The sound entries"): its own entry that is
    // the sound (the last of its list), or one taken from the singleton's +0x3C, given to `record` and held through
    // its part (0x001E0090; with `handle`, kept on it: 0x001E0628); a new entry joins its list once held. `*out`,
    // when given, is the hold's answer, 0x15 at most. Null when it may not start (+0x4A clear, the id 0xFFFFFFFF,
    // +0x49 clear, or with +0x4B the sound's player not 5 to 7), no entry is free, or the hold failed.
    Entry109A64* startSound(uint32_t id, Part10A464* record, SoundHandle* handle, int32_t* out);
    // 0x0019A4D4, its virtual +0x00: the archive's sound `id` prepared on `handle` by its name, as the marks of a
    // placed actor's sounds say when it is such an actor's (effect/sound_play.cpp). Whether an entry was begun.
    bool startById(SoundHandle& handle, uint32_t id, int32_t* out);
    // 0x0019A364, its virtual +0x04: held on `handle`.
    bool holdById(SoundHandle& handle, uint32_t id, int32_t* out) { return startSound(id, nullptr, &handle, out) != nullptr; }
    // 0x0019A6C8: its part set up as a 3D actor through the sound system (0x00588078).
    void setUp3D();
    // 0x0019AA88: startSound with no handle and no answer.
    Entry109A64* startSound(uint32_t id, Part10A464* record) { return startSound(id, record, nullptr, nullptr); }
    // 0x0019A020: an entry of its own begun for the archive's sound `name` (on `holder` when given) and joined to its
    // list; `*out`, when given, is the preparing's answer, 0x15 at most. Null when no entry is free, there is no
    // such sound, it may not start (as startSound, but +0x4A is not asked) or the beginning failed.
    Entry109A64* startNamed(const sead::SafeString& name, SoundHandle* holder, int32_t* out);
    // 0x0019A014 (falling into 0x0019A020): the same with no holder and no answer.
    Entry109A64* startNamed(const sead::SafeString& name) { return startNamed(name, nullptr, nullptr); }
    // 0x00527794: whether one of its entries is the sound `name`.
    bool playsNamed(const sead::SafeString& name);
    // 0x0019A6DC: each of its entries that is the sound `id` stopped over `frames`, and taken off its list when that
    // is at once.
    void stopSound(uint32_t id, int32_t frames);
    // 0x0019A848: with +0x48 set, its entries unpaused (0x001E05CC with 5), then each stopped over 5 frames; with it
    // clear, each entry whose sound's user parameter has 0x08000000, or that is in use with +0x10A set, stopped at
    // once; either way taken off its list when stopped at once. Then +0x38, +0x3C, +0x4C and +0x4D set back.
    void stopSounds();
    // 0x0019A2EC, each frame: its entries no longer in use taken off its list.
    void calc();
    // 0x00199F84 and 0x0019A248: `value` given to each of its entries by set128 (by set130 with no frames), but for those
    // whose sound's user parameter has 0x40000000, and kept at +0x40 (+0x44).
    void sendAll128(float value);
    void sendAll130(float value);
    // 0x0019A38C: with +0x48 set, each of its entries paused over one frame, but those whose sound's user parameter has
    // 0x04000000.
    void pauseSounds();
    // The object a node of its list belongs to.
    static Entry109994* objectOf(sead::ListNode* n) { return static_cast<sead::TListNode<Entry109994>*>(n)->data; }

    sead::IDisposer disposer;         // +0x04
    Part109994* part = nullptr;       // +0x14: null when the heap had no room
    sead::TListNode<Entry109994> node{this};   // +0x18: its place in Pool1078C0's lists
    // +0x20: its place in its actor's list (0x001507D8 puts it there by the list's offset, the actor's +0x404, whose
    // value is not traced; +0x20 is the node the object has free).
    sead::TListNode<Entry109994> node20{this};
    sead::ListImpl list28;            // +0x28: its sounds (Entry109A64's node00)
    uint32_t m34 = 0;                 // +0x34: list28's offset
    uint32_t m38 = 0;                 // +0x38
    int32_t m3C = -1;                 // +0x3C
    float m40 = 0.0f;                 // +0x40
    float m44 = 0.0f;                 // +0x44
    uint8_t m48 = 0;                  // +0x48
    uint8_t m49 = 1;                  // +0x49
    uint8_t m4A = 1;                  // +0x4A
    uint8_t m4B = 0;                  // +0x4B
    uint8_t m4C = 0;                  // +0x4C
    uint8_t m4D = 0;                  // +0x4D
};

class Pool1078C0;

// What Pool1078C0's two delegates call through (4 bytes: the pool).
struct Pool1078C0Hook {
    explicit Pool1078C0Hook(Pool1078C0* pool_) : pool(pool_) {}
    void call002974F0(float value);   // each object's sendAll128
    void call002975CC(float value);   // each object's sendAll130
    Pool1078C0* pool;      // +0x00
};

// The singleton's +0x38 (0x94 bytes; 0x001078C0): 96 entries, all in the first list at the start; two ramps, the
// second calling 0x002975CC through its delegate when it gets to its target.
class Pool1078C0 {
public:
    static constexpr uint32_t k3dsSize = 0x94;
    Pool1078C0();
    // 0x00297750: each entry's part set up as a 3D actor (Entry109994::setUp3D), in order.
    void setUp3D();
    // 0x00297648: each entry's +0x4A cleared: startSound refuses until it is set.
    void refuseStarts();
    // 0x0029753C: each entry's +0x49 and +0x4A set and +0x4B cleared: sounds may start.
    void allowStarts();
    // 0x00297724: each entry's +0x4B set: until allowStarts it starts only sounds of the players 5 to 7.
    void limitStarts();
    // 0x00297780: the ramp +0x5C at 1.0 and +0x74 at 0.0 at once, and +0x8C and +0x90 0.0.
    void resetVolumes();
    // 0x002977C8, each frame: the ramp +0x74 stepped, its value kept at +0x90; then each object of the second list
    // stepped, and one with no sound left, no +0x38 and no +0x4D moved to the end of the first.
    void calc();
    // 0x002974A0: pauseSounds on each object of the second list.
    void pauseSounds();

    sead::ObjArray<Entry109994> entries;          // +0x00
    sead::OffsetList list14;                      // +0x14
    sead::OffsetList list24;                      // +0x24
    Pool1078C0Hook hook34;                        // +0x34
    sead::Delegate1<Pool1078C0Hook, float> delegate38;   // +0x38 (vtable 0x006F7BB4)
    Pool1078C0Hook hook48;                        // +0x48
    sead::Delegate1<Pool1078C0Hook, float> delegate4C;   // +0x4C (vtable 0x006F7BC0)
    Ramp ramp5C;                                  // +0x5C
    Ramp ramp74;                                  // +0x74
    float m8C = 0.0f;                             // +0x8C
    float m90 = 0.0f;                             // +0x90
};

class Part10A464;
class Entry109994;

// 0x001507D8 (a method of the actor's class, which is not traced): the archive's sound `name` started for `actor` by
// its sound object (+0x3F4; one taken from the singleton's +0x38 and placed at the actor's +0x3D0 the first time,
// and given back when that first start fails), and given to `record`. Whether it started.
bool startActorSound(Actor* actor, const sead::SafeString& name, Part10A464* record);

// One of the 128 entries of Pool107AF8 (0x138 bytes; 0x00109A64): a sound the game keeps track of. Its four nodes put
// it in the lists that hold it (docs/sound.md, "The sound entries"): the ring's (+0x40's) or an actor's sound
// object's (+0x00), the pool's own (+0x08), a group's or the pool +0x48's third list (+0x10), and the singleton's
// +0x44 (+0x18). Five ramps, each calling one of the entry's handlers through a delegate when it gets to its target.
class Entry109A64 {
public:
    static constexpr uint32_t k3dsSize = 0x138;
    Entry109A64();

    void handle0048BCD8(float value);
    void handle001DFEB4(float value);
    void handle001DF678(float value);
    void handle001DF968(float value);
    void handle001DF7F0(float value);

    // 0x0052EF94: whether it is in use (+0x109 set, or its handle holding a sound) and the archive's label for its
    // +0xE0, cut to 63 characters, has `name` in it (sead's include); false with no label.
    bool labelHas(const sead::SafeString& name) const;
    // 0x0052EF6C: whether it is in use: +0x109 set, or its handle holding a sound.
    bool active() const;
    // 0x0052EF04: whether it is the sound `id`: in use, and `id` is either its handle's sound's (+0xE0 when the
    // handle holds none) or its +0xE4.
    bool isSound(uint32_t id) const;
    // 0x0052F210: its handle's sound's id; +0xE0 when the handle holds none.
    uint32_t soundId() const;
    // 0x00110DB8: +0x109 cleared, +0xF8 0 and +0xF4 0x00FFFFFF, then its handle's sound stopped over `frames`
    // (0x00110DDC).
    void stop(int32_t frames);
    // 0x001E0634: the volume `volume` (+0x104) given to its sound over `frames` (below 0 taken as 0), when its handle
    // holds one. With +0x108 clear, nothing when +0x100 is below `volume`; with +0x110 clear, +0x100 becomes `volume`,
    // otherwise +0x104 is +0x100 times it.
    void setVolume(float volume, int32_t frames);
    // 0x001E01C4: everything set back as the pool hands it out (the five ramps to 0 at once, the record let go).
    void reset();
    // 0x001E0090 (falling into 0x001E0098 with its own handle +0x20): the sound `id` held on `handle` (its own when
    // null) through `actor` (nw::snd's hold), +0x111 set when it differs from the last; the first time (+0x108
    // clear) it joins its group (docs/sound.md). True when the hold succeeded.
    bool hold(Part10C428* actor, uint32_t id, SoundHandle* handle = nullptr);
    // 0x001E0628: +0x110 set, then hold.
    bool holdKept(Part10C428* actor, uint32_t id, SoundHandle* handle);
    // 0x001E035C (falling into 0x001E0364 with its own handle): the entry set up for the sound `id` and joined to its
    // group, the sound prepared on `handle` through `actor` when +0x110 is set and `handle` is not its own. False
    // for the id 0xFFFFFFFF, and when the preparing failed.
    bool begin(Part10C428* actor, uint32_t id, SoundHandle* handle = nullptr);
    // 0x001E02B4: begin with the archive's sound `name`, on its own handle. False with no such sound.
    bool beginNamed(Part10C428* actor, const sead::SafeString& name);
    // 0x001DF624: +0x110 set, then begin with the sound `name` on `holder`, the sound prepared on it when it is not
    // the entry's own.
    bool beginNamed(Part10C428* actor, const sead::SafeString& name, SoundHandle* holder);
    // 0x001DFE74: the record `r` kept (+0x2C), the one kept before let go (0x0025B70C); none kept when the entry is
    // not in use.
    void keep(Part10A464* r);
    // 0x001DFECC: the record let go when it is `r`.
    void letGo(const Part10A464* r);
    // 0x001DF950: its sound sent the command 0x0B with `value` (0x0040D864); nothing when the handle holds none.
    void command0B(int8_t value);
    // 0x001DF8F8: with a sound in use, that it is the archive's sound `name` as well (+0xE4), and whether that is another one
    // than its own (+0x10F).
    void alsoSound(const sead::SafeString& name);
    // 0x001E05E8: +0x118, its own pitch, set, and given to its sound (0x0048BD10) when its handle holds one.
    void setPitch(float pitch);
    // 0x001DF690: +0x128 set, and given to its sound (0x0040D5EC) when its handle holds one.
    void set128(float value);
    // 0x001E02FC, 0x001DF984, 0x001DF5C4 and 0x001DF80C: +0x11C, +0x120, +0x124 or +0x12C set, and that ramp moved
    // to it over `frames` (below 0 taken as 0) when its handle holds a sound.
    void set11C(float value, int32_t frames);
    void set120(float value, int32_t frames);
    void set124(float value, int32_t frames);
    void set12C(float value, int32_t frames);
    // 0x001DFB30: the entry begun (+0x109) started through its actor: the sound begin prepared let go, or one started
    // with +0x34 as its start info; then all that was set on the entry before given to the sound. False when it was not
    // begun, has no actor or was refused.
    bool start();
    // 0x001DFA10 (running on into 0x001DFB30), each frame: nothing while its sound is paused (+0x10C, or the library's).
    // Once it plays (+0x108): the stop it was given (+0xF4 frames from now, over +0xF8) counted down, the five ramps
    // stepped and the frame counted (+0xFC). Before: its waits counted down, +0xF0 first, then +0xE8, and started at the
    // end of them, unless held back (+0x10A).
    void step();
    // 0x001DFE4C: start, unless it waits (+0xF0, +0xE8) or is held back (+0x10A).
    bool startIfReady();
    // 0x001E0040: not yet started, to wait `delay` frames (+0xF0; 0 for 0x1000000 or more), or started now with none,
    // unless +0xE8 is set.
    void startIn(uint32_t delay);
    // 0x001DFFA8: the volume it is to start at (+0x100) times `by`; nothing once started.
    void scaleStart(float by);
    // 0x001DF9E4: its volume (+0x100) times `by`: kept so before the start, given to its sound (+0x104) after.
    void scaleVolume(float by);
    // 0x001DFEE0: with +0x10D set and `frames` above 0, its sound's auto-stop count set to `frames` (0x0040D9C8), once
    // it is in use (+0x109) or its handle holds a sound, and when the handle holds one.
    void setAutoStop(int32_t frames);
    // 0x001DF744: +0x130 set, and its fifth ramp moved to it over `frames` (below 0 taken as 0) when its handle holds a
    // sound.
    void set130(float value, int32_t frames);
    // 0x001E05CC: its sound let go of its pause over `frames` (0x0048BCF4), and +0x10C cleared.
    void unpause(int32_t frames);
    // 0x001E01A8: its sound paused over `frames` (0x0048BCBC), and +0x10C set.
    void pause(int32_t frames);
    // 0x001E0018: the player `player` kept (+0x40) and +0x34's bit 2 set, for the players 0x04000002 to 0x0400000A.
    void setPlayer(uint32_t player);
    // The entry a node belongs to.
    static Entry109A64* entryOf(sead::ListNode* n) { return static_cast<sead::TListNode<Entry109A64>*>(n)->data; }

    sead::TListNode<Entry109A64> node00{this};  // +0x00: in the ring's list, or an actor's sound object's
    sead::TListNode<Entry109A64> node{this};    // +0x08: its place in Pool107AF8's lists
    sead::TListNode<Entry109A64> node10{this};  // +0x10: in a group's list, or the pool +0x48's third
    sead::TListNode<Entry109A64> node18{this};  // +0x18: in the singleton's +0x44
    SoundHandle handle20;                       // +0x20: holding no sound, as the constructor leaves it
    SoundHandle* handle = &handle20;            // +0x24: the handle in use
    Entry109994* owner = nullptr;               // +0x28: the actor's sound object that started it
    Part10A464* record = nullptr;               // +0x2C: the record keeping it
    uint8_t m30 = 0xFF;                         // +0x30: the last hold's or preparing's answer
    // +0x34 to +0x7B are the start's info as nw::snd takes it (SoundStartInfo), used when +0x34 is not 0. FIX (A):
    // +0x38, +0x3C, +0x44 and +0x48 are left unset by the constructor; 0 here (docs/fixes.md).
    uint32_t m34 = 0;                           // +0x34
    uint8_t m38 = 0;                            // +0x38
    int32_t m3C = 0;                            // +0x3C
    uint32_t m40 = 0;                           // +0x40
    uint32_t m44 = 0;                           // +0x44
    uint32_t m48 = 0;                           // +0x48
    uint32_t m4C = 0;                           // +0x4C
    uint32_t m50 = 0;                           // +0x50
    int32_t m54 = -1;                           // +0x54
    int32_t m58 = -1;                           // +0x58
    int32_t m5C = -1;                           // +0x5C
    int32_t m60 = -1;                           // +0x60
    uint32_t m64 = 0;                           // +0x64
    uint32_t m68 = 0;                           // +0x68
    uint32_t m6C = 0;                           // +0x6C
    uint8_t m70 = 0;                            // +0x70
    uint8_t m71 = 0xFF;                         // +0x71
    uint32_t m78 = 0;                           // +0x78
    sead::ObjArray<Ramp> ramps;                 // +0x7C
    sead::Delegate1<Entry109A64, float> delegates[5];   // +0x90 (vtable 0x006F7ADC)
    int32_t mE0 = -1;                           // +0xE0
    int32_t mE4 = -1;                           // +0xE4
    uint32_t mE8 = 0;                           // +0xE8
    uint32_t mEC = 0;                           // +0xEC
    uint32_t mF0 = 0;                           // +0xF0
    uint32_t mF4 = 0x00FFFFFF;                  // +0xF4
    uint32_t mF8 = 0;                           // +0xF8
    uint32_t mFC = 0;                           // +0xFC: 0 in the frame of its start
    float m100 = 1.0f;                          // +0x100
    float m104 = 1.0f;                          // +0x104
    uint8_t m108 = 0;                           // +0x108: set once it has joined its group
    uint8_t m109 = 0;                           // +0x109: in use
    uint8_t m10A = 0;                           // +0x10A: held back
    uint8_t m10B = 0;                           // +0x10B: a sound prepared by begin
    uint8_t m10C = 0;                           // +0x10C
    uint8_t m10D = 0;                           // +0x10D
    uint8_t m10E = 0;                           // +0x10E: its group has seen to its start
    uint8_t m10F = 0;                           // +0x10F
    uint8_t m110 = 0;                           // +0x110
    uint8_t m111 = 0;                           // +0x111: the last hold's sound differed from the one before
    Part10C428* actor = nullptr;                // +0x114: the actor begin prepared through
    float m118 = 1.0f;                          // +0x118
    float m11C[6] = {};                         // +0x11C
    float m134 = 1.0f;                          // +0x134
};

// The singleton's +0x3C (0x38 bytes; 0x00107AF8): 128 entries, all in the first list at the start.
class Pool107AF8 {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Pool107AF8();

    // 0x005471B4: whether an entry of the second list has `name` in its label (labelHas).
    bool anyLabelHas(const sead::SafeString& name);
    // 0x0054722C (through 0x00547224 on the sound system): whether an entry of the second list is the sound `id`
    // (isSound).
    bool anyIsSound(uint32_t id);
    // 0x002DEB3C (through 0x002DEB34 on the sound system): an entry moved from the first list to the end of the
    // second and handed out; null when the first is empty.
    Entry109A64* take();
    // 0x002DEAD0 (through 0x002DEAC8): `e` reset and moved from the second list to the end of the first, when it is in
    // no list of the ring's kind (its node00 unlinked); nothing otherwise.
    void giveBack(Entry109A64* e);
    // 0x002DF0B8 (through 0x002DF0B0 on the sound system): stopById for the archive's sound `name` (0x00587FCC);
    // nothing when the archive has none.
    void stopByName(const sead::SafeString& name, int32_t frames);
    // 0x002DF17C (through 0x002DF174): over the second list, each entry's next read before the entry is looked at, an
    // entry not in use given back, and one that is the sound `id` stopped over `frames` (Entry109A64::stop) and, with
    // `frames` 0, given back.
    void stopById(uint32_t id, int32_t frames);
    // 0x002DEBA0: over the second list, each entry in use stopped over `frames` unless its sound's player is 2, and given
    // back with `frames` 0; one not in use given back.
    void stopForScene(int32_t frames);
    // 0x002DEE24: over the second list, each entry in use stopped over `frames` unless its sound is on the sound player 2 or
    // 3 or has bit 4 of its user parameter, and given back with `frames` 0; one not in use given back.
    void stopForPlace(int32_t frames);
    // 0x002DEFD8 (through 0x002DEFCC, with 30), as the picture goes over to the next field: over the second list, each entry in use stopped
    // over `frames` unless its sound is on the sound player 2, 3, 5, 6, 7 or 10, and given back with `frames` 0; one not in use given back.
    void stopForScroll(int32_t frames);
    // 0x002DF220, each frame: over the second list, each entry in use stepped, but with the sounds paused (the sound
    // system's +0x79), and one not in use given back.
    void calc();
    // 0x002DEA2C: each entry of the second list in use whose sound is not on the sound player 2 or 3 paused over
    // `frames`; +0x34 set.
    void pauseAll(int32_t frames);
    // 0x002DE9CC: each entry of the second list let go of its pause over `frames`; +0x34 cleared.
    void resumeAll(int32_t frames);

    sead::ObjArray<Entry109A64> entries;   // +0x00
    sead::OffsetList list14;               // +0x14
    sead::OffsetList list24;               // +0x24
    uint8_t m34 = 0;                       // +0x34: paused
};

// One of the 32 entries of Pool107E6C (0xAC bytes; 0x0010A4CC): a list and five ramps (the first at 1, the rest at 0).
class Entry10A4CC {
public:
    static constexpr uint32_t k3dsSize = 0xAC;
    Entry10A4CC();

    // 0x00322274: `e` joined to its list (by its node10), when that node is in no list; otherwise `e` stopped at once.
    void add(Entry109A64* e);
    // 0x003223B8: the bits `bits` set in +0x18 (0x10 clears the others first). With 0x10, while it has no +0x24, its
    // +0x24 becomes the archive's item named by the format at 0x00322458 over the label of its +0x28; none clears
    // +0x18.
    void mark(uint32_t bits);
    // 0x003221DC: everything set back as the pool hands it out.
    void reset();
    // 0x003222C4, each frame (docs/sound.md, "The groups"): the sounds no longer in use taken off its list, +0x1C the
    // number of the rest that count (not started yet, or past their first frame) and +0x20 the last frame's; then, by
    // +0x18, playAsOne (0x10), or startWaiting (1, 2, 8) and shareVolume (4).
    void step();
    // 0x00321900: the first ramp aimed at 1 / (ln(sum) + 1) for the sum of its sounds' volumes (1.0 up to a sum of 1.0),
    // stepped, and each sound's volume scaled by it.
    void shareVolume();
    // 0x00321D9C: with bit 8, joinStarts; then each new sound started: with bit 1 quieter by 0.2 for each before it,
    // from 0.9 down to 0.3, and with bit 2 two frames or more after the one before.
    void startWaiting();
    // Its first part, up to 0x00322058: several sounds started together stopped, and the archive's item for that many
    // of them, or its "bind" one, started in their place, as loud and where they would have been.
    void joinStarts();
    // 0x00321A24: the group's own item (+0x24) kept playing through the ring in the place of its sounds, as loud and
    // where they are together (their own voices are not touched here).
    void playAsOne();

    // The group a node of Pool107E6C's lists belongs to.
    static Entry10A4CC* entryOf(sead::ListNode* n) { return static_cast<sead::TListNode<Entry10A4CC>*>(n)->data; }

    sead::TListNode<Entry10A4CC> node{this};   // +0x00: its place in Pool107E6C's lists
    sead::OffsetList list08;  // +0x08 (its offset 0x10)
    uint32_t m18 = 0;         // +0x18: what the group is (bits 1, 2, 4, 8, 0x10)
    uint32_t m1C = 0;         // +0x1C
    uint32_t m20 = 0;         // +0x20
    int32_t m24 = -1;         // +0x24: the archive's item for bit 0x10
    int32_t m28 = -1;         // +0x28: the sound it is the group of
    uint16_t m2C = 0;         // +0x2C
    uint16_t m2E = 0;         // +0x2E
    Ramp ramps[5];            // +0x30
    uint8_t mA8 = 0;          // +0xA8
};

// The singleton's +0x48 (0x38 bytes; 0x00107E6C): 32 entries, all in the first list at the start, and a list of its
// own (0x0010B368, its offset 0x10).
class Pool107E6C {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Pool107E6C();

    struct List10B368 : sead::OffsetList {
        static constexpr uint32_t k3dsSize = 0x10;
        List10B368() { offset = 0x10; }   // 0x0010B368
    };

    sead::ObjArray<Entry10A4CC> entries;   // +0x00
    sead::OffsetList list14;               // +0x14
    sead::OffsetList list24;               // +0x24
    List10B368* list34 = nullptr;          // +0x34: null when the heap had no room

    // 0x00379AF4 (through 0x00379AEC): the entry of the second list that is the group of the sound `id`; null when none.
    Entry10A4CC* find(uint32_t id);
    // 0x00379B54 (through 0x00379B4C): an entry moved from the first list to the end of the second, made the group
    // of `id` with `e` added; null when the first is empty.
    Entry10A4CC* make(uint32_t id, Entry109A64* e);
    // 0x005704A4 (through 0x0057049C): whether an entry of +0x34's list is the sound `id`.
    bool anyIsSound(uint32_t id);
    // 0x00429A80 (through 0x00429A78): `e` at the end of +0x34's list.
    void keep(Entry109A64* e);
    // 0x00429AA4 (falling into 0x0049F5FC): a step of each group, one with no sound left given back to the first list;
    // then +0x34's list emptied.
    void calc();
};

// The audio manager's framework part (0x8C bytes, vtables 0x006F572C and 0x006F5778; 0x0010B6E0): the settings nw::snd's
// sound system is started with, and the start. The manager makes one of these when its list object gives none; the
// game's is the sound system's +0x20, a Part107CFC.
class Part10B6E0 {
public:
    static constexpr uint32_t k3dsSize = 0x8C;
    explicit Part10B6E0(uint32_t address3ds);
    virtual ~Part10B6E0() = default;
    // Slot +0x0C, the deleting destructor: 0x0048F260 (the lock at +0x70 destroyed, then the block freed).
    void destroy();

    // Slot +0x10: 0x0048EF78, nw::snd's sound system started with the settings (docs/sound.md, "The audio manager").
    virtual void start();
    // Slot +0x14: 0x0048F20C, nw::snd's sound system and nn::snd finished (slot +0x40, 0x003D2F98 in both vtables), the
    // work memories given back, and the parameters and the start marked undone.
    void stop();
    // Slot +0x2C: 0x0048F1EC, whether aux bus `busId` (1 is bus B; anything else bus A) can take an effect.
    bool busFree(int8_t busId) const;
    // Slot +0x28: 0x0048F094, the effects on aux bus `busId` (1 is bus B; anything else bus A) cleared over `frames`.
    void clearEffect(int8_t busId, int32_t frames);
    // Slot +0x24: 0x0048F0B0, the holder's effect handed to nw::snd's aux bus `busId` (1 is bus B; anything else bus
    // A) by the effect's kind. nw::snd's answer.
    bool appendEffect(int8_t busId, EffectHolder* holder);

    uint32_t m08 = 4;              // +0x08: copied into params.m00 by the start
    uint32_t m0C = 3;              // +0x0C: into params.m10
    uint32_t m10 = 0x4000;         // +0x10: into params.m08
    uint32_t m14 = 0x4000;         // +0x14: into params.m14
    sead::Heap* workHeap = nullptr;   // +0x18: where the start takes nw::snd's work memory (null: the current heap)
    void* work = nullptr;          // +0x1C: nw::snd's work memory
    uint32_t workSize = 0;         // +0x20
    uint8_t m24 = 0;               // +0x24: into params.m04; 1 in a Part107CFC
    uint8_t m25 = 1;               // +0x25: into params.m1C
    uint8_t m26 = 0;               // +0x26: into params.m1D
    int32_t m28 = -1;              // +0x28: into params.m20
    uint8_t m2C = 1;               // +0x2C: into params.m1E
    SystemParams params;           // +0x30
    uint8_t paramsSet = 0;         // +0x54: set by the start
    void* userWork = nullptr;      // +0x58: the user work memory, with userWorkOnly
    uint8_t userWorkOnly = 0;      // +0x5C: set, the start hands nw::snd a user work area and only sizes the rest
    uint8_t started = 0;           // +0x5D: set once nw::snd's sound system is started
    sead::OffsetList list60;       // +0x60 (its offset 4)
    sead::CriticalSection cs;      // +0x70
};

// The sound system's +0x20 (vtables 0x006E07F8 and 0x006E0844; 0x00107CFC over 0x0010B6E0).
class Part107CFC : public Part10B6E0 {
public:
    explicit Part107CFC(uint32_t address3ds);
    // Slot +0x10: 0x00321368, the base's start, then nn::snd's master volume (1.0), 0x003DE2D0 with 0, and nw::snd's
    // output mode set from nn::snd's (0, 1 or 2; any other is left).
    void start() override;
};

// A 0x230-byte part of Part107C90 (vtables 0x006F6C94 and 0x006F6CB4 at +0x0C; 0x0010CAAC over 0x0010D370 and
// 0x0010DECC). +0x14 to +0x213 is a buffer the constructor leaves as it was.
class Part10CAAC {
public:
    static constexpr uint32_t k3dsSize = 0x230;
    // 0x004957DC: what the archive's opens left (+0x220 to +0x22C) let go.
    void finish();
    // Slot +0x04, the deleting destructor: 0x00495C2C, the same, then its block given back (0x0058FA5C).
    void destroy();
    uint32_t m04 = 0;       // +0x04
    uint32_t m08 = 0;       // +0x08
    uint32_t m10 = 0;       // +0x10
    uint16_t m214 = 0;      // +0x214
    uint8_t m216 = 0;       // +0x216
    uint32_t m218 = 0;      // +0x218
    uint32_t m21C = 0;      // +0x21C
    uint32_t m220 = 0;      // +0x220
    uint32_t m224 = 0;      // +0x224
    uint32_t m228 = 0;      // +0x228
    uint8_t m22C = 0;       // +0x22C
};

// What a sound player's volume ramp calls (4 bytes): the player.
class PlayerVolume {
public:
    static constexpr uint32_t k3dsSize = 4;
    explicit PlayerVolume(SoundPlayer* player_) : player(player_) {}
    // 0x00320EBC: the ramp's value as the player's volume.
    void set(float value) { player->setVolume(value); }
    SoundPlayer* player;   // +0x00
};

// The audio manager's archive player (0x16C bytes, vtables 0x006F56C4, 0x006F5708 at +0x04, 0x006F5720 at +0x11C;
// 0x0010B64C over 0x0010C67C): its library side is nw::snd's (docs/sound.md, "The library's side"). The manager makes
// one when its list object gives none; the game's is the sound system's +0x24, a Part107C90. Mostly rings and zeros at
// the start; the library fills in the players (+0x1C, +0x20) and the sound heap (+0x144) when the archive opens.
class Part10B64C {
public:
    static constexpr uint32_t k3dsSize = 0x16C;
    explicit Part10B64C(uint32_t address3ds);
    // Slot +0x0C, the deleting destructor: 0x0048EEB0 over 0x0048EEC0: the buffers, the sound heap and the data manager
    // given back, then its block (0x0058FA5C).
    void destroy();

    // Slot +0x10: 0x0048EABC, nothing.
    void start() {}
    // Slot +0x14: 0x0048ED90. With nw::snd's archive player available: every sound player's sounds stopped at once, the
    // sound heap given back, nw::snd's archive player finished (twice), the buffers given back and the data manager's
    // archive let go.
    void stop();
    // Slot +0x18: 0x0048ECF4. With nw::snd's sound system running, its archive player's update, under the lock when
    // +0x168 is set.
    virtual void calc();
    // 0x0048EB14: the player's memory the library asks for, scaled by `scale`, then allocate. `userArg` is the user
    // area asked for (the holder's +0x18), `streamArg` what the stream buffer is sized from (its +0x1C).
    void setUp(float scale, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048EB80: the same with `extra` bytes added to the player's memory instead of a scale.
    void setUpWith(uint32_t extra, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048EBE8: the stream buffer, the player's memory (`size`, none when 0) and the user area (when `userArg` is set)
    // taken from `heap`, 0x20-aligned, and nw::snd's archive player set up in them.
    void allocate(bool archive, uint32_t size, uint32_t userArg, uint32_t streamArg, sead::Heap* heap);
    // 0x0048ED44: every sound player's sounds stopped with `frames` of fade.
    void stopAllSounds(int32_t frames);
    // 0x0048EE5C and 0x0048EAC0: every sound player's sounds paused, or let go of their pause, over `frames`, and +0x148
    // set to 1 or 0; nothing with no sound players.
    void pausePlayers(int32_t frames);
    void resumePlayers(int32_t frames);

    uint32_t m08 = 0;                 // +0x08
    uint32_t m0C = 0x006F0410;        // +0x0C: a vtable word that no later constructor replaces (a member's)
    Part10B64C* self10;               // +0x10: the object at +0x04 (this + 4)
    uint32_t m14[2] = {};             // +0x14
    // 0x00409F74, its +0x04 given: the sound player `id` (its low 24 bits), with no check of the count.
    SoundPlayer* playerById(uint32_t id) const;

    uint32_t playerCount = 0;         // +0x1C
    SoundPlayer* players = nullptr;   // +0x20
    uint32_t m24[2] = {};             // +0x24
    uint32_t m2C = 0;                 // +0x2C
    Ring ring30;                      // +0x30
    uint32_t m38 = 0;                 // +0x38
    Ring ring3C;                      // +0x3C
    // +0x44: a member with vtable 0x006F0580
    uint32_t m48[5] = {};             // +0x48
    Ring ring5C;                      // +0x5C
    uint32_t m64 = 0;                 // +0x64
    Ring ring68;                      // +0x68
    uint32_t m70[3] = {};             // +0x70
    Ring ring7C;                      // +0x7C
    uint32_t m84 = 0;                 // +0x84
    Ring ring88;                      // +0x88
    // +0x90: a member with vtable 0x006F0568
    uint32_t m94[5] = {};             // +0x94
    Ring ringA8;                      // +0xA8
    uint32_t mB0 = 0;                 // +0xB0
    Ring ringB4;                      // +0xB4
    uint32_t mBC[3] = {};             // +0xBC
    Ring ringC8;                      // +0xC8
    uint32_t mD0 = 0;                 // +0xD0
    Ring ringD4;                      // +0xD4
    uint32_t mF4 = 0;                 // +0xF4
    // +0xF8: a member with vtable 0x006F08E4 whose word at +0x04 points at the next (+0x104, vtable 0x006F0914)
    uint32_t m100 = 0;                // +0x100
    uint32_t m108[5] = {};            // +0x108
    void* streamBuffer = nullptr;     // +0x120: sized by the library (0x00569F3C)
    uint32_t streamSize = 0;          // +0x124
    void* playerBuffer = nullptr;     // +0x128: the archive player's own memory
    uint32_t playerSize = 0;          // +0x12C
    uint32_t playerNeed = 0;          // +0x130: what the library says the archive player needs (0x0056A0D0)
    uint32_t m134 = 0;                // +0x134
    void* userBuffer = nullptr;       // +0x138: sized by the library (0x0056A0A0)
    uint32_t userSize = 0;            // +0x13C
    Part10CAAC* part140 = nullptr;    // +0x140: null when the heap had no room
    void* soundHeap = nullptr;        // +0x144: the library's sound heap (SoundLibrary::makeSoundHeap)
    uint8_t m148 = 0;                 // +0x148: its sound players paused
    sead::CriticalSection cs;         // +0x14C
    uint8_t m168 = 0;                 // +0x168
};

// The sound system's +0x24 (0x1A8 bytes, vtables 0x006E0790, 0x006E07D4 at +0x04, 0x006E07EC at +0x11C; 0x00107C90 over
// 0x0010B64C): the game's sound archive player, with a volume ramp for each of its sound players.
class Part107C90 : public Part10B64C {
public:
    static constexpr uint32_t k3dsSize = 0x1A8;
    explicit Part107C90(uint32_t address3ds) : Part10B64C(address3ds) {}

    // Slot +0x18: 0x00320F20, the game's. With nw::snd's sound system running: a step of each volume ramp, the sound
    // system's 0x004E9A08, the base's calc, the sound system's 0x0025BF64.
    void calc() override;
    // 0x00320F90: a volume ramp for each sound player, each calling the player's volume through a delegate.
    void buildPlayerVolumes();
    // 0x00320E80: the volume ramp of the sound player `id` (0x04000000 and up, below +0x1C's count of them) set to
    // `value` over `frames`; nothing for another id. A player past `volumes` has no ramp, and the original sets one
    // through null there.
    void setPlayerVolume(uint32_t id, uint32_t frames, float value);
    // 0x00320EC4: every sound player's volume ramp set to 1.0 at once.
    void resetPlayerVolumes();

    sead::ObjArray<Ramp> volumes;                                     // +0x16C
    sead::ObjArray<PlayerVolume> playerVolumes;                       // +0x180
    sead::ObjArray<sead::Delegate1<PlayerVolume, float>> setters;     // +0x194 (vtable 0x006F7BCC)
};

// The default third part of the audio manager (0x10 bytes, vtable 0x006F6778; 0x00493EAC over 0x0048CF5C, vtable
// 0x006F52C8): the manager makes one when its list object gives none, which the game's never does (its +0x08 is 0).
class Part493EAC {
public:
    static constexpr uint32_t k3dsSize = 0x10;
    // Slot +0x08: 0x0048CF50 into 0x0048CF54, the manager kept.
    void attach(AudioMgr* mgr_) { mgr = mgr_; }
    // Slot +0x0C: 0x00493D8C. Once the fade at 0x007A3AAC reaches 0 with the state at 1 and +0x08 at 1, every sound
    // player's sounds are stopped at once and +0x08 becomes 2. Called once a frame by the manager's calc (0x0049E89C).
    void update();
    // Slot +0x14: 0x0057EE84, true when +0x08 is set, else 0x0057E050's answer. Never called; preserved.
    bool slot14() const;
    // Slot +0x04: 0x00493EDC, sead's delete (0x0058FA5C).

    AudioMgr* mgr = nullptr;   // +0x04
    uint8_t m08 = 0;           // +0x08
    uint8_t state = 0;         // +0x09: 1 turns to 2 when the fade reaches 0; 2, nothing is done
    float m0C = 1.0f;          // +0x0C
};

// The fade 0x00493D8C reads (the four words at 0x007A3AAC): from `from` to `to` over `frames`, `frame` of them gone.
struct Fade007A3AAC {
    float from = 0.0f;      // +0x00
    float to = 0.0f;        // +0x04
    int32_t frames = 0;     // +0x08
    int32_t frame = 0;      // +0x0C
};
extern Fade007A3AAC gFade007A3AAC;

class Archive1097A4;

// The sound system's +0x28 (0x24 bytes, vtable 0x006F6E1C; 0x00109758): the parts the audio manager is started with,
// and its members (offset 4), which the manager's start moves into its own list. The AudioTask is given it as its
// parameter (0x00588054, from the root task's prepare).
class Links109758 {
public:
    static constexpr uint32_t k3dsSize = 0x24;
    Links109758() { list14.offset = 4; }
    Part10B6E0* framework = nullptr;   // +0x04: the sound system's +0x20
    Part493EAC* third = nullptr;       // +0x08: none in the game
    Part10B64C* player = nullptr;      // +0x0C: the sound system's +0x24
    Archive1097A4* holder = nullptr;   // +0x10: the sound system's +0x2C
    sead::OffsetList list14;           // +0x14 (its offset 4)

    // 0x00109730: `node` goes at the end of the list.
    void append(sead::ListNode* node) { list14.pushBack(node); }
};

// The sound system's +0x2C (0x30 bytes, vtable 0x006F7064; 0x001097A4): how the sound archive is opened (by path or
// from memory) and the sizes the archive player is set up with.
class Archive1097A4 {
public:
    static constexpr uint32_t k3dsSize = 0x30;
    // 0x00109790: the path kept (its text pointer) and the kind set to 1.
    void setPath(const sead::SafeString& p) {
        path.str = p.str;
        kind = 1;
    }
    // Slot +0x10: 0x004991E4 into 0x004991F0. The manager kept, then the archive opened in the manager's archive
    // player's data manager, by kind: 1 and 3 by path, 2 from memory; any other, nothing.
    void open(AudioMgr* mgr_);
    // Slot +0x14: 0x004992EC into 0x004992F4. The manager's archive player set up from the sizes here, then its sound
    // heap of soundHeapSize bytes made.
    void setUp();
    // Slot +0x18: 0x00499408, nothing.
    void stop() {}

    uint8_t kind = 0;              // +0x04
    sead::Heap* heap = nullptr;    // +0x08: where the opens and the set-up take memory (null: the current heap)
    uint32_t soundHeapSize = 0;    // +0x0C
    uint32_t extra = 0;            // +0x10: set, the archive player gets this many bytes more (0x0048EB80)
    float scale = 1.0f;            // +0x14: else its own buffer is scaled by this (0x0048EB14)
    uint32_t m18 = 0;              // +0x18: sizes the archive player's user area (0x0056A0A0), when set
    uint32_t m1C = 0;              // +0x1C: sizes its stream buffer (0x00569F3C)
    sead::SafeString path;         // +0x20 (vtable 0x006F5988), empty at first: the text at 0x006C57E0
    uint32_t memory = 0;           // +0x28: the archive in memory, for kind 2
    AudioMgr* mgr = nullptr;       // +0x2C
};

// The sound system's +0x30 (0x1C bytes, vtable 0x006F5270; 0x001095EC), in Links109758's list: the aux buses.
class Part1095EC : public AudioMember {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    // Slot +0x14: 0x0048CB18, once: the manager kept, and busCount buses made in `heap`.
    void start(AudioMgr* mgr_, sead::Heap* heap) override;
    // Slot +0x18: 0x0048CEC0, once started: each bus's effects cleared when one is running and its three lists
    // emptied.
    void stop() override;
    // Slot +0x1C: 0x0048CBFC. On each bus nw::snd says is free (slot +0x2C of the framework part): the effects being
    // taken off give their buffers back; then, on each free bus with none being taken off and taking effects, those
    // waiting start.
    void calc() override;

    AudioMgr* mgr = nullptr;       // +0x0C
    int32_t busCount = 2;          // +0x10
    uint8_t started = 0;           // +0x14
    EffectBus** buses = nullptr;   // +0x18

    // 0x0048CD0C: the holder handed to bus `bus`. A bus taking effects gets it at once (its work buffer taken, then
    // the bus's owner's framework part asked to start it); a bus that is busy puts it at the end of its waiting list.
    // False when the buffer or nw::snd refuses.
    bool appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap);
    // 0x0048CE44: each bus's running effects cleared over `frames` and put back at the end of its waiting list, and the
    // bus told to take none (+0x3C).
    void holdEffects(int32_t frames);
    // 0x0048CE10: every bus taking effects again; those waiting start at the next calc.
    void releaseEffects();
};

// 0x3C bytes, vtables 0x006F02FC and 0x006F031C at +0x04 (0x0010C51C).
class Part10C51C {
public:
    static constexpr uint32_t k3dsSize = 0x3C;
    uint32_t m08 = 0;                           // +0x08
    uint32_t listenerCount = 0;                 // +0x0C
    Ring listeners;                             // +0x10: the Params10C5EC joined by 0x0048C6A0 (their +0x64)
    Angles10C4E4* angles = &gAngles0079D15C;    // +0x18: the 3D engine
    uint32_t m1C = 0x20;                        // +0x1C
    float m20 = 0.9f;                           // +0x20
    float m24 = 0.0f;                           // +0x24
    int32_t m28 = -1;                           // +0x28
    uint32_t m2C = 0;                           // +0x2C
    uint32_t m30 = 0;                           // +0x30
    uint32_t m34 = 0;                           // +0x34
    uint8_t m38 = 0;                            // +0x38

    // Slot +0x0C, 0x00408F94: the engine's start priority for the sound (its slot +0x0C), 0 with no engine.
    int32_t ambientPriority(const Sound3DParam& arg, uint32_t id) const;
    // Slot +0x08, 0x00408FD0: a sound's update through the engine (its slot +0x08); nothing with no engine.
    void updateAmbientParam(const Sound3DParam& arg, uint32_t id, AmbientParam& out) const;
};

// 0x6C bytes of floats (0x0010C5EC).
struct Params10C5EC {
    static constexpr uint32_t k3dsSize = 0x6C;
    float m00[18] = {};       // +0x00
    float m48 = 1.0f;         // +0x48
    float m4C = 1.0f;         // +0x4C
    float m50 = 1.0f;         // +0x50
    uint32_t m54 = 0;         // +0x54
    float m58 = 0.5f;         // +0x58
    float m5C = 1.0f;         // +0x5C
    uint8_t m60 = 1;          // +0x60
    Ring link{nullptr};       // +0x64: its place in Part10C51C's listeners

    // 0x00409200: the matrix (+0x00) and the speed (+0x3C) at 0, and the next moveTo taken as the first.
    void reset();
    // 0x00409258: the listener where a camera of this view matrix (+0x00) stands (+0x30), and how far it came since
    // the last call (+0x3C), which the first call (+0x60) leaves alone.
    void moveTo(const float view[12]);
};

// Six numbers (0x18 bytes) that 0x001064F8 makes three of; 0x0010C58C copies the first into Params10C5EC's +0x48.
struct Floats6 {
    static constexpr uint32_t k3dsSize = 0x18;
    float m00, m04, m08;
    uint32_t m0C;
    float m10, m14;
};

class Part1064F8;

// 0x4C bytes, vtable 0x006D68A0 (0x00109D78, over Angles10C4E4's constructor).
class Part109D78 : public Angles10C4E4 {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    Part109D78(Part1064F8* owner_, float* at80_);
    // Slot +0x10, 0x002569FC: the game's own 3D update of a sound's AmbientParam by the first listener (docs/sound.md,
    // "The 3D update"): nothing but a silent volume without the game's view or with the owner's +0xA2 clear; with +0x48
    // set, the sound heard from where the listener's line along the owner's +0x80 crosses the sound's level, its spread
    // (+0x20, +0x24 times the height between them) taken off, and the pan worked out here; each value moved toward its
    // new one by a step after the first update; and the send ramped by distance unless the user parameter's bit 30.
    void updateAmbientParam(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id, uint32_t flags,
                            AmbientParam& out) override;
    // 0x002570F0: its ramp, +0x40, +0x44 and +0x1C at 0.
    void reset();
    // 0x00257130: a step of its ramp, whose value +0x44 keeps, and +0x1C the height of the play camera's eye when there is one.
    void calc();

    Part1064F8* owner;        // +0x14
    float* at80;              // +0x18: the owner's +0x80
    float m1C = 0.0f;         // +0x1C: how high the play camera's eye is
    float m20 = 0.29641333f;  // +0x20 (the word 0x3E97C37D)
    float m24 = 0.29641333f;  // +0x24
    Ramp ramp;                // +0x28, at 1
    float m40 = 0.0f;         // +0x40
    float m44 = 0.0f;         // +0x44
    uint8_t m48 = 1;          // +0x48
};

// The singleton's +0x34 (0xA4 bytes, vtable 0x006C7BC0; 0x001064F8 over 0x0010B418), in Links109758's list: two
// parts, a Part109D78, three Floats6, a matrix (vtable 0x006F5108) copied from the identity at 0x007A96F0, and floats.
class Part1064F8 : public AudioMember {
public:
    static constexpr uint32_t k3dsSize = 0xA4;
    Part1064F8();
    // Slot +0x14: 0x0048C6A0. With an archive the library says is available: the 3D manager (+0x0C) given its work
    // memory from `heap` and started, and the listener (+0x10) joined to it.
    void start(AudioMgr* mgr, sead::Heap* heap) override;
    // Slot +0x18: 0x0048C7A0, the 3D manager finished and its work memory given back.
    void stop() override;
    void calc() override {}   // slot +0x1C: 0x00491168, bx lr
    // 0x0014A098 and 0x0014A0FC: its 3D engine's +0x48 cleared and the second Floats6 given to the listener, or +0x48 set
    // and the first given; +0xA0 says which (1 the first).
    void useSecondFloats();
    void useFirstFloats();
    // 0x0014A0C0: +0x48 cleared and the third given; +0xA0 0.
    void useThirdFloats();
    // 0x00257128 (falling into 0x00257130): its 3D engine's calc.
    void stepEngine();
    // 0x002568B4 (falling into 0x002568BC): `out` as the 3D engine gives it for the sound `id` where `object` is, all
    // but the pitch, the filter and the priority, and with no send of the engine's own.
    void ambientFor(uint32_t id, const Entry109994& object, AmbientParam& out);
    // 0x00149D44: a stage entered: its 3D engine reset and the first Floats6 given, the distance (+0x98, +0x9C) 25.
    void stageEntered();
    // 0x004091F8, which runs on into 0x00409200: the listener's parameters back at the start (Params10C5EC::reset).
    void resetListener();
    void giveFloats(const Floats6* f);   // 0x0010C58C: `f` into the listener's parameters
    // 0x00149D98, each frame: the sounds heard from what a view looks at, a tenth further on along its line, with +z up;
    // or with +0xA0 clear from the target itself, with +y up. Nothing when the eye is at the target or no number.
    void hearFrom(const float eye[3], const float target[3], float fov);

    Part10C51C* part0C = nullptr;      // +0x0C
    Params10C5EC* params = nullptr;    // +0x10
    void* work = nullptr;              // +0x14: the 3D manager's work memory
    Part109D78* part18 = nullptr;      // +0x18
    Floats6* floats1C = nullptr;       // +0x1C
    Floats6* floats20 = nullptr;       // +0x20
    Floats6* floats24 = nullptr;       // +0x24
    float matrix[12];                  // +0x2C (the matrix object at +0x28)
    float m5C[12];                          // +0x5C: the matrix's eye, target and up, then the view's way (+0x80)
    player::Player* player = nullptr;       // +0x8C: Link (SoundSystem::setPlayer)
    // +0x90: the view's field of view in degrees, its eye's height over the listener (+0x94) and how far the listener is from
    // it (+0x9C)
    float m90[4];
    uint8_t mA0 = 0;                   // +0xA0
    uint8_t mA1 = 1;                   // +0xA1
    uint8_t mA2 = 0;                   // +0xA2: the listener was put
};

// The 3D engines' helpers (docs/sound.md, "The 3D update"), each on the listener (`l`) and the sound's parameters.
// 0x00409940: the volume by distance past the listener's +0x4C over its +0x50 (curve 1: the ratio to that power;
// curve 2: falling by 1 - ratio per unit, not below 0; else 1), and the priority, minus the quiet part of the
// manager's +0x1C.
void distanceVolume(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, float distance,
                    float* volume, int32_t* priority);
// 0x00409A00: the sound's place in the listener's matrix, then 0x00409610 on it with the engine's angles (`angles`,
// its +0x08 to +0x10).
void listenerPan(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, const float* angles, float* pan,
                 float* span);
// 0x00409610: the pan and span for a place in the listener's space, its distance, the listener's +0x48, the
// manager's +0x20 and the three angles.
void panForPlace(const float* place, float* pan, float* span, float near, float distance, float width, float a,
                 float b, float c);
// 0x00409838: the place's angle round the listener (atan2f) and how far out it is against `near`.
void placeAngle(const float* place, float* angle, float* reach, float distance, float near);
// 0x0040C650: the value at `x` on the line through (x0, y0) and (x1, y1); their middle when x0 equals x1.
float lineAt(float x, float x0, float x1, float y0, float y1);
// 0x00409A64: the Doppler ratio from the sound's and the listener's speeds (`toSound` from the listener, `distance`
// its length) and the manager's +0x24; 1 when that is 0.
float dopplerPitch(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, const float* toSound,
                   float distance);
// 0x004098FC: the filter by distance past the listener's +0x4C, at most its +0x5C.
float distanceFilter(const Params10C5EC& l, float distance);
// 0x0068B070: where the line `ray` (a point and a direction) meets the plane (a normal and its distance): 1 and the
// distance along the line in `t` (when not null), 3 when it lies in the plane, 0 when it runs beside it.
int32_t linePlane(const float* ray, const float* plane, float* t);

// The identity matrix at 0x007A96F0 (3 rows of 4; the static initializer 0x005A8630 sets it).
extern const float kIdentity007A96F0[12];

// 0x00110DDC (nw::snd's SoundHandle::Stop): the sound the handle holds stopped over `frames`; nothing when it holds
// none.
void stopHandle(SoundHandle& handle, int32_t frames);

// The singleton's +0x40 (0x88 bytes; 0x00106FC4 over 0x0010C428): a ring the play-by-name calls fill.
class Ring106FC4 : public Part10C428 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    // 0x0025BDA4: the sound named `name` (its id from the archive, 0x00587FCC) begun on a free entry of the sound
    // system's pool (0x001E035C), which then goes at the end of the ring's list; null when the archive has no such
    // sound, the start is refused (mayStart), the pool has no free entry or the begin fails (the entry given back).
    // An entry taken that is still in a list of the ring's kind is given back and another taken.
    // `ring` is the singleton's +0x40, read only once the id is known.
    static Entry109A64* startByName(Ring106FC4* ring, const sead::SafeString& name);
    // 0x0025BE98: the same with the id known.
    static Entry109A64* start(Ring106FC4* ring, uint32_t id);
    // 0x0025B970: whether the sound `id` may start, by its player and its user parameter (the archive's answers; with
    // its bit 2, not while the sound system's pool has the sound; with bit 1, not while the ring has it). Before
    // saying yes, bit 3 stops the sound in the pool at once (0x002DF174), else bit 1 stops it in the ring (stopById).
    bool mayStart(uint32_t id);
    // 0x0025BAAC: the sound `name` started (startById) once the archive's id is known (0x00587FCC); null when the
    // archive has no such sound.
    static Entry109A64* startByIdNamed(Ring106FC4* ring, const sead::SafeString& name);
    // 0x0025BAE4: null unless +0x84 is set or the sound's player (0x005883B0) is 3, or 5 to 7 with +0x85 set; then
    // the sound held (0x001E0090) through the ring by the list's first entry that is it, or by a free entry of the
    // singleton's +0x3C (those still in a list of this kind given back first), which joins the list once held. Null
    // when no entry is free or the hold failed.
    Entry109A64* startById(uint32_t id);
    // 0x0025BF90, each frame: the entries no longer in use taken off the list, the counts +0x68 and +0x6C one down, +0x70
    // and +0x74 cleared when theirs gets to 0, and the sound at +0x78 started.
    void calc();
    // 0x0025BCAC: the sounds of the list that are the archive's item `name` stopped (stopById); nothing when the
    // archive has no such item. `ring` is the singleton's +0x40, read only once the id is known.
    static void stopByName(Ring106FC4* ring, const sead::SafeString& name, int32_t frames);
    // 0x0025BCE8: each entry of the list walked: one no longer in use is taken out; one that is the sound `id` is
    // stopped over `frames`, and taken out too when `frames` is 0. Nothing for the id 0xFFFFFFFF.
    void stopById(uint32_t id, int32_t frames);
    // An entry from its node (its node00: the list's offset, +0x64, is 0 from the constructor 0x00106FC4).
    static Entry109A64* entryOf(sead::ListNode* node) { return Entry109A64::entryOf(node); }
    // 0x0025BC5C: set up as an actor by the sound system (0x00407880), and +0x7C given the archive's id of its sound
    // (the text 0x0025BC5C's code names).
    void setUp();

    sead::ListImpl list58;      // +0x58
    uint32_t m64 = 0;           // +0x64
    uint32_t m68[4] = {};       // +0x68
    int32_t m78 = -1;           // +0x78
    int32_t m7C = -1;           // +0x7C
    uint32_t m80 = 0x00FFFFFF;  // +0x80
    uint8_t m84 = 1;            // +0x84
    uint8_t m85 = 1;            // +0x85
    uint8_t m86 = 1;            // +0x86
};

// The singleton's +0x44 (0x10 bytes; 0x00107AE0): a list (its offset 0x18).
struct List107AE0 : sead::OffsetList {
    static constexpr uint32_t k3dsSize = 0x10;
    List107AE0() { offset = 0x18; }
    // 0x0049F5A8 (falling into 0x0049F5FC): each entry started if it is ready (startIfReady), then the list emptied.
    void startAll();
};

// A part of the first music machine (vtable 0x006D68BC; 0x0010A464): a disposer in the current heap.
class Part10A464 : public sead::IDisposer {
public:
    explicit Part10A464(uint32_t address3ds);
    ~Part10A464() override;

    // 0x00539200: whether it has an entry (+0x10).
    bool started() const { return entry != nullptr; }
    // 0x0025B838: its entry given the volume (Entry109A64::setVolume); nothing with none.
    void setVolume(float volume, int32_t frames);
    // 0x0025B824: its entry's setPitch; nothing with none.
    void setPitch(float pitch);
    // 0x0025B7D8: the sound player `player`, one of 0x04000002 to 0x0400000A, kept for the entry it takes (+0x14's bit 2) and given to the
    // one it has.
    void setPlayer(uint32_t player);
    // 0x0025B6A8: `e` taken (the entry it had let go first: 0x001DFECC), and `e` told to keep it (0x001DFE74); with
    // +0x14's bit 2, `e` given +0x20 as its player (0x001E0018).
    void take(Entry109A64* e);
    // 0x0025B74C: its entry's command0B (0x001DF950); nothing with none.
    void command0B(int8_t value);
    // 0x0025B738: its entry's alsoSound (0x001DF8F8); nothing with none.
    void alsoSound(const sead::SafeString& name);
    // 0x005391D8: whether its entry's last hold started a sound other than the one before (+0x111); false with none.
    bool entryChanged() const;
    // 0x0025B810, 0x0025B61C, 0x0025B680 and 0x0025B788: its entry's set11C, set124, set12C and setAutoStop; nothing
    // with none.
    void set11C(float value, int32_t frames);
    void set124(float value, int32_t frames);
    void set12C(float value, int32_t frames);
    void setAutoStop(int32_t frames);
    // 0x0025B70C: its entry let go (0x001DFECC), +0x10 and +0x14 cleared.
    void drop();
    // 0x005391EC (through 0x001E007C): its entry's handle's sound, whose +0x30 the original hands back (null with no
    // sound, or no entry); what is there is nw::snd's, read through SoundLibrary::soundPart30.
    const LibrarySound* entrySound() const;

    Entry109A64* entry = nullptr;   // +0x10
    uint32_t m14 = 0;      // +0x14
    uint32_t m18 = 0;      // +0x18 to +0x28: FIX (A), left unset by the constructor (0x0010A464); 0 here (docs/fixes.md)
    uint32_t m1C = 0;
    uint32_t m20 = 0;      // +0x20: a player id, given to the entry with +0x14's bit 2
    uint32_t m24 = 0;
    uint32_t m28 = 0;
    uint32_t m2C = 0;      // +0x2C
    uint32_t m30 = 0;      // +0x30
    int32_t m34 = -1;      // +0x34
    int32_t m38 = -1;      // +0x38
    int32_t m3C = -1;      // +0x3C
    int32_t m40 = -1;      // +0x40
    uint32_t m44 = 0;      // +0x44
    uint32_t m48 = 0;      // +0x48
    uint32_t m4C = 0;      // +0x4C
    uint8_t m50 = 0;       // +0x50
    uint8_t m51 = 0xFF;    // +0x51
    uint32_t m58 = 0;      // +0x58
};

// 0x38 bytes, vtable 0x006F5784 (0x0010B7D8): a node of a tree, with a value, a byte, its parent and a list of its
// children (their node at +0x30). Its first members are a ramp's: 0x0029740C sets one with the ramp's 0x0010C7F8.
class Node10B7D8 : public Ramp {
public:
    static constexpr uint32_t k3dsSize = 0x38;
    Node10B7D8(float v, uint8_t b) : Ramp(v), m18(b) { children.offset = 0x30; }   // 0x0010B7D8
    // 0x0048F288: its ramp's step, then its children's.
    void stepAll();
    // 0x0057E558: its value with its parent's when the parent's +0x18 is 1 and those of its children whose +0x18 is 2: the
    // product (mode 0), the sum (1), the least (2) or the most (3).
    float combined(uint32_t mode) const;
    // 0x0010B7A4: `child` goes at the end of the children, with this as its parent.
    void addChild(Node10B7D8* child) {
        children.pushBack(&child->childNode);
        child->parent = this;
    }

    uint8_t m18;                  // +0x18
    Node10B7D8* parent = nullptr; // +0x1C
    sead::OffsetList children;    // +0x20 (its offset 0x30)
    sead::ListNode childNode;     // +0x30
};

// The singleton's +0x54 (0x110 bytes; 0x00107D38): seventeen one-argument delegates (vtable 0x006F7B3C, invoke
// 0x0068B714) on itself, one for each of the seventeen command functions of the table at 0x006A37F0. The event
// scripts reach them through SoundSystem::runCommand (docs/sound.md, "The sound commands"). Each command takes the
// script's argument; where it reaches a function not ported yet, the program stops there.
class Commands107D38 {
public:
    static constexpr uint32_t k3dsSize = 0x110;
    using Command = void (Commands107D38::*)(int32_t);
    static const Command kCommands[17];   // the table at 0x006A37F0
    Commands107D38();

    void command003217B0(int32_t arg);   // a sound by name (0x00711FC8), started by the ring (0x0025BDA4)
    void command00321738(int32_t arg);   // the same names, to 0x0025BCAC
    void command0032181C(int32_t arg);   // a music row (0x007120E4)
    void command00321800(int32_t arg);   // the music stopped (0x00297298)
    void command0032140C(int32_t arg);   // a music row, to 0x00297138
    void command00321610(int32_t arg);   // the singleton's +0x74: 1 for an argument above 0, 0 for 0
    void command0032153C(int32_t arg);   // the same for +0x76
    void command00321690(int32_t arg);   // a music row, to 0x004EBB28
    void command00321634(int32_t arg);   // to 0x004EC4FC
    void command00321560(int32_t arg);   // to 0x004EB4A4
    void command00321570(int32_t arg);   // a music row, to 0x00296784
    void command00321650(int32_t arg);   // the music machines in the first three lists marked (0x00296A38)
    void command003213FC(int32_t arg);   // to 0x002973C4
    void command003214AC(int32_t arg);   // with 0: the name at 0x00711FB0, to 0x002944C4
    void command003214F4(int32_t arg);   // with 0: the same name, to 0x004EA120
    void command00321678(int32_t arg);   // the singleton's +0x80 cleared
    void command00321660(int32_t arg);   // and set

    sead::Delegate1<Commands107D38, int32_t> commands[17];   // +0x00
};

}  // namespace sound
}  // namespace albw

#endif
