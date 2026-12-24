// The sound system's three state machines (docs/sound.md, "The game's sound system"): the first (19 states, the
// singleton's +0x50), the second (3 states, the singleton's +0x4C), and the third (11 states), eight of which the
// second keeps. The state names are the game's own (its data); what each state does is in its handlers, which are
// ALBW-126's: here each one stops the program, naming its address, if it is ever called.
#ifndef ALBW_GAME_SOUND_MUSIC_MACHINES_H
#define ALBW_GAME_SOUND_MUSIC_MACHINES_H

#include <cstdint>

#include "game/common/object_00709df8.h"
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
    // 0x00537DB4: whether its handle holds a sound and that sound is the archive's item `name`.
    bool playsName(const sead::SafeString& name) const;
    // 0x002583A0: where the stream its handle holds is, -1 when it holds none.
    int32_t streamPosition() const;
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
    // 0x0048BD24: the volume of the sound it holds.
    void setVolume(float volume, int32_t frames);
    // 0x002590C4: the pitch of the stream it holds, when `pitch` is over 0.
    void setPitch(float pitch);
    // 0x00258520: after a play by name (0x00294404). Nothing once it is marked started (+0x64). With +0x68 or +0x69
    // set, `frames` (at least 1) is kept at +0x44; otherwise `frames` above 0 is kept there, and with 0 or less the
    // sound it has set up is started (the library's startPrepared) and its state chosen.
    void startOrWait(int32_t frames);
    // 0x00257A40: unless paused already (+0x66), the sound its handle holds paused over `frames` (none: nothing) and
    // +0x66 set.
    void pauseFor(int32_t frames);
    // 0x00257F98: with +0x65, +0x66 or +0x67 set, the sound its handle holds paused at once.
    void pauseIfHeld();
    // 0x00257528: once a sound is started: +0x64 marks whether it started, the words +0x40 to +0x5C are reset, the
    // stream's loop read (+0x6B, +0x62, +0x50), and, unless held (+0x6A), a state chosen from the music's name, the
    // room and the engine (docs/sound.md, "The music's states"); then the sound paused once (+0x65) when a machine of
    // the second's first list is a battle room's.
    void chooseState(uint32_t id);
    // 0x00258CF4: the sound `id` started on `actor` at once (with the frames of +0x48, when above 0, in a start
    // info), then its kind and state; or, when it plays already, started from where it was set up and its state
    // chosen. Answers +0x64 (whether it started), or 0 for no id or a start already marked with a sound held.
    int8_t startNow(Part10C428& actor, uint32_t id);
    // 0x00258ED4: nothing when held (+0x6A); otherwise the library's command 0x0B (with 0) sent for the sound it
    // holds, then the sound's +0xE4 set to `value`.
    void setSoundE4(float value);
    // 0x00259118: setSoundE4's opposite: the library's command 0x0B with 1, then the sound's +0xE4 set to 0.0.
    void clearSoundE4();
    // 0x00258CCC: unless it is so already (+0x65), its sound paused over `frames` and +0x65 set.
    void pause65(int32_t frames);
    // 0x00258F24 and 0x002581CC: +0x65 (+0x66) cleared when set and, with neither of the other two of +0x65 to +0x67
    // set, the sound let go of its pause over `frames`.
    void resume65(int32_t frames);
    void resume66(int32_t frames);
    // 0x00258CA8: its sound stopped over `frames` (0x00110DDC), +0x40 -1 and +0x64 cleared.
    void stop(int32_t frames);
    // 0x00537D70: whether it waits to start: it holds a sound or has one asked for next (+0x40), is not marked
    // started (+0x64), and has frames to wait (+0x44 above 0).
    bool waiting() const;

    // 0x00257EA0, each frame while it plays: its state's handler, then the frame counted (+0x4C), but for one whose sound
    // has been paused by +0x65 and has no frames of the pause's fade left, or that has no sound.
    void calc();
    // 0x0025828C, each frame while it waits: its frames to wait (+0x44) one down, but while a held machine plays (with
    // +0x68) or the save's +0x44 or the dark field's music is there (with +0x69); at 0 the sound it has set up started and
    // its state chosen. True then; false with nothing to wait for or already going.
    bool stepWait();
    // 0x00258244: the sound asked for next (+0x40) started on `actor` over +0x48's frames; nothing when there is none.
    void startNext(Part10C428& actor);

    void enter00258998();
    void enter00258830();
    void enter00257E5C();
    void enter0025825C();
    void enter00258778();
    void enter00258B2C();
    void enter00258C68();
    void execute00257A3C();
    // 0x00257A68 (BardSong): with both actors of the kinds at 0x00693814 and 0x00693810 in the world (0x00706E20),
    // the second kept only when its class is the one 0x006F64F4 names; then, with the object at 0x0070B728: with its
    // +0x44 set, once (+0x60's bit 1) track 2 silenced over 15 frames when it counts either actor (checkActor), and
    // +0x60 2; with it clear, once (bit 2) track 2 back to full over 60 frames and +0x60 1. Then the second actor's
    // sound (0x001507D8, not ported).
    void execute00257A68();
    // 0x002587A8 (DemoFrameCheck): the stream followed (back to state 0 without one or once it went back past +0x58),
    // with the loop checked (checkLoop).
    void execute002587A8();
    // 0x002583E4 (StaffCredit): back to state 0 unless the engine's +0x25 is 3 and the object at 0x00709DF8 has a
    // +0x14; then the stream followed as 0x002587A8 does, and once it plays past the next of the twelve points at
    // 0x006A37C0 (+0x3C counts them), the credits moved from state 3 to 4 (0x0031D8C4) and +0x3C one more.
    void execute002583E4();
    // 0x0025915C (Race): in step 0, once the race's fraction (0x00523958) reaches 0.75 (its bits compared as signed
    // words), track 2 to full over 60 frames and the next step.
    void execute0025915C();
    void execute00257A38();
    // 0x0025808C (EventZora): with the object at 0x0070B728: with its +0x44 set, once (+0x60's bit 1) tracks 1 and 2
    // crossed over 15 frames (1 silent, 2 full) and +0x6C set when it counts the actor of the kind at 0x00693700,
    // and +0x60 2; with it clear, once (bit 2) the tracks crossed back, +0x60 1 and +0x6C cleared.
    void execute0025808C();
    // 0x002585A0 (DungionCastle): once the first machine is in state 30 and Link's +0x1C value (its float +0x04) is below
    // 1.0 (as signed words), the room's music played over 60 frames (0x004EB908), the first machine's +0x58 to +0x63
    // cleared and the fourth music name stopped over 30 frames.
    void execute002585A0();
    // 0x0025862C (EventTriforce): step 0 sets the music's volume by Link's +0x1C value (full up to 8.0, falling by 0.1 a
    // unit to 18.0, silent above) and moves on once the 15th music name plays held; step 1, once it no longer does,
    // brings the volume back to full over 60 frames and moves on.
    void execute0025862C();
    // 0x00258890 (BossMediumGanon2nd) and 0x00258B6C (BossMediumGanon2ndEvent): in step 1, at a point of the stream
    // (docs/sound.md, "The third machine's handlers"), the music stopped over 60 (120) frames and the ninth (tenth)
    // music name played (0x004EC66C), and the next step.
    void execute00258890();
    void execute00258B6C();
    // 0x002589F8: with +0x67 set, the stream's position checked against where the sound system's frame count says it
    // should be (docs/sound.md); when it is close enough, or after 15 checks too far ahead with `count` set and
    // nothing paused (+0x65, +0x66, the archive player's +0x148), the pause let go over 30 frames and +0x67 cleared.
    // Back to state 0 instead of the check without a demo and with the engine's +0x25 not 3.
    void checkLoop(int32_t position, int32_t count);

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

    // 0x00407F04 (falling into 0x00407F88): the volume tree stepped, then sound player 0 given the least of the tree's
    // values (Node10B7D8::combined with 2) times the four ramps, each stepped first.
    void calc();
    // 0x00294644, each frame: the five lists of third machines (docs/sound.md, "The end of the sound's frame").
    void step();
    // 0x0054050C: whether a machine of the first list is held (+0x6A).
    bool anyHeld();
    // 0x00293F30 (Normal): nothing.
    void execute00293F30();
    // 0x00295ABC (PlayerDown): once +0x1A5 is set and the sound named by the text in its code (read from the player's
    // code.bin) is not in the sound system's pool, the name 8 of 0x00711E68 played (play, 30 frames, no marks), the
    // state changed to Normal and +0x1A5 cleared.
    void execute00295ABC();
    // 0x00296434 (PlayerDownResurge): once Link's object answers part10Byte598, the second ramp (+0x178's) set to 1.0
    // over 60 frames, the state changed to Normal and the sound players' volumes raised over 60 frames.
    void execute00296434();
    // 0x002960B4 and 0x002968E0 (the delegates 0 and 2): the first machine of the first list that plays the name 2
    // (7 for 0x002968E0) of 0x00711E68 gets its track 1 lowered to 0.0 and its track 2 raised to 1.0, over 30 frames
    // (120).
    void call002960B4();
    void call002968E0();
    // 0x0029699C and 0x00296844 (the delegates 1 and 3): the first machine of the first list that plays the name 6
    // (7 for 0x00296844) of 0x00711E68 gets one added to its +0x3C.
    void call0029699C();
    void call00296844();
    // 0x00540988: whether the music is busy: a machine of the first list not held (anyUnheld), or one of the third or
    // second list not held and waiting to start (MusicMachine3::waiting).
    bool busy();
    // 0x0029678C: every machine of the first three lists that plays the archive's item `name` marked (+0x38's 0x100);
    // nothing when the archive has no such item.
    void markPlaying(const sead::SafeString& name);
    // 0x002973CC: the delegate `index` (0 to 3) called; nothing for another index.
    void runCall(int32_t index);
    // 0x002944CC: the archive's item `name` played held (playIdHeld); no such item sets +0x128's 0x10.
    void playHeld(const sead::SafeString& name);
    // 0x00294D18: while +0x1A4 is set, the machines of the first list not held paused over 10 frames (pauseFor),
    // +0x128's 0x10 set, the sound `id` played held (playId), and the sound players' volumes set to 0.0 over 10
    // frames.
    void playIdHeld(uint32_t id);
    // 0x00294E2C: each machine of the first list paused if it is held so (pauseIfHeld).
    void pauseHeld();
    // 0x00296A40: every third machine in the first three lists marked (+0x38 |= 0x200, +0x6C = 1).
    void markListed();
    // 0x00296D70: the third machines that play `which` (any for -1) and that `mask` picks by their kinds (+0x38; all
    // with its bit 0x10000), those held (+0x6A) kept when `keepHeld`, stopped: of the first list over `frames`, moved
    // to the fourth list (or, with no frames, reset and freed); of the second and third lists only those waiting to
    // start (waiting), at once, reset and freed. When a battle room's music (+0x38's bit 4) was among them and `mask`
    // has no bit 4, the machines of the second and third lists of the battle room's end (bit 8) are freed too
    // (freeKinds), +0x1A8 cleared and +0x128's bits 0x60. Returns whether one was stopped.
    bool stopMachines(uint32_t mask, int32_t which, int32_t frames, int32_t keepHeld);
    // 0x002964B8, each frame as Link goes through a crack between the worlds, `frames` since he began: the pitch of the music swings up and
    // down, faster and wider all the time, between half and four times its own, that of the fourth list's machines too; from 120 frames on
    // the first list's grow quiet, over 200 frames.
    void warp(int32_t frames);
    // 0x00296BD0: every machine that plays stopped over `frames`, those held too (stopMachines).
    void stopAll(int32_t frames);
    // 0x0029450C: every machine of the second and third lists stopped at once, reset and freed.
    void freeListed();
    // 0x00295E40: the machines of the second and third lists with a bit of `mask` in their kinds stopped at once,
    // reset and freed.
    void freeKinds(uint32_t mask);
    // 0x00297140: the music named `name` played by a third machine: the one in the third list playing it already, or
    // the one in the second list playing it or about to; else the first free one (the fifth list) told to play it
    // and moved to the second list. Null when none is free. A free machine whose start fails stays free and is
    // still answered.
    MusicMachine3* playByName(const sead::SafeString& name);
    // 0x00540568: the machine of the third list whose handle holds the sound `id`, or null.
    MusicMachine3* findPlaying(uint32_t id);
    // 0x005405D4: the machine of the second list that plays `id` or waits to (+0x40), or null.
    MusicMachine3* findPlayingOrNext(uint32_t id);
    // 0x00540850: whether the music `name` is on its way: a machine of the first list not held plays the archive's
    // item (anyUnheldPlays, once the id is known), or one of the third or second list not held plays it
    // (MusicMachine3::playsName) and waits to start.
    bool pending(const sead::SafeString& name);
    // 0x00540A78: whether a machine of the first list plays the archive's item `name` (playsName).
    bool playsName(const sead::SafeString& name);
    // 0x005403D4: where the first of them that does is in it (streamPosition), -1 when none does.
    int32_t positionIn(const sead::SafeString& name);
    // 0x0054030C: whether a machine of the first list is not held (its +0x6A clear).
    bool anyUnheld();
    // 0x0029740C: the second node of the tree (+0x164's) set to 1.0, over 30 frames when a machine of the first list
    // is not held and at once otherwise.
    void raiseNode();
    // 0x0029733C: that node set to 0.4 over 15 frames, for the time someone talks: when a machine of the first list is not held,
    // and none of them has its +0x6C set.
    void lowerNode();
    // 0x00294404: the music `name` played. With any of `frames`, `mark68` and `mark69` nonzero, through playByName,
    // the machine's +0x68 and +0x69 marked as asked (when it is not marked started), then its startOrWait(frames);
    // with all three 0, the archive's item of that name played by id (playId), when the machine's +0x1A4 is set.
    MusicMachine3* play(const sead::SafeString& name, int32_t frames, int32_t mark68, int32_t mark69);
    // 0x00293DC0: the sound `id` played by a machine that is then kept in the first list: held (+0x6A) when `hold`.
    // Not held, nothing when a machine of the first list that is not held plays it already; held, the held ones that
    // play it are stopped over 10 frames first. The machine is the third list's that plays it, else the second's that
    // plays or waits for it, else the first free one; started (startNow), it goes to the first list; not, it is reset
    // and freed. Null when none is played.
    MusicMachine3* playId(uint32_t id, int32_t hold);
    // 0x00295D34: the machines of the first list that play `id` (any, for -1), only the held ones when `heldOnly`,
    // stopped over `frames` and moved: to the fourth list with frames, else reset to the free list.
    void stopPlaying(uint32_t id, int32_t frames, int32_t heldOnly);
    // 0x00540288 and 0x00540488: whether a machine of the first list that is not held (held) plays `id`.
    bool anyUnheldPlays(uint32_t id);
    bool anyHeldPlays(uint32_t id);
    // 0x00296D28, once the archive's item is known: the sound `id` played (playId, not held) when +0x1A4 is set.
    void playNamed(uint32_t id);
    // 0x00540370 (through 0x00540368 on the sound system): whether a machine of the first list has a bit of `mask`
    // in its kinds (+0x38).
    bool anyKind(uint32_t mask);
    // 0x00293CF0 and 0x00293DA0: the third node of the tree set to 1.0 or 0.4 over `frames`. With fewer than three
    // nodes the original sets a ramp through null.
    void raiseThirdNode(uint32_t frames);
    void lowerThirdNode(uint32_t frames);

    // 0x00293F60, each frame of the world (docs/sound.md, "The world's part in the sound"): the music back after a held
    // piece, the first sound player's settings by what Link does, the machine's own state, then the wait after a battle.
    void worldFrame();
    // 0x0029536C: the first sound player's settings, its first ramp and the machines' sounds back as they are at the start.
    void clearPlayer0();
    // 0x002972C0: resume65 for each machine of the first list.
    void resume65All(int32_t frames);
    // 0x0029669C: the first machine of the third list, or else of the second, whose kinds have the bit 8 played by its
    // sound's id (playId, not held), while +0x1A4 is set.
    void playKind8();
    // 0x00296190: the music of the first list stopped over `frames`, but for the machines with the kind 0x80 whose +0x6B is
    // clear, and those of the second and third lists that wait to start freed.
    void stopForPlace(int32_t frames);

    // 0x00540AE8: whether the first list has a machine, held or not.
    bool anyListed() const;
    // 0x00540784: whether there is music at all: a machine in the first list, or one of the third or second that waits to
    // start (held or not, unlike busy).
    bool anyListedOrWaiting() const;
    // 0x00296C48: as a place's music starts anew: the four ramps and the three nodes back to 1.0 over `frames`, clearPlayer0
    // (whose first ramp takes its own 10 frames), the state Normal, and +0x1A5 and +0x128 cleared.
    void putBack(int32_t frames);

    // 0x00296AF0: its actor (+0x64) set up by the sound system twice (0x00407880), its two sound players kept, and the
    // archive's ids of its names 11 and 12 (of 0x00711E68) in +0x194 and +0x198.
    void setUp();

    sead::ObjArray<MusicMachine3> machines;        // +0x000
    sead::OffsetList lists[5];                     // +0x014 (their offsets 0)
    Part10C428 part64;                             // +0x064
    SoundPlayer* player0 = nullptr;                // +0x0BC: the archive player's sound player 0 (0x00409F64)
    SoundPlayer* player1 = nullptr;                // +0x0C0: its sound player 1 (0x00588258)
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

// 0x005382AC: the music of `room` (docs/sound.md, "Room music"), its name put in `out`, from the room's row of
// Mapdata (its sound group), the event flags, the race, Link and the music playing; true when it names one the archive
// has, false with `out` emptied otherwise. Nothing, not even `out` emptied, for no `out` or a room of kind -1. `flag`
// lets the race's music be chosen. The original takes the first machine as well, and never reads it.
bool chooseRoomMusic(sead::BufferedSafeString* out, const Room& room, int32_t flag);

// The first machine (0xDC bytes; 0x00106714). States: Exit, Normal, Demo, DungeonEast, DungeonWind, DungeonHera,
// DungeonCastle, CastleHyrule, WalkwayHyrule, WalkwayLowrule, ForestSword, ForestSwordEpilogue, HolyPlace,
// ZoraSpring, WaterFallPre, WaterFall, Mountain, Volcano, UnderBridge. Every state has a per-frame handler; only
// ForestSwordEpilogue has an enter and an exit handler too.
class MusicMachine1 {
public:
    static constexpr uint32_t k3dsSize = 0xDC;
    static constexpr uint8_t kStateCount = 19;
    explicit MusicMachine1(uint32_t address3ds);

    // 0x0025AF44, each frame but in state 0: the room's numbers kept (+0x44, +0x4C) with the last frame's beside them,
    // +0xD9 and whether it changed (+0xDA); the state's handler; then, in a room of number 4, 5 or 6 there, the sound
    // of the code's own text kept going on the record, its volume moved to 1.0, 0.75 or 0.5 when the number changed:
    // over 60 frames, or at once coming from none (docs/sound.md, "The start of the sound's frame").
    void calc();
    // 0x0025B324: the effects' heap made and the effects started, once.
    void setUpEffects();
    // 0x0025B1B4: the heap emptied, the reverb's and the delay's parameters set, each effect built and handed to its
    // bus when its work buffer fits.
    void startEffects();

    // 0x0053900C: the music of the room the game is in (the object at 0x00709DF8's room) chosen into `out`
    // (chooseRoomMusic, with `flag`). The machine it is called on is never read.
    static bool roomMusic(sead::BufferedSafeString& out, int32_t flag);
    // 0x00259384: does nothing (given the name of the music the second machine was told to play).
    void playByName(const sead::SafeString& name) { (void)name; }
    // 0x0025B398: the game goes to another scene: unless the engine's +0x25 is 2 or 3, freeSceneSounds; then the state
    // changed to 0.
    void sceneAsked();
    // 0x00259CC4 (through 0x00259CBC on the sound system): bit `bit` of the words at +0x58 set; -1 sets all three
    // words to -1, and a bit of 0x40 or more (unsigned) does nothing. A bit from 0x20 to 0x3F sets bit `bit` - 0x20 of
    // +0x58 after copying +0x5C over it: +0x5C itself is never changed (docs/sound.md, "The music's states").
    void setBit(int32_t bit);

    // 0x005380E0 and 0x005381B4: the two volumes (each a float) the dungeon handlers give the singleton's +0x38's
    // first ramp and +0x34's, by the room's kind and this machine's +0x3C (docs/sound.md, "The first machine's
    // dungeon handlers").
    float volume005380E0() const;
    float volume005381B4() const;
    // 0x00539024: the dungeon's name by the room's kind put in `out` (from the field table at 0x007121C0 or two texts
    // of the code), with the save's flag 0x2D2 for kind 21; false for no `out` or a room of kind -1. The machine
    // itself is never read.
    static bool dungeonName(sead::BufferedSafeString* out);

    void execute0025B618();
    void execute00259350();
    void execute0025B614();
    // 0x00259D28 (DungeonEast) and 0x0025A258 (DungeonWind), the same code with each its own sound: with +0xD9, the
    // sound started on the record (+0x78); with +0xDA, the volumes set over 60 frames (+0xD9: the music 0.6 and the
    // other two 0; without: the music 1.0 and the two by the room).
    void execute00259D28();
    void execute0025A258();
    // 0x00259E44 (DungeonHera): DungeonCastle's start and the music's volume (its own sound, the record's volume
    // 0.5 + 0.05 per +0x4C, the music's held under it while +0x4C differs from +0x50 or +0xDA is set, with no music
    // of kind 0x10), then, without the save's flag 0x172, the music changed by a flag of the map's (0x005822A0, bank
    // 1, flag 0x17): set, the dungeon's name (+0xD9) or the room's music played when not playing; clear, the
    // dungeon's name played once +0x4C passes +0x50 from 13 up; then the volumes as DungeonCastle sets them.
    void execute00259E44();
    // 0x0025A668 (DungeonCastle): with +0xD9 its sound started on the record, and the record's volume set to 0.5 +
    // 0.08 per +0x4C (held to 0.5 to 1), the music's lowered by 0.7 of it; then, while +0x4C differs from +0x50 or
    // +0xDA is set and the music is busy, the music's volume set; with +0xDA, the other two.
    void execute0025A668();
    // 0x0025A4B0 (CastleHyrule): with +0x44 not +0x48: at 3, flag 0 of +0x58 set (setBit) when the field's tenth name
    // waits to play and Link's +0x1C value is above 4.0 (its bits as a signed word); otherwise +0x58 to +0x63
    // cleared.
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

    // The world's part in the sound (docs/sound.md, "The world's part in the sound"), src/game/sound/world_sound.cpp.
    // 0x002591B4, a stage entered: the room it is in now (the world's) and the sound group of it in Mapdata, with the
    // last ones kept beside them.
    void stageEntered();
    // 0x00259938, the end of it: the three volumes by the room (volume005380E0, volume005381B4, and 0.8 or 0.0 for the
    // pool's second ramp: 0.8 with the group 0x11), over 30 frames.
    void raiseRoomVolumes();
    // 0x00259304, a kind of place entered: the same two at once, and the third 0.0.
    void setRoomVolumes();
    // 0x00259214, a kind of place dropped: the three to 0.0 over 30 frames, then the sound heap taken back: to its start
    // from or to a place outside the maps, else to the first level, but with the group 0x1A not at all.
    void kindDropped();
    // 0x0025954C, which runs on into 0x00259550: the sound groups of `room` loaded, each at its own depth of the sound
    // heap (docs/sound.md). The machine itself is never read.
    static void loadGroups(const Room& room);
    // 0x0025B57C: the archive's group `name` loaded unless it is already, and the heap's level kept at `depth`; whether it
    // was loaded now. The machine itself is never read.
    static bool loadGroup(const sead::SafeString& name, int32_t depth);
    // 0x00537F50, which runs on into 0x00537F54: whether the music goes on into `room`.
    bool musicGoesOn(const Room& room) const;

    // The music as a place is entered (docs/sound.md), src/game/sound/place_music.cpp.
    // 0x00538FEC: whether the music goes on into the room the world is in now.
    bool musicGoesOnHere() const;
    // 0x0053819C: whether the room before was a cutscene's (kind 8 or 0x26).
    bool cameFromCutscene() const;
    // 0x00538274: whether it was a house of either world (kind 2 or 3).
    bool cameFromIndoors() const;
    // 0x00538F00: whether the music of the room the world is in is `name`. The machine itself is never read.
    static bool roomMusicIs(const sead::SafeString& name);
    // 0x0025AA50, once a place's music is chosen: the kinds of place it goes on into (setBit), then stateForPlace.
    void placeMusicChosen(bool walked);
    // 0x002599A4: the state for the place: by its kind for a cutscene and the dungeons 9 to 0xC, else by its sound group. With
    // `walked`, the room taken first, as stageEntered does.
    void stateForPlace(bool walked);

    // 0x0025B398's part from 0x0025B3BC to 0x0025B548: out of state 0, +0x44 to +0x50 set to -1, +0xD9 and +0xDA
    // cleared and, on the way to a room of kind 0x15, its music asked for; then the sound heap taken back as far as the
    // next room's sound group asks (docs/sound.md, "A scene change").
    void freeSceneSounds();

    // The room of the world, whose object is there, and its sound group taken, the last ones kept; the faults are the caller's.
    void takeRoom(uint32_t worldFault, uint32_t rowFault);

    StateMgr<MusicMachine1> state;       // +0x00
    Room room24;                         // +0x24: the room of the stage it is in (stageEntered)
    Room room30;                         // +0x30: the one before
    uint32_t m3C = 0;                    // +0x3C: that room's sound group (MapRow::group)
    uint32_t m40 = 0;                    // +0x40: the group before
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
