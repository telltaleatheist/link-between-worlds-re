// Our side of startup_enemy_death.py's ops (enemy_death_ops.h).
#include "enemy_death_ops.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <sstream>
#include <type_traits>
#include <vector>

#include "game/actor/actor_profile.h"
#include "game/actor/left_things.h"
#include "game/app/game_input.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_file.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/enemies/enemy.h"
#include "game/enemies/reactions.h"
#include "game/graphics/model_instance.h"
#include "game/player/player.h"
#include "game/sdk/h3d_model.h"
#include "made_player.h"

namespace objtest {

namespace {

namespace en = albw::enemies;
using BchStateSetOf = std::remove_pointer_t<decltype(albw::display::ModelInstance::states)>;
using MaterialStateOf = std::remove_pointer_t<decltype(BchStateSetOf::states)>;

// Another actor than a rupee, for the spawn that answers one.
struct Other : albw::Actor006F64F4 {};

struct World {
    Bare<albw::GameInput> input;
    Bare<albw::Object0070B728> save;
    Bare<albw::Object0070FB60> link;
    Bare<albw::player::Player> player;
    Bare<albw::Object00709DF8> world;
    Bare<albw::Object0070C8E0> map;
    Bare<albw::StageObject> stage;
    Bare<albw::Object0070D858> race;
    std::vector<albw::StageState> rows;
    Bare<en::Enemy> actor;   // the fields its death works on, and no more of it made
    Kept<albw::ActorRupee> rupee;
    Kept<Other> other;
    albw::ActorProfile profile;
    albw::ActorReaction reaction;
    int spawned = 0;
    Bare<albw::display::ModelInstance> instances[7];
    Bare<BchStateSetOf> sets[7];
    std::vector<MaterialStateOf> materials[7];
    std::string log;
};
World* gWorld = nullptr;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}
uint32_t bits(float f) {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
}
float real(uint32_t u) {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}

std::string record(const albw::Placement& p) {
    std::string out = hex(p.profile ? p.profile->id : 0xFFFFFFFF);
    for (int i = 0; i < 3; ++i)
        out += "," + hex(bits(p.position[i])) + "," + hex(bits(p.scale[i])) + "," + hex(p.angles[i]);
    for (const uint32_t v : {uint32_t(p.arg0), uint32_t(p.arg1), uint32_t(p.arg2), uint32_t(p.arg3), uint32_t(p.arg4),
                             uint32_t(p.arg5), uint32_t(p.arg6), uint32_t(p.arg7), uint32_t(p.onBank), uint32_t(p.offBank),
                             uint32_t(p.onFlag), uint32_t(p.offFlag), uint32_t(p.arg8), uint32_t(p.arg9),
                             uint32_t(p.arg10), uint32_t(p.arg11), uint32_t(p.arg12), bits(p.arg13), p.type, p.m4C,
                             uint32_t(uint16_t(p.room)), uint32_t(uint16_t(p.m52)), uint32_t(uint16_t(p.unique)),
                             uint32_t(uint16_t(p.serial)), uint32_t(p.linkCount), uint32_t(p.railCount), p.m2C0})
        out += "," + hex(v);
    return out;
}

void say(const std::string& s) { gWorld->log += " " + s; }

void fakes() {
    albw::gLeftThingParts.queue = [](const albw::Placement& p) { say("queue " + record(p)); };
    albw::gLeftThingParts.spawn = [](const albw::Placement& p) -> albw::Actor* {
        say("spawn " + record(p));
        if (gWorld->spawned == 0)
            return nullptr;
        return gWorld->spawned == 1 ? static_cast<albw::Actor*>(&gWorld->other.get())
                                    : static_cast<albw::Actor*>(&gWorld->rupee.get());
    };
    albw::gLeftThingParts.sound = [](albw::Actor006F64F4&, const char* name) { say(std::string("sound ") + name); };
    albw::gLeftThingParts.effect = [](albw::Actor006F64F4&, const char* name) { say(std::string("effect ") + name); };
}

void set(std::istringstream& in) {
    delete gWorld;
    gWorld = new World;
    World& w = *gWorld;
    fakes();
    albw::GameInput& input = w.input.clear();
    albw::Object0070B728& save = w.save.clear();
    albw::Object0070FB60& link = w.link.clear();
    albw::player::Player& player = w.player.clear();
    link.m10 = &player;
    albw::Object00709DF8& world = w.world.clear();
    albw::Object0070C8E0& map = w.map.clear();
    albw::StageObject& stage = w.stage.clear();
    map.stage = &stage;
    albw::Object0070D858& race = w.race.clear();
    albw::GameInput::sInstance = &input;
    albw::Object0070B728::sInstance = &save;
    albw::Object0070FB60::sInstance = &link;
    albw::Object00709DF8::sInstance = &world;
    albw::Object0070C8E0::sInstance = &map;
    albw::Object0070D858::sInstance = &race;
    en::Enemy& actor = w.actor.clear();
    albw::ActorRupee& rupee = w.rupee.renew();
    w.other.renew();
    actor.profile = &w.profile;
    rupee.m425 = rupee.m426 = 0xAA;
    for (int i = 0; i < 3; ++i)
        rupee.m530[i] = rupee.m3DC[i] = real(0x11111111);
    rupee.m544 = real(0x11111111);
    for (std::string item; in >> item;) {
        const std::size_t eq = item.find('=');
        const std::string key = item.substr(0, eq);
        std::vector<uint32_t> v;
        std::istringstream values(item.substr(eq + 1));
        for (std::string s; std::getline(values, s, ',');)
            v.push_back(uint32_t(std::stoul(s, nullptr, 16)));
        if (key == "seed") {
            for (int i = 0; i < 4; ++i)
                input.random.state[i] = v.at(i);
        } else if (key == "kind") {
            world.room.kind = int8_t(v.at(0));
        } else if (key == "flag") {
            save.setFlag(v.at(0), v.at(1) != 0);
        } else if (key == "life") {
            player.m598 = uint8_t(v.at(0));
            player.m599 = uint8_t(v.at(1));
        } else if (key == "link") {   // the room Link is in, and its number
            stage.room = int16_t(v.at(0));
            if (stage.room >= 0)
                stage.rooms[stage.room].number = int32_t(v.at(1));
        } else if (key == "rows") {   // the stage's number and how many rows there are
            map.stageNumber = v.at(0);
            map.stateCount = v.at(1);
            w.rows.assign(v.at(1), albw::StageState{});
            for (albw::StageState& r : w.rows)
                for (uint32_t& b : r.bits)
                    b = v.at(2);
            map.states = w.rows.data();
        } else if (key == "race") {
            race.m2B4 = v.at(0);
        } else if (key == "pos") {
            for (int i = 0; i < 3; ++i)
                actor.m3D0[i] = real(v.at(i));
        } else if (key == "angle") {
            actor.m3E8 = v.at(0);
        } else if (key == "arg0") {
            actor.record.arg0 = uint16_t(v.at(0));
        } else if (key == "serial") {
            actor.record.serial = int16_t(v.at(0));
        } else if (key == "room") {
            actor.record.room = int16_t(v.at(0));
        } else if (key == "actor") {
            w.profile.id = v.at(0);
        } else if (key == "drops") {
            w.reaction.drops = int16_t(v.at(0));
            actor.m3A0 = &w.reaction;
        } else if (key == "spawn") {
            w.spawned = int(v.at(0));
        } else if (key == "m5a0") {
            actor.m5A0 = v.at(0);
        } else if (key == "m4dc") {
            actor.m4DC = uint8_t(v.at(0));
        } else if (key == "leaves") {
            actor.leaves = uint8_t(v.at(0));
        } else if (key == "m854") {
            actor.m854 = real(v.at(0));
        } else if (key == "m858") {
            actor.m858 = uint8_t(v.at(0));
        } else if (key == "m894") {
            actor.m894 = uint8_t(v.at(0));
        } else if (key == "count") {
            actor.parts.modelCount = uint8_t(v.at(0));
        } else if (key == "model") {   // its place, whether it is there, how, its flags, then two words a material
            const uint32_t i = v.at(0);
            actor.parts.models[i].how = uint8_t(v.at(2));
            albw::display::ModelInstance& m = w.instances[i].clear();
            m.flags = v.at(3);
            auto& set_ = w.sets[i].clear();
            const std::size_t n = (v.size() - 4) / 2;
            w.materials[i].assign(n, MaterialStateOf{});
            for (std::size_t k = 0; k < n; ++k) {
                w.materials[i][k].m24[0] = v.at(4 + 2 * k);
                w.materials[i][k].m24[1] = v.at(5 + 2 * k);
            }
            set_.states = w.materials[i].data();
            set_.count = uint32_t(n);
            m.states = &set_;
            actor.parts.models[i].model = v.at(1) ? &m : nullptr;
        } else {
            std::abort();
        }
    }
}

std::string state() {
    World& w = *gWorld;
    std::string out = " m5a0=" + hex(w.actor->m5A0) + " m4dc=" + hex(w.actor->m4DC) + " gone=" + hex(w.actor->m2D7) + " leaves=" + hex(uint8_t(w.actor->leaves)) + " rand=";
    for (const uint32_t s : w.input->random.state)
        out += hex(s) + ",";
    for (int i = 0; i < 7; ++i) {
        const albw::display::ModelInstance* const model = w.actor->parts.models[i].model;
        if (!model)
            continue;
        out += " model" + hex(i) + "=" + hex(model->flags);
        for (const MaterialStateOf& m : w.materials[i])
            out += "," + hex(m.m24[0]) + "," + hex(m.m24[1]);
    }
    out += " rows=";
    for (std::size_t r = 0; r < w.rows.size(); ++r)
        for (uint32_t k = 0; k < albw::StageState::kWords; ++k)
            out += hex(w.rows[r].bits[k]) + ",";
    const albw::ActorRupee& r = w.rupee.get();
    out += " rupee=" + hex(r.m425) + "," + hex(r.m426);
    for (int i = 0; i < 3; ++i)
        out += "," + hex(bits(r.m3DC[i])) + "," + hex(bits(r.m530[i]));
    return out + "," + hex(bits(r.m544));
}

void call(std::istringstream& in, std::string& answer) {
    World& w = *gWorld;
    std::string what;
    in >> what;
    std::vector<uint32_t> v;
    for (std::string s; in >> s;)
        v.push_back(uint32_t(std::stoul(s, nullptr, 16)));
    auto x = [&](std::size_t i) { return v.at(i); };
    en::Enemy& actor = w.actor.get();
    float a[3], b[3];
    auto three = [&](float* out, std::size_t from) {
        for (int i = 0; i < 3; ++i)
            out[i] = real(x(from + i));
    };
    uint32_t ret = 0;
    w.log.clear();
    if (what == "die") {
        ret = actor.die(int32_t(x(0)), int32_t(x(1)), int32_t(x(2)));
    } else if (what == "leaving") {
        actor.dieLeaving(uint8_t(x(0)));
    } else if (what == "again") {
        actor.dieAgainLeaving(uint8_t(x(0)));
    } else if (what == "first" || what == "second") {
        const en::Color& c = what == "first" ? en::Reactions::tintFirst() : en::Reactions::tintSecond();
        ret = uint32_t(c.a) | uint32_t(c.b) << 8 | uint32_t(c.g) << 16 | uint32_t(c.r) << 24;
    } else if (what == "dying") {
        actor.dyingFrame(int32_t(x(0)));
    } else if (what == "effect") {
        actor.deathEffect(x(0), x(1));
    } else if (what == "untint") {
        actor.untint();
    } else if (what == "uncolor") {
        actor.parts.uncolor(int32_t(x(0)));
    } else if (what == "tint") {
        actor.tint();
    } else if (what == "color") {
        const en::Color c{uint8_t(x(0)), uint8_t(x(1)), uint8_t(x(2)), uint8_t(x(3))};
        actor.parts.color(c, int32_t(x(4)));
    } else if (what == "leave") {
        three(a, 0);
        albw::leaveThing(actor, a, x(3), int32_t(x(4)));
    } else if (what == "react") {
        three(a, 0);
        albw::leaveByReaction(actor, a, x(3));
    } else if (what == "bit") {
        albw::Object0070C8E0::sInstance->setSerialTaken(x(0), x(1) != 0);
    } else if (what == "mark") {
        albw::markTaken(actor.record);
    } else if (what == "pick") {
        uint16_t row[albw::kDropThings];
        for (int i = 0; i < albw::kDropThings; ++i)
            row[i] = uint16_t(x(i));
        ret = uint32_t(albw::pickDrop(row));
    } else if (what == "apart") {
        ret = uint32_t(albw::pickDropApart(x(0)));
    } else if (what == "heart") {
        three(a, 0);
        albw::leaveHeart(a, int32_t(x(3)));
    } else if (what == "rupee") {
        three(a, 2);
        three(b, 5);
        ret = uint32_t(albw::leaveRupee(a, x(0), x(1), b, int32_t(x(8))));
    } else if (what == "fairy") {
        three(a, 0);
        const uint32_t angle = x(3);
        albw::leaveFairy(a, angle, x(4), int32_t(x(5)));
    } else if (what == "jar") {
        three(a, 0);
        albw::leaveMagicJar(a, x(3), int32_t(x(4)));
    } else if (what == "bee") {
        three(a, 0);
        albw::leaveBee(a, x(3), x(4), uint16_t(x(5)));
    } else if (what == "part") {
        three(a, 1);
        albw::leaveMonsterPart(a, x(0), uint16_t(x(4)), int32_t(x(5)));
    } else {
        std::abort();
    }
    answer = hex(ret) + ";" + w.log + ";" + state();
}

}  // namespace

bool enemyDeathOp(const std::string& text, std::string& answer) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op == "edset") {
        set(in);
        answer = "-";
    } else if (op == "edcall") {
        call(in, answer);
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
