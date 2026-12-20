// The Link harness's native program (docs/link.md, "The harness"): reads a case on stdin, runs it on our code and
// prints what tests/link/link_harness.py prints for the original. Its argument is the player's code.bin, for
// the tables and constants the code reads from it.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/game/engine/mtx_math.h"
#include "../../src/game/player/effect_slots.h"
#include "link_world.h"

using namespace albw::player;
using link_harness::World;

namespace {

std::vector<uint8_t> g_code;
albw::SinCosTable g_sincos;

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
        w.tag("createEmitterSet", S{World::text(arg->m0C), World::hex(arg->m18), World::hex(arg->m1C)});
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
    void updateEmitterSet(EmitterSet* set) override { w.tag("updateEmitterSet", S{w.name(set)}); }
    int32_t emitterIndex(EmitterSet* set, const SafeName& name) override {
        w.tag("emitterIndex", S{w.name(set), World::text(name.text)});
        return int32_t(w.retWord("emitterIndex"));
    }
    void* emitterByName(EmitterSet* set, const SafeName& name) override {
        w.tag("emitterByName", S{w.name(set), World::text(name.text)});
        return w.retPtr("emitterByName");
    }
    const Mtx34* jointMatrix90(Model* model) override {
        w.tag("jointMatrix90", S{w.name(model)});
        return static_cast<const Mtx34*>(w.retPtr("jointMatrix90"));
    }
    const Mtx34* jointMatrix94(Model* model) override {
        w.tag("jointMatrix94", S{w.name(model)});
        return static_cast<const Mtx34*>(w.retPtr("jointMatrix94"));
    }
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
    ModelAnim* makeModelAnim(void* memory, int32_t a, int32_t b) override {
        w.tag("makeModelAnim", S{w.name(memory), World::hex(uint32_t(a)), World::hex(uint32_t(b))});
        return static_cast<ModelAnim*>(w.retPtr("makeModelAnim"));
    }
    void bindAnim(ModelAnim* anim, int32_t a, const SafeName& name, uint32_t res) override {
        w.tag("bindAnim", S{w.name(anim), World::hex(uint32_t(a)), World::text(name.text), World::hex(res)});
    }
    void setAnimRange(ModelAnim* anim, int32_t a, int32_t b, int32_t c) override {
        w.tag("setAnimRange", S{w.name(anim), World::hex(uint32_t(a)), World::hex(uint32_t(b)), World::hex(uint32_t(c))});
    }
    void* makeAnimRate(int32_t a, int32_t b, int32_t c) override {
        w.tag("makeAnimRate", S{"L", World::hex(uint32_t(a)), World::hex(uint32_t(b)), World::hex(uint32_t(c))});
        return &rate;   // the original's answers its own object on the caller's stack
    }
    void setAnimRate(ModelAnim* anim, void*) override { w.tag("setAnimRate", S{w.name(anim), "L"}); }
    void stepAnim(ModelAnim* anim) override { w.tag("stepAnim", S{w.name(anim)}); }
    void applyAnim(ModelAnim* anim, EmitterSet* set, int32_t a) override {
        w.tag("applyAnim", S{w.name(anim), w.name(set), World::hex(uint32_t(a))});
    }
    const albw::SinCosTable& sinCos() override { return g_sincos; }

    uint8_t rate[0x20] = {};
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
    std::fprintf(stderr, "not a joint slot: %s\n", c.c_str());
    std::exit(2);
}

void addSlots(World& w, SlotHost& host) {
    using link_harness::plain;
    w.types["Player"] = plain<Player>({LINK_FIELD(Player, "m3D4", 'f', m3D4), LINK_FIELD(Player, "m3E8", 'u', m3E8),
                                       LINK_FIELD(Player, "model", 'p', model), LINK_FIELD(Player, "m614", 'p', m614)});
    w.types["PlayerState"] = plain<PlayerState>({LINK_FIELD(PlayerState, "m28", 'u', m28), LINK_FIELD(PlayerState, "m2C", 'u', m2C)});
    w.types["Player614"] = plain<Player614>({LINK_FIELD(Player614, "m9C", 'u', m9C)});
    w.types["Model"] = plain<uint8_t[0x100]>({});
    w.types["Mtx34"] = plain<Mtx34>({LINK_FIELD(Mtx34, "m", 'm', m)});
    w.types["Word"] = plain<uint32_t>({link_harness::Field{"w", 'u', [](void* o) { return o; }}});
    w.types["Raw"] = plain<uint8_t[0xA8]>({});
    w.types["EmitterSet"] = plain<EmitterSet>({
        LINK_FIELD(EmitterSet, "data", 'p', data), LINK_FIELD(EmitterSet, "res", 'p', res), LINK_FIELD(EmitterSet, "alive", 'b', alive),
        LINK_FIELD(EmitterSet, "m74", 'u', m74), LINK_FIELD(EmitterSet, "m78", 'u', m78), LINK_FIELD(EmitterSet, "m7C", 'u', m7C),
        LINK_FIELD(EmitterSet, "mtx", 'm', mtx.m), LINK_FIELD(EmitterSet, "flags", 'u', flags)});
    w.types["EmitterSetData"] = plain<EmitterSetData>({LINK_FIELD(EmitterSetData, "emitters", 'u', emitters)});
    w.types["EmitterSetRes"] = plain<EmitterSetRes>({LINK_FIELD(EmitterSetRes, "matrices", 'p', matrices)});
    w.types["EffectTable"] = plain<EffectTable>({
        LINK_FIELD(EffectTable, "m1C", 'u', m1C), LINK_FIELD(EffectTable, "m20", 'u', m20), LINK_FIELD(EffectTable, "m24", 'u', m24),
        LINK_FIELD(EffectTable, "m28", 'u', m28), LINK_FIELD(EffectTable, "m2C", 'u', m2C), LINK_FIELD(EffectTable, "m30", 'u', m30),
        LINK_FIELD(EffectTable, "m34", 'u', m34), LINK_FIELD(EffectTable, "m38", 'u', m38), LINK_FIELD(EffectTable, "m3C", 'u', m3C),
        LINK_FIELD(EffectTable, "m40", 'u', m40), LINK_FIELD(EffectTable, "m44", 'u', m44), LINK_FIELD(EffectTable, "m48", 'u', m48),
        LINK_FIELD(EffectTable, "m4C", 'u', m4C), LINK_FIELD(EffectTable, "m50", 'u', m50), LINK_FIELD(EffectTable, "m54", 'u', m54),
        LINK_FIELD(EffectTable, "m408", 'u', m408), LINK_FIELD(EffectTable, "m424", 'u', m424)});
    w.types["ModelAnim"] = plain<ModelAnim>({LINK_FIELD(ModelAnim, "frames", 'u', frames), LINK_FIELD(ModelAnim, "frame", 'p', frame)});
    w.types["AnimFrame"] = plain<AnimFrame>({
        LINK_FIELD(AnimFrame, "m08", 'f', m08), LINK_FIELD(AnimFrame, "m0C", 'f', m0C), LINK_FIELD(AnimFrame, "m10", 'f', m10),
        LINK_FIELD(AnimFrame, "m14", 'f', m14), LINK_FIELD(AnimFrame, "m18", 'u', m18), LINK_FIELD(AnimFrame, "m25", 'b', m25),
        LINK_FIELD(AnimFrame, "m26", 'b', m26)});

    w.types["Slot6E6CF0"] = slotType<EffectSlot6E6CF0>({LINK_FIELD(EffectSlot6E6CF0, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E6CF0, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E6CF0, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E6CF0, "s3", 'p', sets[3])});
    for (const char* v : {"6E88C4", "6E8914", "6E7FC0", "6E495C", "6E7F98"})
        w.types[std::string("Slot") + v] = slotType<EffectSlotJoint>({});
    w.types["Slot6E6CA0"] = slotType<EffectSlot6E6CA0>({LINK_FIELD(EffectSlot6E6CA0, "bow", 'p', bow),
        LINK_FIELD(EffectSlot6E6CA0, "emitter", 'u', emitter), LINK_FIELD(EffectSlot6E6CA0, "wx", 'f', where[0]),
        LINK_FIELD(EffectSlot6E6CA0, "wy", 'f', where[1]), LINK_FIELD(EffectSlot6E6CA0, "wz", 'f', where[2])});
    w.types["Slot6E893C"] = slotType<EffectSlot6E893C>({LINK_FIELD(EffectSlot6E893C, "anim", 'p', anim)});
    w.types["Slot6E8F7C"] = slotType<EffectSlot6E8F7C>({LINK_FIELD(EffectSlot6E8F7C, "hook", 'p', hook)});
    w.types["Slot6E9904"] = slotType<EffectSlot6E9904>({LINK_FIELD(EffectSlot6E9904, "anim", 'p', anim)});
    w.types["Slot6E7FE8"] = slotType<EffectSlot6E7FE8>({LINK_FIELD(EffectSlot6E7FE8, "s0", 'p', sets[0]),
        LINK_FIELD(EffectSlot6E7FE8, "s1", 'p', sets[1]), LINK_FIELD(EffectSlot6E7FE8, "s2", 'p', sets[2]),
        LINK_FIELD(EffectSlot6E7FE8, "s3", 'p', sets[3])});

    // slot NAME CLASS @OWNER
    w.commands["slot"] = [&w](const std::vector<std::string>& a) {
        PlayerState* owner = static_cast<PlayerState*>(w.ref(a[3]));
        const std::string& c = a[2];
        EffectSlot* s;
        if (c == "6E6CF0") s = new EffectSlot6E6CF0(owner);
        else if (c == "6E6CA0") s = new EffectSlot6E6CA0(owner);
        else if (c == "6E893C") s = new EffectSlot6E893C(owner);
        else if (c == "6E8F7C") s = new EffectSlot6E8F7C(owner);
        else if (c == "6E9904") s = new EffectSlot6E9904(owner);
        else if (c == "6E7FE8") s = new EffectSlot6E7FE8(owner);
        else s = new EffectSlotJoint(owner, jointKind(c));
        w.add(a[1], "Slot" + c, s, 1);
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
        else if (m == "isType") {
            const void* own = nullptr;
            const std::string c = w.block(a[1]).type.substr(4);
            if (c == "6E6CF0") own = EffectSlot6E6CF0::type();
            else if (c == "6E6CA0") own = EffectSlot6E6CA0::type();
            else if (c == "6E893C") own = EffectSlot6E893C::type();
            else if (c == "6E8F7C") own = EffectSlot6E8F7C::type();
            else if (c == "6E9904") own = EffectSlot6E9904::type();
            else if (c == "6E7FE8") own = EffectSlot6E7FE8::type();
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

}  // namespace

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
    World w;
    SlotHost host(w);
    addSlots(w, host);
    w.run(stdin);
    return 0;
}
