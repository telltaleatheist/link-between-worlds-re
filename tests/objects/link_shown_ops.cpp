// Our side of link_shown_read.py's operation, run from startup_cli.cpp.
#include "link_shown_ops.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <set>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "course_ops.h"
#include "game/actor/actor_shadow.h"
#include "game/app/engine_singleton.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/shadow_shapes.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "link_body_ops.h"
#include "link_made_ops.h"
#include "made_player.h"

namespace objtest {

namespace {

using namespace albw::player;
using namespace albw::display;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

std::string gAsked;
Bare<PostEffectHolder> gHolder;
Bare<PostEffectFilter> gFilters[3];

Player& him() { return *linkMade(); }
// Him as a painting, or one with nothing when he has none.
FlatLink& flat() {
    static FlatLink none;
    FlatLink* const has = him().m604 ? him().m604->m28 : nullptr;
    return has ? *has : none;
}
uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }
void ask(const std::string& what) { gAsked += (gAsked.empty() ? "" : " ") + what; }

std::string shown(const ModelInstance* i) { return i ? hx(i->bits.filled) : "-"; }
const Shadow* shadowOf(const Player& p) { return p.m60C ? p.m60C->shadow : nullptr; }

std::string now() {
    const Player& p = him();
    const Shadow* const s = shadowOf(p);
    return "@" + shown(p.model->instance) + shown(p.model->second) + shown(flat().painting) + (s ? hx(s->shown) : "-") + hx(p.model->mC8) +
           hx(p.model->instance ? p.model->instance->flags >> 30 & 1 : 0);
}

// The game's own answers, each noted first.
class NotedHost final : public EffectSlotHost {
public:
    EffectSlotHost& game = gameSlotHost();
    const albw::LinkModels* linkModels() override { return game.linkModels(); }
    void initCreateArg(ModelInstanceArg* arg, BchModel* model) override { game.initCreateArg(arg, model); }
    ModelInstance* createInstance(ModelInstanceArg* arg) override { return game.createInstance(arg); }
    const uint32_t* stateWord(ModelInstance* set, int32_t m, int32_t w) override { return game.stateWord(set, m, w); }
    void setStateWord(ModelInstance* set, int32_t m, int32_t a, const void* b) override { game.setStateWord(set, m, a, b); }
    void setShown(ModelInstance* set, int32_t v, int32_t b) override {
        ask("s" + hx(instance3(set)) + "=" + hx(uint32_t(v)) + now());
        game.setShown(set, v, b);
    }
    void placeJoints(ModelInstance* set) override {
        ask("p" + hx(instance3(set)));
        game.placeJoints(set);
    }
    int32_t joint(ModelInstance* set, const SafeName& name) override { return game.joint(set, name); }
    int32_t meshNamed(ModelInstance* set, const SafeName& name) override { return game.meshNamed(set, name); }
    const Mtx34* jointMatrix80(albw::LinkModel* m) override { return ask("j53ecf8"), game.jointMatrix80(m); }
    const Mtx34* jointMatrix88(albw::LinkModel* m) override { return ask("j53ecb4"), game.jointMatrix88(m); }
    const Mtx34* jointMatrix90(albw::LinkModel* m) override { return ask("j53ed3c"), game.jointMatrix90(m); }
    const Mtx34* jointMatrix94(albw::LinkModel* m) override { return ask("j53ed74"), game.jointMatrix94(m); }
    const Mtx34* jointMatrix9C(albw::LinkModel* m) override { return ask("j53ed14"), game.jointMatrix9C(m); }
    const Mtx34* jointMatrixA0(albw::LinkModel* m) override { return ask("j53ed58"), game.jointMatrixA0(m); }
    int32_t stateLevel(PlayerItems* items) override { return game.stateLevel(items); }
    const albw::ActorProfile* actorProfile(uint32_t id) override { return game.actorProfile(id); }
    uint32_t playerProfileId() override { return game.playerProfileId(); }
    void* allocate(uint32_t size) override { return game.allocate(size); }
    ModelAnimator* makeAnimator(void* memory, int32_t count, const SafeName& name, int32_t plays) override { return game.makeAnimator(memory, count, name, plays); }
    void setAnimation(ModelAnimator* a, int32_t i, BchAnimation* animation) override { game.setAnimation(a, i, animation); }
    void setJoints(ModelAnimator* a, int32_t i, const SafeName& name, const BchResource* file) override { game.setJoints(a, i, name, file); }
    void setMaterials(ModelAnimator* a, int32_t i, const SafeName& name, const BchResource* file) override { game.setMaterials(a, i, name, file); }
    void setUpAnimator(ModelAnimator* a, int32_t tracks, int32_t frames, ModelInstance* set) override { game.setUpAnimator(a, tracks, frames, set); }
    AnimatorRequest makeRequest(int32_t number, int32_t frames, uint8_t keep) override { return game.makeRequest(number, frames, keep); }
    void playAgain(ModelAnimator* a, const AnimatorRequest& request) override { game.playAgain(a, request); }
    void ask(ModelAnimator* a, const AnimatorRequest& request) override { game.ask(a, request); }
    void call4CEA18(ModelInstance* set, int32_t a, int32_t b) override { game.call4CEA18(set, a, b); }
    void restJoints(BchModel* model, BchSkeleton* skeleton) override { game.restJoints(model, skeleton); }
    void drawList2(ModelInstance* set, int32_t on, int32_t index) override { game.drawList2(set, on, index); }
    uint32_t inputRandomU32() override { return game.inputRandomU32(); }
    void* inputPart340() override { return game.inputPart340(); }
    void stepAnimator(ModelAnimator* a) override {
        ask("n" + hx(a3(a)));
        game.stepAnimator(a);
    }
    void applyAnimator(ModelAnimator* a, ModelInstance* set, int32_t always) override {
        ask("w" + hx(a3(a)));
        game.applyAnimator(a, set, always);
    }
    const albw::SinCosTable& sinCos() override { return game.sinCos(); }

private:
    static void ask(const std::string& what) { objtest::ask(what); }
};
NotedHost& host() {
    static NotedHost noted;
    return noted;
}

// The kinds of action that are not ported, made without a word; what one does before he is drawn is noted.
struct Posed : QuietActions {
    void posed(uint32_t) override { ask("a" + now()); }
};

std::string seen() {
    const Player& p = him();
    const albw::LinkModel& m = *p.model;
    std::string out = shown(m.instance) + shown(m.second) + shown(flat().painting);
    for (const FlatLink::Body& body : flat().bodies)
        out += shown(body.instance);
    out += " ";
    for (const EffectSlot* const s : p.m630)
        out += s ? shown(s->set) : "-";
    if (m.instance) {
        out += " ";
        for (uint32_t i = 0; i < (m.instance->bits.count + 7) / 8; ++i)
            out += hx(m.instance->bits.bits[i]) + ",";
    }
    const Holder2C3034* const views = Holder2C3034::sInstance;
    out += " " + hx(m.view && m.view->node.list ? 1 : 0) + (views ? "," + hx(uint32_t(views->list.count)) : "");
    out += " " + hx(m.mC9) + "," + hx(p.m614 ? p.m614->mBC[4] : 0);
    if (const Shadow* const s = shadowOf(p))
        out += " " + hx(s->shown) + "," + hx(s->moved) + "," + words(s->position, 3) + "," + words(s->scale, 3);
    if (const EffectSlot* const lamp = p.m630[(0x65C - 0x630) / 4])
        out += " " + hx(static_cast<const EffectSlotLamp*>(lamp)->joint94);
    for (const auto& kept : gFilters) {
        const PostEffectFilter& f = kept.get();
        out += " " + hx(uint32_t(f.m10)) + "," + hx(f.m18) + "," + hx(f.m1C) + "," + words(&f.m20, 1) + "," + hx(f.m34) + "," + hx(f.m35);
    }
    return out;
}

template <class F>
std::string asked(F what) {
    gAsked.clear();
    what();
    return std::exchange(gAsked, {});
}

void hide() {
    Player& p = him();
    p.model->setShown(0);
    p.m604->showPainting(0);
    for (EffectSlot* const s : p.m630)
        if (s)
            s->show(gameSlotHost(), 0);
}

void give(const std::string& name, uint32_t v) {
    Player& p = him();
    StateMachine& m = *p.m614;
    if (name[0] == 'i' && name != "item") {
        p.part40C.m28[std::stoul(name.substr(1), nullptr, 16)] = int32_t(v);
        return;
    }
    const std::pair<const char*, uint8_t*> bytes[] = {
        {"there", &p.m6BC}, {"m7f", &m.m7F}, {"m80", &m.m80}, {"item", &m.m84}, {"glasses", &m.mBC[4]}, {"c3", &m.mBC[7]}, {"c5", &m.mBC[9]}, {"c6", &m.mBC[10]},
        {"c8", &p.model->mC8}, {"c9", &p.model->mC9}, {"eaten0", &static_cast<EffectSlotJoint*>(p.slotAt(0x670))->eaten},
        {"eaten1", &static_cast<EffectSlotJoint*>(p.slotAt(0x674))->eaten}, {"lamp", &static_cast<EffectSlotLamp*>(p.slotAt(0x65C))->joint94}};
    for (const auto& [n, at] : bytes)
        if (name == n) {
            *at = uint8_t(v);
            return;
        }
    const std::pair<const char*, float*> floats[] = {
        {"wall", &p.m5AC.m04}, {"size", &p.m6D0}, {"high", &p.m724}, {"x", &p.m3D0[0]}, {"y", &p.m3D0[1]}, {"z", &p.m3D0[2]}, {"lift", &m.mAC}, {"share", &m.mB4},
        {"nx", &p.m604->ground.normal[0]}, {"ny", &p.m604->ground.normal[1]}, {"nz", &p.m604->ground.normal[2]}, {"ox", &p.m60C->offset[0]}, {"oy", &p.m60C->offset[1]},
        {"oz", &p.m60C->offset[2]}, {"sx", &p.m60C->scale[0]}};
    for (const auto& [n, at] : floats)
        if (name == n) {
            *at = toFloat(v);
            return;
        }
    const std::pair<const char*, uint32_t*> numbers[] = {{"held", &p.m620}, {"looks", &p.m71C}, {"angle", &p.m3E8}, {"frames", &m.frames}};
    for (const auto& [n, at] : numbers)
        if (name == n) {
            *at = v;
            return;
        }
    if (name == "state") m.current = int16_t(v);
    else if (name == "motion") p.model->upper.number = int16_t(v);
    else if (name == "b0" || name == "b1" || name == "b2") p.m694[name[1] - '0'].m05 = int8_t(v);
    else std::abort();
}

void gone(const std::string& what, uint32_t k) {
    Player& p = him();
    if (what == "place") albw::Object00709DF8::sInstance = nullptr;
    else if (what == "engine") albw::EngineSingleton::sInstance = nullptr;
    else if (what == "events") albw::Object0070B728::sInstance = nullptr;
    else if (what == "holder") PostEffectHolder::sInstance = nullptr;
    else if (what == "filter") gHolder->filter = nullptr;
    else if (what == "views") Holder2C3034::sInstance = nullptr;
    else if (what == "shapes") ShadowShapes::sInstance = nullptr;
    else if (what == "model") p.model = nullptr;
    else if (what == "stands") p.m604 = nullptr;
    else if (what == "shadow") p.m60C = nullptr;
    else if (what == "machine") p.m614 = nullptr;
    else if (what == "flat") p.m604->m28 = nullptr;
    else if (what == "painting") flat().painting = nullptr;
    else if (what == "instance") p.model->instance = nullptr;
    else if (what == "second") p.model->second = nullptr;
    else if (what == "view") p.model->view = nullptr;
    else if (what == "shape") p.m60C->shadow = nullptr;
    else if (what == "action") p.m614->slot = nullptr;
    else if (what == "owner") p.m614->player = nullptr;
    else if (what == "slot") p.m630[k] = nullptr;
    else if (what == "set") p.m630[k]->set = nullptr;
    else if (what == "skeleton") p.model->instance->skeleton = nullptr;
    else std::abort();
}

// An instance of his, or of a thing's: the lamp's asks the lamp as its joints are placed.
std::string thing(const ModelInstance* i) {
    const auto* const lamp = static_cast<const EffectSlotLamp*>(him().slotAt(0x65C));
    return instanceText(*him().model, i, lamp ? &lamp->callback : nullptr, a3(lamp) + 0x1C);
}

// His things' instances and animators, by where they are.
std::string things() {
    const Player& p = him();
    std::set<std::pair<uint32_t, const ModelInstance*>> sets;
    std::set<std::pair<uint32_t, const ModelAnimator*>> animators;
    const auto set = [&](const ModelInstance* i) {
        if (i)
            sets.insert({instance3(i), i});
    };
    const auto animator = [&](const ModelAnimator* a) { animators.insert({a3(a), a}); };
    for (const EffectSlot* const s : p.m630) {
        if (!s)
            continue;
        set(s->set);
        if (const auto* const four = dynamic_cast<const EffectSlot6E6CF0*>(s))
            std::for_each(four->sets, four->sets + 4, set);
        else if (const auto* const two = dynamic_cast<const EffectSlot6E7FE8*>(s))
            std::for_each(two->sets, two->sets + 4, set);
        else if (const auto* const a = dynamic_cast<const EffectSlot6E893C*>(s))
            animator(a->anim);
        else if (const auto* const b = dynamic_cast<const EffectSlot6E9904*>(s))
            animator(b->anim);
        else if (const auto* const c = dynamic_cast<const EffectSlotBottle*>(s))
            animator(c->anim);
        else if (const auto* const l = dynamic_cast<const EffectSlotLamp*>(s))
            animator(l->anim);
    }
    std::string out;
    for (const auto& [at, i] : sets)
        out += ";" + thing(i);
    for (const auto& [at, a] : animators)
        out += ";" + animatorText(a);
    return out;
}

}  // namespace

bool linkShownOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lh")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    Player& p = him();
    answer = "-";
    if (verb == "on") {
        for (FlatLink::Body& body : flat().bodies) {
            ModelInstanceArg arg(p.model->second->model);
            body.instance = createModelInstance(arg);
        }
        for (EffectSlot* const s : p.m630)
            s->create(gameSlotHost());
        PostEffectHolder& h = gHolder.clear();
        h.filter = &gFilters[0].clear();
        h.m14 = &gFilters[1].clear();
        h.m18 = &gFilters[2].clear();
        PostEffectHolder::sInstance = &h;
        static Posed posed;
        g_standInLog = &posed;
    } else if (verb == "give") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            give(w[i], x(i + 1));
    } else if (verb == "bodies") {
        for (uint32_t i = 0; i < 4; ++i)
            if (!(x(0) >> i & 1))
                flat().bodies[i].instance = nullptr;
    } else if (verb == "filter") {
        PostEffectFilter& f = gFilters[x(0)].get();
        f.m34 = 0;
        f.m35 = uint8_t(x(1));
        f.m18 = x(2);
        f.m1C = x(3);
        f.m10 = int32_t(x(4));
        for (uint32_t i = 0; i < 4; ++i)
            f.color[i] = uint8_t(x(5) >> 8 * i);
    } else if (verb == "holder") {
        gHolder->m5C = uint8_t(x(0));
        gHolder->m14 = x(1) ? &gFilters[1].get() : nullptr;
        gHolder->m18 = x(2) ? &gFilters[2].get() : nullptr;
        gHolder->m1C = x(3) ? &gFilters[1].get() : nullptr;
    } else if (verb == "world") {
        albw::Object00709DF8::sInstance->room.kind = int8_t(x(0));
        albw::Object00709DF8::sInstance->room.number = int32_t(x(1));
    } else if (verb == "engine") {
        albw::EngineSingleton::sInstance->m25 = uint8_t(x(0));
    } else if (verb == "flag") {
        albw::Object0070B728::sInstance->setFlag(0xFA, x(0) != 0);
    } else if (verb == "event") {
        auto* const events = albw::Object0070B728::sInstance;
        events->m44 = x(0) ? reinterpret_cast<albw::Object0070B728Part44*>(events) : nullptr;   // asked for null alone
    } else if (verb == "action") {
        p.m614->buildAction(uint8_t(x(0)));
        if (auto* const a = std::get_if<StandInAction<23>>(p.m614->slot))
            a->m168 = x(1);
    } else if (verb == "place") {
        p.m630[x(0)] = p.m630[x(1)];
    } else if (verb == "gone") {
        gone(w.at(0), w.size() > 1 ? x(1) : 0);
    } else if (verb == "ready" || verb == "step") {
        const std::string log = asked([&] { p.ready(host()); });
        answer = log + ";" + seen();
        if (verb == "step")
            return true;
        const albw::LinkModel& m = *p.model;
        answer += ";" + instanceText(m, m.instance) + ";" + instanceText(m, m.second);
        for (const ModelAnimator* const a : m.parts)
            answer += ";" + animatorText(a);
        answer += ";" + animatorText(m.upper.animator) + ";" + animatorText(m.lower.animator) + things();
        answer += ";" + instanceText(m, flat().painting);
        for (const FlatLink::Body& body : flat().bodies)
            answer += ";" + instanceText(m, body.instance);
        linkMadeState(blocks, heaps);
    } else if (verb == "seen") {
        hide();
        const std::string log = asked([&] { p.show(host()); });
        answer = log + ";" + seen();
        if (p.slotAt(0x65C)) {
            const auto& lamp = *static_cast<const EffectSlotLamp*>(p.slotAt(0x65C));
            answer += ";" + thing(lamp.set) + ";" + animatorText(lamp.anim);
        }
    } else if (verb == "each") {
        answer.clear();
        const std::function<void(size_t)> go = [&](size_t i) {
            if (i == w.size()) {
                hide();
                p.show();
                answer += (answer.empty() ? "" : "/") + seen();
                return;
            }
            for (uint32_t v = x(i + 1); v <= x(i + 2); ++v) {
                give(w[i], v);
                go(i + 3);
            }
        };
        go(0);
    } else if (verb == "second") {
        p.showSecond(int32_t(x(0)));
        answer = seen();
    } else if (verb == "fade") {
        PostEffectHolder::sInstance->fadeIn(x(0) != 0);
        answer = seen();
    } else if (verb == "slope") {
        const float up[3] = {toFloat(x(0)), toFloat(x(1)), toFloat(x(2))};
        answer = hx(albw::slopeOf(up));
    } else if (verb == "flags") {
        const ModelInstance& i = *p.model->instance;
        for (uint32_t k = 0; k < i.states->count; ++k)
            i.states->states[k].flags = uint16_t(x(0));
    } else if (verb == "mesh") {
        ModelInstance& i = x(0) ? *p.model->second : *p.model->instance;
        i.showMesh(x(1) != 0, int32_t(x(2)));
        answer = anim_ops::model(i);
    } else if (verb == "shadow") {
        p.m60C->setShown(int32_t(x(0)));
        answer = hx(uint32_t(p.m60C->isShown())) + shadowPlace(p.m60C->shadow);
    } else if (verb == "list") {
        p.m60C->setKind(int32_t(x(0)));
    } else if (verb == "is") {
        const StateMachine& m = *p.m614;
        const std::string& what = w.at(0);
        answer = hx(what == "kind"        ? m.stateKind()
                    : what == "blinks"    ? m.blinksOut()
                    : what == "boomerang" ? m.boomerangInHand()
                    : what == "flippers"  ? m.flippersOn()
                                          : m.bellInHand());
    } else if (verb == "under") {
        float out[3];
        p.m614->shadowPlace(gameSlotHost(), out);
        answer = words(out, 3);
    } else if (verb == "joints") {
        EffectSlotHost& h = gameSlotHost();
        answer.clear();
        for (const Mtx34* const m : {h.jointMatrix80(p.model), h.jointMatrix88(p.model), h.jointMatrix90(p.model), h.jointMatrix94(p.model), h.jointMatrix9C(p.model),
                                     h.jointMatrixA0(p.model)})
            answer += (answer.empty() ? "" : ";") + words(m->m, 12);
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
