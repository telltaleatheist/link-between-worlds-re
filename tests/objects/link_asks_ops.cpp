// Our side of the operation of tests/objects/link_asks_read.py: Link's frame with what the game gives his state machine.
#include "link_asks_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>

#include "crt/arm_float.h"
#include "game/actor/actor_profile.h"
#include "game/actor/area_change_clip.h"
#include "game/app/game_input.h"
#include "game/common/fader_tasks.h"
#include "game/common/met_actors.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/model_instance2.h"
#include "game/effect/effect_holder.h"
#include "game/player/effect_slots.h"
#include "game/common/world_objects.h"
#include "game/player/blast.h"
#include "game/player/flat_link.h"
#include "game/player/link_leap.h"
#include "game/player/player.h"
#include "game/sound/link_sounds.h"
#include "game/player/player_host.h"
#include "game/player/player_parts.h"
#include "game/player/player_step.h"
#include "game/player/state_action.h"
#include "game/player/state_machine.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_library.h"
#include "course_ops.h"
#include "link_made_ops.h"
#include "links_ops.h"
#include "quiet_actor.h"

namespace objtest {

namespace {

using namespace albw::player;
using albw::sound::SoundSystem;

const PlayerParts gGame = gPlayerParts;   // as the game has them, before any test
const StepParts gGameStep = gStepParts;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
std::string word(float v) { return hex(albw_f32_bits(v)); }
std::string three(const float* v) { return word(v[0]) + "," + word(v[1]) + "," + word(v[2]); }
void note(const std::string& text) { linksLog() += (linksLog().empty() ? "" : " ") + text; }

struct Variables final : albw::sound::NotPortedLibrary {
    void writeGlobalVariable(int32_t variable, int32_t value) override { note("4102bc:" + hex(uint32_t(variable)) + "," + hex(uint32_t(value))); }
};

// The game's own, but for what is not ported that he meets here: that is answered as link_asks_read.py's ANSWERED is.
struct AskHost final : GameHost {
    void call4102BC(int32_t a, int32_t b) override {   // the game's, on a library that says what it is told
        static Variables variables;
        albw::sound::SoundLibrary& own = albw::sound::soundLibrary();
        albw::sound::setSoundLibrary(&variables);
        GameHost::call4102BC(a, b);
        albw::sound::setSoundLibrary(&own);
    }
    void call18B874(float* at, const float* speed, uint32_t way, int32_t strong, uint32_t number) override {
        note("18b874:" + three(at) + "," + three(speed) + "," + hex(way) + "," + hex(uint32_t(strong)) + "," + hex(number));
    }
    albw::Actor* spawnActor(albw::Placement* record, int32_t how) override {
        if (!answersSpawns)
            return GameHost::spawnActor(record, how);
        uint32_t kind = 0;
        while (albw::actorProfile(kind) != record->profile)
            ++kind;
        std::string turned;
        for (uint32_t angle : record->angles)
            turned += "," + hex(angle);
        note("4c4af4:" + hex(kind) + "," + three(record->position) + turned + "," + hex(record->arg0) + "," + hex(uint32_t(how)));
        static QuietActor<>& one = *::new QuietActor<>;
        return spawns ? &one : nullptr;
    }
    int32_t call52E7D8(Player* player, int32_t damage) override {
        if (hurts == 0)
            return GameHost::call52E7D8(player, damage);
        note("52e7d8:" + hex(uint32_t(damage)));
        return hurts;
    }
    bool answersSpawns = false, spawns = false;
    int32_t hurts = 0;
};

// One actor of each class he asks about, in link_asks_read.py's order.
struct QuietDoor : QuietActor<albw::Actor007260C8> {
    uint32_t action(uint32_t*) override { return 0; }
    int32_t act(albw::ActorDeed&) override { return 0; }
};
struct QuietThing : QuietActor<albw::Actor00726A64> {
    uint32_t action(uint32_t*) override { return 0; }
    int32_t act(albw::ActorDeed&) override { return 0; }
};
template <class Hole>
struct QuietHole : QuietActor<Hole> {
    void goesIn() override {}
};
template <class Clip>
struct QuietClip : Clip {
    using Clip::Clip;
    void endSetUp() override {}
    void setUp() override {}
    bool mayCalc() override { return false; }
    void afterCalc(int32_t) override {}
};
template <class T, class... Args>
albw::Actor* kept(Args&&... args) { return ::new T(static_cast<Args&&>(args)...); }   // no heap's, and never taken out
albw::Actor* actorOf(uint32_t i) {
    if (i >= 12) {
        static albw::Actor* const scene[] = {kept<QuietHole<albw::Actor0072688C>>(), kept<QuietHole<albw::Actor00725FB8>>(), kept<QuietActor<albw::Actor00725E88>>()};
        return scene[i - 12];
    }
    if (i >= 10) {   // a clip, or the class of the stairs: made whole, with its collider in the world
        albw::Placement record{};
        static albw::ActorProfile profile = *albw::actorProfile(0x167);   // no kind's own shape is read in this scene
        profile.shapes[0].type = albw::Shape::Ball;
        record.profile = &profile;
        return i == 10 ? kept<QuietClip<albw::ActorClip>>(record) : kept<QuietClip<albw::Actor0072665C>>(record);
    }
    static albw::Actor* const made[] = {
        kept<QuietActor<>>(), kept<QuietActor<albw::Actor006F64F4>>(), kept<QuietThing>(), kept<QuietDoor>(), kept<QuietSwingDoor>(), kept<QuietCarried>(),
        kept<QuietActor<albw::Actor00725F18>>(),
        kept<QuietActor<albw::Actor00725B28>>(), kept<QuietActor<albw::Actor007279C4>>()};
    return i < sizeof made / sizeof *made ? made[i] : linkMade();
}

// Whether a leap's ball met something, and the last thing that counted (its kind is 0x1F until one does).
std::string metBy(const LeapProbe& probe, bool met) {
    return hex(met) + "," + hex(probe.kind) + (probe.kind == 0x1F ? "" : "," + hex(probe.surface) + "," + three(probe.normal));
}

// What there is of him that link_made_ops.cpp has nothing of: how large his sword is drawn, each half of him's frame and rate, and whether
// the effects of swings go on.
std::string drawn(const Player& p) {
    const EffectSlot* const sword = p.m630[0];
    std::string out = sword && sword->set ? three(sword->set->scale) : "-";
    for (const albw::LinkModel::Motion* half : {&p.model->upper, &p.model->lower})
        out += ";" + word(half->frame()) + "," + word(half->animator->plays0.ptr->m10);
    const auto* const effects = albw::effect::EffectHolder::sInstance;
    return out + ";" + (effects ? hex(effects->uses[4].flag) : "-");
}

// A number of the action of the sword or of swimming, of his things or of his machine's: link_asks_read.py's PUTS.
void set(const std::string& name, uint32_t v) {
    Player& p = *linkMade();
    StateMachine& m = *p.m614;
    if (name == "level" || name == "spin") {
        p.part40C.m28[name == "level" ? 0 : 0x2C] = int32_t(v);
        return;
    }
    if (name == "since" || name == "age") {
        (name == "since" ? m.mA4 : m.frames) = v;
        return;
    }
    if (name == "taken") {
        p.m604->m168 = uint8_t(v);
        return;
    }
    if (name == "afloat") {
        m.mA8 = v;
        return;
    }
    if (name == "flows") {
        p.m604->m529 = uint8_t(v);
        return;
    }
    for (int i = 0; i < 3; ++i)
        if (name == std::string("flow") + "xyz"[i]) {
            p.m604->m51C[i] = albw_f32_from_bits(v);
            return;
        }
    if (SwimAction* const swims = std::get_if<SwimAction>(m.slot)) {
        if (name == "edge" || name == "stroke")
            (name == "edge" ? swims->m70 : swims->m74) = int32_t(v);
        else if (name == "dashed")
            swims->m78 = uint8_t(v);
    }
    SwordAction* const sword = std::get_if<SwordAction>(m.slot);
    if (!sword)
        return;
    SwordAction& a = *sword;
    const std::pair<const char*, uint8_t*> bytes[] = {{"falls", &a.m155}, {"soft", &a.m156}, {"turns", &a.m158}};
    for (const auto& [n, at] : bytes)
        if (name == n)
            *at = uint8_t(v);
    const std::pair<const char*, int32_t*> counts[] = {{"still", &a.m160}, {"held", &a.m17C}, {"stands", &a.m1BC}, {"cuts", &a.m15C}};
    for (const auto& [n, at] : counts)
        if (name == n)
            *at = int32_t(v);
    const std::pair<const char*, float*> floats[] = {{"pushx", &a.m180[0]}, {"pushy", &a.m180[1]}, {"pushz", &a.m180[2]}, {"began", &a.m1C8}, {"over", &a.m148}};
    for (const auto& [n, at] : floats)
        if (name == n)
            *at = albw_f32_from_bits(v);
    const std::pair<const char*, albw::EffectPlayed*> played[] = {{"swingid", &a.swing}, {"spinid", &a.spin}, {"chargeid", &a.charge}, {"chargedid", &a.charged}};
    for (const auto& [n, at] : played)
        if (name == n)
            at->id = v;
    if (name == "row")
        a.m74 = int8_t(v);
}

// One of the game's answers asked for by itself, with what its callers give it.
std::string asked(GameHost& host, const std::string& what, const std::vector<std::string>& w) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto name = [&](size_t i) { return sead::SafeString(w.at(i).c_str()); };
    Player& p = *linkMade();
    StateMachine& m = *p.m614;
    SoundSystem* const sound = host.object711F50();
    if (what == "size") {
        int32_t angle = int32_t(x(0));
        return hex(host.call58E2B8(&angle));
    } else if (what == "way") {
        const float v[3] = {f(0), f(1), f(2)};
        return hex(host.call68C690(v));
    } else if (what == "chase") {
        float v = f(0);
        host.chaseByRate(&v, f(1), f(2), f(3), f(4));
        return word(v);
    } else if (what == "row") {
        uint32_t words[sizeof(albw::PlacedLook) / 4];
        const albw::PlacedLook row = host.cameraRow(x(0));
        std::memcpy(words, &row, sizeof words);
        std::string out;
        for (uint32_t v : words)
            out += hex(v) + ",";
        return out;
    } else if (what == "side") {
        albw::CaptureFader::sSlitSide = int8_t(x(0));
        const std::string was = hex(uint8_t(*host.byte7128A8()));
        *host.byte7128A8() = int8_t(x(1));
        return was + "," + hex(uint8_t(albw::CaptureFader::sSlitSide));
    } else if (what == "bits") {
        static albw::Object007142C8& game = *::new albw::Object007142C8;
        albw::Object007142C8* const had = albw::Object007142C8::sInstance;
        albw::Object007142C8::sInstance = &game;
        game.m33E = uint16_t(x(0));
        host.object7142C8()->m33E |= 4;
        albw::Object007142C8::sInstance = had;
        return hex(game.m33E);
    } else if (what == "place") {
        return three(host.object70FB60()->m1C);
    } else if (what == "wall") {
        p.m5AC.m04 = f(0);
        p.m5AC.m14 = x(0);
        p.m5AC.m00[1] = uint8_t(x(0));
        for (float* v : {p.m5AC.m08, p.m5AC.m18, p.m5AC.m24, p.m5AC.m30, p.m5AC.m3C})
            v[0] = v[1] = v[2] = f(0);
        host.call1E45E0(&p.m5AC);
        host.call1FE4C0(p.m5F4);
    } else if (what == "hand") {
        const Mtx34& hand = *host.call53ED3C(p.model);
        std::string out;
        for (int i = 0; i < 12; ++i)
            out += word(hand.m[i]) + ",";
        return out;
    } else if (what == "last") {
        return word(host.call53EDAC(x(0) ? &p.model->lower : &p.model->upper));
    } else if (what == "hearts") {
        p.m598 = uint8_t(x(0));
        return hex(uint32_t(host.call1DD48C(&p, int32_t(x(1)), 1)));
    } else if (what == "flat") {
        p.m59C[3] = f(2);
        return hex(uint32_t(host.call1DCE44(&p, int32_t(x(0)), int32_t(x(1)))));
    } else if (what == "leave") {
        p.m59C[3] = f(0);
        p.m5AC.m00[1] = uint8_t(x(1));
        p.m5AC.m04 = f(2);
        return hex(uint32_t(host.call52E83C(&p)));
    } else if (what == "stands") {
        p.m604->ground.flags = x(0);
        p.m604->groundBefore.flags = x(1);
        p.m604->m168 = uint8_t(x(2));
        p.m604->m169 = uint8_t(x(3));
        p.m604->m16A = uint8_t(x(4));
        return hex(uint32_t(host.call552FC0(p.m604)));
    } else if (what == "stick") {
        p.m5FC->m24 = f(0);
        p.m5FC->m28 = f(1);
        p.m5FC->m2C = x(2);
        return hex(host.call54C998(p.m5FC, x(3)));
    } else if (what == "bottles") {
        std::string out;
        for (uint32_t i = 0x11; i < 0x18; ++i) {
            p.part40C.m28[i] = i == x(0) ? 0 : int32_t(0x100 + i);
            if (i >= 0x12 && i <= 0x16)
                p.part40C.mDC[i - 0x12] = 0x200 + i;
        }
        for (int32_t i = 0x11; i < 0x18; ++i)
            out += (out.empty() ? "" : ",") + hex(uint32_t(host.call537C14(&p, i)));
        return out;
    } else if (what == "let") {
        const float at[3] = {f(2), f(3), f(4)};
        p.m620 = x(0);
        host.call1DC3C4(&p, at, int32_t(x(1)));
        return hex(p.m620);
    } else if (what == "gone") {
        m.m5C = x(0);
        return hex(uint32_t(host.call5591A0(&m)));
    } else if (what == "ended") {
        m.m84 = decltype(m.m84)(x(0));
        host.call2919DC(&m);
    } else if (what == "look") {
        const float at[3] = {f(1), f(2), f(3)};
        host.setLookAt(p.model, x(0) != 0, at, f(4), f(5));
    } else if (what == "sort") {
        HitReceiver& hits = *p.m608;
        hits.m394 = int32_t(w.size());
        for (size_t i = 0; i < w.size(); ++i) {
            hits.nodes[i].far = f(i);
            hits.m39C[i] = &hits.nodes[i];
        }
        host.sortHits(&hits);
        std::string out;
        for (size_t i = 0; i < w.size(); ++i)
            out += hex(uint32_t(hits.m39C[i] - hits.nodes)) + ",";
        for (size_t i = 0; i < w.size(); ++i)
            hits.nodes[i].far = 0.0f;
        hits.m394 = 0;
        return out;
    } else if (what == "named") {
        SoundArgs688F58 args;
        host.call688F58(&args, name(1));
        const std::string out = std::string(args.name.cstr()) + ",";
        p.m604->ground.kind = uint8_t(x(0));
        host.call4EBC10(sound, &args);
        return out + args.name.cstr();
    } else if (what == "room") {
        return hex(uint32_t(host.call581D60()));
    } else if (what == "kind") {
        const albw::Placement had = p.record;
        p.record.arg4 = decltype(p.record.arg4)(x(0));
        p.record.arg5 = decltype(p.record.arg5)(x(1));
        p.record.arg6 = decltype(p.record.arg6)(x(2));
        p.record.arg7 = decltype(p.record.arg7)(x(3));
        const std::string out = hex(host.call588BE4(&p)) + "," + hex(uint32_t(host.call588BF0(&p, 0))) + "," + hex(uint32_t(host.call588BF0(&p, 1)));
        p.record = had;
        return out;
    } else if (what == "class") {
        albw::Actor* const a = actorOf(x(0));
        const bool is[] = {host.isActorType725B44(a), host.isActorType726A64(a), host.isActorType7260C8(a), host.isActorType726954(a), host.isRateActor(a),
                           host.isActorType72665C(a), host.isActorType725F18(a), host.isActorType725B28(a), host.isActorType7279C4(a),
                           host.isActorType72688C(a), host.isActorType725FB8(a), host.isActorType725E88(a)};
        std::string out;
        for (bool v : is)
            out += v ? '1' : '0';
        return out;
    } else if (what == "sand") {
        auto& sand = static_cast<albw::Actor00725B28&>(*actorOf(7));
        sand.m440 = uint8_t(x(0));
        sand.m2D7 = 0;
        host.call147DA0(&sand);
        return hex(sand.m2D7);
    } else if (what == "light") {
        static albw::Object006E62DC light;
        light.distance = f(3);
        const float at[3] = {f(0), f(1), f(2)};
        host.call3879AC(&light, at);
        return three(light.places[0]);
    } else if (what == "events") {
        std::string out;
        for (void* const part : m.parts) {
            auto* const event = static_cast<albw::Object0070B728Part44*>(part);
            out += std::string(host.isActorType7261E8(event) ? "1" : "0") + (host.isActorType725EF8(event) ? "1" : "0") + ",";
        }
        return out;
    } else if (what == "flag") {
        const std::string was = hex(uint32_t(host.call584B94(host.object70B728(), x(0))));
        host.call4CDF40(host.object70B728(), x(0), x(1));
        return was + "," + hex(uint32_t(host.call584B94(host.object70B728(), x(0))));
    } else if (what == "effect") {
        host.call4A1B9C(p.effects.m20, w.at(0).c_str());
    } else if (what == "start") {
        host.call4E9BEC(sound, name(0), 0);
    } else if (what == "step") {
        return hex(albw::sound::startStep(*sound, name(0), nullptr, false, f(1)));
    } else if (what == "speak") {
        if (x(0) == 0) {
            host.call150A84Name(&p, name(1), 0);
        } else {
            SoundArgs688F58 args;
            host.call688F58(&args, name(1));
            host.call150A84(&p, &args, 0);
        }
    } else if (what == "stop") {
        host.call2DF0B0(sound, name(0), int32_t(x(1)));
    } else if (what == "hold") {
        host.call587B50(sound, name(0), 0);
    } else if (what == "music") {
        return hex(uint32_t(host.call540304(sound)));
    } else if (what == "meets") {   // a leap's ball told of one thing
        LeapProbe probe;
        host.call377220(&probe, p.m2CC, 0.2f, int32_t(x(4)), int32_t(x(5)));
        probe.facing = uint8_t(x(6));
        probe.way = x(7);
        albw::LineAnswer answer;
        answer.kind = uint16_t(x(0));
        for (int i = 0; i < 3; ++i)
            answer.normal[i] = f(1 + size_t(i));
        return metBy(probe, probe.told.met(answer));
    } else if (what == "leap") {
        LeapProbe probe;
        host.call377220(&probe, p.m2CC, 0.2f, 1, 1);
        uint32_t way = x(0);
        const int32_t met = host.call5465D0(&m.action(), &probe, &way, f(1), f(2));
        return metBy(probe, met != 0) + "," + hex(way);
    } else if (what == "ball") {
        LeapProbe probe;
        host.call377220(&probe, p.m2CC, f(6), int32_t(x(7)), int32_t(x(8)));
        const float from[3] = {f(0), f(1), f(2)}, to[3] = {f(3), f(4), f(5)};
        return metBy(probe, probe.goes(from, to));
    } else if (what == "listed") {
        host.call2D3110(p.m604->m28, int32_t(x(0)));
        const albw::display::ModelInstance2& painting = *p.m604->m28->painting;
        std::string out = hex(painting.flags) + ":";
        for (int32_t i = 0; i < painting.meshes.ptrNum; ++i)
            out += hex(static_cast<albw::display::MeshDraw*>(painting.meshes.ptrs[i])->mesh07) + ",";
        return out;
    } else if (what == "lands") {
        p.m604->ground.kind = uint8_t(x(0));
        if (w.size() > 1)
            sound->player = nullptr;
        host.call4EB5E8(sound);
        sound->player = &p;
    } else if (what == "act") {
        if (auto* const swims = std::get_if<SwimAction>(m.slot))
            swims->frame(m.current, x(0));
        else
            std::get<SwordAction>(*m.slot).frame(m.current, x(0));
    } else if (what == "enters") {
        albw::player::StateChange change;
        auto* const swims = std::get_if<SwimAction>(m.slot);
        change.from = w.size() > 1 ? int16_t(x(1)) : m.current;
        change.to = int16_t(x(0));
        change.toKind = swims ? 8 : 2;
        change.fromKind = w.size() > 2 ? uint8_t(x(2)) : change.toKind;
        if (swims)
            swims->enter(change);
        else
            std::get<SwordAction>(*m.slot).enter(change);
    } else if (what == "numbered") {
        p.playNumberedSound(x(0), nullptr);
    } else if (what == "swung") {
        if (!w.empty())
            sound->player = nullptr;
        albw::sound::swordSwung(*sound);
        sound->player = &p;
    } else if (what == "blast") {
        albw::Object00706E20& actors = *albw::Object00706E20::sInstance;
        albw::Object00709DF8* const world = albw::Object00709DF8::sInstance;
        albw::Actor *at[2], **const begin = actors.begin, **const end = actors.end;
        for (size_t i = 0; i < 2; ++i) {
            const size_t a = 3 + 5 * i;
            if (w[a] == "n") {
                at[i] = nullptr;
                continue;
            }
            at[i] = x(a) ? static_cast<albw::Actor*>(::new QuietActor<albw::Actor007261C0>) : ::new QuietActor<>;
            at[i]->profile = albw::actorProfile(x(a + 1));
            at[i]->m2D7 = uint8_t(x(a + 2));
            at[i]->m3D0[0] = f(a + 3);
            at[i]->m3D0[2] = f(a + 4);
        }
        actors.begin = at;
        actors.end = at + 2;
        const auto kind = world->room.kind;
        if (w[2] == "n")
            albw::Object00709DF8::sInstance = nullptr;
        else
            world->room.kind = int8_t(x(2));
        blast(host, w[1] == "n" ? nullptr : at[x(1)], int32_t(x(0)));
        actors.begin = begin;
        actors.end = end;
        albw::Object00709DF8::sInstance = world;
        world->room.kind = kind;
        std::string out;
        for (albw::Actor* one : at)
            if (one) {
                auto* const marked = dynamic_cast<albw::Actor007261C0*>(one);
                out += (out.empty() ? "" : ",") + hex(marked ? marked->m748 : 0);
            }
        return out;
    } else if (what == "variable") {
        host.GameHost::call4102BC(int32_t(x(0)), int32_t(x(1)));
    } else {
        std::abort();
    }
    return "-";
}

}  // namespace

bool linkAsksOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "la")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const sead::ScopedCurrentHeapSetter current(courseHeap());
    answer = "-";
    static AskHost host;
    if (verb == "host") {
        gPlayerParts.host = &host;
    } else if (verb == "on") {
        gPlayerParts = gGame;
        gPlayerParts.host = &host;
        g_standInLog = nullptr;   // the kinds of action that aren't ported stop, as in the game
        gStepParts = gGameStep;
    } else if (verb == "pad") {
        auto& pad = *static_cast<sead::ControllerBase*>(linkMade()->m5FC->input);
        pad.padHold = x(0);
        pad.padTrig = x(1);
    } else if (verb == "frames") {
        Player& p = *linkMade();
        linksLog().clear();
        for (uint32_t i = 0; i < x(0); ++i)
            if (p.mayCalc())
                p.calc();
        answer = hex(uint32_t(p.m614->current)) + ";" + three(p.m3D0) + ";" + three(p.m3DC) + ";" + drawn(p);
        linkMadeLog() = linksLog();
        linksLog().clear();
        linkMadeAnswered(answer, blocks, heaps);
    } else if (verb == "hurts") {
        host.hurts = int32_t(x(0));
    } else if (verb == "spawn") {
        host.answersSpawns = true;
        host.spawns = x(0) != 0;
    } else if (verb == "set") {
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            set(w[i], x(i + 1));
    } else if (verb == "ask") {
        const std::string what = w.at(0);
        w.erase(w.begin());
        linksLog().clear();
        answer = asked(host, what, w);
        if (what == "class")
            return true;
        linkMadeLog() = linksLog();
        linksLog().clear();
        linkMadeAnswered(answer, blocks, heaps);
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
