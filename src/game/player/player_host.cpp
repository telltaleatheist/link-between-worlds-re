// What the game gives Link's state machine and his effect slots for what they call (gameHost and gameSlotHost, player.h).
//
// The slots' calls are all but a few the ports themselves. Of the machine's, player_host.h says which are joined
// (docs/link.md, "How he is made in our code").
#include <cstring>
#include <new>

#include "game/actor/actor_profile.h"
#include "game/app/game_input.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/effect_slots.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_model.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

namespace {

class GameSlotHost final : public EffectSlotHost {
public:
    const LinkModels* linkModels() override { return there(Object00711010::sInstance, 0x001DEBEC).models; }
    void initCreateArg(display::ModelInstanceArg* arg, display::BchModel* model) override { *arg = display::ModelInstanceArg(model); }
    display::ModelInstance* createInstance(display::ModelInstanceArg* arg) override { return display::createModelInstance(*arg); }
    const uint32_t* stateWord(display::ModelInstance* set, int32_t material, int32_t word) override { return set->stateWord(material, word); }
    void setStateWord(display::ModelInstance* set, int32_t material, int32_t word, const void* value) override {
        std::memcpy(set->stateWord(material, word), value, 4);
    }
    void setShown(display::ModelInstance* set, int32_t shown, int32_t) override { set->setShown(shown); }
    void placeJoints(display::ModelInstance* set) override { set->placeJoints(); }
    int32_t joint(display::ModelInstance* set, const SafeName& name) override { return int32_t(set->joint(sead::SafeString(name.text))); }
    int32_t meshNamed(display::ModelInstance* set, const SafeName& name) override { return set->meshNamed(sead::SafeString(name.text)); }
    const Mtx34* jointMatrix80(LinkModel* model) override { return matrix(model, &LinkModel::Joints::center, 0x0053ECF8); }
    const Mtx34* jointMatrix88(LinkModel* model) override { return matrix(model, &LinkModel::Joints::head, 0x0053ECB4); }
    const Mtx34* jointMatrix90(LinkModel* model) override { return matrix(model, &LinkModel::Joints::leftHand, 0x0053ED3C); }
    const Mtx34* jointMatrix94(LinkModel* model) override { return matrix(model, &LinkModel::Joints::rightHand, 0x0053ED74); }
    const Mtx34* jointMatrix9C(LinkModel* model) override { return matrix(model, &LinkModel::Joints::leftLeg, 0x0053ED14); }
    const Mtx34* jointMatrixA0(LinkModel* model) override { return matrix(model, &LinkModel::Joints::rightLeg, 0x0053ED58); }
    int32_t stateLevel(PlayerItems* items) override {   // 0x00537B48: how good his item 0 is: 0 to 3 of 2 to 5, else 4
        const int32_t level = items->m28[0];
        return level >= 2 && level <= 5 ? level - 2 : 4;
    }
    const ActorProfile* actorProfile(uint32_t id) override { return albw::actorProfile(id); }
    uint32_t playerProfileId() override { return 32; }
    void* allocate(uint32_t size) override { return sead::allocFromCurrentHeap(size, sizeof(display::ModelAnimator)); }
    display::ModelAnimator* makeAnimator(void* memory, int32_t count, const SafeName&, int32_t plays) override {
        return new (memory) display::ModelAnimator(count, nullptr, plays);
    }
    void setAnimation(display::ModelAnimator* anim, int32_t i, display::BchAnimation* animation) override { anim->set(uint32_t(i), animation); }
    void setJoints(display::ModelAnimator* anim, int32_t i, const SafeName& name, const display::BchResource* file) override {
        display::ModelAnimator::setJoints(anim, uint32_t(i), sead::SafeString(name.text), file);
    }
    void setMaterials(display::ModelAnimator* anim, int32_t i, const SafeName& name, const display::BchResource* file) override {
        display::ModelAnimator::setMaterials(anim, uint32_t(i), sead::SafeString(name.text), file);
    }
    void setUpAnimator(display::ModelAnimator* anim, int32_t tracks, int32_t frames, display::ModelInstance* set) override {
        anim->setUp(tracks, frames, set);
    }
    display::AnimatorRequest makeRequest(int32_t number, int32_t frames, uint8_t keep) override {
        return display::AnimatorRequest(number, frames, keep);
    }
    void playAgain(display::ModelAnimator* anim, const display::AnimatorRequest& request) override { anim->playAgain(request); }
    void ask(display::ModelAnimator* anim, const display::AnimatorRequest& request) override { anim->ask(request); }
    void call4CEA18(display::ModelInstance* set, int32_t shown, int32_t mesh) override { set->showMesh(shown != 0, mesh); }
    void restJoints(display::BchModel* model, display::BchSkeleton* skeleton) override {
        display::h3dRestJoints(*model->h3d, model->model, *skeleton);
    }
    void drawList2(display::ModelInstance* set, int32_t on, int32_t index) override { set->drawList2(on, index); }
    uint32_t inputRandomU32() override { return there(GameInput::sInstance, 0x00111A64).random.getU32(); }
    // The third wrapper's controller. With no input the original keeps the address 0x340, which nothing here asks of.
    void* inputPart340() override {
        GameInput* const input = GameInput::sInstance;
        return input ? &input->wrapper(2)->base : nullptr;
    }
    void stepAnimator(display::ModelAnimator* anim) override { anim->step(); }
    void applyAnimator(display::ModelAnimator* anim, display::ModelInstance* set, int32_t always) override { anim->apply(*set, always); }
    const SinCosTable& sinCos() override { return gameTables().sinCos; }

private:
    static const Mtx34* matrix(LinkModel* model, uint32_t LinkModel::Joints::*joint, uint32_t code) {
        const display::BchSkeleton& skeleton = there(there(there(model, code).instance, code + 8).skeleton, code + 0x10);
        return reinterpret_cast<const Mtx34*>(skeleton.inverses[model->joints.*joint]);
    }
};

}  // namespace

StateMachineHost& gameHost() {
    static GameHost host;
    return gPlayerParts.host ? *gPlayerParts.host : host;
}

EffectSlotHost& gameSlotHost() {
    static GameSlotHost host;
    return host;
}

}  // namespace player
}  // namespace albw
