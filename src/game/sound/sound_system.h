// The game's sound system: the singleton main makes (0x00103230) and its fourteen members (docs/sound.md, "The game's
// sound system"). Its start reads no file: it keeps the sound archive's path for later.
#ifndef ALBW_GAME_SOUND_SOUND_SYSTEM_H
#define ALBW_GAME_SOUND_SOUND_SYSTEM_H

#include <cstdint>

#include "game/sead/singleton.h"
#include "game/sound/music_machines.h"
#include "game/sound/sound_parts.h"

namespace sead {
class Heap;
class SafeString;
struct TaskCreateArg;
}

namespace albw {
class Actor006F64F4;
class LayoutHolder;
namespace player {
class Player;
}
namespace sound {
class Part10A464;

// 0x84 bytes (its disposer's vtable 0x006F80D8).
class SoundSystem {
public:
    static constexpr uint32_t k3dsSize = 0x84;
    static SoundSystem* sInstance;                                  // 0x00711F50
    static sead::SingletonDisposer<SoundSystem>* sSingletonDisposer_;   // 0x00711F54
    // 0x00103230: made once in `heap` (the current heap when null); with no room, null.
    static SoundSystem* createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // the disposer's destructor past its check: not ported

    SoundSystem(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x00105DBC

    // 0x004EC564, from the root task's prepare, once: a volume ramp for each sound player, the effects started, the
    // archive's "GROUP_STATIC" loaded and the sound heap's state saved (its level in +0x10).
    void prepare();
    // 0x004E9A08, at the start of the sound's frame (0x00320F20): with +0x83 set, startPlaceMusic and +0x83 cleared;
    // then the second music machine's volume, the first's room sound, the sounds waiting to start, the groups
    // and the 3D engine's ramp (docs/sound.md, "The start of the sound's frame").
    void startFrame();
    // 0x0025BF64 (running on into 0x0025BF90), at its end, after the library's update: the music, the sound entries, the
    // actors' sound objects and the ring stepped (docs/sound.md, "The end of the sound's frame").
    void endFrame();
    // 0x0014A0E8, which runs on into 0x0014A0F4: Link given as he is made, and nothing as he is taken out; the 3D engine's part
    // (+0x34) too. FIX (A): with no sound system or no such part it is used through null.
    static void setPlayer(SoundSystem* self, player::Player* player);
    // 0x004E9BEC, which runs on into 0x001507D8: a sound started at Link, while he is there. FIX (A): as above.
    static void startOnPlayer(SoundSystem* self, const sead::SafeString& name, Part10A464* record);
    // 0x00540504 (running on into 0x0054050C): the second machine's anyHeld.
    bool musicHeld();
    // 0x004EC178: whether +0x7D, the mark that the dark field's music waits, still holds: cleared once the room is no
    // longer one of darkFieldRoom's.
    bool darkFieldWaits();
    // 0x004E9A68, from the root task's step each frame: the sounds paused and let go as +0x79 (every sound player's) and
    // +0x7A (the tracked sounds') ask, then the 3D sounds' settings by Link's +0x28 (docs/sound.md, "The pause").
    void step();
    // 0x00407880, falling into 0x0040789C: `actor` set up with the archive player at +0x24 (none when +0x24 is null).
    // The only way the game's plain actors are set up (docs/sound.md, "Priority and the limits").
    void setUpActor(Part10C428& actor) const;
    // 0x00296ACC, which runs on into 0x00296AF0, from the root task's enter: the pool's sound objects set up as 3D
    // actors (+0x38, 0x00297750), the ring (+0x40, 0x0025BC5C), then the second music machine (+0x4C, 0x00296AF0).
    void setUpActors();
    // 0x00588078: `part`'s slot +0x10 (Part109994::setUp3D) with `system`'s +0x34. `system` is the singleton's pointer
    // as the caller read it.
    static void setUp3D(SoundSystem* system, Part109994* part);
    // 0x00409F64 and 0x00588258, each running on into 0x00409F74: the archive player's sound player 0 and 1.
    SoundPlayer* firstPlayer();
    SoundPlayer* secondPlayer();
    // 0x00588A64 (over 0x00409F74): the instance's archive player's sound player `index`, null past the last.
    static SoundPlayer* playerAt(uint32_t index);
    // 0x00588054, from the root task's prepare only (0x004ECB20): `arg` asked to make its heap of 6 MB in the root heap
    // of its index, and given the list object (+0x28) as its word, the AudioTask's parameter.
    void presetTaskArg(sead::TaskCreateArg& arg) const;
    // 0x0032178C (falling into 0x00321794): command `index` of +0x54 run with `arg`; nothing for 17 and above.
    void runCommand(uint32_t index, int32_t arg);
    // 0x00587FCC: the id of the archive's item named `name`, 0xFFFFFFFF when none.
    uint32_t itemId(const sead::SafeString& name);
    // 0x005883F8: whether the archive has no item named `name`.
    bool lacksItem(const sead::SafeString& name);
    // 0x00588354: whether it has one.
    bool hasItem(const sead::SafeString& name);
    // 0x005697B8 (falling into 0x005697E0): the 3D information of the archive's sound `id`; false when it has none.
    bool sound3DInfo(uint32_t id, Sound3DInfo* out);
    // 0x004EA174 (a jump to 0x002568B4): +0x34's ambientFor.
    void ambientFor(uint32_t id, const Entry109994& object, AmbientParam& out);
    // 0x00588154: the archive's label for item `id`, null when it has none.
    const char* itemLabel(uint32_t id);
    // 0x005883B0: the player id of the archive's sound `id`, 0xFFFFFFFF when none.
    uint32_t soundPlayerId(uint32_t id);
    // 0x00588174: the user parameter of the archive's sound `id` (0xFFFFFFFF when it has none, 0 when no such sound).
    uint32_t soundUserParam(uint32_t id);
    // 0x00297298 (falling into 0x002972A0): the second machine's third machines stopped, those held kept.
    bool stopMusic(int32_t arg);
    // 0x00296A38 (falling into 0x00296A40): the second machine's markListed.
    void markMachines();
    // 0x004EBB28: the music named `name` played by the second machine (0x00294404, with `word`), then the first
    // machine's playByName.
    void playMusicRow(const sead::SafeString& name, uint32_t word);
    // 0x004EC4FC: the first machine asked for the music the room has (0x0053900C), and that played by the second
    // machine (0x00294404) with `arg`.
    void playRoomMusic(int32_t arg, int32_t r2);
    // 0x004EB4A4: with +0x7B clear, +0x7F set; otherwise the music stopped (0x002972A0) at once.
    void stopMusicNow();
    // 0x004EA120 (a jump to 0x00297140): the second machine's playByName. 0x00297138 is the same code, falling into
    // 0x00297140.
    MusicMachine3* playMusic(const sead::SafeString& name);
    // 0x00539000 (falling into 0x0053900C with the flag 1): the first machine's roomMusic.
    bool roomMusic(sead::BufferedSafeString& out);
    // 0x00540A70 (falling into 0x00540A78): the second machine's playsName.
    bool musicPlays(const sead::SafeString& name);
    // 0x005403CC (falling into 0x005403D4): the second machine's positionIn.
    int32_t musicPosition(const sead::SafeString& name);
    // 0x005471AC (falling into 0x005471B4): the pool at +0x3C's anyLabelHas.
    bool soundLabelHas(const sead::SafeString& name);
    // 0x00547224 (falling into 0x0054722C): the pool at +0x3C's anyIsSound.
    bool poolHasSound(uint32_t id);
    // 0x0058791C: whether the pool at +0x3C has the sound the archive names `name` (false when it has no such item).
    bool soundPlays(const sead::SafeString& name);
    // 0x00540448 (falling into 0x00540450): whether a held machine of the second machine's first list plays the
    // archive's item `name` (anyHeldPlays); false when there is no such item.
    bool heldMusicPlays(const sead::SafeString& name);
    // 0x00588090: whether the first music machine's +0x3C is `value`.
    bool musicState1Is(uint32_t value);
    // 0x005883E8: the archive player's (+0x24) byte +0x148, signed.
    int8_t part24Byte148();
    // 0x004EB908: the first machine asked for the music the room has (0x0053900C with `flag`), and that played by the
    // second machine (0x00294404) over `frames`.
    void playRoomMusicFor(int32_t frames, int32_t flag);
    // 0x0025A64C (falling into 0x0025A654): the first music machine's +0x58, +0x5C and +0x60 cleared.
    void clearMusic1Words();
    // 0x00296B84 (falling into 0x00296B8C): the second machine's machines that play the archive's item `name` stopped
    // over `frames` (stopMachines, all kinds, held ones too); nothing when there is no such item.
    void stopMusicNamed(const sead::SafeString& name, int32_t frames);
    // 0x004EC66C: the archive's item `name` played by the second machine (0x00296D28: playNamed), then the first
    // machine's playByName (empty).
    void playMusicNamed(const sead::SafeString& name);
    // 0x004EC988: the ring's sound `name` started (Ring106FC4::startByIdNamed) and given to `record`, unless there
    // is no Link object or Link's +0x14's +0x42 is 0x62; nothing more with no record.
    // `system` is the singleton's pointer as the caller read it (null faults only past the Link test).
    static void startRecordNamed(SoundSystem* system, const sead::SafeString& name, Part10A464* record);
    // 0x004E97BC: the ring's sound `name` started through its check (Ring106FC4::startByName) and given to `record`
    // with the first machine's +0xDB (as startRecordNamed, with no Link test); nothing more with no record.
    static void startRecordChecked(SoundSystem* system, const sead::SafeString& name, Part10A464* record);
    // 0x00587F74: the same without the first machine's byte: whether the sound started.
    static bool startChecked(SoundSystem* system, const sead::SafeString& name, Part10A464* record);
    // 0x00587B50: the sound `name` started or, when it plays already, kept going (Ring106FC4::startByIdNamed), and given to `record`;
    // whether there is one.
    static bool holdNamed(SoundSystem* system, const sead::SafeString& name, Part10A464* record);
    // 0x00587B7C: the ring's sound `id` started or, when it plays already, kept going (Ring106FC4::startById), and given to
    // `record`; whether there is one.
    static bool holdSound(SoundSystem* system, uint32_t id, Part10A464* record);
    // 0x00587BE0: the ring's sound `name` started through its check (Ring106FC4::start) and given to `record` (one of its
    // own, let go at the end, with none); then, unless the archive's 3D information for the sound has bit 2 clear, heard
    // left or right by where the root pane of `holder`'s layout is (0x00588004; docs/sound.md, "The buttons' sounds").
    // The original is given the owner of `holder` (its +0x1C), and does the same with no owner. Whether it started.
    static bool startOn(SoundSystem* system, const sead::SafeString& name, const LayoutHolder* holder,
                        Part10A464* record);
    // 0x005887F8 (0x00532F70 calls it with the singleton): a button's own version of the sound `name`, the first the archive
    // has of `name`_<layout>_<root pane>, `name`_<root pane> and `name`_<layout>, started as startOn does and then counted
    // as `name` too (Entry109A64::alsoSound). With none of them, `name` itself if `plain`, or nothing. Whether it started.
    static bool startOwn(SoundSystem* system, const sead::SafeString& name, const LayoutHolder* holder, Part10A464* record,
                         bool plain);
    // 0x004EB6BC: the game goes to another scene (docs/sound.md, "A scene change"): the music and the sounds stopped,
    // the sound heap taken back to the level the next room shares with this one, and no new sound started until the
    // ring's +0x84 and the sound objects' +0x4A are set again.
    static void sceneAsked(SoundSystem* system);
    // 0x004EC690 and 0x004EC8E8: someone starts to talk and stops: the music lowered and raised again, and the sound of each, when
    // +0x74 and +0x76 (the way of talking) ask for it.
    static void talkStarted(SoundSystem* system, int32_t always, uint16_t kind);
    static void talkEnded(SoundSystem* system);
    // 0x0025B8E0: the ring's sound `name` started, when its +0x86 is set.
    static void startTalk(SoundSystem* system, const sead::SafeString& name);
    // 0x00581314, which runs on into 0x0025B8FC and 0x0025B904: a quarter of a heart fills. SE_S_HEART_RECOVER starts for the
    // first of a run (the ring's +0x70 is 0) and for each fourth after it; what counts +0x68 down is not traced.
    static void heartFills(SoundSystem* system);
    // 0x004EAC54: the sound heap taken back to the level kept at `depth` (0 to 3; anything else does nothing), or to the
    // nearest one before it that is above 0, and the deeper levels forgotten. With 0 the heap is asked twice.
    void loadHeapLevel(int32_t depth);
    // 0x004EB9F4: the heap taken back to the level the prepare kept (+0x10), and the others forgotten.
    void loadHeapStart();
    // 0x002DF0B0 (falling into 0x002DF0B8): the pool at +0x3C's stopByName.
    static void stopPoolNamed(SoundSystem* system, const sead::SafeString& name, int32_t frames);
    // 0x002DF174 (falling into 0x002DF17C): the pool at +0x3C's stopById.
    void stopPoolSound(uint32_t id, int32_t frames);
    // 0x00540304 (falling into 0x0054030C): the second machine's anyUnheld.
    static bool musicUnheld(SoundSystem* system);
    // 0x00294F4C (falling into 0x00294F54): the second machine's third ramp set; with fewer than three, a fault.
    void setMusic2Ramp3(float to, int32_t frames);
    // 0x00297448 and 0x00297474 (falling into 0x00297450 and 0x0029747C): +0x38's ramp +0x5C (+0x74) set and its
    // +0x8C (+0x90) given the value.
    void setPoolRamp5C(float to, int32_t frames);
    void setPoolRamp74(float to, int32_t frames);
    // 0x004EC074 (a jump to 0x00256870, falling into 0x00256878): +0x34's +0x18's ramp set and its +0x40 given the
    // value, its +0x44 too with no frames.
    void setPart34Ramp(float to, int32_t frames);
    // 0x00540848 (falling into 0x00540850): the second machine's pending.
    bool musicPending(const sead::SafeString& name);
    // 0x00540980 (falling into 0x00540988): the second machine's busy.
    bool musicBusy();
    // 0x00296784 (falling into 0x0029678C): the second machine's markPlaying.
    void markPlaying(const sead::SafeString& name);
    // 0x002973C4 (falling into 0x002973CC): the second machine's runCall.
    void runMusicCall(int32_t index);
    // 0x002944C4 (falling into 0x002944CC): the second machine's playHeld.
    void playMusicHeld(const sead::SafeString& name);
    // 0x00259354: the second machine plays `name` (its play, with `frames` and no marks), then the first machine is
    // told of it (0x00259384, nothing).
    void playMusicFor(const sead::SafeString& name, int32_t frames);
    // 0x004EB970 and 0x004EBFFC: the volume ramps of the sound players 4, 8, 9 and 10 (0x04000004 to 0x0400000A of
    // +0x24) set to 1.0 over `frames` (converted as the VFP converts a float to an unsigned word), or to `value` over
    // `frames`.
    void raisePlayerVolumes(float frames);
    void setPlayerVolumes(uint32_t frames, float value);
    // 0x0058843C: the dark field's rule of the room music: with the save's flags there, none of the three dark field
    // names playing and `room` of kind 1, whether its number and +0x08 are one of the places listed, each with its
    // flag clear (docs/sound.md, "Room music").
    bool darkFieldRoom(const Room& room);
    // 0x00259CBC: the first music machine's setBit.
    void setMusic1Bit(int32_t bit);
    // 0x00540368: the second music machine's anyKind.
    bool anyMusicKind(uint32_t mask);
    // The world's part in the sound (docs/sound.md), src/game/sound/world_sound.cpp. `system` is the singleton's pointer
    // as the caller read it.
    // 0x004EA08C: a kind of place made ready: for a cutscene's (kind 8), its room's music played by name.
    static void kindMade(SoundSystem* system, const Room& room);
    // 0x004E985C: a kind of place entered: the volumes at once, and the ring and the actors' sound objects may start sounds.
    static void kindEntered(SoundSystem* system);
    // 0x004E977C: a kind of place dropped: the volumes away, the heap taken back, and no new sounds.
    static void kindDropped(SoundSystem* system);
    // 0x004E9C00: a stage made ready: its sound groups loaded.
    static void stageMade(SoundSystem* system, const Room& room);
    // 0x004E9584: a stage entered: the room's volumes and 3D settings, and sounds may start.
    static void stageEntered(SoundSystem* system);
    // 0x004EA15C: each frame of the world: the second music machine's worldFrame, with +0x58 set.
    static void worldFrame(SoundSystem* system);
    // 0x004EB178: sounds may start again after a warp: the ring's and the sound objects'.
    static void allowSounds(SoundSystem* system);
    // 0x004EA104: the sound `name` started for Link, while he is there (actor/placed_sound.cpp), kept by `record` when one is given.
    // Whether it started.
    static bool playAtLink(SoundSystem* system, const sead::SafeString& name, Part10A464* record);
    // 0x004EAD1C: another place asked for within the same group of places: the music let go on into `room` or stopped.
    static void roomAsked(SoundSystem* system, const Room& room);
    // 0x004EB254: any other place asked for: the same, but music that may last from place to place is kept.
    static void placeAsked(SoundSystem* system, const Room& room);
    // 0x004EC784: a stage left.
    static void stageLeft(SoundSystem* system);
    // The music as a place is entered (docs/sound.md), src/game/sound/place_music.cpp.
    // 0x004EA1E4: the music of the place Link has come to: what plays goes on, or goes and the place's own starts; with
    // `walked`, he came over from the next field without a stop.
    void startPlaceMusic(bool walked);
    // 0x002976F8, which runs on into 0x00297724: Link has walked over into the next field: the sounds that don't come along
    // stopped over 30 frames, startPlaceMusic, and the actors' sound objects start only some sounds for now.
    static void walkedOver(SoundSystem* system);
    // 0x004EAA3C and 0x004EAE34: the second (third) set of distances given to the 3D sounds, and +0x60's bit 0 cleared (and
    // bit 2 set, which keeps `step` from changing the set).
    void listenSecond();
    void listenThird();
    // 0x00587BA8: whether the data of the archive's item `name` is loaded.
    bool dataLoaded(const sead::SafeString& name);
    // 0x004EA028: the data of the archive's item `name` loaded into the sound heap; false when it was not.
    bool loadNamed(const sead::SafeString& name);
    // 0x004EADBC: the sound heap's level kept at `depth` (0 to 3; anything else does nothing) unless one above 0 is kept
    // there, and the deeper ones forgotten.
    void keepHeapLevel(int32_t depth);
    // 0x00588268: whether the pool of tracked sounds has one of the two sounds of a riddle being read.
    bool riddleSoundPlays();
    // 0x004EB350: the first music machine's record sent the command 0x0B with `value`, which +0xDB keeps.
    void command0BMusic1(uint8_t value);
    // 0x0048CD04: Part1095EC::appendEffect on +0x30.
    bool appendEffect(int32_t bus, EffectHolder* holder, sead::Heap* heap);

    // The sound entries' calls on the singleton (docs/sound.md, "The sound entries"). Each reads its part first: a
    // null one faults there.
    // 0x002DEB34 and 0x002DEAC8 (falling into 0x002DEB3C and 0x002DEAD0): +0x3C's take and giveBack.
    Entry109A64* takeEntry();
    void giveBackEntry(Entry109A64* e);
    // 0x00379AEC and 0x00379B4C (falling into 0x00379AF4 and 0x00379B54): +0x48's find and make.
    Entry10A4CC* findGroup(uint32_t id);
    Entry10A4CC* makeGroup(uint32_t id, Entry109A64* e);
    // 0x00588250 (a jump to 0x0057049C): +0x48's anyIsSound.
    bool keptSound(uint32_t id);
    // 0x004EB380 (a jump to 0x00429A78): +0x48's keep.
    void keepEntry(Entry109A64* e);
    // 0x00297948 (falling into 0x00297950): `e` at the end of +0x44's list.
    void listEntry(Entry109A64* e);
    // 0x00588194: the archive's word for the sound `id` that 0x005699DC reads with 1 (soundUserWord); 0 with none.
    uint32_t soundUserWord(uint32_t id);
    // 0x00588224: whether the sound `id`'s user parameter (0x00569884) has a bit of `mask`.
    bool soundUserParamHas(uint32_t id, uint32_t mask);
    // 0x00569834 (falling into 0x00569884): the user parameter of the archive's sound `name`.
    uint32_t userParamOf(const sead::SafeString& name);
    // 0x005881C8: whether that has a bit of `mask`.
    bool userParamHasNamed(const sead::SafeString& name, uint32_t mask);
    // 0x00297674 (falling into 0x0029767C): an actor's sound object taken from +0x38's first list (null when none), at
    // the end of its second, with its +0x14's reset (0x0019A2DC) and its +0x38 the actor's +0x2CC (when there is an
    // actor).
    Entry109994* takeSoundObject(Actor* actor);
    // 0x00297574 (falling into 0x0029757C): `o`'s sounds stopped (0x0019A848) and `o` moved back to +0x38's first list.
    void giveBackSoundObject(Entry109994* o);

    sead::SingletonDisposer<SoundSystem> singletonDisposer;   // +0x00
    int32_t m10[4] = {-1, -1, -1, -1};                         // +0x10
    Part107CFC* part20 = nullptr;                              // +0x20
    Part107C90* part24 = nullptr;                              // +0x24
    Links109758* links = nullptr;                              // +0x28
    Archive1097A4* archive = nullptr;                          // +0x2C
    Part1095EC* part30 = nullptr;                              // +0x30
    Part1064F8* part34 = nullptr;                              // +0x34
    Pool1078C0* pool38 = nullptr;                              // +0x38
    Pool107AF8* pool3C = nullptr;                              // +0x3C
    Ring106FC4* ring40 = nullptr;                              // +0x40
    List107AE0* list44 = nullptr;                              // +0x44
    Pool107E6C* pool48 = nullptr;                              // +0x48
    MusicMachine2* machine2 = nullptr;                         // +0x4C
    MusicMachine1* machine1 = nullptr;                         // +0x50
    Commands107D38* commands = nullptr;                        // +0x54
    player::Player* player = nullptr;                          // +0x58: Link, while he is there (setPlayer)
    Actor006F64F4* shadowLink = nullptr;                       // +0x5C: EnemyShadowLink, from its making (0x002BABF4) to its end (0x002BB304)
    uint32_t m60[3] = {};                                      // +0x60
    int32_t m6C = -1;                                          // +0x6C
    int32_t m70 = -1;                                          // +0x70
    uint16_t m74 = 0xFFFF;                                     // +0x74
    uint16_t m76 = 0xFFFF;                                     // +0x76
    uint8_t m78[12] = {};                                      // +0x78: +0x79 and +0x7A the pauses asked for; +0x83 what startFrame looks at
};

// The word at 0x00714CB8, which the sound system's start sets to 14 (docs/sound.md).
extern uint32_t g00714CB8;

// The archive's path, the text at 0x00106010.
extern const char kSoundArchivePath[];

}  // namespace sound
}  // namespace albw

#endif
