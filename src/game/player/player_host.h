// What the game gives Link's state machine for what it calls (player.h's gameHost). Joined: its buttons, what makes the machine and
// its events, what moves his model, the event of a way in, and a line through the world. Every other call stops, at the function's
// address when that is not ported, and else as one that is there and not joined (docs/link.md, "How he is made in our code").
#ifndef ALBW_GAME_PLAYER_PLAYER_HOST_H
#define ALBW_GAME_PLAYER_PLAYER_HOST_H

#include <new>

#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/common/angle_leaves.h"
#include "game/common/float_leaves.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/stage_lookups.h"
#include "game/common/way_in_event.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/player/link_walk.h"
#include "game/player/effect_slots.h"
#include "game/player/player.h"
#include "game/player/player_buttons.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "game/player/state_machine_events.h"
#include "game/sead/heap.h"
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
    void call4EBC10(void*, SoundArgs688F58* args) override {   // his only caller gives the sound system
        sound::namedByGround(there(sound::SoundSystem::sInstance, 0x004EBC1C), args->name);
    }
    int32_t call581D60() override { return Object0070C8E0::roomNumber(Object0070C8E0::sInstance); }
    int32_t call52E454(Player* player, const float at[3], float reach, int32_t more) override {
        return gPlayerParts.nothingUnder(*player, at, reach, more);
    }
    int32_t call54CB00(PlayerPart5FC* part, uint32_t* way, uint32_t fallback, Player* player) override {
        return bit1PressedWay(part, way, fallback, player);
    }
    uint32_t call4A9640(void* world, CollisionQuery& query, uint32_t mask) override { return CollisionMgr::queryRooms(static_cast<CollisionMgr*>(world), query, mask); }
    FoundActor* actorAt(const void*) override { notJoined(0x00706E20); }
    const void* nextEntry(const void*) override { notJoined(0x00706E20); }
    bool isActorType725F18(FoundActor*) override { notJoined(0x00725F18); }

    // What a scene asks (player_scene.cpp).
    void call1DC844(Player* player, int32_t hide) override { player->hideForScene(gameSlotHost(), hide != 0); }
    void call1DE2B0(Player* player, int32_t on) override { player->setLit(on != 0); }
    void call1DE330(Player* player, int32_t word) override { player->plainColor(gameSlotHost(), word); }
    float call53EE20(LinkModel::Motion* channel) override { return rateOf(*channel); }
    void call4EB178(SoundObject711F50*) override { sound::SoundSystem::allowSounds(sound::SoundSystem::sInstance); }
    void call297298(SoundObject711F50*, int32_t how) override { there(sound::SoundSystem::sInstance, 0x00297298).stopMusic(how); }
    bool call581B9C() override { return hasRails(Object0070C8E0::sInstance); }
    const StageRails& call582250() override { return railsOf(Object0070C8E0::sInstance); }

    int32_t call587F74(void*, const sead::SafeString& name, int32_t) override {   // his only callers give the sound system and no record
        return sound::SoundSystem::startChecked(sound::SoundSystem::sInstance, name, nullptr);
    }

    // Not joined.
    void call19C330(FoundActor*) override { notJoined(0x0019C330); }
    void actorCall4C(FoundActor*) override { notJoined(0x00706E20); }
    bool isActorType72688C(FoundActor*) override { notJoined(0x0072688C); }
    bool isActorType725FB8(FoundActor*) override { notJoined(0x00725FB8); }
    bool isActorType725E88(FoundActor*) override { notJoined(0x00725E88); }
    FoundActor*actorById(uint32_t) override { notJoined(0x0052FBA0); }
    bool isRateActor(FoundActor*) override { notJoined(0x007260D0); }
    float actorRate(FoundActor*) override { notJoined(0x00706E20); }
    Object70B728*object70B728() override { notJoined(0x0070B728); }
    Object70C8E0*object70C8E0() override { notJoined(0x0070C8E0); }
    Object708998*object708998() override { notJoined(0x00708998); }
    int32_t call52E8A0(Player*) override { notJoined(0x0052E8A0); }
    int32_t call52EE58(Player*) override { return Player::inRsPlace(); }
    int32_t call584A38(Object70B728*, void*) override { notJoined(0x00584A38); }
    int32_t call552FC0(PlayerPart604*) override { notJoined(0x00552FC0); }
    int32_t call5591A0(void*) override { notJoined(0x005591A0); }
    int32_t call53B3E8(void*, int32_t*, float*) override { notJoined(0x0053B3E8); }
    uint32_t call4D80EC(float*, const float*, uint32_t) override { notPorted(0x004D80EC); }
    uint32_t call68C690(const float*) override { notJoined(0x0068C690); }
    int32_t call53F2D4(StateMachine*, const float*, const float*, uint32_t) override { notPorted(0x0053F2D4); }
    int32_t call52E7D8(Player*, int32_t) override { notPorted(0x0052E7D8); }
    int32_t call1DD48C(Player* player, int32_t quarters, int32_t) override { return player->giveHearts(quarters); }
    void call1E8A70(Object708998Part18*) override { notPorted(0x001E8A70); }
    void call28FE68(void*) override { notJoined(0x0028FE68); }
    void call377308(void*, Player* player, uint32_t& frames, uint32_t flag) override { countDown(player, frames, flag); }
    bool isActorType7261E8(void*) override { notJoined(0x007261E8); }
    bool isActorType725EF8(void*) override { notJoined(0x00725EF8); }
    uint16_t objectD4Half2E(void*) override { notJoined(0x00706E20); }
    ActorListEnds*actorListEnds() override { notJoined(0x00706E20); }
    const void*call5841A8(uint32_t, const void*) override { notJoined(0x005841A8); }
    SoundObject711F50*object711F50() override { notJoined(0x00711F50); }
    void call4EA104(void*, const sead::SafeString& name, int32_t) override {   // his only callers give the sound system and no record
        sound::SoundSystem::playAtLink(sound::SoundSystem::sInstance, name, nullptr);
    }
    void call4EA118(SoundObject711F50*) override { notPorted(0x004EA118); }
    void call2DEFCC(SoundObject711F50*) override { notPorted(0x002DEFCC); }
    int32_t actor6C(FoundActor*) override { notJoined(0x00706E20); }
    bool isActorType725B44(FoundActor*) override { notJoined(0x00725B48); }
    void call341A34(PlayerPart604* p604, float* position, int32_t a, int32_t b) override { p604->keepPlace(position, a != 0, b != 0); }
    Object70FB60*object70FB60() override { notJoined(0x0070FB60); }
    const CameraRow*cameraRow(uint32_t) override { notJoined(0x00708AA0); }
    void call120FBC(Object708998Part18*, StageHandle*, const float*, const CameraRow*, uint32_t, uint32_t, const float*) override { notJoined(0x00120FBC); }
    void call377220(Probe377220*, uint32_t, float, int32_t, int32_t) override { notPorted(0x00377220); }
    int32_t call5465D0(StateAction*, Probe377220*, uint32_t*, float, float) override { notPorted(0x005465D0); }
    float call53EDAC(LinkModel::Motion*) override { notPorted(0x0053EDAC); }
    void call28D700(LinkModel::Motion*, float, float) override { notPorted(0x0028D700); }
    void call29218C(StateMachine*, int32_t, uint32_t, int32_t, int32_t) override { notPorted(0x0029218C); }
    uint32_t call54C998(PlayerPart5FC*, uint32_t) override { notJoined(0x0054C998); }
    uint32_t inputWord(void*) override { notJoined(0x007124F0); }
    PlayerItem*item(Player*, int32_t) override { notJoined(0x001DDAF0); }
    int32_t call1DD3A0(Player*) override { notPorted(0x001DD3A0); }
    int32_t call52E2B8(Player*) override { notPorted(0x0052E2B8); }
    int32_t call537C14(Player*, int32_t) override { notJoined(0x00537C14); }
    Object7142C8*object7142C8() override { notJoined(0x007142C8); }
    void call519D38(void*) override { notPorted(0x00519D38); }
    void call4E9BEC(void*, const sead::SafeString&, int32_t) override { notJoined(0x004E9BEC); }
    void call2DF0B0(void*, const sead::SafeString&, int32_t) override { notJoined(0x002DF0B0); }
    void call4EB418(void*, int32_t, int32_t) override { notPorted(0x004EB418); }
    void call4EB5E8(void*) override { notPorted(0x004EB5E8); }
    void call14E500(void*, const sead::SafeString&, int32_t) override { notPorted(0x0014E500); }
    void call150A84(void*, SoundArgs688F58*, int32_t) override { notJoined(0x00150A84); }
    int32_t call53F958(StateMachine*) override { notPorted(0x0053F958); }
    void call2919DC(StateMachine*) override { notJoined(0x002919DC); }
    uint32_t call588BE4(FoundActor*) override { notJoined(0x00588BE4); }
    bool isActorType725B28(FoundActor*) override { notJoined(0x00725B28); }
    void call1DC3C4(Player* player, const float* v, int32_t mark) override { player->letGo(v, mark); }
    float call53EE30(LinkModel::Motion*) override { notPorted(0x0053EE30); }
    Object70BB18*object70BB18() override { notJoined(0x0070BB18); }
    void*object709D28() override { return CollisionMgr::sInstance; }
    void call4A8F40(void* world, CollisionQuery& query, uint32_t mask) override { CollisionMgr::query(static_cast<CollisionMgr*>(world), query, mask); }
    void sortHits(HitReceiver*) override { notJoined(0x0048C258); }
    int32_t call4A8030(void* mgr, const LineQuery* query, int32_t layers) override {
        return CollisionMgr::line(static_cast<CollisionMgr*>(mgr), *query, uint32_t(layers));
    }
    bool isActorType726A64(FoundActor*) override { notJoined(0x00726A64); }
    bool isActorType726954(FoundActor*) override { notJoined(0x00726954); }
    bool isActorType7260C8(FoundActor*) override { notJoined(0x007260C8); }
    uint32_t actorAction(FoundActor*, uint32_t*) override { notJoined(0x00706E20); }
    int32_t actorCall50(FoundActor*, ActorArg50*) override { notJoined(0x00706E20); }
    int32_t call52E620(Player*, int32_t) override { notJoined(0x0052E620); }
    int32_t call52E83C(Player*) override { notJoined(0x0052E83C); }
    int32_t call588BF0(FoundActor*, int32_t) override { notJoined(0x00588BF0); }
    int32_t call1DCE44(Player*, int32_t, int32_t) override { notJoined(0x001DCE44); }
    void call4EAF8C(void*, const sead::SafeString&, int32_t) override { notPorted(0x004EAF8C); }
    void call2D56A8(StateAction*, float) override { notPorted(0x002D56A8); }
    void call18B874(float*, const float*, uint32_t, int32_t, uint32_t) override { notPorted(0x0018B874); }
    void call4E2880(EffectSlot*, uint32_t, int32_t, int32_t, int32_t, float) override { notPorted(0x004E2880); }
    bool isActorType7279C4(FoundActor*) override { notJoined(0x007279C4); }
    void call147DA0(FoundActor*) override { notJoined(0x00147DA0); }
    void call147DBC(FoundActor*) override { notPorted(0x00147DBC); }
    void call148354(FoundActor*) override { notPorted(0x00148354); }
    void call510288(FoundActor*) override { notPorted(0x00510288); }
    void call510388(FoundActor*) override { notPorted(0x00510388); }
    uint32_t call148724(int32_t, float*, uint32_t, uint32_t, int32_t) override { notPorted(0x00148724); }
    void*actorProfile(uint32_t) override { notJoined(0x0019B04C); }
    FoundActor*spawnActor(ActorSpawn*, int32_t) override { notJoined(0x004C4AF4); }
    void call51E5F8(float*, const float*, float, float) override { notJoined(0x0051E5F8); }
    bool mapFlag(uint32_t, uint32_t) override { notJoined(0x005822A0); }
    void setLookAt(LinkModel*, bool, const float*, float, float) override { notJoined(0x0028C920); }
    int32_t refindActor(FoundActor*) override { notPorted(0x00556068); }
    void actorPlace20(FoundActor*, float*) override { notJoined(0x00706E20); }
    void chaseByRate(float* value, float target, float rate, float minStep, float maxStep) override {
        approach(*value, target, rate, minStep, maxStep);   // 0x0068C794
    }
    void playSwordPutIn(SoundObject711F50*) override { notPorted(0x004EBA34); }
    void call1E6778(PlayerRail*, Player*, uint8_t, int8_t, int32_t, float) override { notPorted(0x001E6778); }
    int32_t call1E5FC4(PlayerRail*, float*, uint32_t*, int32_t, int32_t, float) override { notPorted(0x001E5FC4); }
    void call4CDB2C(Object70B728*, void*) override { notJoined(0x004CDB2C); }
    void call3879AC(void*, const float*) override { notJoined(0x003879AC); }
    void call1DE378(Player* player, const float* at, uint32_t way) override { player->putAt(at, way); }
    void call52138C(FoundActor*, StageQuery*) override { notJoined(0x0052138C); }
    FoundActor*actorByNumber(int32_t, int32_t) override { notJoined(0x0052FBDC); }
    bool isActorType72665C(FoundActor*) override { notJoined(0x0072665C); }
    Object712450*object712450() override { notJoined(0x00712450); }
    int32_t call520A8C(Object712450*) override { notJoined(0x00520A8C); }
    int32_t call520B48(Object712450*) override { notJoined(0x00520B48); }
    void entryCall10(Object712450Entry*, uint32_t) override { notJoined(0x00712450); }
    int32_t call5416A0(void*) override { notPorted(0x005416A0); }
    int32_t call2FDB08(void*, int32_t) override { notPorted(0x002FDB08); }
    void call2D3110(void*, int32_t) override { notPorted(0x002D3110); }
    void call2E1B70(StageHandle*) override { notJoined(0x002E1B70); }
    void call1E4090(FoundActor*, int32_t) override { notPorted(0x001E4090); }
    void call3249B4(FoundActor*) override { notPorted(0x003249B4); }
    void call4A8304(void*, uint32_t) override { notJoined(0x004A8304); }
    void call150A84Name(void*, const sead::SafeString&, int32_t) override { notJoined(0x00150A84); }
    void call1FE4C0(PlayerContacts*) override { notJoined(0x001FE4C0); }
    PointTriples*call2C1658(display::ModelInstance2*) override { notPorted(0x002C1658); }
    Object70BB80*object70BB80() override { notJoined(0x0070BB80); }
    void call27033C(Object70BB80*, const sead::SafeString&, int32_t, int32_t) override { notJoined(0x0027033C); }
    void call270784(Object70BB80*, int32_t) override { notJoined(0x00270784); }
    void call270878(Object70BB80*, int32_t) override { notJoined(0x00270878); }
    void call270954(Object70BB80*) override { notJoined(0x00270954); }
    void call2706E0(Object70BB80*, int32_t) override { notPorted(0x002706E0); }
    void call1696F8(Object70BB80Part1CC*, const BlendList*) override { notJoined(0x001696F8); }
    void call271D94() override { notJoined(0x00271D94); }
    Object70B960*object70B960() override { notJoined(0x0070B960); }
    uint8_t*byte7128A8() override { notJoined(0x007128A8); }
    void call4102BC(int32_t a, int32_t b) override { sound::soundLibrary().writeGlobalVariable(a, b); }
    int32_t call584B94(Object70B728*, uint32_t) override { notJoined(0x00584B94); }
    void call4CDF40(Object70B728*, uint32_t, uint32_t) override { notJoined(0x004CDF40); }
    SlitAnims*call504D48(const display::RenderMgr::LoadArg&) override { notJoined(0x00504D48); }
    void call568068(const SlitAnimData*, SlitAnimSample*, int32_t, float) override { notPorted(0x00568068); }
    int32_t call540304(SoundObject711F50*) override { notJoined(0x00540304); }
    int32_t call58843C(SoundObject711F50*, const Room*) override { notJoined(0x0058843C); }
    void call4EC4FC(SoundObject711F50*, int32_t, int32_t) override { notJoined(0x004EC4FC); }
    void call587B50(void*, const sead::SafeString&, int32_t) override { notJoined(0x00587B50); }
    void call296098(void*) override { notPorted(0x00296098); }
    void call2964B8(void*, uint32_t) override { notPorted(0x002964B8); }
};

}  // namespace player
}  // namespace albw

#endif
