// What the game gives Link's state machine for what it calls (player.h's gameHost). Joined: its buttons, what makes the machine and
// its events, and every question whose function is ported. The rest stop at the function's address (docs/link.md, "How he is made in
// our code", and "What still stops him").
#ifndef ALBW_GAME_PLAYER_PLAYER_HOST_H
#define ALBW_GAME_PLAYER_PLAYER_HOST_H

#include <new>

#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/angle_leaves.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/float_leaves.h"
#include "game/common/game_tables.h"
#include "game/common/met_actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/play_screen.h"
#include "game/common/room_exit.h"
#include "game/common/stage_lookups.h"
#include "game/common/stage_object.h"
#include "game/common/talk_event.h"
#include "game/common/way_in_event.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_animation.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/player/hit_receiver.h"
#include "game/player/link_leap.h"
#include "game/player/link_models.h"
#include "game/player/link_walk.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_buttons.h"
#include "game/player/player_events.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "game/player/state_machine_events.h"
#include "game/sdk/h3d_play.h"
#include "game/sead/heap.h"
#include "game/sound/link_sounds.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_library.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace player {

template <class T>
T& there(T* object, uint32_t at) {   // FIX (A): docs/fixes.md
    if (!object)
        originalFaults(at, "something Link's parts ask of is not there: read through null");
    return *object;
}

class GameHost : public StateMachineEvents {
public:
    // What needs nothing but him.
    void logState(float frame, ActorEffects* effects, const sead::SafeString& name, int32_t how) override {
        effects->play(name, frame, ActorEffects::How(how));
    }
    void call4A1B9C(EffectLink* link, const char* name) override { startEffect(there(link, 0x004A1B9C), name); }
    int32_t call52E5E4(Player* player, int32_t item) override { return Player::hasItem(player, item); }
    void call1E45E0(WallWay* at) override { at->reset(); }
    void call4D80A4(float* out, uint32_t angle, float length) override { way_along(*reinterpret_cast<float (*)[3]>(out), angle, length); }
    uint32_t call58E2B8(int32_t* angle) override { return angle_size(uint32_t(*angle)); }
    const SinCosTable& sinCos() override { return gameTables().sinCos; }
    bool isActorType726E8C(EffectSlot* slot) override { return slot->isType(EffectSlot6E6CA0::type()); }
    const Mtx34* call53ED3C(LinkModel* model) override { return gameSlotHost().jointMatrix90(model); }

    // How he moves (link_motion.cpp).
    int32_t machineAnim(StateMachine* machine) override { return there(machine->model, 0x0053F7E8).standing(*machine); }
    void playAnim(LinkModel::Motion* motion, int32_t n, int32_t again, bool fade, int32_t frames) override {
        motion->ask(n, uint8_t(again), fade, frames);
    }
    int32_t call52E920(Player* player, int32_t state) override { return StateMachine::carries(*player, state); }
    void call28C8EC(LinkModel* model, int32_t version) override { model->face(uint32_t(version)); }
    int32_t call53EDBC(LinkModel::Motion* motion) override { return motion->ended(); }
    float call53EE30(LinkModel::Motion* motion) override { return motion->frame(); }
    float call53EDAC(LinkModel::Motion* motion) override { return motion->lastFrame(); }
    int32_t call54000C(StateMachine* machine) override { return machine->shieldInHand(); }
    void call28C76C(LinkModel* model) override { model->show(); }

    // What is shown of him (link_shown.cpp).
    int32_t call53F5E0(StateMachine* machine) override { return machine->stateKind(); }
    void call1DC928(Player* player, int32_t shown) override { player->showSecond(shown); }

    // The event of a way in.
    uint8_t part70Byte7C(void* event) override { return static_cast<WayInEvent*>(event)->m7C; }
    int32_t call2FD11C(void* event, int32_t now) override { return static_cast<WayInEvent*>(event)->arrived(now != 0); }

    // As he stands and walks (link_walk.cpp, and his steps in link_steps.cpp).
    int32_t call1DCD60(Player* player, uint32_t* angle, float f) override { return jumpsOffEdge(*this, *player, angle, f); }
    void call28D7A4(LinkModel::Motion* channel, float f) override { setRate(*channel, f); }
    int32_t call53EE40(LinkModel::Motion* channel, float frame) override { return passedFrame(*channel, frame); }
    float call2900EC(StateMachine* machine, int32_t flag) override { return walkSpeed(*machine, flag); }
    void call2D5350(StateAction* action, int32_t walk, int32_t seven, float speed) override { walkMotion(*action, walk, seven, speed); }
    void footstepSounds(StateAction* action, int32_t anim, float rate) override { stepSounds(*action, anim, rate); }
    void call4EB78C(float rate) override { sound::footstep(there(sound::SoundSystem::sInstance, 0x004EB79C), rate); }
    int32_t call2D55E8(StateAction* action) override { return groundState(*action); }
    int32_t call2D5A38(StateAction* action) override { return dropsDown(*action); }
    void call2D5AB0(StateAction* action) override { sizeBack(*action); }
    uint32_t call5466E8(StateAction* action, uint32_t* angle, uint32_t from) override { return swordAsked(*action, angle, from); }
    int32_t call3617B0(HitReceiver* hits, int32_t body, int32_t head) override { return tryHits(*this, *hits, body, head); }
    int32_t call361910(HitReceiver* hits) override { return tryShield(*this, *hits); }
    int32_t call5530A4(PlayerPart604* moves) override { return fallsIn(*this, *moves); }
    void call688F58(SoundArgs688F58* out, const sead::SafeString& name) override { out->name.copy(name); }
    void call4EBC10(sound::SoundSystem*, SoundArgs688F58* args) override {   // his only caller gives the sound system
        sound::namedByGround(there(sound::SoundSystem::sInstance, 0x004EBC1C), args->name);
    }
    int32_t call581D60() override { return Object0070C8E0::roomNumber(Object0070C8E0::sInstance); }
    int32_t call52E454(Player* player, const float at[3], float reach, int32_t more) override {
        return gPlayerParts.nothingUnder(*player, at, reach, more);
    }
    int32_t call54CB00(PlayerPart5FC* part, uint32_t* way, uint32_t fallback, Player* player) override {
        return bit1PressedWay(part, way, fallback, player);
    }
    // What he asks of the world's actors. FIX (A): what is not there is read through null (docs/fixes.md).
    Object00706E20* actors() override { return &there(Object00706E20::sInstance, 0x00706E20); }
    Actor* actorById(uint32_t number) override { return Object00706E20::find(Object00706E20::sInstance, number); }
    Actor* actorByNumber(int32_t unique, int32_t skip) override { return Object00706E20::findUnique(Object00706E20::sInstance, unique, skip); }
    Actor** call5841A8(uint32_t kind, Actor** from) override { return actors()->findIf(from, ActorKindIs(kind)); }
    ActorProfile* actorProfile(uint32_t kind) override { return albw::actorProfile(kind); }
    Actor* spawnActor(Placement* record, int32_t how) override { return Object00706E20::spawnActor(Object00706E20::sInstance, *record, how); }
    uint32_t call588BE4(Actor* actor) override { return actor->kind(); }
    int32_t call588BF0(Actor* actor, int32_t i) override { return actor->flagOn(uint32_t(i)); }
    void call52138C(const Actor* actor, Room* out) override { exitRoom(out, there(actor, 0x0052138C).record); }
    bool isActorType725B44(Actor* actor) override { return is<Actor006F64F4>(actor); }
    bool isActorType726A64(Actor* actor) override { return is<Actor00726A64>(actor); }
    bool isActorType7260C8(Actor* actor) override { return is<Actor007260C8>(actor); }
    bool isActorType726954(Actor* actor) override { return is<Actor00726954>(actor); }
    bool isRateActor(Actor* actor) override { return is<Actor007260D0>(actor); }
    bool isActorType72665C(Actor* actor) override { return is<Actor0072665C>(actor); }
    bool isActorType725F18(Actor* actor) override { return is<Actor00725F18>(actor); }
    bool isActorType725B28(Actor* actor) override { return is<Actor00725B28>(actor); }
    bool isActorType7279C4(Actor* actor) override { return is<Actor007279C4>(actor); }
    uint32_t actorAction(Actor00726A64* actor, uint32_t* out) override { return actor->action(out); }
    int32_t actorCall50(Actor00726A64* actor, ActorDeed* deed) override { return actor->act(*deed); }
    float actorRate(Actor007260D0* actor) override { return actor->pace(); }
    int32_t actor6C(Actor007260D0* actor) override { return actor->slot6C(); }
    void call147DA0(Actor00725B28* sand) override { sand->drop(); }

    // What a scene asks (player_scene.cpp).
    void call1DC844(Player* player, int32_t hide) override { player->hideForScene(gameSlotHost(), hide != 0); }
    void call1DE2B0(Player* player, int32_t on) override { player->setLit(on != 0); }
    void call1DE330(Player* player, int32_t word) override { player->plainColor(gameSlotHost(), word); }
    void call1DC3C4(Player* player, const float* v, int32_t mark) override { player->letGo(v, mark); }
    float call53EE20(LinkModel::Motion* channel) override { return rateOf(*channel); }
    void call19C330(Actor00725E88* floor) override { startGo(*floor); }
    void actorCall4C(Actor0072688C* hole) override { hole->goesIn(); }
    bool isActorType72688C(Actor* actor) override { return is<Actor0072688C>(actor); }
    bool isActorType725FB8(Actor* actor) override { return is<Actor00725FB8>(actor); }
    bool isActorType725E88(Actor* actor) override { return is<Actor00725E88>(actor); }
    bool call581B9C() override { return hasRails(Object0070C8E0::sInstance); }
    const StageRails& call582250() override { return railsOf(Object0070C8E0::sInstance); }

    // What he asks of himself.
    int32_t call52E8A0(Player* player) override { return player->noHearts(); }
    int32_t call52EE58(Player*) override { return Player::inRsPlace(); }
    int32_t call1DD48C(Player* player, int32_t quarters, int32_t) override { return player->giveHearts(quarters); }
    int32_t call52E620(Player* player, int32_t anyway) override { return player->wallAhead(anyway); }
    int32_t call52E83C(Player* player) override { return player->mayLeaveWall(); }
    int32_t call1DCE44(Player* player, int32_t empty, int32_t anyway) override { return player->askWall(empty != 0, anyway); }
    ButtonSlot* item(Player* player, int32_t number) override { return player->slotOf(number); }
    int32_t call537C14(Player* player, int32_t bottle) override { return int32_t(player->part40C.inBottle(bottle)); }
    uint32_t call54C998(PlayerPart5FC* part, uint32_t fallback) override { return stickWay(part, fallback); }
    int32_t call552FC0(PlayerPart604* moves) override { return there(moves, 0x00552FC0).stands(); }
    int32_t call5591A0(StateMachine* machine) override { return machine->heartsGoneLong(); }
    void call28FE68(StateMachine* machine) override { machine->stepShine(); }
    void call377308(StateMachine* machine, uint32_t busy) override { machine->countHeartsGone(busy); }
    void call2919DC(StateMachine* machine) override { machine->endItem(); }
    void setLookAt(LinkModel* model, bool on, const float* at, float pull, float keep) override { model->lookAt(on, at, pull, keep); }
    void call1FE4C0(PlayerContacts* contacts) override { there(contacts, 0x001FE4C0).forget(); }
    void sortHits(HitReceiver* hits) override { hits->sortFound(); }
    void call341A34(PlayerPart604* moves, float* position, int32_t all, int32_t anywhere) override { moves->keepPlace(position, all != 0, anywhere != 0); }
    void call1DE378(Player* player, const float* at, uint32_t way) override { player->putAt(at, way); }

    // What he asks of the world.
    CollisionMgr* object709D28() override { return CollisionMgr::sInstance; }
    void call4A8F40(CollisionMgr* mgr, CollisionQuery& query, uint32_t mask) override { CollisionMgr::query(mgr, query, mask); }
    uint32_t call4A9640(CollisionMgr* mgr, CollisionQuery& query, uint32_t mask) override { return CollisionMgr::queryRooms(mgr, query, mask); }
    int32_t call4A8030(CollisionMgr* mgr, const LineQuery* query, int32_t layers) override {
        return CollisionMgr::line(mgr, *query, uint32_t(layers));
    }
    void call4A8304(CollisionMgr*, Collider* collider) override { CollisionMgr::remove(there(collider, 0x004A8304)); }
    Object0070C8E0* object70C8E0() override { return &there(Object0070C8E0::sInstance, 0x0070C8E0); }
    int32_t call53B3E8(StageObject* stage, int32_t* out, const float* place) override { return there(stage, 0x0053B3E8).findRoom(*out, place); }
    bool mapFlag(uint32_t id, uint32_t bank) override { return object70C8E0()->flagOf(id, bank); }
    Object0070FB60* object70FB60() override { return &there(Object0070FB60::sInstance, 0x0070FB60); }
    Object007142C8* object7142C8() override { return &there(Object007142C8::sInstance, 0x007142C8); }
    Object70BB18* object70BB18() override { return &there(Object70BB18::sInstance, 0x0070BB18); }
    void call3879AC(Object006E62DC* light, const float* place) override { light->putFrom(place); }
    uint32_t call68C690(const float* way) override { return way_angle(way); }
    void chaseByRate(float* value, float target, float rate, float minStep, float maxStep) override {
        approach(*value, target, rate, minStep, maxStep);   // 0x0068C794
    }

    // The events, and the save's flags.
    Object0070B728* object70B728() override { return &there(Object0070B728::sInstance, 0x0070B728); }
    int32_t call584A38(Object0070B728* events, Object0070B728Part44* event) override { return events->isFree(event); }
    void call4CDB2C(Object0070B728* events, Object0070B728Part44* event) override { events->withdraw(event); }
    bool isActorType7261E8(Object0070B728Part44* event) override { return dynamic_cast<TalkEvent*>(event) != nullptr; }
    bool isActorType725EF8(Object0070B728Part44* event) override { return dynamic_cast<ItemGotEvent*>(event) != nullptr; }
    int32_t call584B94(Object0070B728* events, uint32_t id) override { return events->flag(id); }
    void call4CDF40(Object0070B728* events, uint32_t id, uint32_t on) override { events->setFlag(id, on != 0); }

    // The camera, and what the picture goes over by.
    PlayCamera* object708998() override { return &there(PlayCamera::sInstance, 0x00708998); }
    PlacedLook cameraRow(uint32_t row) override { return gameTables().stairLooks[row - 0x23]; }
    void call120FBC(CameraView* view, ViewHandle* handle, const float* place, const PlacedLook* look, uint32_t frames, uint32_t mode,
                    const float* limits) override {
        view->lookTo(handle->id, place, *look, int32_t(frames), int32_t(mode), limits);
    }
    void call2E1B70(ViewHandle* handle) override { handle->letGo(); }
    FaderSet* object712450() override { return FaderSet::sInstance; }
    int32_t call520A8C(FaderSet* set) override { return FaderSet::covered(set); }
    int32_t call520B48(FaderSet* set) override { return FaderSet::busy(set); }
    void entryCall10(sead::TaskBase* fader, uint32_t pause) override { fader->pauseCalc(pause != 0); }
    int8_t* byte7128A8() override { return &CaptureFader::sSlitSide; }

    // How the picture is drawn.
    display::RenderSingleton* object70B960() override { return &there(display::RenderSingleton::sInstance, 0x0070B960); }
    void call51E5F8(float* out, const float* way, float share, float upright) override { object70B960()->leanTurn(out, way, share, upright); }
    display::PostEffectHolder* object70BB80() override { return &there(display::PostEffectHolder::sInstance, 0x0070BB80); }
    void call27033C(display::PostEffectHolder* holder, const sead::SafeString& path, const uint8_t* color, int32_t frames) override {
        holder->show(path, color, frames);
    }
    void call270784(display::PostEffectHolder* holder, int32_t frames) override { holder->hide(frames); }
    void call270878(display::PostEffectHolder* holder, int32_t atOnce) override { holder->fadeIn(atOnce != 0); }
    void call270954(display::PostEffectHolder* holder) override { holder->fadeOut(); }
    void call1696F8(display::ModelAnimator* animator, const display::AnimatorRequest& request) override { animator->play(request); }
    void call271D94() override { there(display::AssetSingleton::sInstance, 0x00271D94).changePostEffect(); }
    display::BchResource* call504D48(const display::RenderMgr::LoadArg& arg) override {
        return static_cast<display::BchResource*>(display::RenderMgr::load(display::RenderMgr::sInstance, arg));
    }

    // The sounds and the music.
    sound::SoundSystem* object711F50() override { return sound::SoundSystem::sInstance; }
    int32_t call587F74(sound::SoundSystem* system, const sead::SafeString& name, int32_t) override {
        return sound::SoundSystem::startChecked(system, name, nullptr);
    }
    void call4E9BEC(sound::SoundSystem* system, const sead::SafeString& name, int32_t) override {
        sound::SoundSystem::startOnPlayer(system, name, nullptr);
    }
    void call4EA104(sound::SoundSystem* system, const sead::SafeString& name, int32_t) override {
        sound::SoundSystem::playAtLink(system, name, nullptr);
    }
    void call4EB178(sound::SoundSystem* system) override { sound::SoundSystem::allowSounds(system); }
    void call297298(sound::SoundSystem* system, int32_t how) override { there(system, 0x00297298).stopMusic(how); }
    void call150A84(Actor006F64F4* actor, SoundArgs688F58* sound, int32_t) override { there(actor, 0x00150A84).playSound(sead::SafeString(sound->name.cstr()), nullptr); }
    void call150A84Name(Actor006F64F4* actor, const sead::SafeString& name, int32_t) override { there(actor, 0x00150A84).playSound(name, nullptr); }
    void call14E500(Actor006F64F4* actor, const sead::SafeString& name, int32_t) override { there(actor, 0x0014E500).playFollowingSound(name, nullptr); }
    void call2DF0B0(sound::SoundSystem* system, const sead::SafeString& name, int32_t frames) override {
        sound::SoundSystem::stopPoolNamed(system, name, frames);
    }
    void call587B50(sound::SoundSystem* system, const sead::SafeString& name, int32_t) override {
        sound::SoundSystem::holdNamed(system, name, nullptr);
    }
    int32_t call540304(sound::SoundSystem* system) override { return sound::SoundSystem::musicUnheld(system); }
    int32_t call58843C(sound::SoundSystem* system, const Room* room) override { return there(system, 0x0058843C).darkFieldRoom(*room); }
    void call4EC4FC(sound::SoundSystem* system, int32_t frames, int32_t flag) override { there(system, 0x004EC4FC).playRoomMusic(frames, flag); }
    void call4102BC(int32_t a, int32_t b) override { sound::soundLibrary().writeGlobalVariable(a, b); }

    void call377220(LeapProbe* probe, uint32_t number, float radius, int32_t edgesOnly, int32_t notWalls) override { probe->begin(number, radius, edgesOnly != 0, notWalls != 0); }
    int32_t call5465D0(StateAction* action, LeapProbe* probe, uint32_t* angle, float length, float down) override { return leapMeets(*action, *probe, *angle, length, down); }
    void call4EB5E8(sound::SoundSystem* system) override { sound::landing(there(system, 0x004EB5F0)); }

    void call1E8A70(CameraView* view) override { view->turnFlat(); }
    void call4EA118(sound::SoundSystem* system) override { there(there(system, 0x004EA118).pool38, 0x0029753C).allowStarts(); }
    void call2DEFCC(sound::SoundSystem* system) override { there(there(system, 0x002DEFCC).pool3C, 0x002DEFE4).stopForScroll(0x1E); }
    void call28D700(LinkModel::Motion* motion, float at, float rate) override { motion->setFrame(at, rate); }
    void call519D38(Object007142C8* object) override {
        if (object->playScreen)
            object->playScreen->gaugeFails();
    }
    void call4EB418(sound::SoundSystem* system, Actor006F64F4* by, int32_t speaks) override { sound::thrown(there(system, 0x004EB424), by, speaks != 0); }
    int32_t call53F958(StateMachine* machine) override { return machine->shieldMayFollow(); }
    void call4EAF8C(sound::SoundSystem* system, const sead::SafeString& name, int32_t) override { sound::speak(there(system, 0x004EAFE0), name, nullptr); }
    void call2D56A8(StateAction* action, float scale) override { walkAiming(*action, scale); }
    void playSwordPutIn(sound::SoundSystem* system) override { sound::swordPutAway(there(system, 0x004EBA34)); }
    int32_t call2FDB08(void* event, int32_t) override {   // the event of a way in
        Object0070B728* const events = Object0070B728::sInstance;
        return events && events->ask(static_cast<WayInEvent*>(event));
    }
    void call2D3110(FlatLink* flat, int32_t on) override { there(flat, 0x002D3118).setListed(on != 0); }
    void call1E4090(Actor00726954* door, int32_t animation) override { door->play(animation); }
    void call3249B4(Actor00726954* door) override { door->stopAsking(); }
    void call2706E0(display::PostEffectHolder* holder, int32_t frames) override { holder->showWaiting(frames); }
    void call568068(const display::BchAnimation& animation, display::BchBonePose* out, int32_t track, float frame) override {
        display::h3dPlayTrack(*animation.h3d, animation.record, uint32_t(track), *out, frame);
    }
    void call296098(sound::MusicMachine2* machine) override { there(machine, 0x00296098).stopMachines(0x10000, -1, 0, 0); }
    void call2964B8(sound::MusicMachine2* machine, uint32_t frames) override { there(machine, 0x002964B8).warp(int32_t(frames)); }

    // Not ported.
    uint32_t call4D80EC(float*, const float*, uint32_t) override { notPorted(0x004D80EC); }
    int32_t call53F2D4(StateMachine*, const float*, const float*, uint32_t) override { notPorted(0x0053F2D4); }
    int32_t call52E7D8(Player*, int32_t) override { notPorted(0x0052E7D8); }
    void call29218C(StateMachine*, int32_t, uint32_t, int32_t, int32_t) override { notPorted(0x0029218C); }
    int32_t call1DD3A0(Player*) override { notPorted(0x001DD3A0); }
    int32_t call52E2B8(Player*) override { notPorted(0x0052E2B8); }
    void call18B874(float*, const float*, uint32_t, int32_t, uint32_t) override { notPorted(0x0018B874); }
    void call4E2880(EffectSlot*, uint32_t, int32_t, int32_t, int32_t, float) override { notPorted(0x004E2880); }
    void call147DBC(Actor00725B28*) override { notPorted(0x00147DBC); }
    void call148354(Actor00725B28*) override { notPorted(0x00148354); }
    void call510288(Actor007279C4*) override { notPorted(0x00510288); }
    void call510388(Actor007279C4*) override { notPorted(0x00510388); }
    uint32_t call148724(int32_t, float*, uint32_t, uint32_t, int32_t) override { notPorted(0x00148724); }
    int32_t refindActor(PlayerPartBase*) override { notPorted(0x00556068); }
    void actorPlace20(PlayerPartBase*, float*) override { notPorted(0x00556068); }   // only once that has said yes
    void call1E6778(PlayerRail*, Player*, uint8_t, int8_t, int32_t, float) override { notPorted(0x001E6778); }
    int32_t call1E5FC4(PlayerRail*, float*, uint32_t*, int32_t, int32_t, float) override { notPorted(0x001E5FC4); }
    int32_t call5416A0(Actor*) override { notPorted(0x005416A0); }
    PointTriples* call2C1658(display::ModelInstance2*) override { notPorted(0x002C1658); }

private:
    template <class T>
    static bool is(Actor* actor) { return dynamic_cast<T*>(actor) != nullptr; }
};

}  // namespace player
}  // namespace albw

#endif
