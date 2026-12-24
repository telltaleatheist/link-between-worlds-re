// The Link harness's native program (docs/link.md, "The harness"): reads a case on stdin, runs it on our code and
// prints what tests/link/link_harness.py prints for the original. Its argument is the player's code.bin, for
// the tables and constants the code reads from it.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <deque>
#include <set>
#include <stdexcept>
#include <new>
#include <utility>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "game/common/game_tables.h"
#include "game/actor/actor_profile.h"
#include "game/common/not_ported.h"
#include "game/effect/effect_links.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_mgr.h"
#include "game/player/flat_link.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "../../src/game/engine/mtx_math.h"
#include "../../src/game/player/effect_slots.h"
#include "../../src/game/player/hit_receiver.h"
#include "../../src/game/player/link_walk.h"
#include "game/collision/collider.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/shape.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/graphics/bch_animation.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/task.h"
#include "../../src/game/player/player_parts.h"
#include "../../src/game/common/object_00709df8.h"
#include "../../src/game/player/state_machine.h"
#include "game/sead/heap.h"
#include "link_world.h"

// The world here has no events, so its listener is never told of one.
void albw::Object00709DF8::eventChanged(albw::Object0070B728Part44*) { albw::notPorted(0x004EF2E4); }

using namespace albw::player;
using link_harness::World;
using namespace albw;

// The world names what reads the next field (src/game/common/read_ahead.cpp), which Link's own code never asks for.
void albw::Object00709DF8::makeArchive(const sead::ResourceLoadArg*) { std::abort(); }

namespace {

std::vector<uint8_t> g_code;
albw::SinCosTable g_sincos;
World* g_world = nullptr;

// A word of the original's read-only data, from code.bin (the segment starts 0x593000 into the file).
uint32_t rodataWord(uint32_t address) {
    uint32_t w = 0;
    const size_t at = 0x593000 + (address - 0x693000);
    if (at + 4 <= g_code.size()) std::memcpy(&w, &g_code[at], 4);
    return w;
}

// ---- Link's effect slots (ALBW-214) ----

// What the slots call, answered from the case: each call prints its tag (the stub names are the harness's, listed
// with their addresses in docs/link.md).
struct ModelStandIn {
    alignas(display::BchModel) uint8_t bytes[sizeof(display::BchModel)];
    void* m08;   // its +0x08, the file's model, which ours has as a place in the file
};
class SlotHost : public EffectSlotHost {
public:
    explicit SlotHost(World& w) : w(w) {}
    World& w;
    using S = std::vector<std::string>;

    const LinkModels* linkModels() override { return static_cast<const LinkModels*>(w.ref("@EffectTable")); }
    static std::string low(const void* p) { return World::hex(uint32_t(uintptr_t(p))); }   // a word of the case's kept in a pointer
    void initCreateArg(display::ModelInstanceArg* arg, display::BchModel* model) override {
        w.tag("initCreateArg", S{low(model)});
        *arg = display::ModelInstanceArg{};
        arg->resourceName = arg->modelName = sead::SafeString(nullptr);
        arg->flags = 0x10;   // the harness's fill, so the slots' or with 1 shows
    }
    display::ModelInstance* createInstance(display::ModelInstanceArg* arg) override {
        w.tag("createEmitterSet", S{World::text(arg->resourceName.cstr()), World::text(arg->modelName.cstr()), w.name(arg->model), low(arg->source),
                                    World::hex(arg->flags), World::hex(arg->type), World::hex(arg->mode), low(arg->heap),
                                    low(arg->workHeap), low(arg->slotHeap), low(arg->slotHeap2), low(arg->skeleton),
                                    low(arg->states), World::hex(arg->ownStates), World::hex(arg->layer)});
        return static_cast<display::ModelInstance*>(w.retPtr("createEmitterSet"));
    }
    const uint32_t* stateWord(display::ModelInstance* set, int32_t material, int32_t word) override {
        w.tag("emitterWord", S{w.name(set), World::hex(uint32_t(material)), World::hex(uint32_t(word))});
        return static_cast<const uint32_t*>(w.retPtr("emitterWord"));
    }
    void setStateWord(display::ModelInstance* set, int32_t material, int32_t a, const void* b) override {
        w.tag("setEmitterValue", S{w.name(set), World::hex(uint32_t(material)), World::hex(uint32_t(a)), w.name(b)});
    }
    void setShown(display::ModelInstance* set, int32_t a, int32_t b) override {
        w.tag("fadeEmitterSet", S{w.name(set), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    // Placing the set's joints asks its callback, which moves the lamp's: the case's `move` positions stand in for it,
    // one each time the set has a callback.
    void placeJoints(display::ModelInstance* set) override {
        w.tag("updateEmitterSet", S{w.name(set)});
        if (set->m16C && !moves.empty()) {
            for (int k = 0; k < 3; ++k) static_cast<LampJointCall*>(set->m16C)->owner->pos[k] = moves.front()[k];
            moves.pop_front();
        }
    }
    int32_t joint(display::ModelInstance* set, const SafeName& name) override {
        w.tag("emitterIndex", S{w.name(set), World::text(name.text)});
        return int32_t(w.retWord("emitterIndex"));
    }
    int32_t meshNamed(display::ModelInstance* set, const SafeName& name) override {
        w.tag("emitterByName", S{w.name(set), World::text(name.text)});
        return int32_t(w.retWord("emitterByName"));
    }
    const Mtx34* matrix(const char* stub, LinkModel* model) {
        w.tag(stub, S{w.name(model)});
        return static_cast<const Mtx34*>(w.retPtr(stub));
    }
    const Mtx34* jointMatrix80(LinkModel* model) override { return matrix("jointMatrix80", model); }
    const Mtx34* jointMatrix88(LinkModel* model) override { return matrix("jointMatrix88", model); }
    const Mtx34* jointMatrix90(LinkModel* model) override { return matrix("jointMatrix90", model); }
    const Mtx34* jointMatrix94(LinkModel* model) override { return matrix("jointMatrix94", model); }
    const Mtx34* jointMatrix9C(LinkModel* model) override { return matrix("jointMatrix9C", model); }
    const Mtx34* jointMatrixA0(LinkModel* model) override { return matrix("jointMatrixA0", model); }
    int32_t stateLevel(PlayerItems* items) override {
        w.tag("stateLevel", S{w.name(items)});
        return int32_t(w.retWord("stateLevel"));
    }
    const ActorProfile* actorProfile(uint32_t id) override {
        w.tag("actorProfile", S{World::hex(id)});
        return static_cast<const ActorProfile*>(w.retPtr("actorProfile"));
    }
    uint32_t playerProfileId() override { return rodataWord(0x006930E0); }
    void* allocate(uint32_t size) override {
        w.tag("allocate", S{World::hex(size)});
        return w.retPtr("allocate");
    }
    display::ModelAnimator* makeAnimator(void* memory, int32_t a, const SafeName& name, int32_t b) override {
        w.tag("makeModelAnim", S{w.name(memory), World::hex(uint32_t(a)), World::text(name.text), World::hex(uint32_t(b))});
        return static_cast<display::ModelAnimator*>(w.retPtr("makeModelAnim"));
    }
    void setJoints(display::ModelAnimator* anim, int32_t a, const SafeName& name, const display::BchResource* file) override {
        w.tag("bindAnim", S{w.name(anim), World::hex(uint32_t(a)), World::text(name.text), low(file)});
    }
    void setMaterials(display::ModelAnimator* anim, int32_t a, const SafeName& name, const display::BchResource* file) override {
        w.tag("bindAnim2", S{w.name(anim), World::hex(uint32_t(a)), World::text(name.text), low(file)});
    }
    void setAnimation(display::ModelAnimator* anim, int32_t a, display::BchAnimation* animation) override {
        w.tag("bindAnimRes", S{w.name(anim), World::hex(uint32_t(a)), low(animation)});
    }
    void setUpAnimator(display::ModelAnimator* anim, int32_t a, int32_t b, display::ModelInstance* set) override {
        w.tag("setAnimRange", S{w.name(anim), World::hex(uint32_t(a)), World::hex(uint32_t(b)), w.name(set)});
    }
    display::AnimatorRequest makeRequest(int32_t a, int32_t b, uint8_t c) override {
        w.tag("makeAnimRate", S{"L", World::hex(uint32_t(a)), World::hex(uint32_t(b)), World::hex(c)});
        display::AnimatorRequest r;
        r.plays[0] = {0, 0.0f, 0.0f, 0.0f, 0.0f, 0};
        r.frames = 0xDEAD;   // the harness's fill, so a slot's clearing it shows
        filled = true;
        return r;
    }
    // +0x04 and +0x08 are the room and the place of its plays, which ours has none of: the original's words by who filled it.
    void playAgain(display::ModelAnimator* anim, const display::AnimatorRequest& r) override {
        const display::AnimatorRequest::Play& p = r.plays[0];
        const std::string words = filled ? "0" : "FFFFFFFF";   // the slit image writes its loop as a word
        w.tag("setAnimRate", S{w.name(anim), "L", World::hex(uint32_t(r.count)), filled ? "0" : World::hex(uint32_t(r.kRoom)), filled ? "0" : "L",
                               World::hex(uint32_t(p.number)), World::hex(albw_f32_bits(p.from)), World::hex(albw_f32_bits(p.rate)),
                               World::hex(albw_f32_bits(p.last)), World::hex(albw_f32_bits(p.m10)), p.loop == -1 || filled ? words : "?",
                               World::hex(uint32_t(r.frames)), World::hex(r.keep)});
        filled = false;
    }
    void ask(display::ModelAnimator* anim, const display::AnimatorRequest& r) override {
        w.tag("setAnimRate2", S{w.name(anim), "L", World::hex(uint32_t(r.frames))});
        filled = false;
    }
    void call4CEA18(display::ModelInstance* set, int32_t a, int32_t b) override {
        w.tag("setSetFlags", S{w.name(set), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    void restJoints(display::BchModel* model, display::BchSkeleton* skeleton) override {
        w.tag("call566750", S{w.name(reinterpret_cast<ModelStandIn*>(model)->m08), w.name(skeleton)});
    }
    void drawList2(display::ModelInstance* set, int32_t a, int32_t b) override {
        w.tag("call4CF864", S{w.name(set), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    // The case's block named Input stands for the game's input singleton.
    uint32_t inputRandomU32() override {
        w.tag("randomU32", S{w.name(field("Input", "random"))});
        return w.retWord("randomU32");
    }
    void* inputPart340() override { return field("Input", "m340"); }
    void* field(const std::string& block, const std::string& name) {
        const link_harness::Block& b = w.block(block);
        for (const link_harness::Field& f : w.types.at(b.type).fields)
            if (f.name == name) return f.at(b.base);
        std::fprintf(stderr, "no field %s of %s\n", name.c_str(), block.c_str());
        std::exit(2);
    }
    void stepAnimator(display::ModelAnimator* anim) override { w.tag("stepAnim", S{w.name(anim)}); }
    void applyAnimator(display::ModelAnimator* anim, display::ModelInstance* set, int32_t a) override {
        w.tag("applyAnim", S{w.name(anim), w.name(set), World::hex(uint32_t(a))});
    }
    const albw::SinCosTable& sinCos() override { return g_sincos; }

    bool filled = false;   // the request in hand is one makeRequest filled
    std::deque<std::array<float, 3>> moves;
};

// The base's fields, then the class's own.
template <class T>
std::vector<link_harness::Field> slotFields(std::vector<link_harness::Field> own) {
    std::vector<link_harness::Field> f = {
        LINK_FIELD(T, "set", 'p', set),  LINK_FIELD(T, "owner", 'p', owner), LINK_FIELD(T, "w0", 'u', words[0]),
        LINK_FIELD(T, "w1", 'u', words[1]), LINK_FIELD(T, "w2", 'u', words[2]), LINK_FIELD(T, "m18", 'b', m18),
    };
    f.insert(f.end(), own.begin(), own.end());
    return f;
}

template <class T>
link_harness::Type slotType(std::vector<link_harness::Field> own) {
    link_harness::Type t;
    t.size = sizeof(T);
    t.fields = slotFields<T>(std::move(own));
    return t;
}

// The joint slots, by the vtable a case names them with.
EffectSlotJoint::Kind jointKind(const std::string& c) {
    using K = EffectSlotJoint::Kind;
    if (c == "6E88C4") return K::Slot634;
    if (c == "6E8914") return K::Slot638;
    if (c == "6E7FC0") return K::Slot63C;
    if (c == "6E495C") return K::Bow;
    if (c == "6E7F98") return K::Hammer;
    if (c == "6E992C") return K::Slot660;
    if (c == "6E58B8") return K::Slot668;
    if (c == "6EA6D8") return K::Slot66C;
    if (c == "6E9DD4") return K::Slot670;
    if (c == "6EAA68") return K::Slot674;
    if (c == "6E88EC") return K::Slot680;
    if (c == "6E6CC8") return K::Slot68C;
    if (c == "6E7F70") return K::Slot690;
    std::fprintf(stderr, "not a joint slot: %s\n", c.c_str());
    std::exit(2);
}

void addSlots(World& w, SlotHost& host) {
    using link_harness::plain;
    using link_harness::raw;
    w.types["Player"] = raw<Player>({LINK_FIELD(Player, "m2CC", 'u', m2CC), LINK_FIELD(Player, "m324", '-', effects),
        LINK_FIELD(Player, "m344", 'u', effects.m20), LINK_FIELD(Player, "m3D0", 'f', m3D0[0]),
        LINK_FIELD(Player, "m3D4", 'f', m3D0[1]), LINK_FIELD(Player, "m3D8", 'f', m3D0[2]),
        LINK_FIELD(Player, "m3DC", 'f', m3DC[0]), LINK_FIELD(Player, "m3E0", 'f', m3DC[1]),
        LINK_FIELD(Player, "m3E4", 'f', m3DC[2]), LINK_FIELD(Player, "m3E8", 'u', m3E8),
        LINK_FIELD(Player, "m40C", '-', part40C), LINK_FIELD(Player, "m434", 'u', part40C.m28[0]),
        LINK_FIELD(Player, "m438", 'u', part40C.m28[1]), LINK_FIELD(Player, "m440", 'u', part40C.m28[3]),
        LINK_FIELD(Player, "m444", 'u', part40C.m28[4]), LINK_FIELD(Player, "m450", 'u', part40C.m28[7]),
        LINK_FIELD(Player, "m454", 'u', part40C.m28[8]), LINK_FIELD(Player, "m458", 'u', part40C.m28[9]),
        LINK_FIELD(Player, "m4A4", 'u', part40C.m28[28]), LINK_FIELD(Player, "m4B4", 'u', part40C.m28[32]), LINK_FIELD(Player, "m598", 'b', m598),
        LINK_FIELD(Player, "m59C", 'f', m59C[0]), LINK_FIELD(Player, "m5A0", 'f', m59C[1]),
        LINK_FIELD(Player, "m5A4", 'f', m59C[2]), LINK_FIELD(Player, "m5AC", 'b', m5AC.m00[0]),
        LINK_FIELD(Player, "m5A8", 'f', m59C[3]), LINK_FIELD(Player, "m5B4", 'f', m5AC.m08[0]),
        LINK_FIELD(Player, "m5B8", 'f', m5AC.m08[1]), LINK_FIELD(Player, "m5BC", 'f', m5AC.m08[2]),
        LINK_FIELD(Player, "m5C0", 'u', m5AC.m14), LINK_FIELD(Player, "m5B0", 'u', m5AC.m04),
        LINK_FIELD(Player, "m5F4", 'p', m5F4), LINK_FIELD(Player, "m5F8", 'p', m5F8), LINK_FIELD(Player, "m5FC", 'p', m5FC),
        LINK_FIELD(Player, "model", 'p', model), LINK_FIELD(Player, "m604", 'p', m604), LINK_FIELD(Player, "m608", 'p', m608),
        LINK_FIELD(Player, "m614", 'p', m614), LINK_FIELD(Player, "m618", 'p', m618), LINK_FIELD(Player, "m61C", 'p', m61C),
        LINK_FIELD(Player, "m620", 'u', m620), LINK_FIELD(Player, "m624", 'u', m624), LINK_FIELD(Player, "m628", 'u', m628),
        LINK_FIELD(Player, "m62C", 'u', m62C), LINK_FIELD(Player, "m644", 'p', m630[5]),
        LINK_FIELD(Player, "m654", 'u', m630[9]), LINK_FIELD(Player, "m69B", 'b', m694[0].m07),
        LINK_FIELD(Player, "m6A5", 'b', m694[1].m05), LINK_FIELD(Player, "m6A7", 'b', m694[1].m07),
        LINK_FIELD(Player, "m6B1", 'b', m694[2].m05), LINK_FIELD(Player, "m6B3", 'b', m694[2].m07),
        LINK_FIELD(Player, "m6BC", 'b', m6BC), LINK_FIELD(Player, "m6BD", 'b', m6BD), LINK_FIELD(Player, "m6BF", 'b', m6BF), LINK_FIELD(Player, "m6C1", 'b', m6C1),
        LINK_FIELD(Player, "m6C6", 'b', m6C6), LINK_FIELD(Player, "m610", 'p', m610),
        LINK_FIELD(Player, "m6E4", 'p', m6E4.m00), LINK_FIELD(Player, "m704", 'b', m6E4.m20)});
    w.types["PlayerState"] = raw<PlayerItems>({LINK_FIELD(PlayerItems, "m28", 'u', m28[0]),
        LINK_FIELD(PlayerItems, "m2C", 'u', m28[1])});
    w.types["Player614"] = raw<StateMachine>({LINK_FIELD(StateMachine, "m42", 'h', current),
        LINK_FIELD(StateMachine, "m9C", 'u', m9C)});
    w.types["Profile"] = raw<ActorProfile>({LINK_FIELD(ActorProfile, "m1EC", 'u', models[9])});
    w.types["EmitterEntry"] = raw<display::BchBonePose>({LINK_FIELD(display::BchBonePose, "flags", 'u', flags)});
    w.types["Part50"] = raw<ModelStandIn>({LINK_FIELD(ModelStandIn, "m08", 'p', m08)});
    w.types["Model"] = raw<LinkModel>({});
    w.types["Mtx34"] = plain<Mtx34>({LINK_FIELD(Mtx34, "m", 'm', m)});
    // Eight bytes, so that a list of them is one of pointers too, each with its word.
    w.types["Word"] = plain<uint64_t>({link_harness::Field{"w", 'u', [](void* o) { return o; }}});
    w.types["Raw"] = raw<display::ModelAnimator>({});
    w.types["EmitterSet"] = raw<display::ModelInstance>({LINK_FIELD(display::ModelInstance, "data", 'p', states),
        LINK_FIELD(display::ModelInstance, "res", 'p', skeleton),
        LINK_FIELD(display::ModelInstance, "alive", 'b', bits.filled), LINK_FIELD(display::ModelInstance, "m50", 'p', model),
        LINK_FIELD(display::ModelInstance, "m74", 'u', scale[0]), LINK_FIELD(display::ModelInstance, "m78", 'u', scale[1]),
        LINK_FIELD(display::ModelInstance, "m7C", 'u', scale[2]), LINK_FIELD(display::ModelInstance, "mtx", 'm', matrix80),
        LINK_FIELD(display::ModelInstance, "flags", 'u', flags), LINK_FIELD(display::ModelInstance, "callback", 'p', m16C)});
    w.types["EmitterSetData"] = raw<display::BchStateSet>({LINK_FIELD(display::BchStateSet, "list", 'p', states),
        LINK_FIELD(display::BchStateSet, "emitters", 'u', count)});
    w.types["EmitterSetRes"] = raw<display::BchSkeleton>({LINK_FIELD(display::BchSkeleton, "entries", 'p', poses),
        LINK_FIELD(display::BchSkeleton, "matrices", 'p', inverses)});
    w.types["EffectTable"] = raw<LinkModels>({LINK_FIELD(LinkModels, "m18", 'p', models[2]),
        LINK_FIELD(LinkModels, "m1C", 'u', models[3]), LINK_FIELD(LinkModels, "m20", 'u', models[4]),
        LINK_FIELD(LinkModels, "m24", 'u', models[5]), LINK_FIELD(LinkModels, "m28", 'u', models[6]),
        LINK_FIELD(LinkModels, "m2C", 'u', models[7]), LINK_FIELD(LinkModels, "m30", 'u', models[8]),
        LINK_FIELD(LinkModels, "m34", 'u', models[9]), LINK_FIELD(LinkModels, "m38", 'u', models[10]),
        LINK_FIELD(LinkModels, "m3C", 'u', models[11]), LINK_FIELD(LinkModels, "m40", 'u', models[12]),
        LINK_FIELD(LinkModels, "m44", 'u', models[13]), LINK_FIELD(LinkModels, "m48", 'u', models[14]),
        LINK_FIELD(LinkModels, "m4C", 'u', models[15]), LINK_FIELD(LinkModels, "m50", 'u', models[16]),
        LINK_FIELD(LinkModels, "m54", 'u', models[17]), LINK_FIELD(LinkModels, "m58", 'u', models[18]),
        LINK_FIELD(LinkModels, "m5C", 'u', models[19]), LINK_FIELD(LinkModels, "m60", 'u', models[20]),
        LINK_FIELD(LinkModels, "m64", 'u', models[21]), LINK_FIELD(LinkModels, "m68", 'u', models[22]),
        LINK_FIELD(LinkModels, "m6C", 'u', models[23]), LINK_FIELD(LinkModels, "m70", 'u', models[24]),
        LINK_FIELD(LinkModels, "m74", 'u', models[25]), LINK_FIELD(LinkModels, "m78", 'u', models[26]),
        LINK_FIELD(LinkModels, "m7C", 'u', models[27]), LINK_FIELD(LinkModels, "m80", 'u', models[28]),
        LINK_FIELD(LinkModels, "m84", 'u', models[29]), LINK_FIELD(LinkModels, "m88", 'u', models[30]),
        LINK_FIELD(LinkModels, "m8C", 'u', models[31]), LINK_FIELD(LinkModels, "m408", 'u', itemFiles[1]),
        LINK_FIELD(LinkModels, "m424", 'u', itemFiles[8]), LINK_FIELD(LinkModels, "m428", 'u', itemFiles[9])});
    w.types["ModelAnim"] = raw<display::ModelAnimator>({LINK_FIELD(display::ModelAnimator, "frames", 'u', plays0.num),
        LINK_FIELD(display::ModelAnimator, "frame", 'p', plays0.ptr)});
    w.types["AnimFrame"] = raw<display::AnimatorPlay>({LINK_FIELD(display::AnimatorPlay, "m08", 'f', m08),
        LINK_FIELD(display::AnimatorPlay, "m0C", 'f', m0C), LINK_FIELD(display::AnimatorPlay, "m10", 'f', m10),
        LINK_FIELD(display::AnimatorPlay, "m14", 'f', m14), LINK_FIELD(display::AnimatorPlay, "m18", 'u', m18),
        LINK_FIELD(display::AnimatorPlay, "m25", 'b', m25), LINK_FIELD(display::AnimatorPlay, "m26", 'b', m26)});

    w.types["Slot6E6CF0"] = slotType<EffectSlot6E6CF0>({LINK_FIELD(EffectSlot6E6CF0, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E6CF0, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E6CF0, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E6CF0, "s3", 'p', sets[3])});
    for (const char* v : {"6E88C4", "6E8914", "6E7FC0", "6E495C", "6E7F98", "6E992C", "6E58B8", "6EA6D8", "6E9DD4",
                          "6EAA68", "6E88EC", "6E6CC8", "6E7F70"})
        w.types[std::string("Slot") + v] = slotType<EffectSlotJoint>({});
    w.types["Slot6E9954"] = slotType<EffectSlotLamp>({LINK_FIELD(EffectSlotLamp, "cb", '-', callback),
        LINK_FIELD(EffectSlotLamp, "cbOwner", 'p', callback.owner), LINK_FIELD(EffectSlotLamp, "cbEmitter", 'u', callback.joint),
        LINK_FIELD(EffectSlotLamp, "anim", 'p', anim), LINK_FIELD(EffectSlotLamp, "joint94", 'b', joint94),
        LINK_FIELD(EffectSlotLamp, "emitter", 'u', joint), LINK_FIELD(EffectSlotLamp, "angle", 'u', angle[0]),
        LINK_FIELD(EffectSlotLamp, "angleSpeed", 'u', angle[1]), LINK_FIELD(EffectSlotLamp, "px", 'f', pos[0]),
        LINK_FIELD(EffectSlotLamp, "py", 'f', pos[1]), LINK_FIELD(EffectSlotLamp, "pz", 'f', pos[2]),
        LINK_FIELD(EffectSlotLamp, "lx", 'f', last[0]), LINK_FIELD(EffectSlotLamp, "ly", 'f', last[1]),
        LINK_FIELD(EffectSlotLamp, "lz", 'f', last[2]), LINK_FIELD(EffectSlotLamp, "qx", 'f', prev[0]),
        LINK_FIELD(EffectSlotLamp, "qy", 'f', prev[1]), LINK_FIELD(EffectSlotLamp, "qz", 'f', prev[2])});
    w.types["Slot6E7F48"] = slotType<EffectSlotBottle>({LINK_FIELD(EffectSlotBottle, "anim", 'p', anim)});
    w.types["Slot6EA700"] = slotType<EffectSlotPair>({LINK_FIELD(EffectSlotPair, "side", 'b', side)});
    w.types["Slot6E6C78"] = slotType<EffectSlotFade>({LINK_FIELD(EffectSlotFade, "side", 'b', side),
        LINK_FIELD(EffectSlotFade, "size", 'f', spring[0]), LINK_FIELD(EffectSlotFade, "speed", 'f', spring[1]),
        LINK_FIELD(EffectSlotFade, "frames", 'u', frames)});
    w.types["Slot6E6CA0"] = slotType<EffectSlot6E6CA0>({LINK_FIELD(EffectSlot6E6CA0, "bow", 'p', bow),
        LINK_FIELD(EffectSlot6E6CA0, "emitter", 'u', joint), LINK_FIELD(EffectSlot6E6CA0, "wx", 'f', where[0]),
        LINK_FIELD(EffectSlot6E6CA0, "wy", 'f', where[1]), LINK_FIELD(EffectSlot6E6CA0, "wz", 'f', where[2])});
    w.types["Slot6E893C"] = slotType<EffectSlot6E893C>({LINK_FIELD(EffectSlot6E893C, "anim", 'p', anim)});
    w.types["Slot6E8F7C"] = slotType<EffectSlot6E8F7C>({LINK_FIELD(EffectSlot6E8F7C, "hook", 'u', hook)});
    w.types["Slot6E9904"] = slotType<EffectSlot6E9904>({LINK_FIELD(EffectSlot6E9904, "anim", 'p', anim)});
    w.types["Slot6E7FE8"] = slotType<EffectSlot6E7FE8>({LINK_FIELD(EffectSlot6E7FE8, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E7FE8, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E7FE8, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E7FE8, "s3", 'p', sets[3])});

    // slot NAME CLASS @OWNER [SIDE]: SIDE is +0x1C of the two pairs (0x006EA700, 0x006E6C78)
    w.commands["slot"] = [&w](const std::vector<std::string>& a) {
        PlayerItems* owner = static_cast<PlayerItems*>(w.ref(a[3]));
        const std::string& c = a[2];
        const uint8_t side = a.size() > 4 ? uint8_t(std::stoul(a[4], nullptr, 16)) : 0;
        EffectSlot* s;
        if (c == "6E6CF0") s = new EffectSlot6E6CF0(owner);
        else if (c == "6E6CA0") s = new EffectSlot6E6CA0(owner);
        else if (c == "6E893C") s = new EffectSlot6E893C(owner);
        else if (c == "6E8F7C") s = new EffectSlot6E8F7C(owner);
        else if (c == "6E9904") s = new EffectSlot6E9904(owner);
        else if (c == "6E7FE8") s = new EffectSlot6E7FE8(owner);
        else if (c == "6E9954") s = new EffectSlotLamp(owner);
        else if (c == "6E7F48") s = new EffectSlotBottle(owner);
        else if (c == "6EA700") s = new EffectSlotPair(owner, side);
        else if (c == "6E6C78") s = new EffectSlotFade(owner, side);
        else s = new EffectSlotJoint(owner, jointKind(c));
        w.add(a[1], "Slot" + c, s, 1);
    };
    // move X Y Z: where the next set update with a callback moves the lamp's emitter to (its callback's work)
    w.commands["move"] = [&host](const std::vector<std::string>& a) {
        host.moves.push_back({std::stof(a[1]), std::stof(a[2]), std::stof(a[3])});
    };
    // call NAME METHOD ARGS...
    w.commands["call"] = [&w, &host](const std::vector<std::string>& a) {
        EffectSlot* s = static_cast<EffectSlot*>(w.ref("@" + a[1]));
        const std::string& m = a[2];
        if (m == "create") s->create(host);
        else if (m == "update") s->update(host, *static_cast<Player*>(w.ref(a[3])));
        else if (m == "clear") s->clear();
        else if (m == "setValue") s->setValue(host, int32_t(std::stoul(a[3], nullptr, 16)), w.ref(a[4]));
        else if (m == "restoreWord") s->restoreWord(host, int32_t(std::stoul(a[3], nullptr, 16)));
        else if (m == "callback") {
            LampJointCall& call = static_cast<EffectSlotLamp*>(s)->callback;
            call.host = &host;
            display::BchSkeleton none;
            const int32_t r = call.placed(none, int32_t(std::stoul(a[3], nullptr, 16)));
            std::printf("R %X\n", uint32_t(r));
        }
        else if (m == "isType") {
            const void* own = nullptr;
            const std::string c = w.block(a[1]).type.substr(4);
            if (c == "6E6CF0") own = EffectSlot6E6CF0::type();
            else if (c == "6E6CA0") own = EffectSlot6E6CA0::type();
            else if (c == "6E893C") own = EffectSlot6E893C::type();
            else if (c == "6E8F7C") own = EffectSlot6E8F7C::type();
            else if (c == "6E9904") own = EffectSlot6E9904::type();
            else if (c == "6E7FE8") own = EffectSlot6E7FE8::type();
            else if (c == "6E9954") own = EffectSlotLamp::type();
            else if (c == "6E7F48") own = EffectSlotBottle::type();
            else if (c == "6EA700") own = EffectSlotPair::type();
            else if (c == "6E6C78") own = EffectSlotFade::type();
            else own = EffectSlotJoint::type(jointKind(c));
            // `other`: the +0x658 slot's type, or the first slot's for that slot itself
            const void* other = c == "6E7FE8" ? EffectSlot6E6CF0::type() : EffectSlot6E7FE8::type();
            const void* t = a[3] == "own" ? own : a[3] == "root" ? EffectSlot::rootType() : a[3] == "other" ? other : nullptr;
            std::printf("R %X\n", s->isType(t) ? 1u : 0u);
        } else {
            std::fprintf(stderr, "unknown method %s\n", m.c_str());
            std::exit(2);
        }
    };
}

// ---- Link's small parts (ALBW-216) ----

// What stands for the game's input singleton: its +0x340 and its generator (+0x660).
// A place of three floats, for what [0x0070FB60]+0x1C points to.
struct Vec3f {
    float v[3] = {};
};

struct InputStandIn {
    uint32_t start = 0;   // so a pointer to +0x340 names the field, not the block
    uint32_t m340 = 0;
    uint32_t random[4] = {};
};

template <class T>
link_harness::Type madeType(std::vector<link_harness::Field> fields) {
    link_harness::Type t;
    t.size = sizeof(T);
    t.fields = std::move(fields);
    return t;
}

// A handler as its address in the original, from the table at 0x006A3340.
uint32_t handlerAddress(void (SlitImage::*f)()) {
    if (!f) return 0;
    static const std::pair<void (SlitImage::*)(), uint32_t> kRows[] = {
        {&SlitImage::enterSleep, 0x004D02B0},    {&SlitImage::executeSleep, 0x002D46A4},
        {&SlitImage::enterFadeIn, 0x002D481C},   {&SlitImage::executeFadeIn, 0x002D46AC},
        {&SlitImage::enterActive, 0x002D4818},   {&SlitImage::executeActive, 0x002D46A8},
        {&SlitImage::enterFadeOut, 0x002D4868},  {&SlitImage::executeFadeOut, 0x002D4760},
    };
    for (const auto& r : kRows)
        if (r.first == f) return r.second;
    return 0xFFFFFFFFu;
}

void addParts(World& w, SlotHost& host) {
    using link_harness::plain;
    using link_harness::raw;
    w.types["Input"] = plain<InputStandIn>({LINK_FIELD(InputStandIn, "m340", 'u', m340),
                                            LINK_FIELD(InputStandIn, "random", '-', random)});
    w.types["Big"] = plain<uint8_t[0x400]>({});
    w.types["EffectRes"] = raw<display::BchResource>({LINK_FIELD(display::BchResource, "count", 'u', animations.ptrNum),
        LINK_FIELD(display::BchResource, "list", 'p', animations.ptrs)});
    w.types["EffectResHandle"] = raw<display::BchModel>({LINK_FIELD(display::BchModel, "res", 'p', resource)});
    w.types["EmitterData"] = raw<display::BchMaterialState>({LINK_FIELD(display::BchMaterialState, "flags", 'h', flags),
        LINK_FIELD(display::BchMaterialState, "c0", 'u', m24[0]), LINK_FIELD(display::BchMaterialState, "c1", 'u', m24[1]),
        LINK_FIELD(display::BchMaterialState, "m110", 'f', coordinators[1][4]),
        LINK_FIELD(display::BchMaterialState, "m128", 'f', coordinators[2][4])});
    w.types["StateLog"] = plain<albw::StateTimeline>({
        LINK_FIELD(albw::StateTimeline, "a", 'p', m20), LINK_FIELD(albw::StateTimeline, "b", 'p', m24),
        LINK_FIELD(albw::StateTimeline, "onA", 'b', m3B), LINK_FIELD(albw::StateTimeline, "onB", 'b', m3C)});
    w.types["StateLogA"] = plain<albw::StateLogA>({LINK_FIELD(albw::StateLogA, "lines", 'p', lines)});
    w.types["StateLogB"] = plain<albw::StateLogB>({LINK_FIELD(albw::StateLogB, "lines", 'p', lines)});
    w.types["StateLogLine"] = plain<albw::StateLogLine>({LINK_FIELD(albw::StateLogLine, "frame", 'u', frame)});
    w.types["SlitImage"] = madeType<SlitImage>({
        LINK_FIELD(SlitImage, "count", 'u', state.count), LINK_FIELD(SlitImage, "current", 'b', state.current),
        LINK_FIELD(SlitImage, "previous", 'b', state.previous), LINK_FIELD(SlitImage, "states", 'b', state.stateCount),
        LINK_FIELD(SlitImage, "nameNum", 'u', state.nameNum), LINK_FIELD(SlitImage, "names", '-', state.names),
        LINK_FIELD(SlitImage, "timeline", 'p', state.timeline), LINK_FIELD(SlitImage, "owner", 'p', state.owner),
        LINK_FIELD(SlitImage, "enter", 'p', state.enter), LINK_FIELD(SlitImage, "execute", 'p', state.execute),
        LINK_FIELD(SlitImage, "exit", 'p', state.exit), LINK_FIELD(SlitImage, "set", 'p', set),
        LINK_FIELD(SlitImage, "anim", 'p', anim), LINK_FIELD(SlitImage, "frame", 'u', frame),
        LINK_FIELD(SlitImage, "fadeFrames", 'u', fadeFrames), LINK_FIELD(SlitImage, "fadeStep", 'f', fadeStep),
        LINK_FIELD(SlitImage, "m38", 'b', m38)});
    w.types["Part5F8"] = madeType<PlayerPart5F8>({LINK_FIELD(PlayerPart5F8, "heap", 'p', disposerHeap),
        LINK_FIELD(PlayerPart5F8, "m10", 'f', m10), LINK_FIELD(PlayerPart5F8, "m14", 'f', m14),
        LINK_FIELD(PlayerPart5F8, "m18", 'u', m18), LINK_FIELD(PlayerPart5F8, "m1C", 'u', m1C),
        LINK_FIELD(PlayerPart5F8, "m20", 'u', m20), LINK_FIELD(PlayerPart5F8, "m24", 'f', m24),
        LINK_FIELD(PlayerPart5F8, "m28", 'f', m28), LINK_FIELD(PlayerPart5F8, "m30", 'f', m30[0]),
        LINK_FIELD(PlayerPart5F8, "m34", 'f', m30[1]), LINK_FIELD(PlayerPart5F8, "m38", 'b', m38),
        LINK_FIELD(PlayerPart5F8, "m39", 'b', m39)});
    w.types["Part5FC"] = madeType<PlayerPart5FC>({LINK_FIELD(PlayerPart5FC, "heap", 'p', disposerHeap),
        LINK_FIELD(PlayerPart5FC, "player", 'p', player), LINK_FIELD(PlayerPart5FC, "input", 'p', input),
        LINK_FIELD(PlayerPart5FC, "m18", 'u', m18), LINK_FIELD(PlayerPart5FC, "m1C", 'u', m1C),
        LINK_FIELD(PlayerPart5FC, "m20", 'u', m20), LINK_FIELD(PlayerPart5FC, "m24", 'f', m24),
        LINK_FIELD(PlayerPart5FC, "m28", 'f', m28), LINK_FIELD(PlayerPart5FC, "m2C", 'u', m2C),
        LINK_FIELD(PlayerPart5FC, "m30", 'f', m30), LINK_FIELD(PlayerPart5FC, "m34", 'f', m34)});
    w.types["Part618"] = madeType<PlayerPart618>({LINK_FIELD(PlayerPart618, "heap", 'p', disposerHeap),
        LINK_FIELD(PlayerPart618, "part", 'p', part), LINK_FIELD(PlayerPart618, "m14", 'f', place[0]),
        LINK_FIELD(PlayerPart618, "m18", 'f', place[1]), LINK_FIELD(PlayerPart618, "m1C", 'f', place[2]),
        LINK_FIELD(PlayerPart618, "m20", 'f', m20[0]), LINK_FIELD(PlayerPart618, "m24", 'f', m20[1]),
        LINK_FIELD(PlayerPart618, "m28", 'f', m20[2]), LINK_FIELD(PlayerPart618, "m2C", 'b', m2C),
        LINK_FIELD(PlayerPart618, "m2D", 'b', m2D), LINK_FIELD(PlayerPart618, "m30", 'u', m30)});
    w.types["Part610"] = madeType<PlayerPart610>({LINK_FIELD(PlayerPart610, "m04", 'u', m04),
        LINK_FIELD(PlayerPart610, "m08", 'u', m08), LINK_FIELD(PlayerPart610, "m0C", 'u', m0C),
        LINK_FIELD(PlayerPart610, "m10", 'b', m10), LINK_FIELD(PlayerPart610, "m14", 'u', m14),
        LINK_FIELD(PlayerPart610, "m18", 'p', m18), LINK_FIELD(PlayerPart610, "player", 'p', player)});

    // part NAME KIND [@ARG]: a part made as the Player constructor makes it (5F8; 5FC @PLAYER; 618 @PART614; 610 @PLAYER)
    w.commands["part"] = [&w, &host](const std::vector<std::string>& a) {
        // the block named first, so the disposer's tag can name it
        const std::string& k = a[2];
        void* o = ::operator new(w.types.at("Part" + k).size);
        w.add(a[1], "Part" + k, o, 1);
        if (k == "5F8") new (o) PlayerPart5F8(0);
        else if (k == "5FC") new (o) PlayerPart5FC(host, static_cast<Player*>(w.ref(a[3])), 0);
        else if (k == "618") new (o) PlayerPart618(static_cast<StateMachine*>(w.ref(a[3])), 0);
        else new (o) PlayerPart610(static_cast<Player*>(w.ref(a[3])));
    };
    // slit NAME: the slit image, given the case's EffectTable
    w.commands["slit"] = [&w, &host](const std::vector<std::string>& a) {
        void* o = ::operator new(sizeof(SlitImage));
        w.add(a[1], "SlitImage", o, 1);
        new (o) SlitImage(host, *static_cast<const LinkModels*>(w.ref("@EffectTable")));
    };
    // slitcall NAME change N | execute: the change of state (0x00663BDC), or the current state's per-frame handler
    w.commands["slitcall"] = [&w](const std::vector<std::string>& a) {
        SlitImage* s = static_cast<SlitImage*>(w.ref("@" + a[1]));
        if (a[2] == "change") s->state.changeState(int8_t(std::stoul(a[3], nullptr, 16)));
        else if (s->state.execute[s->state.current]) (s->*(s->state.execute[s->state.current]))();
    };
    // states NAME: each state's name and handlers (as their addresses)
    w.commands["states"] = [&w](const std::vector<std::string>& a) {
        SlitImage* s = static_cast<SlitImage*>(w.ref("@" + a[1]));
        for (uint32_t i = 0; i < s->state.stateCount; ++i)
            std::printf("N %u %s %X %X %X\n", i, s->state.names ? s->state.names[i].cstr() : "-",
                        handlerAddress(s->state.enter[i]), handlerAddress(s->state.execute[i]),
                        s->state.exit[i] ? 0xFFFFFFFFu : 0u);
    };
}

// ---- Link's state machine (ALBW-224) ----

// The machine's calls out, as tags; the stand-in kinds' calls, as the original's handlers' addresses.
class MachineHost : public StateMachineHost, public StandInLog {
public:
    explicit MachineHost(World& w) : w(w) {}
    World& w;
    using S = std::vector<std::string>;
    std::deque<float> rates;
    // The addresses a case runs as ported, not answered (`real ADDR...`).
    std::set<uint32_t> real;
    bool ours(uint32_t address) const { return real.count(address) != 0; }

    // ---- as he stands and walks (link_walk.cpp) ----
    uint32_t call4A9640(CollisionMgr* world, CollisionQuery& q, uint32_t mask) override {
        w.tag("call4A9640", S{w.name(world), w.name(q.place), w.name(q.listener), w.name(q.first),
                              World::hex(q.number), World::hex(uint16_t(q.room)), World::hex(q.m14), w.name(q.reaction),
                              w.name(q.shape), World::hex(q.m20), World::hex(mask)});
        // the case's `ret hitMark` is written at the receiver's +0x33F, as a contact would
        auto it = w.rets.find("hitMark");
        if (it != w.rets.end() && !it->second.empty())
            for (const link_harness::Block& b : w.blocks)
                for (int i = 0; b.type == "Hits" && i < b.count; ++i) {
                    HitReceiver* const r = reinterpret_cast<HitReceiver*>(b.base) + i;
                    if (q.listener != &r->onHit && q.listener != &r->onGuarded) continue;
                    r->m33F = uint8_t(w.retWord("hitMark"));
                    auto found = w.rets.find("hitFound");
                    if (found != w.rets.end() && !found->second.empty())
                        r->m350 = static_cast<decltype(r->m350)>(w.retPtr("hitFound"));
                }
        return w.retWord("call4A9640");
    }
    bool isActorType725F18(Actor* a) override { return word("actorType0", S{w.name(a), "@725F18"}) != 0; }
    int32_t call581D60() override { return word("call581D60", S{}); }
    int32_t call52E454(Player* p, const float at[3], float reach, int32_t more) override {
        return word("call52E454", S{w.name(p), w.name(at), bits(reach), World::hex(uint32_t(more))});
    }
    int32_t call54CB00(PlayerPart5FC* part, uint32_t* way, uint32_t fallback, Player* p) override {
        const int32_t r = word("call54CB00", S{w.name(part), World::hex(*way), World::hex(fallback), w.name(p)});
        auto q = w.rets.find("turn");
        if (q != w.rets.end() && !q->second.empty()) *way = w.retWord("turn");
        return r;
    }
    void call4EB78C(float rate) override { w.tag("call4EB78C", S{bits(rate)}); }

    static std::string bytes(const char* s) {
        std::string out;
        for (; *s; ++s) out += World::hex(uint8_t(*s));
        return out;
    }
    void* allocate(uint32_t size) override {
        w.tag("allocate", S{World::hex(size)});
        return w.retPtr("allocate");
    }
    void* part(const char* name, void* memory) {
        w.tag(name, S{w.name(memory)});
        return memory;
    }
    void* makeCameraEvent(void* memory, const sead::SafeString& name) override {
        w.tag("cameraEvent", S{w.name(memory), bytes(name.cstr()), "0", "0", "1"});
        return memory;
    }
    void* makePart2FCDA0(void* memory) override { return part("part2FCDA0", memory); }
    void* makePart502E5C(void* memory) override { return part("part502E5C", memory); }
    void* makePart1B687C(void* memory) override { return part("part1B687C", memory); }
    void* makePart2FDFE8(void* memory) override { return part("part2FDFE8", memory); }
    void* makePart230174(void* memory) override { return part("part230174", memory); }
    void* makePart2FCFC8(void* memory) override { return part("part2FCFC8", memory); }
    int32_t machineAnim(StateMachine* m) override {
        w.tag("machineAnim", S{w.name(m)});
        return int32_t(w.retWord("machineAnim"));
    }
    Actor* actorById(uint32_t id) override {
        w.tag("actorById", S{World::hex(id)});
        return static_cast<Actor*>(w.retPtr("actorById"));
    }
    bool isRateActor(Actor* actor) override {
        w.tag("actorType0", S{w.name(actor), "@7260D0"});
        return w.retWord("actorType0") != 0;
    }
    float actorRate(Actor007260D0* actor) override {
        w.tag("actorRate", S{w.name(actor)});
        float f = 0.0f;
        if (!rates.empty()) {
            f = rates.front();
            rates.pop_front();
        }
        return f;
    }
    // A channel as a field of its model (the first is at the start of our Model, so a plain name would give the model).
    std::string channelName(LinkModel::Motion* c) const {
        for (const link_harness::Block& b : w.blocks) {
            if (b.type != "Model2") continue;
            LinkModel* m = reinterpret_cast<LinkModel*>(b.base);
            if (c == &m->upper) return b.name + "+m3C";
            if (c == &m->lower) return b.name + "+m5C";
        }
        return w.name(c);
    }
    void playAnim(LinkModel::Motion* channel, int32_t anim, int32_t one, bool blend, int32_t frames) override {
        w.tag("playAnim", S{channelName(channel), World::hex(uint32_t(anim)), World::hex(uint32_t(one)), blend ? "1" : "0",
                            World::hex(uint32_t(frames))});
    }
    int32_t call52E920(Player* player, int32_t state) override {
        w.tag("call52E920", S{w.name(player), World::hex(uint32_t(state))});
        return int32_t(w.retWord("call52E920"));
    }
    void call28C8EC(LinkModel* model, int32_t zero) override {
        w.tag("call28C8EC", S{w.name(model), World::hex(uint32_t(zero))});
    }
    void logState(float zero, ActorEffects* at, const sead::SafeString& name, int32_t two) override {
        uint32_t bits;
        std::memcpy(&bits, &zero, 4);
        w.tag("logState", S{World::hex(bits), w.name(at), World::text(name.cstr()), World::hex(uint32_t(two))});
    }
    // The globals a case points at its blocks (`global ADDRESS @NAME`).
    Object0070B728* o70B728 = nullptr;
    Object0070C8E0* o70C8E0 = nullptr;
    PlayCamera* o708998 = nullptr;
    Object0070B728* object70B728() override { return o70B728; }
    Object0070C8E0* object70C8E0() override { return o70C8E0; }
    PlayCamera* object708998() override { return o708998; }
    Object0070FB60* o70FB60 = nullptr;
    Object0070FB60* object70FB60() override { return o70FB60; }
    // The rows of the table at 0x00708AA0 as code.bin has them, which the original's side reads in place.
    // (a case may write a row of its own with the `row` command, on both sides)
    PlacedLook rows708AA0[0x25];
    bool rowSet[0x25] = {};
    PlacedLook cameraRow(uint32_t index) override {
        if (!rowSet[index])
            std::memcpy(&rows708AA0[index], &g_code[0x00708AA0 - 0x00100000 + 44 * index], 44);
        return rows708AA0[index];
    }
    void call4EA118(sound::SoundSystem* s) override { w.tag("call4EA118", S{w.name(s)}); }
    void call2DEFCC(sound::SoundSystem* s) override { w.tag("call2DEFCC", S{w.name(s)}); }
    int32_t actor6C(Actor007260D0* a) override { return word("actor6C", S{w.name(a)}); }
    bool isActorType725B44(Actor* a) override { return word("actorType0", S{w.name(a), "@725B48"}) != 0; }
    void call341A34(PlayerPart604* g, float* at, int32_t a, int32_t b) override {
        w.tag("call341A34", S{w.name(g), w.name(at), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    void call120FBC(CameraView* o, ViewHandle* out, const float* at, const PlacedLook* row, uint32_t a, uint32_t b,
                    const float* v) override {
        uint32_t words[11];
        std::memcpy(words, row, 44);
        std::string r;
        for (int i = 0; i < 11; ++i) r += (i ? "," : "") + World::hex(words[i]);
        w.tag("call120FBC", S{w.name(o), bufField(out), bits(at[0]) + "," + bits(at[1]) + "," + bits(at[2]), r, World::hex(a),
                              World::hex(b), bits(v[0]) + "," + bits(v[1]) + "," + bits(v[2])});
    }
    int32_t word(const char* stub, S args) {
        w.tag(stub, args);
        return int32_t(w.retWord(stub));
    }
    int32_t call52E8A0(Player* p) override { return word("call52E8A0", S{w.name(p)}); }
    int32_t call52EE58(Player* p) override { return word("call52EE58", S{w.name(p)}); }
    int32_t call52E5E4(Player* p, int32_t item) override { return word("call52E5E4", S{w.name(p), World::hex(uint32_t(item))}); }
    int32_t call584A38(Object0070B728* o, Object0070B728Part44* part) override { return word("call584A38", S{w.name(o), w.name(part)}); }
    int32_t call552FC0(PlayerPart604* o) override { return word("call552FC0", S{w.name(o)}); }
    int32_t call5530A4(PlayerPart604* o) override {
        if (ours(0x005530A4)) return fallsIn(*this, *o);
        return word("call5530A4", S{w.name(o)});
    }
    int32_t call5591A0(StateMachine* m) override { return word("call5591A0", S{w.name(&m->m54)}); }
    int32_t call53B3E8(StageObject* o, int32_t* out, const float* position) override {
        const int32_t r = word("call53B3E8", S{w.name(o), w.name(position)});
        *out = int32_t(w.retWord("found"));
        return r;
    }
    int32_t call361910(HitReceiver* h) override {
        if (ours(0x00361910)) return tryShield(*this, *h);
        return word("call361910", S{w.name(h)});
    }
    int32_t call3617B0(HitReceiver* h, int32_t one, int32_t b) override {
        if (ours(0x003617B0)) return tryHits(*this, *h, one, b);
        return word("call3617B0", S{w.name(h), World::hex(uint32_t(one)), World::hex(uint32_t(b))});
    }
    // A field of a hit receiver.
    std::string hitsName(const void* p) const {
        for (const link_harness::Block& b : w.blocks)
            if (b.type == "Hits" && p == reinterpret_cast<HitReceiver*>(b.base)->m340) return b.name + "+m340";
        return bufField(p);   // kind 14's +0x70 lies in the action
    }
    uint32_t call4D80EC(float* position, const float* from, uint32_t angle) override {
        return uint32_t(word("call4D80EC", S{w.name(position), hitsName(from), World::hex(angle),
                                              bits(from[0]) + "," + bits(from[1]) + "," + bits(from[2])}));
    }
    void call4D80A4(float* out, uint32_t angle, float length) override {
        uint32_t bits;
        std::memcpy(&bits, &length, 4);
        w.tag("call4D80A4", S{World::hex(angle), World::hex(bits)});
        for (int i = 0; i < 3; ++i) {
            const uint32_t v = w.retWord("facing");
            std::memcpy(&out[i], &v, 4);
        }
    }
    uint32_t call68C690(const float* d) override {
        const std::string name = w.name(d);
        return uint32_t(word("call68C690", name == "L" ? S{name, vec(d)} : S{name}));
    }
    uint32_t call58E2B8(int32_t* angle) override { return uint32_t(word("call58E2B8", S{World::hex(uint32_t(*angle))})); }
    int32_t call53F2D4(StateMachine* m, const float* d, const float* from, uint32_t flags) override {
        return word("call53F2D4", S{w.name(m), w.name(d), hitsName(from), World::hex(flags)});
    }
    int32_t call52E7D8(Player* p, int32_t damage) override {
        return word("call52E7D8", S{w.name(p), World::hex(uint32_t(damage))});
    }
    int32_t call1DD48C(Player* p, int32_t v, int32_t one) override {
        return word("call1DD48C", S{w.name(p), World::hex(uint32_t(v)), World::hex(uint32_t(one))});
    }
    int32_t call53EDBC(LinkModel::Motion* c) override { return word("call53EDBC", S{channelName(c)}); }
    int32_t call2FD11C(void* part, int32_t flag) override { return word("call2FD11C", S{w.name(part), World::hex(uint32_t(flag))}); }
    void call1E8A70(CameraView* o) override { w.tag("call1E8A70", S{w.name(o)}); }
    void call28FE68(StateMachine* m) override { w.tag("call28FE68", S{w.name(&m->m98)}); }
    void call377308(StateMachine* m, uint32_t flag) override { w.tag("call377308", S{w.name(&m->m54), World::hex(flag)}); }
    bool isActorType7261E8(Object0070B728Part44* a) override { return word("isType", S{w.name(a), "7261E8"}) != 0; }
    bool isActorType725EF8(Object0070B728Part44* a) override { return word("isType", S{w.name(a), "725EF8"}) != 0; }
    uint8_t part70Byte7C(void* part) override { return static_cast<uint8_t*>(part)[0x7C]; }
    static std::string bits(float f) {
        uint32_t b;
        std::memcpy(&b, &f, 4);
        return World::hex(b);
    }
    // Kind 0's calls (ALBW-226). The game object ([0x00706E20]) and [0x00711F50] as `global` sets them.
    Object00706E20* ends = nullptr;
    sound::SoundSystem* sound = nullptr;
    const albw::SinCosTable& sinCos() override { return g_sincos; }
    Object00706E20* actors() override { return ends; }
    Actor** call5841A8(uint32_t kind, Actor** from) override {
        w.tag("call5841A8", S{World::hex(kind), w.name(from)});
        return static_cast<Actor**>(w.retPtr("call5841A8"));
    }
    sound::SoundSystem* object711F50() override { return sound; }
    void call4EA104(sound::SoundSystem* s, const sead::SafeString& name, int32_t zero) override {
        w.tag("call4EA104", S{w.name(s), World::text(name.cstr()), World::hex(uint32_t(zero))});
    }
    void call377220(LeapProbe*, uint32_t m2CC, float f, int32_t one, int32_t one2) override {
        w.tag("call377220", S{World::hex(m2CC), bits(f), World::hex(uint32_t(one)), World::hex(uint32_t(one2))});
    }
    // the action lies inside our machine, so it is named as the block Buf rather than by the machine's block
    // (the case's `ret leapTurn`, when it has one, is what it writes at the angle)
    int32_t call5465D0(StateAction* a, LeapProbe*, uint32_t* angle, float x, float y) override {
        const int32_t r = word("call5465D0", S{a ? "Buf" : "0", World::hex(*angle), bits(x), bits(y)});
        auto q = w.rets.find("leapTurn");
        if (q != w.rets.end() && !q->second.empty()) *angle = w.retWord("leapTurn");
        return r;
    }
    float call53EDAC(LinkModel::Motion* c) override {
        w.tag("call53EDAC", S{channelName(c)});
        const uint32_t v = w.retWord("animFrame");
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    void call28D700(LinkModel::Motion* c, float a, float b) override { w.tag("call28D700", S{channelName(c), bits(a), bits(b)}); }
    void call29218C(StateMachine* m, int32_t a, uint32_t b, int32_t zero, int32_t zero2) override {
        w.tag("call29218C", S{w.name(m), World::hex(uint32_t(a)), World::hex(b), World::hex(uint32_t(zero)),
                              World::hex(uint32_t(zero2))});
    }
    // Kind 0's frame (ALBW-227). [0x007142C8] and [0x0070BB18] as `global` sets them.
    void* o7142C8 = nullptr;
    Object70BB18* o70BB18 = nullptr;
    CollisionMgr* o709D28 = nullptr;   // the action button (ALBW-229), as `global` sets it
    // the action lies inside our machine, so it is named as the block Buf
    static std::string actionName(const StateAction* a) { return a ? "Buf" : "0"; }
    int32_t dashPressed(PlayerPart5FC* part) override { return word("in54C984", S{w.name(part)}); }
    int32_t item10Pressed(PlayerPart5FC* part) override { return word("in54CCA4", S{w.name(part)}); }
    int32_t item11Pressed(PlayerPart5FC* part) override { return word("in54CE38", S{w.name(part)}); }
    int32_t item12Pressed(PlayerPart5FC* part) override { return word("in54CFC8", S{w.name(part)}); }
    int32_t item13Pressed(PlayerPart5FC* part) override { return word("in54CF9C", S{w.name(part)}); }
    int32_t item14Pressed(PlayerPart5FC* part) override { return word("in54D020", S{w.name(part)}); }
    int32_t item16Pressed(PlayerPart5FC* part) override { return word("in54CB5C", S{w.name(part)}); }
    int32_t item17Pressed(PlayerPart5FC* part) override { return word("in54CD5C", S{w.name(part)}); }
    int32_t item1OrBit14Pressed(PlayerPart5FC* part) override { return word("in54CA0C", S{w.name(part)}); }
    int32_t item2Pressed(PlayerPart5FC* part) override { return word("in54CD04", S{w.name(part)}); }
    int32_t item3Pressed(PlayerPart5FC* part) override { return word("in54CE94", S{w.name(part)}); }
    int32_t item4Pressed(PlayerPart5FC* part) override { return word("in54CA88", S{w.name(part)}); }
    int32_t item5Pressed(PlayerPart5FC* part) override { return word("in54CF70", S{w.name(part)}); }
    int32_t item6Pressed(PlayerPart5FC* part) override { return word("in54CB88", S{w.name(part)}); }
    int32_t item7Pressed(PlayerPart5FC* part) override { return word("in54CC78", S{w.name(part)}); }
    int32_t item8Pressed(PlayerPart5FC* part) override { return word("in54CD30", S{w.name(part)}); }
    int32_t item9Pressed(PlayerPart5FC* part) override { return word("in54CC00", S{w.name(part)}); }
    int32_t shieldPressed(PlayerPart5FC* part) override { return word("in54C9CC", S{w.name(part)}); }
    int32_t slot1Pressed(PlayerPart5FC* part) override { return word("in54D11C", S{w.name(part)}); }
    int32_t slot2Pressed(PlayerPart5FC* part) override { return word("in54D108", S{w.name(part)}); }
    int32_t slotOrBit1Pressed(PlayerPart5FC* part) override { return word("in54C9F0", S{w.name(part)}); }
    int32_t bottlePressed(PlayerPart5FC* part, int32_t bottle) override {
        return word("in54CCD0", S{w.name(part), World::hex(uint32_t(bottle))});
    }
    uint32_t call54C998(PlayerPart5FC* part, uint32_t angle) override {
        return uint32_t(word("call54C998", S{w.name(part), World::hex(angle)}));
    }
    ButtonSlot* item(Player* p, int32_t number) override {
        w.tag("item", S{w.name(p), World::hex(uint32_t(number))});
        return static_cast<ButtonSlot*>(w.retPtr("item"));
    }
    int32_t item10Ready(PlayerPart5F8* m5F8) override { return word("chk54632C", S{w.name(m5F8)}); }
    int32_t item11Ready(PlayerPart5F8* m5F8) override { return word("chk5463CC", S{w.name(m5F8)}); }
    int32_t item2Ready(PlayerPart5F8* m5F8) override { return word("chk5462AC", S{w.name(m5F8)}); }
    int32_t item3Ready(PlayerPart5F8* m5F8) override { return word("chk5463EC", S{w.name(m5F8)}); }
    int32_t item4Ready(PlayerPart5F8* m5F8) override { return word("chk54630C", S{w.name(m5F8)}); }
    int32_t item5Ready(PlayerPart5F8* m5F8) override { return word("chk54640C", S{w.name(m5F8)}); }
    int32_t item6Ready(PlayerPart5F8* m5F8) override { return word("chk5462CC", S{w.name(m5F8)}); }
    int32_t item7Ready(PlayerPart5F8* m5F8) override { return word("chk5463AC", S{w.name(m5F8)}); }
    int32_t item8Ready(PlayerPart5F8* m5F8) override { return word("chk54634C", S{w.name(m5F8)}); }
    int32_t item9Ready(PlayerPart5F8* m5F8) override { return word("chk54638C", S{w.name(m5F8)}); }
    int32_t call1DD3A0(Player* p) override { return word("call1DD3A0", S{w.name(p)}); }
    int32_t call52E2B8(Player* p) override { return word("call52E2B8", S{w.name(p)}); }
    int32_t call537C14(Player* p, int32_t number) override {
        return word("call537C14", S{w.name(p) + "+m40C", World::hex(uint32_t(number))});
    }
    int32_t call587F74(sound::SoundSystem* s, const sead::SafeString& name, int32_t zero) override {
        return word("call587F74", S{w.name(s), World::text(name.cstr()), World::hex(uint32_t(zero))});
    }
    Object007142C8* object7142C8() override { return static_cast<Object007142C8*>(o7142C8); }
    void call519D38(Object007142C8* o) override { w.tag("call519D38", S{w.name(o)}); }
    void soundCall(const char* tag, void* s, const sead::SafeString& name, int32_t zero) {
        w.tag(tag, S{w.name(s), World::text(name.cstr()), World::hex(uint32_t(zero))});
    }
    void call4E9BEC(sound::SoundSystem* s, const sead::SafeString& name, int32_t zero) override { soundCall("call4E9BEC", s, name, zero); }
    void call2DF0B0(sound::SoundSystem* s, const sead::SafeString& name, int32_t zero) override { soundCall("call2DF0B0", s, name, zero); }
    void call14E500(Actor006F64F4* s, const sead::SafeString& name, int32_t zero) override { soundCall("call14E500", s, name, zero); }
    void call4EB418(sound::SoundSystem* s, Actor006F64F4* by, int32_t one) override {
        w.tag("call4EB418", S{w.name(s), w.name(by), World::hex(uint32_t(one))});
    }
    void call4EB5E8(sound::SoundSystem* s) override { w.tag("call4EB5E8", S{w.name(s)}); }
    void call4A1B9C(EffectLink* m344, const char* text) override { w.tag("call4A1B9C", S{"L", SlotHost::low(m344), World::text(text)}); }
    void call688F58(SoundArgs688F58*, const sead::SafeString& name) override {
        w.tag("call688F58", S{"L", World::text(name.cstr())});
    }
    void call4EBC10(sound::SoundSystem* s, SoundArgs688F58*) override { w.tag("call4EBC10", S{w.name(s), "L"}); }
    void call150A84(Actor006F64F4* s, SoundArgs688F58*, int32_t zero) override {
        w.tag("call150A84", S{w.name(s), "L", World::hex(uint32_t(zero))});
    }
    // the case's `ret turn`, when it has one, is what 0x005466E8 writes at the angle
    uint32_t call5466E8(StateAction* a, uint32_t* angle, uint32_t from) override {
        if (ours(0x005466E8)) return swordAsked(*a, angle, from);
        const uint32_t r = uint32_t(word("call5466E8", S{actionName(a), World::hex(*angle), World::hex(from)}));
        auto q = w.rets.find("turn");
        if (q != w.rets.end() && !q->second.empty()) *angle = w.retWord("turn");
        return r;
    }
    int32_t call53F5E0(StateMachine* m) override { return word("call53F5E0", S{w.name(m)}); }
    int32_t call54000C(StateMachine* m) override { return word("call54000C", S{w.name(m)}); }
    int32_t call53F958(StateMachine* m) override { return word("call53F958", S{w.name(m)}); }
    void call2919DC(StateMachine* m) override { w.tag("call2919DC", S{w.name(m)}); }
    uint32_t call588BE4(Actor* a) override { return uint32_t(word("call588BE4", S{w.name(a)})); }
    bool isActorType725B28(Actor* a) override { return word("actorType0", S{w.name(a), "@725B28"}) != 0; }
    int32_t call2D55E8(StateAction* a) override {
        if (ours(0x002D55E8)) return groundState(*a);
        return word("call2D55E8", S{actionName(a)});
    }
    void call2D5AB0(StateAction* a) override {
        if (ours(0x002D5AB0)) return sizeBack(*a);
        w.tag("call2D5AB0", S{actionName(a)});
    }
    int32_t call2D5A38(StateAction* a) override {
        if (ours(0x002D5A38)) return dropsDown(*a);
        return word("call2D5A38", S{actionName(a)});
    }
    void call2D5350(StateAction* a, int32_t flag, int32_t seven, float speed) override {
        if (ours(0x002D5350)) return walkMotion(*a, flag, seven, speed);
        w.tag("call2D5350", S{actionName(a), World::hex(uint32_t(flag)), World::hex(uint32_t(seven)), bits(speed)});
    }
    int32_t call1DCD60(Player* p, uint32_t* angle, float f) override {
        if (ours(0x001DCD60)) return jumpsOffEdge(*this, *p, angle, f);
        WaitAction* a = nullptr;
        for (const link_harness::Block& b : w.blocks)
            if (b.type == "Machine") a = std::get_if<WaitAction>(reinterpret_cast<StateMachine*>(b.base)->slot);
        return word("call1DCD60", S{w.name(p), a && angle == &a->m80 ? "Buf+m80" : w.name(angle), bits(f)});
    }
    void call1DC3C4(Player* p, const float*, int32_t zero) override {
        w.tag("call1DC3C4", S{w.name(p), "L", World::hex(uint32_t(zero))});
    }
    float wordAsFloat(const char* stub) {
        const uint32_t v = w.retWord(stub);
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    }
    float call53EE30(LinkModel::Motion* c) override {
        w.tag("call53EE30", S{channelName(c)});
        return wordAsFloat("animEnd");
    }
    void call28D7A4(LinkModel::Motion* c, float f) override {
        if (ours(0x0028D7A4)) return setRate(*c, f);
        w.tag("call28D7A4", S{channelName(c), bits(f)});
    }
    float call2900EC(StateMachine* m, int32_t flag) override {
        if (ours(0x002900EC)) return walkSpeed(*m, flag);
        w.tag("call2900EC", S{w.name(m), World::hex(uint32_t(flag))});
        return wordAsFloat("speed");
    }
    // Kind 20 (action_scene).
    void call1DC844(Player* p, int32_t hide) override { w.tag("call1DC844", S{w.name(p), World::hex(uint32_t(hide))}); }
    void call1DE2B0(Player* p, int32_t on) override { w.tag("call1DE2B0", S{w.name(p), World::hex(uint32_t(on))}); }
    void call1DE330(Player* p, int32_t a) override { w.tag("call1DE330", S{w.name(p), World::hex(uint32_t(a))}); }
    float call53EE20(LinkModel::Motion* c) override {
        w.tag("call53EE20", S{channelName(c)});
        return wordAsFloat("animRate");
    }
    void call4EB178(sound::SoundSystem* s) override { w.tag("call4EB178", S{w.name(s)}); }
    void call297298(sound::SoundSystem* s, int32_t how) override { w.tag("call297298", S{w.name(s), World::hex(uint32_t(how))}); }
    void call19C330(Actor00725E88* a) override { w.tag("call19C330", S{w.name(a)}); }
    void actorCall4C(Actor0072688C* a) override { w.tag("actorAction", S{w.name(a), "itself"}); w.retWord("actorAction"); }
    bool call581B9C() override { return word("hasRails", S{w.name(o70C8E0)}) != 0; }
    const StageRails& call582250() override {
        w.tag("rails", S{w.name(o70C8E0)});
        return *static_cast<const StageRails*>(w.retPtr("rails"));
    }
    bool isActorType72688C(Actor* a) override { return word("actorType0", S{w.name(a), "@72688C"}) != 0; }
    bool isActorType725FB8(Actor* a) override { return word("actorType0", S{w.name(a), "@725FB8"}) != 0; }
    bool isActorType725E88(Actor* a) override { return word("actorType0", S{w.name(a), "@725E88"}) != 0; }
    Object70BB18* object70BB18() override { return o70BB18; }
    // Kind 0's action button (ALBW-229).
    CollisionMgr* object709D28() override { return o709D28; }
    // The receiver whose +0x374 or +0x384 a query names.
    HitReceiver* receiverOf(const void* p) {
        for (const link_harness::Block& b : w.blocks) {
            if (b.type != "Hits") continue;
            for (int i = 0; i < b.count; ++i) {
                HitReceiver* r = reinterpret_cast<HitReceiver*>(b.base) + i;
                if (p == &r->onAhead || p == &r->onAround) return r;
            }
        }
        return nullptr;
    }
    // 0x004A8F40 adds the case's `ret hitCount` nodes (`ret hitNode`, each given the number `ret hitId`) to the
    // receiver's list, then sets its +0x5D2 to `ret m5D2` when the case has one.
    void call4A8F40(CollisionMgr* world, CollisionQuery& q, uint32_t mask) override {
        w.tag("call4A8F40", S{w.name(world), World::hex(q.place != nullptr), w.name(q.listener), World::hex(q.first != nullptr), World::hex(q.number),
                              World::hex(uint16_t(q.room)), World::hex(q.m14), World::hex(q.reaction != nullptr), w.name(q.shape),
                              World::hex(q.m20), World::hex(mask)});
        HitReceiver* r = receiverOf(q.listener);
        const uint32_t n = w.retWord("hitCount");
        for (uint32_t i = 0; i < n; ++i) {
            HitNode* node = static_cast<HitNode*>(w.retPtr("hitNode"));
            node->id = w.retWord("hitId");
            r->m39C[r->m394++] = node;
        }
        auto q5 = w.rets.find("m5D2");
        if (q5 != w.rets.end() && !q5->second.empty()) r->m5D2 = int8_t(w.retWord("m5D2"));
    }
    void sortHits(HitReceiver* r) override { w.tag("sortHits", S{w.name(&r->m394), "437950"}); }
    static std::string vec(const float* v) { return bits(v[0]) + "," + bits(v[1]) + "," + bits(v[2]); }
    int32_t call4A8030(CollisionMgr* world, const LineQuery* q, int32_t three) override {
        return word("call4A8030", S{w.name(world), World::hex(q->place != nullptr), World::hex(q->listener != nullptr), World::hex(q->m08),
                                    World::hex(q->number), World::hex(q->m10), World::hex(q->mask), World::hex(q->m18 != nullptr),
                                    vec(q->to), vec(q->from), bits(q->m24), World::hex(q->gathered), World::hex(q->m29),
                                    bits(q->m2C), vec(q->m30), World::hex(uint32_t(three))});
    }
    bool isActorType726A64(Actor* a) override { return word("actorType0", S{w.name(a), "@726A64"}) != 0; }
    bool isActorType726954(Actor* a) override { return word("actorType0", S{w.name(a), "@726954"}) != 0; }
    bool isActorType7260C8(Actor* a) override { return word("actorType0", S{w.name(a), "@7260C8"}) != 0; }
    uint32_t actorAction(Actor00726A64* a, uint32_t* out) override {
        return uint32_t(word("actorAction", S{w.name(a), w.name(out)}));
    }
    int32_t actorCall50(Actor00726A64* a, ActorDeed* arg) override {
        return word("actor50", S{w.name(a), World::hex(arg->m00), World::hex(arg->m04), World::hex(uint32_t(arg->m14))});
    }
    int32_t call52E620(Player* p, int32_t zero) override { return word("call52E620", S{w.name(p), World::hex(uint32_t(zero))}); }
    int32_t call52E83C(Player* p) override { return word("call52E83C", S{w.name(p)}); }
    int32_t call588BF0(Actor* a, int32_t zero) override {
        return word("call588BF0", S{w.name(a), World::hex(uint32_t(zero))});
    }
    int32_t call1DCE44(Player* p, int32_t a, int32_t b) override {
        return word("call1DCE44", S{w.name(p), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    void call4EAF8C(sound::SoundSystem* sound, const sead::SafeString& name, int32_t zero) override {
        w.tag("call4EAF8C", S{w.name(sound), World::text(name.cstr()), World::hex(uint32_t(zero))});
    }
    // The item kinds (ALBW-232).
    void call2D56A8(StateAction* a, float f) override { w.tag("call2D56A8", S{actionName(a), bits(f)}); }
    int32_t call53EE40(LinkModel::Motion* c, float f) override {
        if (ours(0x0053EE40)) return passedFrame(*c, f); return word("call53EE40", S{channelName(c), bits(f)}); }
    void call18B874(float* position, const float* v, uint32_t angle, int32_t strong, uint32_t id) override {
        w.tag("call18B874", S{w.name(position), w.name(v), World::hex(angle), World::hex(uint32_t(strong)), World::hex(id)});
    }
    void call4E2880(EffectSlot* bow, uint32_t angle, int32_t a, int32_t b, int32_t c, float f) override {
        w.tag("call4E2880", S{bow ? w.name(bow) + "+24" : "24", World::hex(angle), World::hex(uint32_t(a)),
                              World::hex(uint32_t(b)), World::hex(uint32_t(c)), bits(f)});
    }
    int32_t item4Up(PlayerPart5FC* p) override { return word("in54CA3C", S{w.name(p)}); }
    int32_t item7Up(PlayerPart5FC* p) override { return word("in54CC2C", S{w.name(p)}); }
    int32_t item8Up(PlayerPart5FC* p) override { return word("in54CAB4", S{w.name(p)}); }
    int32_t item9Up(PlayerPart5FC* p) override { return word("in54CBB4", S{w.name(p)}); }
    bool isActorType726E8C(EffectSlot* a) override { return word("actorType0", S{w.name(a), "@726E8C"}) != 0; }
    bool isActorType7279C4(Actor* a) override { return word("actorType0", S{w.name(a), "@7279C4"}) != 0; }
    void call147DA0(Actor00725B28* a) override { w.tag("call147DA0", S{w.name(a)}); }
    void call147DBC(Actor00725B28* a) override { w.tag("call147DBC", S{w.name(a)}); }
    void call148354(Actor00725B28* a) override { w.tag("call148354", S{w.name(a)}); }
    void call510288(Actor007279C4* a) override { w.tag("call510288", S{w.name(a)}); }
    void call510388(Actor007279C4* a) override { w.tag("call510388", S{w.name(a)}); }
    uint32_t call148724(int32_t zero, float* position, uint32_t angle, uint32_t id, int32_t strong) override {
        return uint32_t(word("call148724", S{World::hex(uint32_t(zero)), w.name(position), World::hex(angle), World::hex(id),
                                             World::hex(uint32_t(strong))}));
    }
    const Mtx34* call53ED3C(LinkModel* m) override {
        w.tag("call53ED3C", S{w.name(m)});
        return static_cast<const Mtx34*>(w.retPtr("call53ED3C"));
    }
    ActorProfile* actorProfile(uint32_t kind) override {
        w.tag("actorProfile", S{World::hex(kind)});
        return static_cast<ActorProfile*>(w.retPtr("actorProfile"));
    }
    Actor* spawnActor(Placement* sp, int32_t zero) override {
        S args{w.name(sp->profile)};
        for (float f : sp->position) args.push_back(bits(f));
        for (float f : sp->scale) args.push_back(bits(f));
        for (uint32_t v : sp->angles) args.push_back(World::hex(uint32_t(v)));
        args.push_back(bits(sp->arg13));
        for (uint32_t v : {uint32_t(sp->type), uint32_t(sp->m4C)}) args.push_back(World::hex(v));
        for (int16_t h : {int16_t(sp->room), int16_t(sp->m52), int16_t(sp->unique), int16_t(sp->serial)}) args.push_back(World::hex(uint16_t(h)));
        args.push_back(World::hex(sp->m2C0));
        args.push_back("0");   // every other byte: zero (the original's side checks its block)
        args.push_back(World::hex(uint32_t(zero)));
        w.tag("spawnActor", args);
        return static_cast<Actor*>(w.retPtr("spawnActor"));
    }
    void call51E5F8(float*, const float* way, float a, float b) override {
        w.tag("call51E5F8", S{bits(way[0]), bits(way[1]), bits(way[2]), bits(a), bits(b)});
    }
    // Kind 21 (ALBW-244).
    bool mapFlag(uint32_t id, uint32_t bank) override { return word("mapFlag", S{World::hex(id), World::hex(bank)}) != 0; }
    void setLookAt(LinkModel* m, bool on, const float* at, float a, float b) override {
        w.tag("setLookAt", S{w.name(m), on ? "1" : "0", vec(at), bits(a), bits(b)});
    }
    int32_t refindActor(PlayerPartBase* a) override { return word("refindActor", S{w.name(a)}); }
    void actorPlace20(PlayerPartBase* a, float* out) override {
        w.tag("actorPlace20", S{w.name(a), "L"});
        for (int i = 0; i < 3; ++i) {
            const uint32_t v = w.retWord("place");
            std::memcpy(&out[i], &v, 4);
        }
    }
    // A pointer into the action, named by its field (the action lies inside the machine's block, which w.name finds
    // first).
    std::string bufField(const void* p) const {
        for (const link_harness::Block& b : w.blocks)
            if (b.name == "Buf")
                for (const link_harness::Field& f : w.types.at(b.type).fields)
                    if (f.at(b.base) == p) return "Buf+" + f.name;
        return w.name(p);
    }
    void chaseByRate(float* value, float target, float rate, float minStep, float maxStep) override {
        w.tag("chaseByRate", S{bufField(value), bits(target), bits(rate), bits(minStep), bits(maxStep)});
    }
    void playSwordPutIn(sound::SoundSystem* s) override { w.tag("playSwordPutIn", S{w.name(s)}); }
    void footstepSounds(StateAction* a, int32_t anim, float f) override {
        if (ours(0x002D57FC)) return stepSounds(*a, anim, f);
        w.tag("footstepSounds", S{actionName(a), World::hex(uint32_t(anim)), bits(f)});
    }
    void call1E6778(PlayerRail* r, Player* p, uint8_t a, int8_t b, int32_t zero, float f) override {
        w.tag("call1E6778", S{w.name(r), w.name(p), World::hex(a), World::hex(uint32_t(int32_t(b))),
                              World::hex(uint32_t(zero)), bits(f)});
    }
    int32_t call1E5FC4(PlayerRail* r, float* position, uint32_t* angle, int32_t a, int32_t b, float speed) override {
        return word("call1E5FC4", S{w.name(r), w.name(position), w.name(angle), World::hex(uint32_t(a)),
                                    World::hex(uint32_t(b)), bits(speed)});
    }
    // Kind 14 (ALBW-252).
    FaderSet* o712450 = nullptr;
    FaderSet* object712450() override { return o712450; }
    void call4CDB2C(Object0070B728* o, Object0070B728Part44* part) override { w.tag("call4CDB2C", S{w.name(o), w.name(part)}); }
    void call28C76C(LinkModel* m) override { w.tag("call28C76C", S{w.name(m)}); }
    void call3879AC(Object006E62DC* o, const float* p) override {
        w.tag("call3879AC", S{w.name(o), w.name(p), bits(p[0]) + "," + bits(p[1]) + "," + bits(p[2])});
    }
    void call1DE378(Player* p, const float* at, uint32_t angle) override {
        w.tag("call1DE378", S{w.name(p), vec(at), World::hex(angle)});
    }
    void call52138C(const Actor* a, Room* q) override {
        w.tag("call52138C", S{a ? w.name(a) : "0"});
        q->kind = int8_t(w.retWord("query"));
        q->number = int32_t(w.retWord("query"));
        q->m08 = uint16_t(w.retWord("query"));
    }
    Actor* actorByNumber(int32_t n, int32_t zero) override {
        w.tag("actorByNumber", S{World::hex(uint32_t(n)), World::hex(uint32_t(zero))});
        return static_cast<Actor*>(w.retPtr("actorByNumber"));
    }
    bool isActorType72665C(Actor* a) override { return word("actorType0", S{w.name(a), "@72665C"}) != 0; }
    int32_t call520A8C(FaderSet* o) override { return word("call520A8C", S{w.name(o)}); }
    int32_t call520B48(FaderSet* o) override { return word("call520B48", S{w.name(o)}); }
    void entryCall10(sead::TaskBase* e, uint32_t flag) override { w.tag("entry10", S{w.name(e), World::hex(flag)}); }
    void call1DC928(Player* p, int32_t flag) override { w.tag("call1DC928", S{w.name(p), World::hex(uint32_t(flag))}); }
    int32_t call5416A0(Actor* o) override { return word("call5416A0", S{w.name(o)}); }
    int32_t call2FDB08(void* part, int32_t zero) override { return word("call2FDB08", S{w.name(part), World::hex(uint32_t(zero))}); }
    void call2D3110(FlatLink* o, int32_t zero) override { w.tag("call2D3110", S{w.name(o), World::hex(uint32_t(zero))}); }
    void call2E1B70(ViewHandle* h) override { w.tag("call2E1B70", S{bufField(h)}); }
    void call1E4090(Actor00726954* a, int32_t one) override { w.tag("call1E4090", S{w.name(a), World::hex(uint32_t(one))}); }
    void call3249B4(Actor00726954* a) override { w.tag("call3249B4", S{w.name(a)}); }
    void call4A8304(CollisionMgr* o, Collider* c) override { w.tag("call4A8304", S{w.name(o), w.name(c)}); }
    void call150A84Name(Actor006F64F4* a, const sead::SafeString& name, int32_t zero) override {
        w.tag("call150A84", S{w.name(a), World::text(name.cstr()), World::hex(uint32_t(zero))});
    }
    // Kind 14's fissure (ALBW-254). [0x0070BB80], [0x0070B960], [0x0070BC60] and [0x0070BC28] as `global` sets them;
    // the byte at 0x007128A8 ours, shown by `byte7128A8`.
    display::PostEffectHolder* o70BB80 = nullptr;
    display::RenderSingleton* o70B960 = nullptr;
    void* o70BC60 = nullptr;
    void* o70BC28 = nullptr;
    int8_t b7128A8 = 0;
    static std::string hx(int32_t v) { return World::hex(uint32_t(v)); }
    void call1FE4C0(PlayerContacts* p) override { w.tag("call1FE4C0", S{w.name(p)}); }
    void call1E45E0(WallWay* at) override {   // writes the case's `ret remade` word over the record's first four bytes
        w.tag("call1E45E0", S{w.name(at)});
        const uint32_t v = w.retWord("remade");
        std::memcpy(at->m00, &v, 4);
    }
    PointTriples* call2C1658(display::ModelInstance2* o) override {
        w.tag("call2C1658", S{w.name(o)});
        return static_cast<PointTriples*>(w.retPtr("call2C1658"));
    }
    display::PostEffectHolder* object70BB80() override { return o70BB80; }
    void call27033C(display::PostEffectHolder* o, const sead::SafeString& name, const uint8_t* a, int32_t b) override {
        w.tag("call27033C", S{w.name(o), World::text(name.cstr()), w.name(a), hx(b)});
    }
    void call270784(display::PostEffectHolder* o, int32_t n) override { w.tag("call270784", S{w.name(o), hx(n)}); }
    void call270878(display::PostEffectHolder* o, int32_t n) override { w.tag("call270878", S{w.name(o), hx(n)}); }
    void call270954(display::PostEffectHolder* o) override { w.tag("call270954", S{w.name(o)}); }
    void call2706E0(display::PostEffectHolder* o, int32_t n) override { w.tag("call2706E0", S{w.name(o), hx(n)}); }
    void call1696F8(display::ModelAnimator* o, const display::AnimatorRequest& l) override {
        const display::AnimatorRequest::Play& e = l.plays[0];
        w.tag("call1696F8", S{w.name(o), hx(l.count), hx(l.kRoom), hx(e.number), bits(e.from), bits(e.rate), bits(e.last),
                              bits(e.m10), World::hex(uint8_t(e.loop)), hx(l.frames), World::hex(l.keep)});
    }
    void call271D94() override { w.tag("call271D94", S{w.name(o70BC60)}); }
    display::RenderSingleton* object70B960() override { return o70B960; }
    int8_t* byte7128A8() override { return &b7128A8; }
    void call4102BC(int32_t a, int32_t b) override { w.tag("call4102BC", S{hx(a), hx(b)}); }
    int32_t call584B94(Object0070B728* o, uint32_t flag) override { return word("call584B94", S{w.name(o), World::hex(flag)}); }
    void call4CDF40(Object0070B728* o, uint32_t id, uint32_t on) override {
        w.tag("call4CDF40", S{w.name(o), World::hex(id), World::hex(on)});
    }
    display::BchResource* call504D48(const albw::display::RenderMgr::LoadArg& a) override {
        const sead::ResourceLoadArg& r = a.arg;
        w.tag("call504D48", S{w.name(o70BC28), World::text(r.path.cstr()), w.name(r.heap), w.name(r.heap2), hx(r.alignment),
                              hx(r.loadAlignment), w.name(r.loadBuffer), World::hex(r.loadBufferSize), w.name(r.factory),
                              w.name(r.device), World::hex(r.divSize), World::text(r.archiveName.cstr()), World::hex(r.b34),
                              World::hex(r.b35), World::hex(r.b36), World::hex(r.b37), World::hex(r.b38),
                              World::text(a.name.cstr()), w.name(a.heap), w.name(a.device), World::hex(a.m4C)});
        return static_cast<display::BchResource*>(w.retPtr("call504D48"));
    }
    void call568068(const display::BchAnimation& d, display::BchBonePose* out, int32_t flag, float frame) override {
        w.tag("call568068", S{w.name(d.h3d), w.name(out), hx(flag), bits(frame)});
        for (float& f : out->scale) f = word32f(w.retWord("sample"));
        for (float& f : out->matrix) f = word32f(w.retWord("sample"));
    }
    static float word32f(uint32_t u) {
        float f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    int32_t call540304(sound::SoundSystem* s) override { return word("call540304", S{w.name(s)}); }
    int32_t call58843C(sound::SoundSystem* s, const albw::Room* r) override { return word("call58843C", S{w.name(s), w.name(r)}); }
    void call4EC4FC(sound::SoundSystem* s, int32_t a, int32_t b) override { w.tag("call4EC4FC", S{w.name(s), hx(a), hx(b)}); }
    void call587B50(sound::SoundSystem* s, const sead::SafeString& name, int32_t zero) override {
        w.tag("call587B50", S{w.name(s), World::text(name.cstr()), hx(zero)});
    }
    void call296098(sound::MusicMachine2* o) override { w.tag("call296098", S{w.name(o)}); }
    void call2964B8(sound::MusicMachine2* o, uint32_t n) override { w.tag("call2964B8", S{w.name(o), World::hex(n)}); }
    void framed(uint32_t handler, int16_t state, uint32_t flag) override {
        w.tag("frame", S{World::hex(handler), World::hex(uint16_t(state)), World::hex(flag)});
    }
    void hit(uint32_t handler) override { w.tag("hit", S{World::hex(handler)}); }
    void built(uint32_t constructor) override { w.tag("ctor", S{World::hex(constructor)}); }
    void left(uint32_t destructor) override { w.tag("leave", S{World::hex(destructor)}); }
    void entered(uint32_t handler, const StateChange& c) override {
        S args{World::hex(handler), World::hex(uint16_t(c.from)), World::hex(uint16_t(c.to)), World::hex(c.fromKind),
               World::hex(c.toKind)};
        for (int i = 0; i < 8; ++i) args.push_back(World::hex(c.params.get32(4 * i)));
        w.tag("enter", args);
    }
};

// The +0x61C machine's owner in the tests (the `mgr61c` command): its handlers tag what they are given.
World* g_mgrWorld = nullptr;
SlotHost* g_slotHost = nullptr;
struct TestOwner61C : SlitImage {
    TestOwner61C() : SlitImage(*g_slotHost) {}
    void enter0() { g_mgrWorld->tag("mgrEnter", {}); }
    void exitAny(int32_t next) { g_mgrWorld->tag("mgrExit", {World::hex(uint32_t(next))}); }
};

// A field of one kind's action, found through the machine's slot: null while the action is of another kind.
#define KIND_FIELD(K, NAME, KIND, MEMBER)                                                                      \
    link_harness::Field{NAME, KIND, [](void* o) -> void* {                                                    \
        K* k = std::get_if<K>(static_cast<StateAction*>(o)->machine->slot);                                  \
        return k ? static_cast<void*>(&k->MEMBER) : nullptr;                                                  \
    }}

void addMachine(World& w, MachineHost& host) {
    using link_harness::plain;
    using link_harness::raw;
    w.types["A410"] = raw<Collider>({LINK_FIELD(Collider, "m10", 'p', fileShape), LINK_FIELD(Collider, "m18", 'p', shape)});
    struct ActorEntry { Actor* actor; };
    w.types["Entry"] = plain<ActorEntry>({LINK_FIELD(ActorEntry, "e", 'p', actor)});
    w.types["Model2"] = raw<LinkModel>({LINK_FIELD(LinkModel, "m3C", 'p', upper.owner),
        LINK_FIELD(LinkModel, "m4C", 'p', upper.animator), LINK_FIELD(LinkModel, "m6C", 'p', lower.animator),
        LINK_FIELD(LinkModel, "m50", 'h', upper.m14), LINK_FIELD(LinkModel, "m52", 'h', upper.number),
        LINK_FIELD(LinkModel, "m5C", 'p', lower.owner), LINK_FIELD(LinkModel, "mC8", 'b', mC8),
        LINK_FIELD(LinkModel, "mFC", 'f', mFC), LINK_FIELD(LinkModel, "m100", 'f', m100)});
    // An actor, as the kinds he can do something with have it; the stairs and what he falls in have other fields where a swinging
    // door has its own, and are types of their own. None is of its class for a dynamic_cast: the case says of what class it is.
    using Door = Actor00726954;
    using Stairs = Actor0072665C;
    using Pit = Actor00725F18;
    const auto common = [](std::vector<link_harness::Field> own) {
        std::vector<link_harness::Field> f = {
            LINK_FIELD(Actor006F64F4, "m2E", 'h', record.arg1), LINK_FIELD(Actor006F64F4, "m30", 'h', record.arg2),
            LINK_FIELD(Actor006F64F4, "m32", 'h', record.arg3), LINK_FIELD(Actor006F64F4, "m50", 'u', record.m4C),
            LINK_FIELD(Actor006F64F4, "m2CC", 'u', m2CC), LINK_FIELD(Actor006F64F4, "m3D0", 'f', m3D0[0]),
            LINK_FIELD(Actor006F64F4, "m3D4", 'f', m3D0[1]), LINK_FIELD(Actor006F64F4, "m3D8", 'f', m3D0[2]),
            LINK_FIELD(Actor006F64F4, "m3E8", 'u', m3E8)};
        f.insert(f.end(), own.begin(), own.end());
        return f;
    };
    w.types["Actor"] = raw<Door>(common({LINK_FIELD(Door, "m484", 'p', m484), LINK_FIELD(Door, "m494", 'b', m494),
                                         LINK_FIELD(Door, "m4A8", 'b', m4A8), LINK_FIELD(Door, "m4A9", 'b', m4A9),
                                         LINK_FIELD(Door, "m4AA", 'b', m4AA)}));
    w.types["Stairs"] = raw<Stairs>(common({LINK_FIELD(Stairs, "m40C", 'p', collider)}));
    w.types["Pit"] = raw<Pit>(common({LINK_FIELD(Pit, "m410", 'p', m410)}));
    w.types["Warp"] = raw<Actor00725FB8>(common({LINK_FIELD(Actor00725FB8, "m478", 'b', m478)}));
    w.types["P610"] = raw<PlayerPart610>({LINK_FIELD(PlayerPart610, "m10", 'b', m10), LINK_FIELD(PlayerPart610, "m18", 'p', m18)});
    w.types["Rail"] = plain<albw::player::Rail>({LINK_FIELD(albw::player::Rail, "m20", 'u', m20), LINK_FIELD(albw::player::Rail, "m28", 'p', m28)});
    w.types["RailPt"] = plain<albw::player::RailPoint>({LINK_FIELD(albw::player::RailPoint, "m18", 'f', m18[0]), LINK_FIELD(albw::player::RailPoint, "m1C", 'f', m18[1]),
                                          LINK_FIELD(albw::player::RailPoint, "m20", 'f', m18[2])});
    // A stage's rails, as kind 20 and 0x005469FC read them; a list of either is a block of Ptr.
    w.types["SRails"] = plain<StageRails>({LINK_FIELD(StageRails, "count", 'u', ptrNum), LINK_FIELD(StageRails, "list", 'p', ptrs)});
    w.types["SRail"] = plain<albw::Rail>({LINK_FIELD(albw::Rail, "count", 'u', points.ptrNum), LINK_FIELD(albw::Rail, "list", 'p', points.ptrs)});
    {
        link_harness::Type t;
        t.size = sizeof(albw::RailPoint);
        t.make = [](int n) -> void* {
            auto* const room = static_cast<albw::RailPoint*>(::operator new(sizeof(albw::RailPoint) * size_t(n)));
            for (int i = 0; i < n; ++i) new (room + i) albw::RailPoint(0, i);
            return room;
        };
        for (int i = 0; i < 9; ++i) {
            char name[8];
            std::snprintf(name, sizeof name, "m%X", 0x18 + 4 * i);
            t.fields.push_back(link_harness::Field{name, 'f', [i](void* o) -> void* {
                albw::RailPoint* const p = static_cast<albw::RailPoint*>(o);
                return i < 3 ? &p->position[i] : &p->handles[(i - 3) / 3][i % 3];
            }});
        }
        w.types["SRailPt"] = t;
    }
    w.types["Entrance"] = plain<StageEntrance>({});
    w.types["AShape"] = raw<BallShape>({LINK_FIELD(BallShape, "m34", 'f', boxMin[0]), LINK_FIELD(BallShape, "m38", 'f', boxMin[1]),
                                       LINK_FIELD(BallShape, "m3C", 'f', boxMin[2]), LINK_FIELD(BallShape, "m40", 'f', boxMax[0]),
                                       LINK_FIELD(BallShape, "m44", 'f', boxMax[1]), LINK_FIELD(BallShape, "m48", 'f', boxMax[2])});
    w.types["O70FB60"] = raw<Object0070FB60>({LINK_FIELD(Object0070FB60, "m1C", 'p', m1C)});
    w.types["P618"] = raw<PlayerPart618>({LINK_FIELD(PlayerPart618, "m30", 'u', m30)});
    w.types["Vec3"] = plain<Vec3f>({LINK_FIELD(Vec3f, "x", 'f', v[0]), LINK_FIELD(Vec3f, "y", 'f', v[1]), LINK_FIELD(Vec3f, "z", 'f', v[2])});
    w.types["P604"] = raw<PlayerPart604>({LINK_FIELD(PlayerPart604, "m28", 'p', m28), LINK_FIELD(PlayerPart604, "m166", 'b', m166), LINK_FIELD(PlayerPart604, "m52C", 'b', m52C), LINK_FIELD(PlayerPart604, "m52A", 'b', m52A),
                                        LINK_FIELD(PlayerPart604, "m168", 'b', m168), LINK_FIELD(PlayerPart604, "m16B", 'b', m16B),
                                        LINK_FIELD(PlayerPart604, "m324", 'b', ground.flags), LINK_FIELD(PlayerPart604, "m170", 'f', m170[0]),
                                        LINK_FIELD(PlayerPart604, "m174", 'f', m170[1]), LINK_FIELD(PlayerPart604, "m178", 'f', m170[2]),
                                        LINK_FIELD(PlayerPart604, "m328", 'u', ground.m04), LINK_FIELD(PlayerPart604, "m33C", 'b', ground.kind),
                                        LINK_FIELD(PlayerPart604, "m4B8", 'b', m4B8), LINK_FIELD(PlayerPart604, "m4F4", 'f', m4F4),
                                        LINK_FIELD(PlayerPart604, "m4F8", 'u', m4F8), LINK_FIELD(PlayerPart604, "m510", 'f', m510[0]),
                                        LINK_FIELD(PlayerPart604, "m514", 'f', m510[1]), LINK_FIELD(PlayerPart604, "m518", 'f', m510[2]),
                                        LINK_FIELD(PlayerPart604, "m528", 'b', m528), LINK_FIELD(PlayerPart604, "m52B", 'b', m52B),
                                        LINK_FIELD(PlayerPart604, "m44", 'p', speed), LINK_FIELD(PlayerPart604, "m4C", 'p', wall),
                                        LINK_FIELD(PlayerPart604, "m4C0", 'f', m4C0[0]), LINK_FIELD(PlayerPart604, "m4C4", 'f', m4C0[1]),
                                        LINK_FIELD(PlayerPart604, "m4C8", 'f', m4C0[2]), LINK_FIELD(PlayerPart604, "m4CC", 'f', m4CC)});
    w.types["Wall"] = plain<WallWay>({LINK_FIELD(WallWay, "m4", 'u', m04)});
    w.types["Sound"] = raw<sound::SoundSystem>({LINK_FIELD(sound::SoundSystem, "m58", 'p', player),
                                               LINK_FIELD(sound::SoundSystem, "m7C", 'b', m78[4]),
                                               LINK_FIELD(sound::SoundSystem, "m40", 'p', ring40),
                                               LINK_FIELD(sound::SoundSystem, "m4C", 'p', machine2),
                                               LINK_FIELD(sound::SoundSystem, "m7D", 'b', m78[5])});
    w.types["SoundP40"] = raw<sound::Ring106FC4>({LINK_FIELD(sound::Ring106FC4, "m84", 'b', m84)});
    // The fissure's crossing (ALBW-254).
    w.types["O7142C8"] = raw<Object007142C8>({LINK_FIELD(Object007142C8, "m33E", 'h', m33E)});
    w.types["O70B960"] = raw<display::RenderSingleton>({LINK_FIELD(display::RenderSingleton, "m2C1E", 'b', m2C18[6])});
    w.types["O70BB80"] = raw<display::PostEffectHolder>({LINK_FIELD(display::PostEffectHolder, "m1C", 'p', m1C)});
    w.types["BB80c"] = raw<display::PostEffectFilter>({LINK_FIELD(display::PostEffectFilter, "mC", 'p', animator)});
    w.types["BB80cc"] = raw<display::ModelAnimator>({LINK_FIELD(display::ModelAnimator, "m4", 'u', tableSize)});
    w.types["P604_28"] = raw<FlatLink>({LINK_FIELD(FlatLink, "m8", 'p', painting)});
    {
        std::vector<link_harness::Field> f;
        static const char* const kNames[12] = {"a0", "a1", "a2", "a3", "a4", "a5", "a6", "a7", "a8", "a9", "aA", "aB"};
        for (int i = 0; i < 12; ++i)
            f.push_back(link_harness::Field{kNames[i], 'f', [i](void* o) -> void* {
                return &static_cast<display::ModelInstance2*>(o)->matrix1F0[i];
            }});
        w.types["P604_28_8"] = raw<display::ModelInstance2>(f);
    }
    w.types["Pts"] = plain<PointTriples>({LINK_FIELD(PointTriples, "count", 'u', count), LINK_FIELD(PointTriples, "list", 'p', list)});
    {
        std::vector<link_harness::Field> f;
        static const char* const kNames[9] = {"x0", "y0", "z0", "x1", "y1", "z1", "x2", "y2", "z2"};
        for (int i = 0; i < 9; ++i)
            f.push_back(link_harness::Field{kNames[i], 'f', [i](void* o) -> void* { return static_cast<float*>(o) + i; }});
        link_harness::Type t;
        t.size = 9 * sizeof(float);
        t.make = [](int n) -> void* { return new float[size_t(n) * 9](); };
        t.fields = f;
        w.types["Pt9"] = t;
    }
    w.types["SlitAnims"] = raw<display::BchResource>({LINK_FIELD(display::BchResource, "count", 'u', animations.ptrNum),
                                                     LINK_FIELD(display::BchResource, "list", 'p', animations.ptrs)});
    // An animation's record: a file of its own that holds nothing else, so the animation's `h3d` is the block.
    struct OneRecord {
        display::H3dResource h3d;
        uint8_t bytes[0xC] = {};
    };
    w.types["SlitAnim"] = plain<display::BchAnimation>({LINK_FIELD(display::BchAnimation, "data", 'p', h3d)});
    link_harness::Type one = plain<OneRecord>({LINK_FIELD(OneRecord, "m4", 'b', bytes[4]), LINK_FIELD(OneRecord, "m8", 'f', bytes[8])});
    one.make = [](int n) -> void* {
        OneRecord* const made = new OneRecord[size_t(n)]();
        for (int i = 0; i < n; ++i)
            made[i].h3d.sections[0].host = made[i].bytes;
        return made;
    };
    w.types["SlitAnimData"] = one;
    w.types["HitNode"] = plain<HitNode>({LINK_FIELD(HitNode, "m0", '-', id), LINK_FIELD(HitNode, "m8", 'u', m8)});
    {
        link_harness::Type t = plain<HitNode*>({});
        t.fields.push_back(link_harness::Field{"p", 'p', [](void* o) -> void* { return o; }});
        w.types["Ptr"] = t;
    }
    w.types["P5F4"] = raw<PlayerContacts>({LINK_FIELD(PlayerContacts, "m30", 'f', m30[0]), LINK_FIELD(PlayerContacts, "m34", 'f', m30[1]),
                                        LINK_FIELD(PlayerContacts, "m38", 'f', m30[2]), LINK_FIELD(PlayerContacts, "m54", 'f', m54[0]),
                                        LINK_FIELD(PlayerContacts, "m58", 'f', m54[1]), LINK_FIELD(PlayerContacts, "m5C", 'f', m54[2]),
                                        LINK_FIELD(PlayerContacts, "m3B40", 'f', m3B40[0]), LINK_FIELD(PlayerContacts, "m3B44", 'f', m3B40[1]),
                                        LINK_FIELD(PlayerContacts, "m3B48", 'f', m3B40[2]), LINK_FIELD(PlayerContacts, "m3B58", 'f', m3B58[0]),
                                        LINK_FIELD(PlayerContacts, "m3B5C", 'f', m3B58[1]), LINK_FIELD(PlayerContacts, "m3B60", 'f', m3B58[2]),
                                        LINK_FIELD(PlayerContacts, "m3B4C", 'f', m3B4C[0]), LINK_FIELD(PlayerContacts, "m3B50", 'f', m3B4C[1]),
                                        LINK_FIELD(PlayerContacts, "m3B54", 'f', m3B4C[2]), LINK_FIELD(PlayerContacts, "m3B64", 'f', m3B64[0]), LINK_FIELD(PlayerContacts, "m3B68", 'f', m3B64[1]),
                                        LINK_FIELD(PlayerContacts, "m3B6C", 'f', m3B64[2])});
    w.types["Item"] = plain<ButtonSlot>({LINK_FIELD(ButtonSlot, "m7", 'b', m07)});
    w.types["Obj70BB18"] = plain<Object70BB18>({LINK_FIELD(Object70BB18, "m90", 'u', m90), LINK_FIELD(Object70BB18, "m98", 'p', m98),
                                                LINK_FIELD(Object70BB18, "mFA9", 'b', mFA9), LINK_FIELD(Object70BB18, "mFAA", 'b', mFAA)});
    w.types["BB18E"] = plain<Object70BB18Entry>({LINK_FIELD(Object70BB18Entry, "m20", 'p', m20),
                                                 LINK_FIELD(Object70BB18Entry, "m24", 'p', m24)});
    {
        std::vector<link_harness::Field> f;
        for (int i = 0; i < 15; ++i) {
            char name[8];
            std::snprintf(name, sizeof name, "m%X", 0x10 + 4 * i);
            f.push_back(link_harness::Field{name, 'p', [i](void* o) -> void* { return &static_cast<FaderSet*>(o)->tasks[i]; }});
        }
        w.types["Obj712450"] = raw<FaderSet>(f);
    }
    w.types["Entry712"] = raw<sead::Task>({LINK_FIELD(sead::Task, "m1E9", 'b', m1E9)});
    w.types["StickC8"] = raw<sead::ControllerBase>({LINK_FIELD(sead::ControllerBase, "m118", 'f', leftStick[0]),
                                                   LINK_FIELD(sead::ControllerBase, "m11C", 'f', leftStick[1])});
    w.types["Mgr61C"] = plain<TestOwner61C>({LINK_FIELD(TestOwner61C, "count", 'u', state.count),
                                             LINK_FIELD(TestOwner61C, "current", 'b', state.current),
                                             LINK_FIELD(TestOwner61C, "previous", 'b', state.previous)});
    w.types["Game"] = raw<Object00706E20>({LINK_FIELD(Object00706E20, "m3DBC0", 'p', begin),
                                            LINK_FIELD(Object00706E20, "m3DBC8", 'p', end)});
    w.types["Hit"] = plain<HitInfo>({LINK_FIELD(HitInfo, "m0", 'b', m0), LINK_FIELD(HitInfo, "m1", 'b', m1),
                                     LINK_FIELD(HitInfo, "kind", 'b', kind), LINK_FIELD(HitInfo, "m3", 'b', m3),
                                     LINK_FIELD(HitInfo, "m10", 'h', m10), LINK_FIELD(HitInfo, "m14", 'f', m14)});
    w.types["Hits"] = plain<HitReceiver>({LINK_FIELD(HitReceiver, "m340", 'f', m340[0]), LINK_FIELD(HitReceiver, "m344", 'f', m340[1]),
                                          LINK_FIELD(HitReceiver, "m348", 'f', m340[2]), LINK_FIELD(HitReceiver, "m34C", 'u', m34C),
                                          LINK_FIELD(HitReceiver, "m350", 'p', m350), LINK_FIELD(HitReceiver, "m354", 'f', m354[0]),
                                          LINK_FIELD(HitReceiver, "m358", 'f', m354[1]), LINK_FIELD(HitReceiver, "m35C", 'f', m354[2]),
                                          LINK_FIELD(HitReceiver, "m360", 'f', m360[0]), LINK_FIELD(HitReceiver, "m364", 'f', m360[1]),
                                          LINK_FIELD(HitReceiver, "m368", 'f', m360[2]), LINK_FIELD(HitReceiver, "m370", 'u', m370),
                                          LINK_FIELD(HitReceiver, "mD4", '-', ahead), LINK_FIELD(HitReceiver, "m130", '-', around),
                                          LINK_FIELD(HitReceiver, "m278", 'u', target.number), LINK_FIELD(HitReceiver, "m374", '-', onAhead),
                                          LINK_FIELD(HitReceiver, "m384", '-', onAround), LINK_FIELD(HitReceiver, "m394", 'u', m394),
                                          LINK_FIELD(HitReceiver, "m39C", 'p', m39C), LINK_FIELD(HitReceiver, "m3A0", 'p', m3A0),
                                          LINK_FIELD(HitReceiver, "m5D2", 'b', m5D2),
                                          LINK_FIELD(HitReceiver, "m10", 'p', player), LINK_FIELD(HitReceiver, "m1C", '-', body),
                                          LINK_FIELD(HitReceiver, "m78", '-', head), LINK_FIELD(HitReceiver, "m18C", '-', guard),
                                          LINK_FIELD(HitReceiver, "m1B4", 'h', guard.flags), LINK_FIELD(HitReceiver, "m1B8", 'u', guard.m2C),
                                          LINK_FIELD(HitReceiver, "m32C", '-', onHit), LINK_FIELD(HitReceiver, "m5A8", '-', onGuarded),
                                          LINK_FIELD(HitReceiver, "m5B8", '-', on362198), LINK_FIELD(HitReceiver, "m33F", 'b', m33F),
                                          LINK_FIELD(HitReceiver, "m5C8", 'p', m5C8[0]), LINK_FIELD(HitReceiver, "m5CC", 'p', m5C8[1]),
                                          LINK_FIELD(HitReceiver, "m5D0", 'b', m5D0), LINK_FIELD(HitReceiver, "m5D1", 'b', m5D1)});
    w.types["Room"] = plain<albw::Object00709DF8>({LINK_FIELD(albw::Object00709DF8, "m18", 'b', room.kind),
                                                   LINK_FIELD(albw::Object00709DF8, "m1C", 'u', room.number),
                                                   LINK_FIELD(albw::Object00709DF8, "m20", 'h', room.m08)});
    // The part at the machine's +0x70, read at the original's offset (its code is outside the machine, so it is raw memory here).
    link_harness::Type p70 = plain<uint8_t[0x84]>({});
    p70.fields = {link_harness::Field{"m7C", 'b', [](void* o) -> void* { return static_cast<uint8_t*>(o) + 0x7C; }}};
    w.types["Part70"] = p70;
    w.types["ObjD4"] = raw<Door>({LINK_FIELD(Door, "m2E", 'h', record.arg1)});
    w.types["Busy"] = raw<Object0070B728>({LINK_FIELD(Object0070B728, "m44", 'p', m44), LINK_FIELD(Object0070B728, "mC8", 'p', mC8)});
    w.types["Obj8E0"] = raw<Object0070C8E0>({LINK_FIELD(Object0070C8E0, "m10", 'f', m10[0]), LINK_FIELD(Object0070C8E0, "m14", 'f', m10[1]),
                                             LINK_FIELD(Object0070C8E0, "m18", 'f', m10[2]), LINK_FIELD(Object0070C8E0, "m28", 'u', m28),
                                             LINK_FIELD(Object0070C8E0, "m32", 'h', m2E[2]), LINK_FIELD(Object0070C8E0, "m38", 'p', stage)});
    w.types["Obj998"] = raw<PlayCamera>({LINK_FIELD(PlayCamera, "m18", 'p', view)});
    w.types["Obj998b"] = raw<CameraView>({LINK_FIELD(CameraView, "m188", 'u', keep),
                                                    LINK_FIELD(CameraView, "m1BC", 'f', poseTarget[0])});
    std::vector<link_harness::Field> a = {LINK_FIELD(StateAction, "request", 'h', request)};
    for (int i = 0; i < 8; ++i)
        a.push_back(link_harness::Field{"p" + std::to_string(i), 'u', [i](void* o) -> void* {
            return &static_cast<StateAction*>(o)->params.bytes[4 * i]; }});   // read as a word by the harness
    for (link_harness::Field f : {LINK_FIELD(StateAction, "player", 'p', player), LINK_FIELD(StateAction, "machine", 'p', machine),
             LINK_FIELD(StateAction, "position", 'p', position), LINK_FIELD(StateAction, "m34", 'p', m34),
             LINK_FIELD(StateAction, "m38", 'p', m38), LINK_FIELD(StateAction, "angle", 'p', angle),
             LINK_FIELD(StateAction, "m40", 'p', m40), LINK_FIELD(StateAction, "m44", 'p', m44),
             LINK_FIELD(StateAction, "m48", 'p', m48), LINK_FIELD(StateAction, "model", 'p', model),
             LINK_FIELD(StateAction, "m50", 'p', m50), LINK_FIELD(StateAction, "m54", 'p', m54),
             LINK_FIELD(StateAction, "m58", 'u', m58), LINK_FIELD(StateAction, "m5C", 'u', m5C),
             LINK_FIELD(StateAction, "m60", 'f', m60)})
        a.push_back(f);
    // Each ported kind's own fields, dumped only while the action is of that kind (on the original's side, while the
    // buffer holds that kind's vtable).
    for (link_harness::Field f : {KIND_FIELD(WaitAction, "m70", 'b', m70), KIND_FIELD(WaitAction, "m71", 'b', m71),
             KIND_FIELD(WaitAction, "m74", 'b', m74), KIND_FIELD(WaitAction, "m78", 'u', m78),
             KIND_FIELD(WaitAction, "m7C", 'u', m7C), KIND_FIELD(WaitAction, "m80", 'u', m80),
             KIND_FIELD(WaitAction, "m84", 'u', m84), KIND_FIELD(WaitAction, "m88", 'f', m88),
             KIND_FIELD(FireRodAction, "k4m70", 'b', m70), KIND_FIELD(FireRodAction, "k4m71", 'b', m71),
             KIND_FIELD(BowAction, "k5m70", 'p', m70), KIND_FIELD(BowAction, "k5m74", 'b', m74),
             KIND_FIELD(BowAction, "k5m78", 'f', m78), KIND_FIELD(BowAction, "k5m7C", 'f', m7C),
             KIND_FIELD(BowAction, "k5m80", 'f', m80), KIND_FIELD(BoomerangAction, "k10m70", 'u', m70),
             KIND_FIELD(SandRodAction, "k12m70", 'u', m70),
             KIND_FIELD(DoorAction, "k18m70", 'u', m70), KIND_FIELD(DoorAction, "k18m74", 'b', m74),
             KIND_FIELD(DoorAction, "k18m78", 'u', m78), KIND_FIELD(DoorAction, "k18m7C", 'f', m7C[0]),
             KIND_FIELD(DoorAction, "k18m80", 'f', m7C[1]), KIND_FIELD(DoorAction, "k18m84", 'f', m7C[2]),
             KIND_FIELD(DoorAction, "k18m88", 'f', m88[0]), KIND_FIELD(DoorAction, "k18m8C", 'f', m88[1]),
             KIND_FIELD(DoorAction, "k18m90", 'f', m88[2]), KIND_FIELD(DoorAction, "k18m94", 'b', m94),
             KIND_FIELD(DoorAction, "k18m98", 'u', m98),
             KIND_FIELD(SceneAction, "k20m70", 'p', rail),
             KIND_FIELD(SceneAction, "k20m74", 'b', m74),
             KIND_FIELD(SceneAction, "k20m75", 'b', m75),
             KIND_FIELD(SceneAction, "k20m76", 'b', m76),
             KIND_FIELD(SceneAction, "k20m77", 'b', m77),
             KIND_FIELD(SceneAction, "k20m78", 'b', m78),
             KIND_FIELD(SceneAction, "k20m7C", 'u', m7C),
             KIND_FIELD(SceneAction, "k20m80", 'f', m80[0]),
             KIND_FIELD(SceneAction, "k20m84", 'f', m80[1]),
             KIND_FIELD(SceneAction, "k20m88", 'f', m80[2]),
             KIND_FIELD(SceneAction, "k20m8C", 'f', m8C),
             KIND_FIELD(SceneAction, "k20m90", 'u', actor),
             KIND_FIELD(SceneAction, "k20m94", 'f', m94[0]),
             KIND_FIELD(SceneAction, "k20m98", 'f', m94[1]),
             KIND_FIELD(SceneAction, "k20m9C", 'f', m94[2]),
             KIND_FIELD(SceneAction, "k20mA0", 'u', mA0),
             KIND_FIELD(SceneAction, "k20mA4", 'f', mA4),
             KIND_FIELD(SceneAction, "k20mA8", 'f', mA8[0]),
             KIND_FIELD(SceneAction, "k20mAC", 'f', mA8[1]),
             KIND_FIELD(SceneAction, "k20mB0", 'f', mA8[2]),
             KIND_FIELD(SceneAction, "k20mB4", 'u', mB4),
             KIND_FIELD(SceneAction, "k20mF0", 'p', cover.machine),
             KIND_FIELD(SceneAction, "k20mF4", 'p', cover.place),
             KIND_FIELD(SceneAction, "k20mF8", 'b', mF8),
             KIND_FIELD(SceneAction, "k20mF9", 'b', mF9),
             KIND_FIELD(SceneAction, "k20mFA", 'b', mFA),
             KIND_FIELD(SceneAction, "k20mFB", 'b', mFB),
             KIND_FIELD(SceneAction, "k20mFC", 'b', mFC),
             KIND_FIELD(SceneAction, "k20mFD", 'b', mFD),
             KIND_FIELD(SceneAction, "k20m100", 'f', m100[0]),
             KIND_FIELD(SceneAction, "k20m104", 'f', m100[1]),
             KIND_FIELD(SceneAction, "k20m108", 'f', m100[2]),
             KIND_FIELD(SceneAction, "k20m10C", 'f', m10C[0]),
             KIND_FIELD(SceneAction, "k20m110", 'f', m10C[1]),
             KIND_FIELD(SceneAction, "k20m114", 'f', m10C[2]),
             KIND_FIELD(SceneAction, "k20m118", 'f', m118[0]),
             KIND_FIELD(SceneAction, "k20m11C", 'f', m118[1]),
             KIND_FIELD(SceneAction, "k20m120", 'f', m118[2]),
             KIND_FIELD(SceneAction, "k20m124", 'h', m124),
             KIND_FIELD(SceneAction, "k20m128", 'u', m128),
             KIND_FIELD(SceneAction, "k20m12C", 'b', m12C),
             link_harness::Field{"k20mFE", 'h', [](void* o) -> void* {   // the constructor leaves it: seen once it is written
                 SceneAction* k = std::get_if<SceneAction>(static_cast<StateAction*>(o)->machine->slot);
                 return k && k->mFD == 3 ? &k->mFE : nullptr;
             }},
             KIND_FIELD(TalkAction, "k21m70", 'p', rail), KIND_FIELD(TalkAction, "k21m74", 'u', m74),
             KIND_FIELD(TalkAction, "k21m78", 'u', m78), KIND_FIELD(TalkAction, "k21m7C", 'f', m7C[0]),
             KIND_FIELD(TalkAction, "k21m80", 'f', m7C[1]), KIND_FIELD(TalkAction, "k21m84", 'f', m7C[2]),
             KIND_FIELD(TalkAction, "k21m88", 'b', m88), KIND_FIELD(TalkAction, "k21m89", 'b', m89),
             KIND_FIELD(TalkAction, "k21m8A", 'b', m8A), KIND_FIELD(TalkAction, "k21m8B", 'b', m8B),
             KIND_FIELD(TalkAction, "k21m8C", 'h', m8C), KIND_FIELD(TalkAction, "k21m8E", 'h', m8E),
             KIND_FIELD(TalkAction, "k21m90", 'h', m90), KIND_FIELD(TalkAction, "k21m94", 'f', m94),
             KIND_FIELD(TalkAction, "k21m98", 'b', m98), KIND_FIELD(TalkAction, "k21m9C", 'u', m9C),
             KIND_FIELD(TalkAction, "k21mA0", 'f', mA0), KIND_FIELD(TalkAction, "k21mA4", 'f', mA4),
             KIND_FIELD(TalkAction, "k21mA8", 'b', mA8),
             KIND_FIELD(StageAction, "k14m70", 'f', m70[0]), KIND_FIELD(StageAction, "k14m74", 'f', m70[1]),
             KIND_FIELD(StageAction, "k14m78", 'f', m70[2]), KIND_FIELD(StageAction, "k14m7C", 'f', m7C[0]),
             KIND_FIELD(StageAction, "k14m80", 'f', m7C[1]), KIND_FIELD(StageAction, "k14m84", 'f', m7C[2]),
             KIND_FIELD(StageAction, "k14m88", 'b', m88), KIND_FIELD(StageAction, "k14m89", 'b', m89),
             KIND_FIELD(StageAction, "k14m8A", 'b', m8A), KIND_FIELD(StageAction, "k14m8B", 'b', m8B),
             KIND_FIELD(StageAction, "k14m8C", 'b', m8C), KIND_FIELD(StageAction, "k14m8D", 'b', m8D),
             KIND_FIELD(StageAction, "k14m90", 'p', m90),
             KIND_FIELD(StageAction, "k14m94", 'u', m94), KIND_FIELD(StageAction, "k14m98", 'p', m98), KIND_FIELD(StageAction, "k14m9C", 'p', m9C),
             KIND_FIELD(StageAction, "k14mA0", 'f', mA0), KIND_FIELD(StageAction, "k14mA4", 'f', mA4),
             KIND_FIELD(StageAction, "k14mA8", 'f', mA8), KIND_FIELD(StageAction, "k14mAC", 'f', mAC),
             KIND_FIELD(StageAction, "k14mB0", 'u', mB0), KIND_FIELD(StageAction, "k14mB4", 'b', mB4),
             KIND_FIELD(StageAction, "k14mB8", 'b', mB8), KIND_FIELD(StageAction, "k14mB9", 'b', mB9),
             KIND_FIELD(StageAction, "k14mBA", 'b', mBA), KIND_FIELD(StageAction, "k14mBB", 'b', mBB),
             KIND_FIELD(StageAction, "k14mBC", 'u', mBC), KIND_FIELD(StageAction, "k14mC0", 'f', mC0[0]),
             KIND_FIELD(StageAction, "k14mC4", 'f', mC0[1]), KIND_FIELD(StageAction, "k14mC8", 'f', mC0[2]),
             KIND_FIELD(StageAction, "k14mCC", 'f', mCC[0]), KIND_FIELD(StageAction, "k14mD0", 'f', mCC[1]),
             KIND_FIELD(StageAction, "k14mD4", 'f', mCC[2]), KIND_FIELD(StageAction, "k14mD8", 'u', mD8),
             KIND_FIELD(StageAction, "k14mDC", 'u', mDC), KIND_FIELD(StageAction, "k14mE0", 'b', mE0),
             KIND_FIELD(StageAction, "k14mE1", 'b', mE1), KIND_FIELD(StageAction, "k14mE2", 'b', mE2),
             KIND_FIELD(StageAction, "k14mE4", 'b', mE4), KIND_FIELD(StageAction, "k14mE8", 'u', mE8),
             KIND_FIELD(StageAction, "k14mEC", 'b', mEC), KIND_FIELD(StageAction, "k14mEE", 'h', mEE),
             KIND_FIELD(StageAction, "k14mF0", 'u', mF0.id), KIND_FIELD(StageAction, "k14mF6", 'h', mF0.frames)})
        a.push_back(f);
    link_harness::Type at;
    at.size = sizeof(WaitAction);
    at.fields = a;
    w.types["Action"] = at;

    using M = StateMachine;
    std::vector<link_harness::Field> m = {
        LINK_FIELD(M, "player", 'p', player), LINK_FIELD(M, "m14", 'p', m14), LINK_FIELD(M, "model", 'p', model),
        LINK_FIELD(M, "m1C", 'p', m1C), LINK_FIELD(M, "m20", 'b', m20), LINK_FIELD(M, "m24", 'u', m24),
        LINK_FIELD(M, "m28", 'u', m28), LINK_FIELD(M, "m2C", 'u', m2C), LINK_FIELD(M, "m30", 'u', m30),
        LINK_FIELD(M, "m34", 'u', m34), LINK_FIELD(M, "m38", 'u', m38), LINK_FIELD(M, "m3C", 'u', m3C),
        LINK_FIELD(M, "previous", 'h', previous), LINK_FIELD(M, "current", 'h', current),
        LINK_FIELD(M, "frames", 'u', frames), LINK_FIELD(M, "m4C", 'p', m4C), LINK_FIELD(M, "m50", 'p', m50),
        LINK_FIELD(M, "m54", 'p', m54), LINK_FIELD(M, "m58", 'p', m58), LINK_FIELD(M, "m5C", 'u', m5C)};
    for (int i = 0; i < 7; ++i)
        m.push_back(link_harness::Field{"part" + std::to_string(i), 'p', [i](void* o) -> void* {
            return &static_cast<M*>(o)->parts[i]; }});
    for (link_harness::Field f : {LINK_FIELD(M, "m7C", 'b', m7C), LINK_FIELD(M, "m7E", 'b', m7E), LINK_FIELD(M, "m7F", 'b', m7F),
             LINK_FIELD(M, "m80", 'b', m80), LINK_FIELD(M, "m84", 'b', m84), LINK_FIELD(M, "m88", 'u', m88),
             LINK_FIELD(M, "m8C", 'f', m8C), LINK_FIELD(M, "m90", 'u', m90), LINK_FIELD(M, "m94", 'b', m94),
             LINK_FIELD(M, "m95", 'b', m95), LINK_FIELD(M, "m96", 'b', m96), LINK_FIELD(M, "m97", 'b', m97),
             LINK_FIELD(M, "m98", 'p', m98), LINK_FIELD(M, "m9C", 'f', m9C), LINK_FIELD(M, "mA0", 'f', mA0),
             LINK_FIELD(M, "mA4", 'u', mA4), LINK_FIELD(M, "mA8", 'u', mA8), LINK_FIELD(M, "mAC", 'f', mAC),
             LINK_FIELD(M, "mB0", 'b', mB0), LINK_FIELD(M, "mB4", 'f', mB4), LINK_FIELD(M, "mB8", 'f', mB8)})
        m.push_back(f);
    for (int i = 0; i < 0x15; ++i)
        m.push_back(link_harness::Field{"m" + World::hex(uint32_t(0xBC + i)), 'b', [i](void* o) -> void* {
            return &static_cast<M*>(o)->mBC[i]; }});
    m.push_back(LINK_FIELD(M, "mD4", 'p', mD4));
    for (int r = 0; r < 2; ++r) {
        const std::string base = r ? "m114" : "mD8";
        auto rec = [r](void* o) -> M::Record& { return r ? static_cast<M*>(o)->m114 : static_cast<M*>(o)->mD8; };
        for (int i = 0; i < 4; ++i)
            m.push_back(link_harness::Field{base + "b" + std::to_string(i), 'b', [rec, i](void* o) -> void* { return &rec(o).b[i]; }});
        for (int i = 0; i < 6; ++i)
            m.push_back(link_harness::Field{base + "f" + std::to_string(i), 'f', [rec, i](void* o) -> void* { return &rec(o).f[i]; }});
        m.push_back(link_harness::Field{base + "m1C", 'u', [rec](void* o) -> void* { return &rec(o).m1C; }});
        m.push_back(link_harness::Field{base + "m20", 'h', [rec](void* o) -> void* { return &rec(o).m20; }});
        for (int i = 0; i < 3; ++i)
            m.push_back(link_harness::Field{base + "m22_" + std::to_string(i), 'h', [rec, i](void* o) -> void* { return &rec(o).m22[i]; }});
        m.push_back(link_harness::Field{base + "m28", 'u', [rec](void* o) -> void* { return &rec(o).m28; }});
        m.push_back(link_harness::Field{base + "m38", 'f', [rec](void* o) -> void* { return &rec(o).m38; }});
    }
    for (link_harness::Field f : {LINK_FIELD(M, "m150", 'b', m150), LINK_FIELD(M, "m154", 'b', m154),
             LINK_FIELD(M, "m158", 'u', m158), LINK_FIELD(M, "m15C", 'h', m15C), LINK_FIELD(M, "m15E", 'b', m15E),
             LINK_FIELD(M, "m160", 'b', m160), LINK_FIELD(M, "m161", 'b', m161), LINK_FIELD(M, "m164", 'b', m164),
             LINK_FIELD(M, "m168", 'u', m168), LINK_FIELD(M, "m16C", 'h', m16C), LINK_FIELD(M, "m16E", 'b', m16E),
             LINK_FIELD(M, "m170", 'f', m170[0]), LINK_FIELD(M, "m174", 'f', m170[1]), LINK_FIELD(M, "m178", 'f', m170[2])})
        m.push_back(f);
    link_harness::Type mt;
    mt.size = sizeof(M);
    mt.fields = m;
    w.types["Machine"] = mt;

    // machine NAME @PLAYER: the machine made as the Player constructor makes it; its action is the block Buf
    w.commands["machine"] = [&w, &host](const std::vector<std::string>& c) {
        void* o = ::operator new(sizeof(M));
        w.add(c[1], "Machine", o, 1);
        M* mm = new (o) M(host, static_cast<Player*>(w.ref(c[2])), 0);
        w.add("Buf", "Action", &mm->action(), 1);
    };
    // request NAME STATE [PARAM...]: 0x002D55D0 on the action, then the parameters written where it answers
    w.commands["request"] = [&w](const std::vector<std::string>& c) {
        M* mm = static_cast<M*>(w.ref("@" + c[1]));
        RequestParams* p = requestState(mm->action(), uint32_t(std::stoul(c[2], nullptr, 16)));
        // the action lies inside our machine, so it is named here rather than by the machine's block
        std::printf("R %s\n", p ? "Buf+p0" : "0");
        for (size_t i = 3; i < c.size() && p; ++i) {
            if (c[i][0] == '@' && i == 4) p->actor = static_cast<Actor*>(w.ref(c[i]));   // the word at +0x04 (FIX (A))
            else if (c[i][0] == '@' && i == 6) p->place = static_cast<StageEntrance*>(w.ref(c[i]));   // the word at +0x0C (FIX (A))
            else if (c[i][0] == '@') throw std::runtime_error("request: only the words at +0x04 and +0x0C take a pointer");
            else p->put32(int(4 * (i - 3)), uint32_t(std::stoul(c[i], nullptr, 16)));
        }
    };
    // byte7128A8: the byte at 0x007128A8 (UraOmoteOut copies Link's +0x5AC there)
    w.commands["byte7128A8"] = [&host](const std::vector<std::string>&) { std::printf("B %X\n", unsigned(uint8_t(host.b7128A8))); };
    // change NAME: 0x002908B8
    w.commands["change"] = [&w](const std::vector<std::string>& c) {
        std::printf("R %X\n", unsigned(static_cast<M*>(w.ref("@" + c[1]))->changeState()));
    };
    // global ADDRESS @NAME: the pointer at a global's address (0x00709DF8, 0x0070B728, 0x0070C8E0, 0x00708998, the game
    // object 0x00706E20, 0x00711F50, 0x007142C8, 0x0070BB18; 0x00725B24
    // as 1, the guard of the type object at 0x00725B28)
    // row INDEX W0 .. W10: the row of 0x00708AA0 the stairs' view reads
    w.commands["row"] = [&host](const std::vector<std::string>& c) {
        const uint32_t i = uint32_t(std::stoul(c[1], nullptr, 16));
        uint32_t words[11];
        for (int k = 0; k < 11; ++k) words[k] = uint32_t(std::stoul(c[2 + k], nullptr, 16));
        std::memcpy(&host.rows708AA0[i], words, 44);
        host.rowSet[i] = true;
    };
    w.commands["global"] = [&w, &host](const std::vector<std::string>& c) {
        const uint32_t at = uint32_t(std::stoul(c[1], nullptr, 16));
        // the type objects' guards (0x00725B24 for 0x00349CD0 and the Sand Rod; 0x00726A60 and 0x00726950 for
        // 0x00348558; 0x00726E88 for the bow, 0x007279C0 for the Ice Rod, 0x007260C4 for the doors, 0x00726658 for kind 14,
        // 0x007260CC and 0x00725B44 for its scroll and stairs, 0x00726888, 0x00725FB4 and 0x00725E84 for kind 20), set: the objects already made
        if (at == 0x725B24 || at == 0x726A60 || at == 0x726950 || at == 0x726E88 || at == 0x7279C0 || at == 0x7260C4 ||
            at == 0x726658 || at == 0x7260CC || at == 0x725B44 || at == 0x726888 || at == 0x725FB4 || at == 0x725E84)
            return;
        void* o = w.ref(c[2]);
        if (at == 0x709DF8) albw::Object00709DF8::sInstance = static_cast<albw::Object00709DF8*>(o);
        else if (at == 0x70B728) host.o70B728 = static_cast<Object0070B728*>(o);
        else if (at == 0x70C8E0) host.o70C8E0 = static_cast<Object0070C8E0*>(o);
        else if (at == 0x708998) host.o708998 = static_cast<PlayCamera*>(o);
        else if (at == 0x706E20) host.ends = static_cast<Object00706E20*>(o);
        else if (at == 0x711F50) host.sound = static_cast<sound::SoundSystem*>(o);
        else if (at == 0x7142C8) host.o7142C8 = o;
        else if (at == 0x70BB18) host.o70BB18 = static_cast<Object70BB18*>(o);
        else if (at == 0x709D28) host.o709D28 = static_cast<CollisionMgr*>(o);
        else if (at == 0x712450) host.o712450 = static_cast<FaderSet*>(o);
        else if (at == 0x70FB60) host.o70FB60 = static_cast<Object0070FB60*>(o);
        else if (at == 0x70BB80) host.o70BB80 = static_cast<display::PostEffectHolder*>(o);
        else if (at == 0x70B960) host.o70B960 = static_cast<display::RenderSingleton*>(o);
        else if (at == 0x70BC60) host.o70BC60 = o;
        else if (at == 0x70BC28) host.o70BC28 = o;
        else throw std::runtime_error("global: not one the machine reads");
    };
    // update NAME @HITS FLAG: 0x002927A0
    w.commands["update"] = [&w](const std::vector<std::string>& c) {
        static_cast<M*>(w.ref("@" + c[1]))->update(static_cast<HitReceiver*>(w.ref(c[2])), uint32_t(std::stoul(c[3], nullptr, 16)));
    };
    // burn NAME: 0x0028FA44
    w.commands["burn"] = [&w](const std::vector<std::string>& c) {
        std::printf("R %X\n", unsigned(static_cast<M*>(w.ref("@" + c[1]))->burn()));
    };
    // ce NAME: 0x002904F8
    w.commands["ce"] = [&w](const std::vector<std::string>& c) { static_cast<M*>(w.ref("@" + c[1]))->updateCE(); };
    // check NAME FLAG: 0x0053FD30
    w.commands["check"] = [&w](const std::vector<std::string>& c) {
        std::printf("R %X\n", unsigned(static_cast<M*>(w.ref("@" + c[1]))->check53FD30(uint32_t(std::stoul(c[2], nullptr, 16)))));
    };
    // mgr61c NAME CURRENT EXIT ENTER: the +0x61C machine in state CURRENT, its exit handler for that state and its
    // enter handler for state 0 each n or z (none) or f, v, w (one, which the original's side reaches directly or
    // through a vtable: ours calls it the one way)
    w.commands["mgr61c"] = [&w](const std::vector<std::string>& c) {
        using Mgr61C = albw::StateMgr<SlitImage>;
        static Mgr61C::ExitFunc exits[3];
        static Mgr61C::Func enters[3];
        g_mgrWorld = &w;
        TestOwner61C* owner = static_cast<TestOwner61C*>(w.ref("@" + c[1]));
        Mgr61C* m = &owner->state;
        const int8_t cur = int8_t(std::stoul(c[2], nullptr, 16));
        for (int i = 0; i < 3; ++i) {
            exits[i] = nullptr;
            enters[i] = nullptr;
        }
        const bool exitOn = c[3] != "n" && c[3] != "z", enterOn = c[4] != "n" && c[4] != "z";
        if (exitOn && cur >= 0 && cur < 3) exits[cur] = static_cast<Mgr61C::ExitFunc>(&TestOwner61C::exitAny);
        if (enterOn) enters[0] = static_cast<Mgr61C::Func>(&TestOwner61C::enter0);
        m->owner = owner;
        m->enter = enters;
        m->exit = exits;
        m->current = cur;
    };
    // act18 NAME: the action's vtable +0x18 (kind 0's 0x0034914C, kind 14's 0x003A7730)
    w.commands["act18"] = [&w](const std::vector<std::string>& c) {
        M* mm = static_cast<M*>(w.ref("@" + c[1]));
        if (StageAction* k = std::get_if<StageAction>(mm->slot)) {
            k->slot18();
            return;
        }
        WaitAction* a = std::get_if<WaitAction>(mm->slot);
        if (!a) throw std::runtime_error("act18: the action is not kind 0's or 14's");
        a->slot18();
    };
    // frame NAME STATE FLAG: the action's vtable +0x14 (kind 0's 0x00349214, or a ported item kind's)
    w.commands["frame"] = [&w](const std::vector<std::string>& c) {
        M* mm = static_cast<M*>(w.ref("@" + c[1]));
        const int16_t state = int16_t(std::stoul(c[2], nullptr, 16));
        const uint32_t flag = uint32_t(std::stoul(c[3], nullptr, 16));
        std::visit([&](auto& a) {
            using T = std::decay_t<decltype(a)>;
            if constexpr (std::is_same_v<T, std::monostate>)
                throw std::runtime_error("frame: no action");
            else
                a.frame(state, flag);
        }, *mm->slot);
    };
    // interact NAME: kind 0's action button (0x00348558) on the machine's action
    w.commands["interact"] = [&w](const std::vector<std::string>& c) {
        M* mm = static_cast<M*>(w.ref("@" + c[1]));
        WaitAction* a = std::get_if<WaitAction>(mm->slot);
        if (!a) throw std::runtime_error("interact: the action is not kind 0's");
        std::printf("R %X\n", unsigned(a->interact()));
    };
    // rate F: what the next actor's rate (its vtable +0x60) answers
    // l5 ADDRESS ARG...: one of link_walk.cpp's functions, with its arguments in the original's order (a float as its
    // bit pattern); `R` and what it answers, then what it wrote at a pointer it was given.
    w.commands["l5"] = [&w, &host](const std::vector<std::string>& c) {
        const uint32_t at = uint32_t(std::stoul(c[1], nullptr, 16));
        const auto hex = [&c](size_t i) { return uint32_t(std::stoul(c[i], nullptr, 16)); };
        const auto real = [&hex](size_t i) { return albw_f32_from_bits(hex(i)); };
        const auto machine = [&w, &c]() -> StateMachine& { return *static_cast<StateMachine*>(w.ref(c[2])); };
        const auto moves = [&w, &c]() -> PlayerPart604& { return *static_cast<PlayerPart604*>(w.ref(c[2])); };
        const auto motion = [&w, &c]() -> LinkModel::Motion& {
            const size_t plus = c[2].find('+');
            LinkModel* m = static_cast<LinkModel*>(w.ref(c[2].substr(0, plus)));
            return c[2].substr(plus + 1) == "m3C" ? m->upper : m->lower;
        };
        const auto hits = [&w, &c]() -> HitReceiver& { return *static_cast<HitReceiver*>(w.ref(c[2])); };
        const auto player = [&w, &c]() -> Player& { return *static_cast<Player*>(w.ref(c[2])); };
        const auto out = [](const std::string& s) { std::printf("R %s\n", s.c_str()); };
        const auto number = [&out](uint32_t v) { out(World::hex(v)); };
        uint32_t way = 0;
        switch (at) {
        case 0x00552FDC: number(movingOnFloor(moves(), real(3))); break;
        case 0x005531F8: {
            way = hex(3);
            const bool r = turnsFromEdge(host, moves(), &way);
            out(World::hex(r) + " " + World::hex(way));
            break;
        }
        case 0x001DCD60: {
            way = hex(3);
            const int32_t r = jumpsOffEdge(host, player(), &way, real(4));
            out(World::hex(uint32_t(r)) + " " + World::hex(way));
            break;
        }
        case 0x0028D7A4: setRate(motion(), real(3)); break;
        case 0x0053EE40: number(passedFrame(motion(), real(3))); break;
        case 0x002900EC: number(albw_f32_bits(walkSpeed(machine(), int32_t(hex(3))))); break;
        case 0x002D5350: walkMotion(machine().action(), int32_t(hex(3)), int32_t(hex(4)), real(5)); break;
        case 0x002D56A8: walkAiming(machine().action(), real(3)); break;
        case 0x002D57FC: stepSounds(machine().action(), int32_t(hex(3)), real(4)); break;
        case 0x002D55E8: number(uint32_t(groundState(machine().action()))); break;
        case 0x002D5A38: number(uint32_t(dropsDown(machine().action()))); break;
        case 0x002D5AB0: sizeBack(machine().action()); break;
        case 0x005466E8: {
            way = hex(3);
            const uint32_t r = swordAsked(machine().action(), &way, hex(4));
            out(World::hex(r) + " " + World::hex(way));
            break;
        }
        case 0x003617B0: number(uint32_t(tryHits(host, hits(), int32_t(hex(3)), int32_t(hex(4))))); break;
        case 0x00361910: number(uint32_t(tryShield(host, hits()))); break;
        case 0x0052E58C: number(shieldReady(host, player())); break;
        case 0x0053F5F4: number(previousKind(machine())); break;
        case 0x005299E4: number(insideActor(host, *static_cast<Actor00725F18*>(w.ref(c[2])))); break;
        case 0x005530A4: number(fallsIn(host, moves())); break;
        case 0x0054682C: number(uint32_t(heldLook(machine().action(), hex(3)))); break;
        case 0x0055365C: {
            float look[3] = {};
            const uint8_t r = waitLooks(*std::get_if<WaitAction>(machine().slot), look);
            out(World::hex(r) + " " + World::hex(albw_f32_bits(look[0])) + " " + World::hex(albw_f32_bits(look[1])) + " " +
                World::hex(albw_f32_bits(look[2])));
            break;
        }
        default: std::fprintf(stderr, "l5 %X is not one\n", at); std::exit(2);
        }
    };
    w.commands["real"] = [&host](const std::vector<std::string>& c) {
        for (size_t i = 1; i < c.size(); ++i) host.real.insert(uint32_t(std::stoul(c[i], nullptr, 16)));
    };
    w.commands["rate"] = [&host](const std::vector<std::string>& c) { host.rates.push_back(std::stof(c[1].substr(2))); };
}

}  // namespace

// The outside calls our sead code makes, answered as stubs: the current heap's new[] (0x0010BA78) and new[] in a heap
// (0x0010CEE0) from the case's `ret`, and a disposer joining its heap (0x0010DA7C) as a tag.
namespace sead {
void* allocFromCurrentHeap(uint32_t size, std::size_t size_here) {
    if (size == 0x1CC)   // his machine's action (0x0010CF28), given in silence on the original's side too
        return ::operator new(size_here);
    g_world->tag("heapNew", {World::hex(size)});
    return g_world->retPtr("heapNew");
}
void* allocFromHeap(uint32_t size, Heap* heap, int32_t alignment, std::size_t) {
    g_world->tag("heapNewIn", {World::hex(size), g_world->name(heap), World::hex(uint32_t(alignment))});
    return g_world->retPtr("heapNewIn");
}
IDisposer::IDisposer(Heap* heap, HeapNullOption option, uint32_t address3ds_)
    : disposerHeap(heap), listNode(this), objectAddress3ds(address3ds_), destructed_(false) {
    if (option != HeapNullOption::NoHeap)   // ours alone: an object the original has as part of another
        g_world->tag("disposer", {g_world->name(this), g_world->name(heap), World::hex(uint32_t(option))});
}
IDisposer::IDisposer(uint32_t address3ds_)   // of an object made here, in no heap
    : disposerHeap(nullptr), listNode(this), objectAddress3ds(address3ds_), destructed_(false) {}
IDisposer::~IDisposer() {}
uint32_t Heap::address3dsOf(const void*) { return 0; }
void freeBlock(void*) { std::abort(); }   // the arrays here are blocks of the case, never let go
}  // namespace sead

// The cover inside kind 20 made and gone, as tags: what it is by itself is tests/differential/test_title*.py's.
namespace albw {
ScreenCover::ScreenCover(HeapNullOption option, uint32_t address3ds) : IDisposer(address3ds) {
    if (g_world) g_world->tag("cover", {World::hex(uint32_t(option))});
}
ScreenCover::~ScreenCover() {
    if (g_world) g_world->tag("coverGone", {});
}
bool ScreenCover::finished() { std::abort(); }
}  // namespace albw

// The hit receiver's shapes and targets are only named here, never asked anything.
namespace albw {
void BallShape::updateBox() {}
void CylinderShape::updateBox() {}
CollisionTarget::~CollisionTarget() {}

// The kinds of the sword and of swimming here are only told of, as those that are not ported are: startup_cli tries them whole.
namespace player {
SwordAction::SwordAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_), sword(nullptr) { g_standInLog->built(0x0032079C); }
SwordAction::~SwordAction() { g_standInLog->left(0x003209BC); }
void SwordAction::enter(const StateChange& change) { g_standInLog->entered(0x0031E54C, change); }
void SwordAction::frame(int16_t state, uint32_t flag) { g_standInLog->framed(0x0031F000, state, flag); }
SwimAction::SwimAction(Player* player_, StateMachine* machine_) : StateAction(player_, machine_) { g_standInLog->built(0x002DD468); }
SwimAction::~SwimAction() { g_standInLog->left(0x002DD494); }
void SwimAction::enter(const StateChange& change) { g_standInLog->entered(0x002DCAE4, change); }
void SwimAction::frame(int16_t state, uint32_t flag) { g_standInLog->framed(0x002DCC3C, state, flag); }
}  // namespace player
bool CollisionTarget::touchedBy(float*, CollisionQuery&) { return false; }
bool CollisionTarget::meets(LineAnswer*, const CollisionQuery&) const { return false; }

// The one record a file of the tests' holds (OneRecord), where the game's looks up the section's place and size.
namespace display {
const uint8_t* bchBytes(const H3dResource& h3d, BchRef at, uint32_t, uint32_t) { return h3d.sections[at.section].host + at.offset; }
}  // namespace display
}  // namespace albw

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    if (argc > 1) {
        if (std::FILE* f = std::fopen(argv[1], "rb")) {
            uint8_t chunk[65536];
            size_t n;
            while ((n = std::fread(chunk, 1, sizeof chunk, f)) > 0) g_code.insert(g_code.end(), chunk, chunk + n);
            std::fclose(f);
        }
    }
    if (g_code.size() < 0x5C3AB8 + sizeof g_sincos) {
        std::fprintf(stderr, "link_cli: no code.bin\n");
        return 2;
    }
    std::memcpy(&g_sincos, &g_code[0x5C3AB8], sizeof g_sincos);   // 0x006C3AB8
    if (!albw::loadGameTables(g_code.data(), g_code.size())) {   // sead's atan table, for the lamp's slot
        std::fprintf(stderr, "link_cli: code.bin too short for the game's tables\n");
        return 2;
    }
    albw_float_mode_set();   // the 3DS's float mode: flush to zero, default NaN
    World w;
    SlotHost host(w);
    g_slotHost = &host;
    g_world = &w;
    addSlots(w, host);
    addParts(w, host);
    MachineHost machineHost(w);
    g_standInLog = &machineHost;
    addMachine(w, machineHost);
    w.run(stdin);
    return 0;
}
