// The Link harness's native program (docs/link.md, "The harness"): reads a case on stdin, runs it on our code and
// prints what tests/link/link_harness.py prints for the original. Its argument is the player's code.bin, for
// the tables and constants the code reads from it.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <array>
#include <deque>
#include <new>
#include <utility>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "game/common/game_tables.h"
#include "../../src/game/engine/mtx_math.h"
#include "../../src/game/player/effect_slots.h"
#include "../../src/game/player/player_parts.h"
#include "game/sead/heap.h"
#include "link_world.h"

using namespace albw::player;
using link_harness::World;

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
class SlotHost : public EffectSlotHost {
public:
    explicit SlotHost(World& w) : w(w) {}
    World& w;
    using S = std::vector<std::string>;

    const EffectTable* effectTable() override { return static_cast<const EffectTable*>(w.ref("@EffectTable")); }
    void initCreateArg(EffectCreateArg* arg, uint32_t effect) override {
        w.tag("initCreateArg", S{World::hex(effect)});
        *arg = EffectCreateArg{};
        arg->m18 = 0x10;   // the harness's fill, so the slots' or with 1 shows
    }
    EmitterSet* createEmitterSet(EffectCreateArg* arg) override {
        w.tag("createEmitterSet", S{World::text(arg->m04), World::text(arg->m0C), w.name(arg->m10), World::hex(arg->m14),
                                    World::hex(arg->m18), World::hex(arg->m1C), World::hex(arg->m1D), World::hex(arg->m20),
                                    World::hex(arg->m24), World::hex(arg->m28), World::hex(arg->m2C), World::hex(arg->m30),
                                    World::hex(arg->m34), World::hex(arg->m38), World::hex(arg->m39)});
        return static_cast<EmitterSet*>(w.retPtr("createEmitterSet"));
    }
    const uint32_t* emitterWord(EmitterSet* set, int32_t emitter, int32_t word) override {
        w.tag("emitterWord", S{w.name(set), World::hex(uint32_t(emitter)), World::hex(uint32_t(word))});
        return static_cast<const uint32_t*>(w.retPtr("emitterWord"));
    }
    void setEmitterValue(EmitterSet* set, int32_t emitter, int32_t a, const void* b) override {
        w.tag("setEmitterValue", S{w.name(set), World::hex(uint32_t(emitter)), World::hex(uint32_t(a)), w.name(b)});
    }
    void fadeEmitterSet(EmitterSet* set, int32_t a, int32_t b) override {
        w.tag("fadeEmitterSet", S{w.name(set), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    // The set's update calls its emitter callback, which moves the lamp's emitter: the case's `move` positions stand
    // in for it, one an update while the set has a callback.
    void updateEmitterSet(EmitterSet* set) override {
        w.tag("updateEmitterSet", S{w.name(set)});
        if (set->callback && !moves.empty()) {
            for (int k = 0; k < 3; ++k) set->callback->owner->pos[k] = moves.front()[k];
            moves.pop_front();
        }
    }
    int32_t emitterIndex(EmitterSet* set, const SafeName& name) override {
        w.tag("emitterIndex", S{w.name(set), World::text(name.text)});
        return int32_t(w.retWord("emitterIndex"));
    }
    void* emitterByName(EmitterSet* set, const SafeName& name) override {
        w.tag("emitterByName", S{w.name(set), World::text(name.text)});
        return w.retPtr("emitterByName");
    }
    const Mtx34* joint(const char* stub, Model* model) {
        w.tag(stub, S{w.name(model)});
        return static_cast<const Mtx34*>(w.retPtr(stub));
    }
    const Mtx34* jointMatrix80(Model* model) override { return joint("jointMatrix80", model); }
    const Mtx34* jointMatrix88(Model* model) override { return joint("jointMatrix88", model); }
    const Mtx34* jointMatrix90(Model* model) override { return joint("jointMatrix90", model); }
    const Mtx34* jointMatrix94(Model* model) override { return joint("jointMatrix94", model); }
    const Mtx34* jointMatrix9C(Model* model) override { return joint("jointMatrix9C", model); }
    const Mtx34* jointMatrixA0(Model* model) override { return joint("jointMatrixA0", model); }
    int32_t stateLevel(PlayerState* state) override {
        w.tag("stateLevel", S{w.name(state)});
        return int32_t(w.retWord("stateLevel"));
    }
    void* actorProfile(uint32_t id) override {
        w.tag("actorProfile", S{World::hex(id)});
        return w.retPtr("actorProfile");
    }
    uint32_t playerProfileId() override { return rodataWord(0x006930E0); }
    void* allocate(uint32_t size) override {
        w.tag("allocate", S{World::hex(size)});
        return w.retPtr("allocate");
    }
    ModelAnim* makeModelAnim(void* memory, int32_t a, const SafeName& name, int32_t b) override {
        w.tag("makeModelAnim", S{w.name(memory), World::hex(uint32_t(a)), World::text(name.text), World::hex(uint32_t(b))});
        return static_cast<ModelAnim*>(w.retPtr("makeModelAnim"));
    }
    void bindAnim(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) override {
        w.tag("bindAnim", S{w.name(anim), World::hex(uint32_t(a)), World::text(name.text), World::hex(res)});
    }
    void bindAnim2(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) override {
        w.tag("bindAnim2", S{w.name(anim), World::hex(uint32_t(a)), World::text(name.text), World::hex(res)});
    }
    void bindAnimRes(ModelAnim* anim, int32_t a, uint32_t res) override {
        w.tag("bindAnimRes", S{w.name(anim), World::hex(uint32_t(a)), World::hex(res)});
    }
    void setAnimRange(ModelAnim* anim, int32_t a, int32_t b, const void* c) override {
        w.tag("setAnimRange", S{w.name(anim), World::hex(uint32_t(a)), World::hex(uint32_t(b)), w.name(c)});
    }
    AnimRate* makeAnimRate(int32_t a, int32_t b, int32_t c) override {
        w.tag("makeAnimRate", S{"L", World::hex(uint32_t(a)), World::hex(uint32_t(b)), World::hex(uint32_t(c))});
        rate = AnimRate{};
        rate.m54 = 0xDEAD;   // the harness's fill, so a slot's clearing it shows
        return &rate;        // the original's answers its own object on the caller's stack
    }
    void setAnimRate(ModelAnim* anim, AnimRate* r) override {
        w.tag("setAnimRate", S{w.name(anim), "L", World::hex(r->m00), World::hex(r->m04), w.name(r->m08), World::hex(r->m0C),
                               World::hex(albw_f32_bits(r->m10)), World::hex(albw_f32_bits(r->m14)),
                               World::hex(albw_f32_bits(r->m18)), World::hex(albw_f32_bits(r->m1C)), World::hex(r->m20),
                               World::hex(r->m54), World::hex(r->m58)});
    }
    void setAnimRate2(ModelAnim* anim, AnimRate* r) override {
        w.tag("setAnimRate2", S{w.name(anim), "L", World::hex(r->m54)});
    }
    void setSetFlags(EmitterSet* set, int32_t a, int32_t b) override {
        w.tag("setSetFlags", S{w.name(set), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
    }
    void call566750(void* a, EmitterSetRes* res) override { w.tag("call566750", S{w.name(a), w.name(res)}); }
    void call4CF864(EmitterSet* set, int32_t a, int32_t b) override {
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
    void stepAnim(ModelAnim* anim) override { w.tag("stepAnim", S{w.name(anim)}); }
    void applyAnim(ModelAnim* anim, EmitterSet* set, int32_t a) override {
        w.tag("applyAnim", S{w.name(anim), w.name(set), World::hex(uint32_t(a))});
    }
    const albw::SinCosTable& sinCos() override { return g_sincos; }

    AnimRate rate;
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
    w.types["Player"] = plain<Player>({LINK_FIELD(Player, "m2CC", 'u', m2CC), LINK_FIELD(Player, "m3D4", 'f', m3D4), LINK_FIELD(Player, "m3DC", 'f', m3DC[0]),
                                       LINK_FIELD(Player, "m3E0", 'f', m3DC[1]), LINK_FIELD(Player, "m3E4", 'f', m3DC[2]),
                                       LINK_FIELD(Player, "m3E8", 'u', m3E8),
                                       LINK_FIELD(Player, "model", 'p', model), LINK_FIELD(Player, "m614", 'p', m614)});
    w.types["PlayerState"] = plain<PlayerState>({LINK_FIELD(PlayerState, "m28", 'u', m28), LINK_FIELD(PlayerState, "m2C", 'u', m2C)});
    w.types["Player614"] = plain<Player614>({LINK_FIELD(Player614, "m42", 'h', m42), LINK_FIELD(Player614, "m9C", 'u', m9C)});
    w.types["Profile"] = plain<ActorProfile>({LINK_FIELD(ActorProfile, "m1EC", 'u', m1EC)});
    w.types["EmitterEntry"] = plain<EmitterEntry>({LINK_FIELD(EmitterEntry, "flags", 'u', flags)});
    w.types["Part50"] = plain<EmitterSetPart50>({LINK_FIELD(EmitterSetPart50, "m08", 'p', m08)});
    w.types["Model"] = plain<uint8_t[0x100]>({});
    w.types["Mtx34"] = plain<Mtx34>({LINK_FIELD(Mtx34, "m", 'm', m)});
    w.types["Word"] = plain<uint32_t>({link_harness::Field{"w", 'u', [](void* o) { return o; }}});
    w.types["Raw"] = plain<uint8_t[0xA8]>({});
    w.types["EmitterSet"] = plain<EmitterSet>({
        LINK_FIELD(EmitterSet, "data", 'p', data), LINK_FIELD(EmitterSet, "res", 'p', res), LINK_FIELD(EmitterSet, "alive", 'b', alive),
        LINK_FIELD(EmitterSet, "m50", 'p', m50), LINK_FIELD(EmitterSet, "m74", 'u', m74), LINK_FIELD(EmitterSet, "m78", 'u', m78),
        LINK_FIELD(EmitterSet, "m7C", 'u', m7C), LINK_FIELD(EmitterSet, "mtx", 'm', mtx.m), LINK_FIELD(EmitterSet, "flags", 'u', flags),
        LINK_FIELD(EmitterSet, "callback", 'p', callback)});
    w.types["EmitterSetData"] = plain<EmitterSetData>({LINK_FIELD(EmitterSetData, "list", 'p', list),
                                                       LINK_FIELD(EmitterSetData, "emitters", 'u', emitters)});
    w.types["EmitterSetRes"] = plain<EmitterSetRes>({LINK_FIELD(EmitterSetRes, "entries", 'p', entries),
                                                     LINK_FIELD(EmitterSetRes, "matrices", 'p', matrices)});
    w.types["EffectTable"] = plain<EffectTable>({LINK_FIELD(EffectTable, "m18", 'p', m18),
        LINK_FIELD(EffectTable, "m1C", 'u', m1C), LINK_FIELD(EffectTable, "m20", 'u', m20), LINK_FIELD(EffectTable, "m24", 'u', m24),
        LINK_FIELD(EffectTable, "m28", 'u', m28), LINK_FIELD(EffectTable, "m2C", 'u', m2C), LINK_FIELD(EffectTable, "m30", 'u', m30),
        LINK_FIELD(EffectTable, "m34", 'u', m34), LINK_FIELD(EffectTable, "m38", 'u', m38), LINK_FIELD(EffectTable, "m3C", 'u', m3C),
        LINK_FIELD(EffectTable, "m40", 'u', m40), LINK_FIELD(EffectTable, "m44", 'u', m44), LINK_FIELD(EffectTable, "m48", 'u', m48),
        LINK_FIELD(EffectTable, "m4C", 'u', m4C), LINK_FIELD(EffectTable, "m50", 'u', m50), LINK_FIELD(EffectTable, "m54", 'u', m54),
        LINK_FIELD(EffectTable, "m58", 'u', m58), LINK_FIELD(EffectTable, "m5C", 'u', m5C), LINK_FIELD(EffectTable, "m60", 'u', m60),
        LINK_FIELD(EffectTable, "m64", 'u', m64), LINK_FIELD(EffectTable, "m68", 'u', m68), LINK_FIELD(EffectTable, "m6C", 'u', m6C),
        LINK_FIELD(EffectTable, "m70", 'u', m70), LINK_FIELD(EffectTable, "m74", 'u', m74), LINK_FIELD(EffectTable, "m78", 'u', m78),
        LINK_FIELD(EffectTable, "m7C", 'u', m7C), LINK_FIELD(EffectTable, "m80", 'u', m80), LINK_FIELD(EffectTable, "m84", 'u', m84),
        LINK_FIELD(EffectTable, "m88", 'u', m88), LINK_FIELD(EffectTable, "m8C", 'u', m8C),
        LINK_FIELD(EffectTable, "m408", 'u', m408), LINK_FIELD(EffectTable, "m424", 'u', m424), LINK_FIELD(EffectTable, "m428", 'u', m428)});
    w.types["ModelAnim"] = plain<ModelAnim>({LINK_FIELD(ModelAnim, "frames", 'u', frames), LINK_FIELD(ModelAnim, "frame", 'p', frame)});
    w.types["AnimFrame"] = plain<AnimFrame>({
        LINK_FIELD(AnimFrame, "m08", 'f', m08), LINK_FIELD(AnimFrame, "m0C", 'f', m0C), LINK_FIELD(AnimFrame, "m10", 'f', m10),
        LINK_FIELD(AnimFrame, "m14", 'f', m14), LINK_FIELD(AnimFrame, "m18", 'u', m18), LINK_FIELD(AnimFrame, "m25", 'b', m25),
        LINK_FIELD(AnimFrame, "m26", 'b', m26)});

    w.types["Slot6E6CF0"] = slotType<EffectSlot6E6CF0>({LINK_FIELD(EffectSlot6E6CF0, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E6CF0, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E6CF0, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E6CF0, "s3", 'p', sets[3])});
    for (const char* v : {"6E88C4", "6E8914", "6E7FC0", "6E495C", "6E7F98", "6E992C", "6E58B8", "6EA6D8", "6E9DD4",
                          "6EAA68", "6E88EC", "6E6CC8", "6E7F70"})
        w.types[std::string("Slot") + v] = slotType<EffectSlotJoint>({});
    w.types["Slot6E9954"] = slotType<EffectSlotLamp>({LINK_FIELD(EffectSlotLamp, "cb", '-', callback),
        LINK_FIELD(EffectSlotLamp, "cbOwner", 'p', callback.owner), LINK_FIELD(EffectSlotLamp, "cbEmitter", 'u', callback.emitter),
        LINK_FIELD(EffectSlotLamp, "anim", 'p', anim), LINK_FIELD(EffectSlotLamp, "joint94", 'b', joint94),
        LINK_FIELD(EffectSlotLamp, "emitter", 'u', emitter), LINK_FIELD(EffectSlotLamp, "angle", 'u', angle[0]),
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
        LINK_FIELD(EffectSlot6E6CA0, "emitter", 'u', emitter), LINK_FIELD(EffectSlot6E6CA0, "wx", 'f', where[0]),
        LINK_FIELD(EffectSlot6E6CA0, "wy", 'f', where[1]), LINK_FIELD(EffectSlot6E6CA0, "wz", 'f', where[2])});
    w.types["Slot6E893C"] = slotType<EffectSlot6E893C>({LINK_FIELD(EffectSlot6E893C, "anim", 'p', anim)});
    w.types["Slot6E8F7C"] = slotType<EffectSlot6E8F7C>({LINK_FIELD(EffectSlot6E8F7C, "hook", 'p', hook)});
    w.types["Slot6E9904"] = slotType<EffectSlot6E9904>({LINK_FIELD(EffectSlot6E9904, "anim", 'p', anim)});
    w.types["Slot6E7FE8"] = slotType<EffectSlot6E7FE8>({LINK_FIELD(EffectSlot6E7FE8, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E7FE8, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E7FE8, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E7FE8, "s3", 'p', sets[3])});

    // slot NAME CLASS @OWNER [SIDE]: SIDE is +0x1C of the two pairs (0x006EA700, 0x006E6C78)
    w.commands["slot"] = [&w](const std::vector<std::string>& a) {
        PlayerState* owner = static_cast<PlayerState*>(w.ref(a[3]));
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
            const int32_t r = static_cast<EffectSlotLamp*>(s)->callback.call(host, int32_t(std::stoul(a[3], nullptr, 16)));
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
    w.types["Input"] = plain<InputStandIn>({LINK_FIELD(InputStandIn, "m340", 'u', m340),
                                            LINK_FIELD(InputStandIn, "random", '-', random)});
    w.types["Big"] = plain<uint8_t[0x400]>({});
    w.types["EffectRes"] = plain<EffectRes>({LINK_FIELD(EffectRes, "count", 'u', count), LINK_FIELD(EffectRes, "list", 'p', list)});
    w.types["EffectResHandle"] = plain<EffectResHandle>({LINK_FIELD(EffectResHandle, "res", 'p', res)});
    w.types["EmitterData"] = plain<EmitterData>({LINK_FIELD(EmitterData, "flags", 'h', flags),
        LINK_FIELD(EmitterData, "c0", 'u', colors[0]), LINK_FIELD(EmitterData, "c1", 'u', colors[1])});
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
        LINK_FIELD(PlayerPart618, "part", 'p', part), LINK_FIELD(PlayerPart618, "m14", 'f', m14[0]),
        LINK_FIELD(PlayerPart618, "m18", 'f', m14[1]), LINK_FIELD(PlayerPart618, "m1C", 'f', m14[2]),
        LINK_FIELD(PlayerPart618, "m20", 'f', m14[3]), LINK_FIELD(PlayerPart618, "m24", 'f', m14[4]),
        LINK_FIELD(PlayerPart618, "m28", 'f', m14[5]), LINK_FIELD(PlayerPart618, "m2C", 'b', m2C),
        LINK_FIELD(PlayerPart618, "m2D", 'b', m2D), LINK_FIELD(PlayerPart618, "m30", 'u', m30)});
    w.types["Part610"] = madeType<PlayerPart610>({LINK_FIELD(PlayerPart610, "m04", 'u', m04),
        LINK_FIELD(PlayerPart610, "m08", 'u', m08), LINK_FIELD(PlayerPart610, "m0C", 'u', m0C),
        LINK_FIELD(PlayerPart610, "m10", 'b', m10), LINK_FIELD(PlayerPart610, "m14", 'u', m14),
        LINK_FIELD(PlayerPart610, "m18", 'u', m18), LINK_FIELD(PlayerPart610, "player", 'p', player)});

    // part NAME KIND [@ARG]: a part made as the Player constructor makes it (5F8; 5FC @PLAYER; 618 @PART614; 610 @PLAYER)
    w.commands["part"] = [&w, &host](const std::vector<std::string>& a) {
        // the block named first, so the disposer's tag can name it
        const std::string& k = a[2];
        void* o = ::operator new(w.types.at("Part" + k).size);
        w.add(a[1], "Part" + k, o, 1);
        if (k == "5F8") new (o) PlayerPart5F8(0);
        else if (k == "5FC") new (o) PlayerPart5FC(host, static_cast<Player*>(w.ref(a[3])), 0);
        else if (k == "618") new (o) PlayerPart618(static_cast<Player614*>(w.ref(a[3])), 0);
        else new (o) PlayerPart610(static_cast<Player*>(w.ref(a[3])));
    };
    // slit NAME: the slit image, given the case's EffectTable
    w.commands["slit"] = [&w, &host](const std::vector<std::string>& a) {
        void* o = ::operator new(sizeof(SlitImage));
        w.add(a[1], "SlitImage", o, 1);
        new (o) SlitImage(host, static_cast<const EffectTable*>(w.ref("@EffectTable")));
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

}  // namespace

// The outside calls our sead code makes, answered as stubs: the current heap's new[] (0x0010BA78) and new[] in a heap
// (0x0010CEE0) from the case's `ret`, and a disposer joining its heap (0x0010DA7C) as a tag.
namespace sead {
void* allocFromCurrentHeap(uint32_t size, std::size_t) {
    g_world->tag("heapNew", {World::hex(size)});
    return g_world->retPtr("heapNew");
}
void* allocFromHeap(uint32_t size, Heap* heap, int32_t alignment, std::size_t) {
    g_world->tag("heapNewIn", {World::hex(size), g_world->name(heap), World::hex(uint32_t(alignment))});
    return g_world->retPtr("heapNewIn");
}
IDisposer::IDisposer(Heap* heap, HeapNullOption option, uint32_t address3ds_)
    : disposerHeap(heap), listNode(this), objectAddress3ds(address3ds_), destructed_(false) {
    g_world->tag("disposer", {g_world->name(this), g_world->name(heap), World::hex(uint32_t(option))});
}
IDisposer::~IDisposer() {}
}  // namespace sead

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
    g_world = &w;
    addSlots(w, host);
    addParts(w, host);
    w.run(stdin);
    return 0;
}
