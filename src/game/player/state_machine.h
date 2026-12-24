// Link's state machine (docs/link.md, "Link's state machine"), decompiled by hand: the object at Player +0x614
// (0x002933AC, 0x17C bytes) that keeps the state Link is in (one of the 178 in player_states.h), the action that runs
// it, and the change from one state to another.
//
// The original builds each action in place, in a 0x1CC-byte buffer at +0x48, through a table of member-function
// pointers (0x006A33C8), one for each of the 25 kinds of state. Ours holds it in a std::variant over the 25 kinds
// (decision #847: native objects): a change of kind destroys the old action and builds the new one in the variant,
// in the original's order. The actions' own handlers are ported kind by kind; until then a kind is a stand-in that
// stops the program at that kind's handler (notPorted).
//
// What the machine reaches outside itself goes through StateMachineHost, whose calls are the original's functions by
// address.
#ifndef ALBW_GAME_PLAYER_STATE_MACHINE_H
#define ALBW_GAME_PLAYER_STATE_MACHINE_H

#include <cstdint>
#include <variant>

#include "game/collision/collision_mgr.h"
#include "game/collision/line.h"
#include "game/common/fader_set.h"
#include "game/common/met_actors.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/player/action_door.h"
#include "game/player/action_items.h"
#include "game/player/action_scene.h"
#include "game/player/action_stage.h"
#include "game/player/action_sword.h"
#include "game/player/action_swim.h"
#include "game/player/action_talk.h"
#include "game/player/action_wait.h"
#include "game/player/effect_slots.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/state_action.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace player {

class LeapProbe;
class StateMachine;

// What 0x00688F58 builds on 0x004EAA98's stack from a sound's name: a sead::FixedSafeString<64>.
struct SoundArgs688F58 {
    sead::FixedSafeString<64> name;
};

using albw::LineQuery;
using albw::Object70BB18;
using albw::Object70BB18Entry;

// The actions, one alternative per kind (the empty one only before the machine's constructor builds the first).
using ActionSlot = std::variant<std::monostate, WaitAction, StandInAction<1>, SwordAction, ShieldAction,
                                FireRodAction, BowAction, StandInAction<6>, StandInAction<7>,
                                SwimAction, StandInAction<9>, BoomerangAction, StandInAction<11>,
                                SandRodAction, IceRodAction, StageAction, StandInAction<15>,
                                StandInAction<16>, StandInAction<17>, DoorAction, StandInAction<19>,
                                SceneAction, TalkAction, StandInAction<22>, StandInAction<23>,
                                StandInAction<24>>;

// The calls out of the machine, each the original's function at its address.
class StateMachineHost {
public:
    virtual ~StateMachineHost() = default;
    // The constructor's parts.
    virtual void* allocate(uint32_t size) = 0;                                          // 0x0010BAB4
    virtual void* makeCameraEvent(void* memory, const sead::SafeString& name) = 0;      // 0x001663BC (name, 0, 0, 1)
    virtual void* makePart2FCDA0(void* memory) = 0;                                     // 0x002FCDA0 (0, 0)
    virtual void* makePart502E5C(void* memory) = 0;                                     // 0x00502E5C
    virtual void* makePart1B687C(void* memory) = 0;                                     // 0x001B687C
    virtual void* makePart2FDFE8(void* memory) = 0;                                     // 0x002FDFE8
    virtual void* makePart230174(void* memory) = 0;                                     // 0x00230174
    virtual void* makePart2FCFC8(void* memory) = 0;                                     // 0x002FCFC8
    // The change of state.
    virtual int32_t machineAnim(StateMachine* machine) = 0;                             // 0x0053F7CC
    virtual Actor* actorById(uint32_t id) = 0;                                     // 0x0052FBA0 on [0x00706E20]+0x3DBBC
    virtual bool isRateActor(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x007260D0: he can carry it
    virtual float actorRate(Actor007260D0* actor) = 0;    // the actor's vtable +0x60
    virtual void playAnim(LinkModel::Motion* channel, int32_t anim, int32_t one, bool blend, int32_t frames) = 0;   // 0x0028D580
    virtual int32_t call52E920(Player* player, int32_t state) = 0;                      // 0x0052E920
    virtual void call28C8EC(LinkModel* model, int32_t zero) = 0;                            // 0x0028C8EC
    virtual void logState(float zero, ActorEffects* at, const sead::SafeString& name, int32_t two) = 0;   // 0x0010DBBC
    // Each frame.
    virtual Object0070B728* object70B728() = 0;                                           // [0x0070B728]
    virtual Object0070C8E0* object70C8E0() = 0;                                           // [0x0070C8E0]
    virtual PlayCamera* object708998() = 0;                                           // [0x00708998]
    virtual int32_t call52E8A0(Player* player) = 0;                                     // 0x0052E8A0
    virtual int32_t call52EE58(Player* player) = 0;                                     // 0x0052EE58
    // 0x0052E5E4: whether any of the three 12-byte rows at the Player's +0x694 has `item` at its +5 (a signed byte)
    virtual int32_t call52E5E4(Player* player, int32_t item) = 0;
    virtual int32_t call584A38(Object0070B728* object, Object0070B728Part44* part) = 0;                   // 0x00584A38
    virtual int32_t call552FC0(PlayerPart604* object) = 0;                                  // 0x00552FC0
    virtual int32_t call5530A4(PlayerPart604* object) = 0;                                  // 0x005530A4
    virtual int32_t call5591A0(StateMachine* machine) = 0;                                        // 0x005591A0 (the machine's +0x54)
    virtual int32_t call53B3E8(StageObject* stage, int32_t* out, const float* position) = 0;        // 0x0053B3E8
    virtual int32_t call361910(HitReceiver* hits) = 0;                                  // 0x00361910
    virtual int32_t call3617B0(HitReceiver* hits, int32_t one, int32_t b) = 0;          // 0x003617B0
    virtual uint32_t call4D80EC(float* position, const float* from, uint32_t angle) = 0;   // 0x004D80EC
    virtual void call4D80A4(float* out, uint32_t angle, float length) = 0;              // 0x004D80A4
    virtual uint32_t call68C690(const float* direction) = 0;                            // 0x0068C690
    virtual uint32_t call58E2B8(int32_t* angle) = 0;                                    // 0x0058E2B8
    virtual int32_t call53F2D4(StateMachine* machine, const float* direction, const float* from, uint32_t flags) = 0;   // 0x0053F2D4
    virtual int32_t call52E7D8(Player* player, int32_t damage) = 0;                     // 0x0052E7D8
    virtual int32_t call1DD48C(Player* player, int32_t value, int32_t one) = 0;         // 0x001DD48C
    virtual int32_t call53EDBC(LinkModel::Motion* channel) = 0;                               // 0x0053EDBC
    virtual int32_t call2FD11C(void* part, int32_t flag) = 0;                           // 0x002FD11C
    virtual void call1E8A70(CameraView* object) = 0;                            // 0x001E8A70
    virtual void call28FE68(StateMachine* machine) = 0;                                            // 0x0028FE68 (the machine's +0x98)
    virtual void call377308(StateMachine* machine, uint32_t flag) = 0;                             // 0x00377308 (the machine's +0x54)
    virtual bool isActorType7261E8(Object0070B728Part44* event) = 0;   // the event's vtable +0x08, given the type object [0x007261E8]
    virtual bool isActorType725EF8(Object0070B728Part44* event) = 0;   // the same, given [0x00725EF8]
    // What the machine reads of objects whose code is outside it.
    virtual uint8_t part70Byte7C(void* part) = 0;      // the part at the machine's +0x70: its +0x7C
    // The actions' calls (kind 0: action_wait.h).
    virtual const SinCosTable& sinCos() = 0;                                            // 0x006C3AB8
    virtual Object00706E20* actors() = 0;                                               // [0x00706E20]
    // 0x005841A8 on [0x00706E20]: the first slot from `from` whose actor is of the kind; the end when none is
    virtual Actor** call5841A8(uint32_t kind, Actor** from) = 0;
    virtual sound::SoundSystem* object711F50() = 0;                                      // [0x00711F50]
    virtual void call4EA104(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x004EA104
    virtual void call4EA118(sound::SoundSystem* sound) = 0;                              // 0x004EA118
    virtual void call2DEFCC(sound::SoundSystem* sound) = 0;                              // 0x002DEFCC
    virtual int32_t actor6C(Actor007260D0* actor) = 0;                                     // the actor's vtable +0x6C
    virtual bool isActorType725B44(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x00725B48
    virtual void call341A34(PlayerPart604* p604, float* position, int32_t a, int32_t b) = 0;   // 0x00341A34
    virtual Object0070FB60* object70FB60() = 0;                                           // [0x0070FB60]
    virtual PlacedLook cameraRow(uint32_t index) = 0;                                    // the row of 0x00708AA0
    virtual void call120FBC(CameraView* object, ViewHandle* out, const float* at, const PlacedLook* row,
                            uint32_t a, uint32_t b, const float* v) = 0;                // 0x00120FBC
    virtual void call377220(LeapProbe* out, uint32_t m2CC, float f, int32_t one, int32_t one2) = 0;   // 0x00377220
    virtual int32_t call5465D0(StateAction* action, LeapProbe* probe, uint32_t* angle, float a, float b) = 0;   // 0x005465D0
    virtual float call53EDAC(LinkModel::Motion* channel) = 0;                                 // 0x0053EDAC
    virtual void call28D700(LinkModel::Motion* channel, float a, float b) = 0;                // 0x0028D700
    virtual void call29218C(StateMachine* machine, int32_t a, uint32_t b, int32_t zero, int32_t zero2) = 0;   // 0x0029218C
    // Kind 0's frame.
    // The +0x5FC part's checks (src/game/player/player_buttons.h; StateMachineButtons maps each to its port).
    virtual int32_t dashPressed(PlayerPart5FC* part) = 0;                                         // 0x0054C984
    virtual int32_t item10Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CCA4
    virtual int32_t item11Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CE38
    virtual int32_t item12Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CFC8
    virtual int32_t item13Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CF9C
    virtual int32_t item14Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054D020
    virtual int32_t item16Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CB5C
    virtual int32_t item17Pressed(PlayerPart5FC* part) = 0;                                       // 0x0054CD5C
    virtual int32_t item1OrBit14Pressed(PlayerPart5FC* part) = 0;                                 // 0x0054CA0C
    virtual int32_t item2Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CD04
    virtual int32_t item3Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CE94
    virtual int32_t item4Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CA88
    virtual int32_t item5Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CF70
    virtual int32_t item6Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CB88
    virtual int32_t item7Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CC78
    virtual int32_t item8Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CD30
    virtual int32_t item9Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054CC00
    virtual int32_t shieldPressed(PlayerPart5FC* part) = 0;                                       // 0x0054C9CC
    virtual int32_t slot1Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054D11C
    virtual int32_t slot2Pressed(PlayerPart5FC* part) = 0;                                        // 0x0054D108
    virtual int32_t slotOrBit1Pressed(PlayerPart5FC* part) = 0;                                   // 0x0054C9F0
    virtual int32_t bottlePressed(PlayerPart5FC* part, int32_t bottle) = 0;             // 0x0054CCD0
    virtual uint32_t call54C998(PlayerPart5FC* part, uint32_t angle) = 0;              // 0x0054C998
    virtual ButtonSlot* item(Player* player, int32_t number) = 0;                       // 0x001DDAF0
    // The checks of the Player's +0x5F8 for item N (player_buttons.h; StateMachineButtons maps each to its port).
    virtual int32_t item10Ready(PlayerPart5F8* m5F8) = 0;                                            // 0x0054632C
    virtual int32_t item11Ready(PlayerPart5F8* m5F8) = 0;                                            // 0x005463CC
    virtual int32_t item2Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x005462AC
    virtual int32_t item3Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x005463EC
    virtual int32_t item4Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x0054630C
    virtual int32_t item5Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x0054640C
    virtual int32_t item6Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x005462CC
    virtual int32_t item7Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x005463AC
    virtual int32_t item8Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x0054634C
    virtual int32_t item9Ready(PlayerPart5F8* m5F8) = 0;                                             // 0x0054638C
    virtual int32_t call1DD3A0(Player* player) = 0;                                     // 0x001DD3A0
    virtual int32_t call52E2B8(Player* player) = 0;                                     // 0x0052E2B8
    virtual int32_t call537C14(Player* player, int32_t number) = 0;    // 0x00537C14 on the Player's +0x40C
    virtual int32_t call587F74(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x00587F74
    virtual Object007142C8* object7142C8() = 0;                                                   // [0x007142C8]
    virtual void call519D38(Object007142C8* object) = 0;                                          // 0x00519D38
    virtual void call4E9BEC(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x004E9BEC
    virtual void call2DF0B0(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x002DF0B0
    virtual void call4EB418(sound::SoundSystem* sound, Actor006F64F4* by, int32_t speaks) = 0;               // 0x004EB418
    virtual void call4EB5E8(sound::SoundSystem* sound) = 0;                                           // 0x004EB5E8
    virtual void call4A1B9C(EffectLink* link, const char* text) = 0;   // 0x004A1B9C (its first argument, on the stack)
    virtual void call14E500(Actor006F64F4* actor, const sead::SafeString& name, int32_t zero) = 0;   // 0x0014E500
    virtual void call688F58(SoundArgs688F58* out, const sead::SafeString& name) = 0;    // 0x00688F58
    virtual void call4EBC10(sound::SoundSystem* sound, SoundArgs688F58* args) = 0;                    // 0x004EBC10
    virtual void call150A84(Actor006F64F4* actor, SoundArgs688F58* args, int32_t zero) = 0;        // 0x00150A84
    virtual uint32_t call5466E8(StateAction* action, uint32_t* angle, uint32_t from) = 0;   // 0x005466E8
    virtual int32_t call53F5E0(StateMachine* machine) = 0;                              // 0x0053F5E0
    virtual int32_t call54000C(StateMachine* machine) = 0;                              // 0x0054000C
    virtual int32_t call53F958(StateMachine* machine) = 0;                              // 0x0053F958
    virtual void call2919DC(StateMachine* machine) = 0;                                 // 0x002919DC
    virtual uint32_t call588BE4(Actor* actor) = 0;                                 // 0x00588BE4
    virtual bool isActorType725B28(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x00725B28
    virtual int32_t call2D55E8(StateAction* action) = 0;                                // 0x002D55E8
    virtual void call2D5AB0(StateAction* action) = 0;                                   // 0x002D5AB0
    virtual int32_t call2D5A38(StateAction* action) = 0;                                // 0x002D5A38
    virtual void call2D5350(StateAction* action, int32_t flag, int32_t seven, float speed) = 0;   // 0x002D5350
    virtual int32_t call1DCD60(Player* player, uint32_t* angle, float f) = 0;           // 0x001DCD60
    virtual void call1DC3C4(Player* player, const float* v, int32_t zero) = 0;          // 0x001DC3C4
    virtual float call53EE30(LinkModel::Motion* channel) = 0;                                 // 0x0053EE30
    virtual void call28D7A4(LinkModel::Motion* channel, float f) = 0;                         // 0x0028D7A4
    virtual float call2900EC(StateMachine* machine, int32_t flag) = 0;                  // 0x002900EC
    virtual Object70BB18* object70BB18() = 0;                                           // [0x0070BB18]
    // Kind 0's action button (0x00348558).
    virtual CollisionMgr* object709D28() = 0;                                                   // [0x00709D28]
    virtual void call4A8F40(CollisionMgr* world, CollisionQuery& query, uint32_t mask) = 0;     // 0x004A8F40
    // 0x0048C258 on the receiver's +0x394, given the comparer 0x00437950: the found actors put in order.
    virtual void sortHits(HitReceiver* receiver) = 0;
    virtual int32_t call4A8030(CollisionMgr* world, const LineQuery* query, int32_t three) = 0;   // 0x004A8030
    virtual bool isActorType726A64(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x00726A64
    virtual bool isActorType726954(Actor* actor) = 0;   // the same, given the object at 0x00726954
    virtual bool isActorType7260C8(Actor* actor) = 0;   // the same, given the object at 0x007260C8 (a door's)
    virtual uint32_t actorAction(Actor00726A64* actor, uint32_t* out) = 0;   // the actor's vtable +0x4C
    virtual int32_t actorCall50(Actor00726A64* actor, ActorDeed* arg) = 0;  // the actor's vtable +0x50
    virtual int32_t call52E620(Player* player, int32_t zero) = 0;                       // 0x0052E620
    virtual int32_t call52E83C(Player* player) = 0;                                     // 0x0052E83C
    virtual int32_t call588BF0(Actor* actor, int32_t zero) = 0;                    // 0x00588BF0
    virtual int32_t call1DCE44(Player* player, int32_t zero, int32_t zero2) = 0;        // 0x001DCE44
    virtual void call4EAF8C(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x004EAF8C
    // The item kinds (action_items).
    virtual void call2D56A8(StateAction* action, float scale) = 0;                      // 0x002D56A8
    virtual int32_t call53EE40(LinkModel::Motion* channel, float frame) = 0;                  // 0x0053EE40
    // 0x0018B874: the Fire Rod's fire, from `position` along `angle`
    virtual void call18B874(float* position, const float* v, uint32_t angle, int32_t strong, uint32_t id) = 0;
    // 0x004E2880 on the bow's +0x24: an arrow along `angle`
    virtual void call4E2880(EffectSlot* arrow, uint32_t angle, int32_t zero, int32_t zero2, int32_t minus1, float f) = 0;
    // The item buttons let go (player_buttons.h; StateMachineButtons maps each to its port).
    virtual int32_t item4Up(PlayerPart5FC* part) = 0;                                   // 0x0054CA3C
    virtual int32_t item7Up(PlayerPart5FC* part) = 0;                                   // 0x0054CC2C
    virtual int32_t item8Up(PlayerPart5FC* part) = 0;                                   // 0x0054CAB4
    virtual int32_t item9Up(PlayerPart5FC* part) = 0;                                   // 0x0054CBB4
    virtual bool isActorType726E8C(EffectSlot* slot) = 0;   // the slot's vtable +0x00, given the object at 0x00726E8C
    virtual bool isActorType7279C4(Actor* actor) = 0;   // the same, given the object at 0x007279C4
    virtual void call147DA0(Actor00725B28* sand) = 0;                                      // 0x00147DA0
    virtual void call147DBC(Actor00725B28* sand) = 0;                                      // 0x00147DBC
    virtual void call148354(Actor00725B28* sand) = 0;                                      // 0x00148354
    virtual void call510288(Actor007279C4* ice) = 0;                                       // 0x00510288
    virtual void call510388(Actor007279C4* ice) = 0;                                       // 0x00510388
    virtual uint32_t call148724(int32_t zero, float* position, uint32_t angle, uint32_t id, int32_t strong) = 0;   // 0x00148724
    virtual const Mtx34* call53ED3C(LinkModel* model) = 0;                                  // 0x0053ED3C
    virtual ActorProfile* actorProfile(uint32_t kind) = 0;                                      // 0x0019B04C
    // 0x004C4AF4 on the game object [0x00706E20]: the actor made
    virtual Actor* spawnActor(Placement* spawn, int32_t zero) = 0;
    virtual void call51E5F8(float* out, const float* way, float a, float b) = 0;       // 0x0051E5F8 on [0x0070B960]
    // Kind 21 (action_talk).
    virtual bool mapFlag(uint32_t id, uint32_t bank) = 0;   // 0x005822A0 on [0x0070C8E0] (world_objects.h's flagOf)
    // 0x0028C920: the model's look (upstream's matched source: +0xCA `on`, +0xD0 `at`, +0x11C and +0x120 the rates)
    virtual void setLookAt(LinkModel* model, bool on, const float* at, float a, float b) = 0;
    // 0x00556068: whether the actor what he looks at is of (its +0x0C) is still there, of the class at 0x00725B48
    virtual int32_t refindActor(PlayerPartBase* at) = 0;
    virtual void actorPlace20(PlayerPartBase* at, float* out) = 0;                 // its vtable +0x20: where it is
    // 0x0068C794: `value` toward `target` by `rate` of the gap, the step held between `minStep` and `maxStep`
    // (upstream's matched source)
    virtual void chaseByRate(float* value, float target, float rate, float minStep, float maxStep) = 0;
    virtual void playSwordPutIn(sound::SoundSystem* sound) = 0;   // 0x004EBA34 (its sound, SE_PL_SWORD_PUT_IN)
    // 0x002D57FC: the footstep sound (0x004EB78C on [0x00711F50]) on the walking animations' step frames
    virtual void footstepSounds(StateAction* action, int32_t anim, float f) = 0;
    virtual void call1E6778(PlayerRail* rail, Player* player, uint8_t a, int8_t b, int32_t zero, float f) = 0;   // 0x001E6778
    // 0x001E5FC4: Link moved along the rail
    virtual int32_t call1E5FC4(PlayerRail* rail, float* position, uint32_t* angle, int32_t zero, int32_t zero2,
                               float speed) = 0;
    // Kind 14 (action_stage).
    virtual void call4CDB2C(Object0070B728* object, Object0070B728Part44* event) = 0;                      // 0x004CDB2C
    virtual void call28C76C(LinkModel* model) = 0;                                          // 0x0028C76C
    virtual void call3879AC(Object006E62DC* object, const float* position) = 0;                   // 0x003879AC
    virtual void call1DE378(Player* player, const float* position, uint32_t angle) = 0;   // 0x001DE378
    virtual void call52138C(const Actor* actor, Room* out) = 0;                    // 0x0052138C
    virtual Actor* actorByNumber(int32_t number, int32_t zero) = 0;   // 0x0052FBDC on [0x00706E20]+0x3DBBC
    virtual bool isActorType72665C(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x0072665C
    virtual FaderSet* object712450() = 0;                                           // [0x00712450]
    virtual int32_t call520A8C(FaderSet* object) = 0;                               // 0x00520A8C
    virtual int32_t call520B48(FaderSet* object) = 0;                               // 0x00520B48
    virtual void entryCall10(sead::TaskBase* entry, uint32_t flag) = 0;   // the entry's vtable +0x10
    virtual void call1DC928(Player* player, int32_t flag) = 0;                          // 0x001DC928
    virtual int32_t call5416A0(Actor* actor) = 0;                                       // 0x005416A0
    virtual int32_t call2FDB08(void* part, int32_t zero) = 0;                           // 0x002FDB08
    virtual void call2D3110(FlatLink* flat, int32_t on) = 0;                            // 0x002D3110
    virtual void call2E1B70(ViewHandle* handle) = 0;                                   // 0x002E1B70
    virtual void call1E4090(Actor00726954* actor, int32_t one) = 0;                        // 0x001E4090
    virtual void call3249B4(Actor00726954* actor) = 0;                                     // 0x003249B4
    virtual void call4A8304(CollisionMgr* world, Collider* collider) = 0;                        // 0x004A8304
    // 0x00150A84 given a sound's name (a sead::SafeString) where kind 0 gives it 0x00688F58's record.
    virtual void call150A84Name(Actor006F64F4* actor, const sead::SafeString& name, int32_t zero) = 0;
    // Kind 14's fissure (UraOmoteIn and UraOmoteOut).
    virtual void call1FE4C0(PlayerContacts* object) = 0;                                     // 0x001FE4C0
    virtual void call1E45E0(WallWay* at) = 0;                                           // 0x001E45E0 (the Player's +0x5AC)
    virtual PointTriples* call2C1658(display::ModelInstance2* painting) = 0;                // 0x002C1658
    virtual display::PostEffectHolder* object70BB80() = 0;                                           // [0x0070BB80]
    virtual void call27033C(display::PostEffectHolder* object, const sead::SafeString& name, const uint8_t* color, int32_t frames) = 0;   // 0x0027033C
    virtual void call270784(display::PostEffectHolder* object, int32_t frames) = 0;                  // 0x00270784
    virtual void call270878(display::PostEffectHolder* object, int32_t zero) = 0;                    // 0x00270878
    virtual void call270954(display::PostEffectHolder* object) = 0;                                  // 0x00270954
    virtual void call2706E0(display::PostEffectHolder* object, int32_t a) = 0;                       // 0x002706E0
    virtual void call1696F8(display::ModelAnimator* object, const display::AnimatorRequest& request) = 0;    // 0x001696F8
    virtual void call271D94() = 0;                                                      // 0x00271D94 on [0x0070BC60]
    virtual display::RenderSingleton* object70B960() = 0;                                           // [0x0070B960]
    virtual int8_t* byte7128A8() = 0;                                                  // the byte at 0x007128A8
    virtual void call4102BC(int32_t a, int32_t b) = 0;                                  // 0x004102BC
    virtual int32_t call584B94(Object0070B728* object, uint32_t flag) = 0;                // 0x00584B94: whether a flag is set
    virtual void call4CDF40(Object0070B728* object, uint32_t id, uint32_t on) = 0;        // 0x004CDF40
    virtual display::BchResource* call504D48(const display::RenderMgr::LoadArg& arg) = 0;          // 0x00504D48 on [0x0070BC28]
    virtual void call568068(const display::BchAnimation& animation, display::BchBonePose* out, int32_t track, float frame) = 0;   // 0x00568068
    virtual int32_t call540304(sound::SoundSystem* sound) = 0;                           // 0x00540304
    virtual int32_t call58843C(sound::SoundSystem* sound, const Room* room) = 0;         // 0x0058843C
    virtual void call4EC4FC(sound::SoundSystem* sound, int32_t frames, int32_t one) = 0;   // 0x004EC4FC
    virtual void call587B50(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) = 0;   // 0x00587B50
    virtual void call296098(sound::MusicMachine2* machine) = 0;                                          // 0x00296098
    virtual void call2964B8(sound::MusicMachine2* machine, uint32_t frames) = 0;                         // 0x002964B8
    // Kind 20 (action_scene).
    virtual void call1DC844(Player* player, int32_t hide) = 0;                          // 0x001DC844
    virtual void call1DE2B0(Player* player, int32_t on) = 0;                            // 0x001DE2B0
    virtual void call1DE330(Player* player, int32_t word) = 0;                          // 0x001DE330
    virtual float call53EE20(LinkModel::Motion* channel) = 0;                           // 0x0053EE20
    virtual void call4EB178(sound::SoundSystem* sound) = 0;                             // 0x004EB178
    virtual void call297298(sound::SoundSystem* sound, int32_t how) = 0;                // 0x00297298
    virtual void call19C330(Actor00725E88* actor) = 0;                                  // 0x0019C330
    virtual void actorCall4C(Actor0072688C* actor) = 0;                                 // the actor's vtable +0x4C, given it alone
    virtual bool call581B9C() = 0;                                                      // 0x00581B9C on [0x0070C8E0]
    virtual const StageRails& call582250() = 0;                                         // 0x00582250 on it
    virtual bool isActorType72688C(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x0072688C
    virtual bool isActorType725FB8(Actor* actor) = 0;   // the same, given the object at 0x00725FB8
    virtual bool isActorType725E88(Actor* actor) = 0;   // the same, given the object at 0x00725E88
    // What Link asks as he stands and walks (link_walk.h).
    virtual uint32_t call4A9640(CollisionMgr* world, CollisionQuery& query, uint32_t mask) = 0;   // 0x004A9640
    virtual bool isActorType725F18(Actor* actor) = 0;   // the actor's vtable +0x00, given the object at 0x00725F18
    virtual int32_t call581D60() = 0;                                   // 0x00581D60 on [0x0070C8E0]: the room's number
    virtual int32_t call52E454(Player* player, const float at[3], float reach, int32_t more) = 0;   // 0x0052E454
    virtual int32_t call54CB00(PlayerPart5FC* part, uint32_t* way, uint32_t fallback, Player* player) = 0;   // 0x0054CB00
    virtual void call4EB78C(float rate) = 0;                            // 0x004EB78C on [0x00711F50]: a footstep
};

// `actor` when it is there and of the class, else null, as the actions take one they found by its number.
inline Actor00726A64* asDeedActor(StateMachineHost& host, Actor* actor) {
    return actor && host.isActorType726A64(actor) ? static_cast<Actor00726A64*>(actor) : nullptr;
}
inline Actor007260C8* asDoor(StateMachineHost& host, Actor* actor) {
    return actor && host.isActorType7260C8(actor) ? static_cast<Actor007260C8*>(actor) : nullptr;
}
inline Actor00726954* asSwingDoor(StateMachineHost& host, Actor* actor) {
    return actor && host.isActorType726954(actor) ? static_cast<Actor00726954*>(actor) : nullptr;
}
inline Actor0072665C* asStairs(StateMachineHost& host, Actor* actor) {
    return actor && host.isActorType72665C(actor) ? static_cast<Actor0072665C*>(actor) : nullptr;
}

// The sound system, for what is read of it itself. FIX (A): read through null with none (docs/fixes.md).
inline sound::SoundSystem& soundThere(StateMachineHost& host, uint32_t address) {
    sound::SoundSystem* const system = host.object711F50();
    if (!system)
        originalFaults(address, "Link's sound with no sound system: read through null");
    return *system;
}

// The Player's +0x614 (0x17C bytes on the 3DS).
class StateMachine : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x17C;

    // 0x002933AC
    StateMachine(StateMachineHost& host, Player* player_, uint32_t address3ds);
    // One the tests make outside any heap, its action in `room`.
    StateMachine(StateMachineHost& host_, ActionSlot& room)
        : IDisposer(nullptr, HeapNullOption::NoHeap, 0), host(host_), player(nullptr), m14(nullptr), model(nullptr), m1C(nullptr),
          slot(&room), m4C(nullptr), m50(this), m54(nullptr), m58(nullptr), m98(this) {}
    StateMachine(const StateMachine&) = delete;
    StateMachine& operator=(const StateMachine&) = delete;

    // 0x002908B8: carries out the action's request, if it has one: 0 when none, else 1.
    int32_t changeState();
    // 0x002927A0: each frame, given the Player's +0x608 (the hit this frame) and a flag: runs the state, or asks for
    // the state a hit, a fall or a burn puts Link in, then changes state.
    void update(HitReceiver* hits, uint32_t flag);
    // 0x0028FA44: on ground that burns, asks for the fire damage state (0x1F in front, 0x20 behind): 1 when asked.
    int32_t burn();
    // 0x002920E0: a blast hurts him by so much (below 0), and he drops into the state 0xB. Not without hearts, on a wall, or in a state a hit does
    // nothing in, but for 0x2F. Whether it did.
    bool hurt(int32_t quarters);
    // 0x002904F8: sets +0xCE from the state Link is in (called from the Player's calc, 0x001DE420).
    void updateCE();
    // Whether the state it is in has any of these flags; `at` is where the original reads them.
    bool stateHas(uint32_t flags, uint32_t at) const;
    // What Link's frame asks (0x001DE420; player_frame.cpp).
    bool gaugeStill() const;         // 0x0053F4BC: an event runs, or the state has flag 0x40: his gauge stands still
    bool gaugePutsOut() const;       // 0x0053F998: flag 0x80: the empty gauge puts him out of the wall
    bool stateFlag2() const;         // 0x0053F910
    bool takesItems() const;         // 0x00540048: not in 0x4D to 0x50 and 0x52, where his buttons keep what they have
    int16_t asked();                 // 0x0053F98C: the state asked for
    // What Link's own step asks (0x00342C24; player_step.cpp).
    bool looksForWall() const;       // 0x0053F608: a wall is looked for: not while he falls, nor in most states but the first kind's
    bool slowsWhenLet() const;       // 0x0053F72C: once more slower when nothing pushes him: in the air, and in the state 0x43
    bool roundsCorners() const;      // 0x0053FB04: flag 0x8000
    bool heldToFloor() const;        // 0x00540084: taken along, he is kept from going under the floor
    bool falling() const { return uint16_t(current) == 0x11; }   // 0x0053F7B8, the other way round
    bool slipsAtWalls() const;       // 0x0053F6D8: held by a wall with no floor under him he is let down a little, but in some states
    bool strikes() const;            // 0x0053FD00: three of a weapon's, in which the ball at his head goes with it
    // What is asked before a place is kept that he can be put back at (0x0034097C; player_good_place.cpp).
    // 0x002914B0, as a stage is made ready: +0xD0, whether the good places he stands on are kept there (PlayerPart604::ballsAndEdge); not
    // in 0 2, 0xF, 0x11 and 0x24, nor in 1 8, 0x11 and 0x1A. FIX (A): without a world its room is read through null.
    void takeStage();
    bool keepsNoPlace();             // 0x0053FC7C: not in this state, or not yet, or he is in deep water
    bool staysPut();                 // 0x0053FF58: asked nothing on firm ground, he stays exactly where he is; not when hurt, pushing or pulling
    // 0x0053FD30 (11 callers)
    bool check53FD30(uint32_t flag);
    // 0x00362834: +0x20 to +0x2C cleared, +0x3C to -1.
    void resetM20();

    // What picks his motion (link_motion.cpp; docs/link.md, "How Link moves").
    // 0x0054000C: he has a shield, is no part of a wall, and neither +0xC3 nor the item in use (+0x84) puts it away.
    bool shieldInHand() const;
    // 0x0053F958: he has a shield and is off the wall, and +0xC9 is set.
    bool shieldMayFollow() const;
    // 0x0053F164: he has item 0x24 and no sword, his hands hold nothing, and he is in a state without flag 0x200 or talking.
    bool item24InHand() const;
    // 0x0052E8B4: the lamp is on one of his buttons, and he is not lighting something with it (state 0x9C).
    bool lampAtHand() const;
    // 0x0052E920: `player` carries something, unless state `state` (0xB2 for the one he is in) is one of getting a thing.
    static bool carries(const Player& player, int32_t state);
    // 0x0053FF0C: whether a state is one of getting a thing (kind 19).
    bool getsThing(int32_t state) const;

    // What decides what is shown of him (link_shown.cpp; docs/link.md, "What is shown of him").
    uint8_t stateKind() const;        // 0x0053F5E0: the kind of the state he is in
    bool blinksOut() const;           // 0x0053F418: after a hit, 10 frames of every 18 he is not drawn, but for an event
    bool boomerangInHand() const;     // 0x0053F768
    bool flippersOn() const;          // 0x0053F9C8: he has them and swims, or floats
    bool bellInHand() const;          // 0x00540230
    void poseAction();                // 0x0028FE4C: what his action does to his pose before it is drawn (its slot +0x1C)
    void shadowPlace(EffectSlotHost& host, float out[3]) const;   // 0x0028F968: under his middle and his feet, by +0xB4

    // As he comes in at a door (player_door.cpp; docs/link.md, "Put at his door").
    void arrive();   // 0x0028F370: what the last place left is set back, and he goes to the state his way in asks for
    // The state asked for there: by the one he was in, then by the place. 0x0028F4A4 to 0x0028F684, inlined.
    uint32_t arrival(const Room& room);
    // 0x0053F758: where the camera is to look, by his action (its slot +0x24), and how it chose. FIX (A): with no action the original
    // goes through null.
    uint8_t lookedAt(float out[3]);
    // 0x0028FE68, at every step: how far he is tipped into shallow water, the light and sound of being invincible, and what his shadow
    // goes by.
    void stepShine();

    // 0x00377308, at every step he is not `busy` (something has him): +0x5C counts the steps he has had no hearts, and is 0 while he has
    // any. From 150 on he is put back where he last stood well (0x001DC4C8, a stop).
    void countHeartsGone(uint32_t busy);
    // 0x005591A0: it has come to 150.
    bool heartsGoneLong() const { return int32_t(m5C) >= 150; }
    // 0x002919DC: he uses no item any more.
    void endItem() { m84 = 0; }

    // The action now (the original's +0x48).
    StateAction& action();
    // The kinds' table (0x006A33C8): builds kind `kind`'s action in place of the one there.
    void buildAction(uint8_t kind);

    // The fifth of `parts`: the event of a way in.
    Object0070B728Part44* wayIn() const { return static_cast<Object0070B728Part44*>(parts[4]); }

    StateMachineHost& host;
    Player* player;                  // +0x10
    PlayerPart5FC* m14;              // +0x14: the Player's +0x5FC
    LinkModel* model;                    // +0x18: the Player's +0x600
    PlayerPart604* m1C;                  // +0x1C: the Player's +0x604
    uint8_t m20 = 0;                 // +0x20 (0x00362834 sets +0x20 to +0x3C)
    uint32_t m24 = 0;                // +0x24
    uint32_t m28 = 0;                // +0x28
    uint32_t m2C = 0;                // +0x2C
    uint32_t m30 = 0, m34 = 0, m38 = 0;   // +0x30 to +0x38: given to the grabs with +0x24 and +0x3C
    int32_t m3C = -1;                // +0x3C
    int16_t previous = -1;           // +0x40: the state before
    int16_t current = 0;             // +0x42: the state now (Wait)
    uint32_t frames = 0;             // +0x44: frames in this state
    ActionSlot* slot;                // +0x48: his action, in a block of his heap's; null without room
    Player* m4C;                     // +0x4C: what each action's constructor is given: the Player,
    StateMachine* m50;               // +0x50: then the machine
    Player* m54;                     // +0x54 (0x00377354)
    Player* m58;                     // +0x58
    uint32_t m5C = 0;                // +0x5C
    void* parts[7] = {};             // +0x60 to +0x78: the events that can take him over (docs/link.md)
    uint8_t m7C = 0, m7E = 0, m7F = 0, m80 = 0;   // +0x7C, +0x7E, +0x7F, +0x80
    uint8_t m84 = 0;                 // +0x84
    uint32_t m88 = 0;                // +0x88
    float m8C = 0.0f;                // +0x8C
    uint32_t m90 = 0;                // +0x90: with +0x94, the two words at 0x006A33C0 (0, 0x178)
    uint8_t m94 = 0x78, m95 = 1, m96 = 0, m97 = 0;   // +0x94 to +0x97
    StateMachine* m98;               // +0x98
    float m9C = 1.0f, mA0 = 0.0f;    // +0x9C (0x0014D9C4 clears it and +0xA0 first)
    uint32_t mA4 = 0, mA8 = 0;       // +0xA4, +0xA8
    float mAC = 0.0f;                // +0xAC
    uint8_t mB0 = 0;                 // +0xB0
    float mB4 = 0.5f, mB8 = 0.5f;    // +0xB4, +0xB8
    uint8_t mBC[0x15] = {};          // +0xBC to +0xD0
    Actor* mD4 = nullptr;            // +0xD4: the way out he is at
    // +0xD8 and +0x114: two of the same 0x3C-byte record.
    struct Record {
        uint8_t b[4] = {};               // +0x00 to +0x03
        float f[6] = {};                 // +0x04 to +0x18
        uint32_t m1C = 0;                // +0x1C
        int16_t m20 = 0;                 // +0x20
        int16_t m22[3] = {-1, -1, -1};   // +0x22 to +0x26
        uint32_t m28 = 0;                // +0x28
        float m38 = 0.0f;                // +0x38
    };
    Record mD8, m114;                // +0xD8, +0x114
    uint8_t m150 = 0, m154 = 0;      // +0x150, +0x154
    uint32_t m158 = 0;               // +0x158
    uint16_t m15C = 0;               // +0x15C
    uint8_t m15E = 0, m160 = 8, m161 = 0, m164 = 0;   // +0x15E, +0x160, +0x161, +0x164
    uint32_t m168 = 0;               // +0x168
    uint16_t m16C = 0;               // +0x16C
    uint8_t m16E = 0;                // +0x16E
    float m170[3] = {};              // +0x170 to +0x178
};

}  // namespace player
}  // namespace albw

#endif
