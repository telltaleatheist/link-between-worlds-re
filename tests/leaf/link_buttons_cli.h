// Link's button and gauge checks (src/game/player/player_buttons) for leaf_cli: tests/differential/test_link_buttons.py.
// Included by tests/assets/leaf_cli.cpp after its Call; the part, the Player, the input, the engine and the object at
// 0x0070B728 are ours, set from the case's state buffer (its layout: test_link_buttons.py, STATE).
#ifndef ALBW_TESTS_LEAF_LINK_BUTTONS_CLI_H
#define ALBW_TESTS_LEAF_LINK_BUTTONS_CLI_H

#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <string>

#include "../../src/game/app/engine_singleton.h"
#include "../../src/game/common/world_objects.h"
#include "../../src/game/globals/globals.h"
#include "../../src/game/player/effect_slots.h"
#include "../../src/game/graphics/model_animator.h"
#include "../../src/game/player/player.h"
#include "../../src/game/player/player_buttons.h"
#include "../../src/game/player/player_parts.h"
#include "../../src/game/sead/controller_mgr.h"

namespace link_buttons {

using namespace albw::player;
namespace display = albw::display;
using albw::ActorProfile;
using albw::LinkModel;
using albw::LinkModels;
using albw::SinCosTable;

// The part's constructor asks its host only for the input; nothing else here is called.
class ButtonHost : public EffectSlotHost {
public:
    void* input = nullptr;
    const SinCosTable* sincos = nullptr;
    const LinkModels* linkModels() override { return {}; }
    void initCreateArg(display::ModelInstanceArg*, display::BchModel*) override {}
    display::ModelInstance* createInstance(display::ModelInstanceArg*) override { return {}; }
    const uint32_t* stateWord(display::ModelInstance*, int32_t, int32_t) override { return {}; }
    void setStateWord(display::ModelInstance*, int32_t, int32_t, const void*) override {}
    void setShown(display::ModelInstance*, int32_t, int32_t) override {}
    void placeJoints(display::ModelInstance*) override {}
    int32_t joint(display::ModelInstance*, const SafeName&) override { return {}; }
    int32_t meshNamed(display::ModelInstance*, const SafeName&) override { return {}; }
    const Mtx34* jointMatrix80(LinkModel*) override { return {}; }
    const Mtx34* jointMatrix88(LinkModel*) override { return {}; }
    const Mtx34* jointMatrix90(LinkModel*) override { return {}; }
    const Mtx34* jointMatrix94(LinkModel*) override { return {}; }
    const Mtx34* jointMatrix9C(LinkModel*) override { return {}; }
    const Mtx34* jointMatrixA0(LinkModel*) override { return {}; }
    int32_t stateLevel(PlayerItems*) override { return {}; }
    const ActorProfile* actorProfile(uint32_t) override { return {}; }
    uint32_t playerProfileId() override { return {}; }
    void* allocate(uint32_t) override { return {}; }
    display::ModelAnimator* makeAnimator(void*, int32_t, const SafeName&, int32_t) override { return {}; }
    void setAnimation(display::ModelAnimator*, int32_t, display::BchAnimation*) override {}
    void setJoints(display::ModelAnimator*, int32_t, const SafeName&, const display::BchResource*) override {}
    void setMaterials(display::ModelAnimator*, int32_t, const SafeName&, const display::BchResource*) override {}
    void setUpAnimator(display::ModelAnimator*, int32_t, int32_t, display::ModelInstance*) override {}
    display::AnimatorRequest makeRequest(int32_t, int32_t, uint8_t) override { return {}; }
    void playAgain(display::ModelAnimator*, const display::AnimatorRequest&) override {}
    void ask(display::ModelAnimator*, const display::AnimatorRequest&) override {}
    void call4CEA18(display::ModelInstance*, int32_t, int32_t) override {}
    void restJoints(display::BchModel*, display::BchSkeleton*) override {}
    void drawList2(display::ModelInstance*, int32_t, int32_t) override {}
    uint32_t inputRandomU32() override { return {}; }
    void* inputPart340() override { return input; }
    void stepAnimator(display::ModelAnimator*) override {}
    void applyAnimator(display::ModelAnimator*, display::ModelInstance*, int32_t) override {}
    const SinCosTable& sinCos() override { return *sincos; }
};

struct Scene {
    ButtonHost host;
    sead::ControllerBase pad{32, 0, 0, 0};
    // Never destroyed: his destructor tells the sound system, which is not here.
    alignas(Player) unsigned char him[sizeof(Player)];
    Player& player = *new (him) Player;
    PlayerPart5FC* part = nullptr;
    albw::Object0070B728 save;
    albw::Object0070B728Part44 busy;
    albw::EngineSingleton* engine = nullptr;

    explicit Scene(const SinCosTable& table) {
        host.input = &pad;
        host.sincos = &table;
        part = new PlayerPart5FC(host, &player, 0);
        engine = reinterpret_cast<albw::EngineSingleton*>(engineBytes);
    }
    // The engine is never constructed (its constructor needs the game's threads and heaps): the checks read only its
    // +0x23, which these zeroed bytes hold.
    alignas(albw::EngineSingleton) uint8_t engineBytes[sizeof(albw::EngineSingleton)] = {};
};

inline uint32_t u32(const uint8_t* p) {
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

// The globals the checks read, put back as they were when the call is done.
struct Restore {
    uint8_t dbc[4];
    albw::EngineSingleton* engine = albw::EngineSingleton::sInstance;
    albw::Object0070B728* save = albw::Object0070B728::sInstance;
    Restore() { std::memcpy(dbc, albw::g_00710DA8 + 0x14, 4); }
    ~Restore() {
        std::memcpy(albw::g_00710DA8 + 0x14, dbc, 4);
        albw::EngineSingleton::sInstance = engine;
        albw::Object0070B728::sInstance = save;
    }
};

// The case's part (its +0x24 and +0x2C) and state buffer put in place.
inline void setUp(Scene& s, const uint8_t* part, const uint8_t* state) {
    float m24;
    std::memcpy(&m24, part + 0x24, 4);
    s.part->m24 = m24;
    s.part->m2C = u32(part + 0x2C);
    s.pad.padTrig = u32(state + 0);
    s.pad.padHold = u32(state + 4);
    s.player.m694[1].m05 = int8_t(state[8]);
    s.player.m694[2].m05 = int8_t(state[9]);
    s.engine->m23 = state[0xA];
    s.save.m44 = state[0xB] ? &s.busy : nullptr;
    std::memcpy(albw::g_00710DA8 + 0x14, state + 0xC, 4);
    std::memcpy(&s.player.m5AC.m04, state + 0x10, 4);
    albw::EngineSingleton::sInstance = s.engine;
    albw::Object0070B728::sInstance = &s.save;
}

template <class Call>
void add(std::map<std::string, std::function<void(Call&)>>& t, const SinCosTable& table) {
    static const SinCosTable* tableAt = &table;
    auto scene = []() -> Scene& { static Scene s(*tableAt); return s; };
    using Check = int32_t (*)(const PlayerPart5FC*);
    static const std::pair<const char*, Check> kChecks[] = {
        {"item2Pressed", item2Pressed}, {"item3Pressed", item3Pressed}, {"item4Pressed", item4Pressed},
        {"item5Pressed", item5Pressed}, {"item6Pressed", item6Pressed}, {"item7Pressed", item7Pressed},
        {"item8Pressed", item8Pressed}, {"item9Pressed", item9Pressed}, {"item10Pressed", item10Pressed},
        {"item11Pressed", item11Pressed}, {"item12Pressed", item12Pressed}, {"item13Pressed", item13Pressed},
        {"item14Pressed", item14Pressed}, {"item16Pressed", item16Pressed}, {"item17Pressed", item17Pressed},
        {"item1OrBit14Pressed", item1OrBit14Pressed}, {"item4Up", item4Up}, {"item5Up", item5Up},
        {"item6Up", item6Up}, {"item7Up", item7Up}, {"item8Up", item8Up}, {"item9Up", item9Up},
        {"item10Up", item10Up}, {"item11Up", item11Up}, {"item6Held", item6Held}, {"dashHeld", dashHeld},
        {"dashPressed", dashPressed}, {"shieldPressed", shieldPressed}, {"slotOrBit1Pressed", slotOrBit1Pressed},
        {"slot2Pressed", slot2Pressed}, {"slot1Pressed", slot1Pressed},
    };
    for (const auto& k : kChecks) {
        const Check fn = k.second;
        // r0 the part (buffer 0), the state in buffer 1
        t[std::string("button_") + k.first] = [scene, fn](Call& c) {
            Scene& s = scene();
            Restore r;
            setUp(s, c.p(0), c.p(1));
            c.r[0] = uint32_t(fn(s.part));
        };
    }
    // r1 the item, or the bottle
    t["button_itemButton"] = [scene](Call& c) {
        Scene& s = scene();
        Restore r;
        setUp(s, c.p(0), c.p(1));
        c.r[0] = itemButton(s.part, int32_t(c.i[1]));
    };
    t["button_bottlePressed"] = [scene](Call& c) {
        Scene& s = scene();
        Restore r;
        setUp(s, c.p(0), c.p(1));
        c.r[0] = uint32_t(bottlePressed(s.part, int32_t(c.i[1])));
    };
    // r1 the way (buffer 1), r2 the fallback, r3 the Player's +0x5AC (ours: the Player); the state in buffer 2
    t["button_bit1PressedWay"] = [scene](Call& c) {
        Scene& s = scene();
        Restore r;
        setUp(s, c.p(0), c.p(2));
        uint32_t way = u32(c.p(1));
        c.r[0] = uint32_t(bit1PressedWay(s.part, &way, c.i[2], &s.player));
        std::memcpy(c.p(1), &way, 4);
    };
    using Gauge = int32_t (*)(const PlayerPart5F8*);
    static const std::pair<const char*, Gauge> kGauges[] = {
        {"item2Ready", item2Ready}, {"item6Ready", item6Ready}, {"item4Ready", item4Ready},
        {"item10Ready", item10Ready}, {"item8Ready", item8Ready}, {"gaugeReady36C", gaugeReady36C},
        {"item9Ready", item9Ready}, {"item7Ready", item7Ready}, {"item11Ready", item11Ready},
        {"item3Ready", item3Ready}, {"item5Ready", item5Ready},
    };
    for (const auto& k : kGauges) {
        const Gauge fn = k.second;
        // r0 the +0x5F8 part (buffer 0): its +0x10
        t[std::string("button_") + k.first] = [fn](Call& c) {
            static PlayerPart5F8 part(0);
            std::memcpy(&part.m10, c.p(0) + 0x10, 4);
            c.r[0] = uint32_t(fn(&part));
        };
    }
}

}  // namespace link_buttons

#endif
