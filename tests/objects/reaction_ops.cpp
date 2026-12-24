// Our side of reaction_read.py's operations.
#include "reaction_ops.h"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/effect_system.h"
#include "game/enemies/reactions.h"
#include "made_player.h"

namespace objtest {

namespace {

using namespace albw::enemies;
using albw::PoolEntry40;
using Handle = Reactions::EffectHandle;

std::function<void(const std::string&)> gTell;
Enemy* gWhose;

// What the fakes answer.
struct Answers {
    uint32_t kind = 4;
    float height = 0.0f;
    uint32_t alive = 0, fall = 0;
    uint32_t keeps = 0xFF, number = 0;
} gAnswers;

// What is made up for them.
float gLinkPlace[3], gPlace[3], gWay[3];
HitRecord gHit;
Kept<albw::Object0070FB60> gLinkObject;
Bare<PoolEntry40> gEntries[3];
alignas(16) uint8_t gSets[3][sizeof(albw::effect::Slot288)];
alignas(16) uint8_t gEngine[sizeof(albw::EngineSingleton)];
alignas(16) uint8_t gLights[sizeof(albw::Object70BB18)];
albw::display::LightCtrl* const kLight = reinterpret_cast<albw::display::LightCtrl*>(uintptr_t(0x1234));

albw::effect::Slot288& set(uint32_t k) { return *reinterpret_cast<albw::effect::Slot288*>(gSets[k]); }

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
std::string bits(const float* v, int n) {
    std::string s;
    for (int i = 0; i < n; ++i)
        s += "," + hex(albw_f32_bits(v[i]));
    return s;
}
void tell(const std::string& s) { gTell(s); }
std::string blowText(const Blow& b) {
    std::string s = bits(b.place, 3) + bits(b.way, 3) + bits(b.m18, 3);
    for (const uint8_t v : {b.weapon, b.element, b.list, b.m27, b.m28, b.m29, b.m2A})
        s += "," + hex(v);
    return s + bits(&b.m2C, 1) + "," + hex(b.number) + "," + hex(b.m34) + bits(b.m38, 3);
}
uint32_t entryOf(const PoolEntry40& e) {
    for (uint32_t k = 0; k < 3; ++k)
        if (&e == &gEntries[k].get())
            return k;
    return 0xFF;
}

const ReactionParts kGame = gReactionParts;
albw::EffectLinkParts gKeptEffects;
bool gFaked = false;

const ReactionParts kFakes = {
    [](const float place[3], float* height, uint32_t a) -> uint32_t {
        tell("wat" + bits(place, 3) + "," + hex(a) + bits(height, 1));
        *height = gAnswers.height;
        return gAnswers.kind;
    },
    [](const Handle& handle) -> bool {
        const uint32_t i = uint32_t(&handle - gWhose->reactions->effects);
        tell("alive," + hex(i));
        return gAnswers.alive >> i & 1;
    },
    [](albw::ActorEffects& effects, Handle& handle, const char* name) {
        tell(std::string("keep,") + name + (&effects == &gWhose->effects ? ",1" : ",0"));
        handle.entry = gAnswers.keeps < 3 ? &gEntries[gAnswers.keeps].get() : nullptr;
        handle.id = gAnswers.number;
    },
    [](PoolEntry40& effect, const float matrix[12]) { tell("put," + hex(entryOf(effect)) + bits(matrix, 12)); },
    [](PoolEntry40& effect, const float place[3]) { tell("putat," + hex(entryOf(effect)) + bits(place, 3)); },
    [](Enemy&, const char* name) { tell(std::string("snd,") + name); },
    [](Enemy&, const char* name, const Blow& blow) {
        tell(std::string("blowsnd,") + name + (&blow == &gWhose->reactions->blow ? ",1" : ",0"));
    },
    [](Blow& blow, float height, const HitRecord& hit, const float* way, uint8_t a, uint32_t b) {
        tell("take" + bits(&height, 1) + (&hit == &gHit ? ",1" : ",0") + bits(way, 3) + "," + hex(a) + "," + hex(b) +
             (&blow == &gWhose->reactions->blowNow ? ",1" : ",0"));
    },
    [](albw::display::LightCtrl* light, uint32_t kind, const float place[3]) {
        tell("fl," + hex(kind) + bits(place, 3) + (light == kLight ? ",1" : ",0"));
    },
    [](const float place[3], uint8_t which) { tell("flr," + hex(which) + bits(place, 3)); },
    [](Reactions&) -> uint32_t {
        tell("fall,1,0,0,0");
        return gAnswers.fall;
    },
    [](Reactions&, const Blow& blow, int32_t a, int32_t b) { tell("tblow," + hex(uint32_t(a)) + "," + hex(uint32_t(b)) + blowText(blow)); },
    [](Enemy&) { tell("noh"); },
    [](Enemy&) { tell("again"); },
    [](Enemy&, int32_t which, int32_t frames, int32_t always) {
        tell("once," + hex(uint32_t(which)) + "," + hex(uint32_t(frames)) + "," + hex(uint32_t(always)));
    },
    [](Enemy&) { tell("pose"); },
    [](Enemy&, int32_t which) { tell("color," + hex(uint32_t(which))); },
    [](Enemy&, float* speed) { tell("fspeed" + bits(speed, 1) + (speed == &gWhose->reactions->m3C[1] ? ",1" : ",0")); },
};

// A field of its reactions by where it is on the 3DS: from +0x38 to the effects there is no pointer, so ours lie as theirs do.
uint8_t* fieldAt(Reactions& r, uint32_t off) {
    if (off == 0x00)
        return reinterpret_cast<uint8_t*>(&r.state.count);
    if (off == 0x04)
        return reinterpret_cast<uint8_t*>(&r.state.current);
    if (off == 0x05)
        return reinterpret_cast<uint8_t*>(&r.state.previous);
    if (off == 0x24)
        return &r.m24;
    if (off >= 0x28 && off < 0x34)
        return reinterpret_cast<uint8_t*>(&r.m28) + (off - 0x28);
    if (reinterpret_cast<uint8_t*>(&r.m2A6) - reinterpret_cast<uint8_t*>(&r.m38) != 0x2A6 - 0x38)
        std::abort();
    if (off == 0x2C0)
        return reinterpret_cast<uint8_t*>(&r.m2C0);
    if (off >= 0x38 && off < 0x2A8)
        return reinterpret_cast<uint8_t*>(&r.m38) + (off - 0x38);
    std::abort();
}

uint8_t* enemyAt(Enemy& e, uint32_t off) {
    const auto at = [](auto& v) { return reinterpret_cast<uint8_t*>(&v); };
    switch (off) {
    case 0x3D0: case 0x3D4: case 0x3D8: return at(e.m3D0) + (off - 0x3D0);
    case 0x3DC: case 0x3E0: case 0x3E4: return at(e.m3DC) + (off - 0x3DC);
    case 0x3E8: return at(e.m3E8);
    case 0x4CC: return at(e.m4CC);
    case 0x4F0: return at(e.heightFromAbove);
    case 0x508: return at(e.life);
    case 0x58C: return at(e.m58C);
    case 0x590: case 0x594: case 0x598: return at(e.m590) + (off - 0x590);
    case 0x59C: return at(e.m59C);
    case 0x5A0: return at(e.m5A0);
    case 0x654: return at(e.m654);
    case 0x655: return at(e.m655);
    case 0x658: return at(e.m658.now);
    case 0x65C: return at(e.m658.limit);
    case 0x73C: return at(e.m73C.now);
    case 0x740: return at(e.m73C.limit);
    case 0x77D: return at(e.m77D);
    case 0x77E: return at(e.m77E);
    case 0x77F: return at(e.m77F);
    case 0x798: return at(e.m798);
    case 0x7FC: return at(e.mode);
    case 0x853: return at(e.m853);
    case 0x89C: return at(e.m89C);
    case 0x89D: return at(e.m89D);
    case 0x8B5: return at(e.m8B5);
    case 0x8B8: return at(e.m8B8);
    default: std::abort();
    }
}

}  // namespace

std::string reactionToldBlow(const Blow& blow) { return gFaked ? blowText(blow) : std::string(); }

void reactionPartsBack() {
    if (!gFaked)
        return;
    gReactionParts = kGame;
    albw::gEffectLinkParts = gKeptEffects;
    gFaked = false;
}

std::string reactionVerb(Enemy* e, const std::vector<std::string>& w, const std::function<void(const std::string&)>& log) {
    const std::string& verb = w.at(0);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    gTell = log;
    gWhose = e;
    Reactions* const r = e->reactions;

    if (verb == "on") {
        gKeptEffects = albw::gEffectLinkParts;
        gReactionParts = kFakes;
        gFaked = true;
        albw::gEffectLinkParts.endSet = [](albw::effect::Slot288& s) {
            for (uint32_t k = 0; k < 3; ++k)
                if (&s == &set(k))
                    tell("endset," + hex(k));
        };
        gAnswers = Answers();
        std::memset(gSets, 0, sizeof gSets);
        std::memset(gEngine, 0, sizeof gEngine);
        std::memset(gLights, 0, sizeof gLights);
        reinterpret_cast<albw::Object70BB18*>(gLights)->lights[0] = kLight;
        gLinkObject.renew();
        gLinkObject->m1C = gLinkPlace;
        for (auto& entry : gEntries)
            entry.clear();
        gHit = HitRecord();
        gHit.hit.m1 = 0;   // as the original's side has it: all zero
        for (int i = 0; i < 3; ++i)
            gLinkPlace[i] = gPlace[i] = gWay[i] = 0.0f;
        albw::Object0070FB60::sInstance = &gLinkObject.get();
        albw::EngineSingleton::sInstance = reinterpret_cast<albw::EngineSingleton*>(gEngine);
        albw::Object70BB18::sInstance = reinterpret_cast<albw::Object70BB18*>(gLights);
    } else if (verb == "set" || verb == "eset") {
        const uint32_t v = x(3);
        std::memcpy(verb == "set" ? fieldAt(*r, x(1)) : enemyAt(*e, x(1)), &v, x(2));
    } else if (verb == "gone") {
        if (w[1] == "link")
            albw::Object0070FB60::sInstance = nullptr;
        else if (w[1] == "engine")
            albw::EngineSingleton::sInstance = nullptr;
        else if (w[1] == "light")
            albw::Object70BB18::sInstance = nullptr;
        else
            e->reactions = nullptr;
    } else if (verb == "frame") {
        reinterpret_cast<albw::EngineSingleton*>(gEngine)->m10 = x(1);
    } else if (verb == "link" || verb == "place" || verb == "way") {
        float* const to = verb == "link" ? gLinkPlace : verb == "place" ? gPlace : gWay;
        for (int i = 0; i < 3; ++i)
            to[i] = f(1 + i);
    } else if (verb == "hit") {
        gHit.hit.m1 = uint8_t(x(1));
    } else if (verb == "water") {
        gAnswers.kind = x(1);
        gAnswers.height = f(2);
    } else if (verb == "alive") {
        gAnswers.alive = x(1);
    } else if (verb == "falls") {
        gAnswers.fall = x(1);
    } else if (verb == "keeps") {
        gAnswers.keeps = x(1);
        gAnswers.number = x(2);
    } else if (verb == "entry") {   // k number flags set id generation live
        PoolEntry40& entry = gEntries[x(1)].get();
        entry.number = x(2);
        entry.m3C = x(3);
        entry.set = x(4) ? &set(x(1)) : nullptr;
        entry.id = int32_t(x(5));
        set(x(1)).generation = int32_t(x(6));
        set(x(1)).liveEmitters = int32_t(x(7));
        set(x(1)).fades = 0;
    } else if (verb == "handle") {   // i k number
        r->effects[x(1)].entry = x(2) < 3 ? &gEntries[x(2)].get() : nullptr;
        r->effects[x(1)].id = x(3);
    } else if (verb == "entries") {
        std::string s;
        for (uint32_t k = 0; k < 3; ++k)
            s += hex(gEntries[k]->m3C) + "," + hex(set(k).fades) + ",";
        return s;
    } else if (verb == "calm") {
        for (uint32_t i = 1; i < Reactions::kStates; ++i) {
            r->state.enter[i] = nullptr;
            r->state.exit[i] = nullptr;
        }
    } else if (verb == "like") {
        r->state.execute[x(1)] = r->state.execute[x(2)];
    } else if (verb == "water?") {
        float deep = -1.0f;
        const uint32_t kind = Reactions::call2AB248(gPlace, x(2) ? &deep : nullptr, x(1));
        return hex(kind) + bits(&deep, 1);
    } else if (verb == "held") {
        const uint16_t weapons = uint16_t(x(1));
        return hex(Reactions::isHeldOff(weapons, int32_t(x(2))));
    } else if (verb == "stunframe") {
        r->call2AB3E0();
    } else if (verb == "endstun") {
        r->call2ABDB0(int32_t(x(1)));
    } else if (verb == "start") {   // reaction hit a b now
        return hex(r->start(x(1), x(2) ? &gHit : nullptr, gWay, uint8_t(x(3)), x(4), int32_t(x(5))));
    } else if (verb == "dmg") {
        Reactions::playDamageSounds(*e, r->blow);
    } else if (verb == "stop") {
        r->stopEffects();
    } else if (verb == "wall") {
        r->call2AC858(f(1));
    } else if (verb == "inwater") {
        return hex(Reactions::isInWater(gPlace));
    } else if (verb == "showblow") {
        Reactions::showBlow(r->blow);
    } else if (verb == "frameend") {
        r->call2ACD14(int32_t(x(1)), int32_t(x(2)));
    } else if (verb == "dfc") {
        return hex(Reactions::call2ACDFC());
    } else if (verb == "e00") {
        return hex(Reactions::call2ACE00());
    } else if (verb == "stun") {
        r->startStun(int32_t(x(1)), int32_t(x(2)));
    } else if (verb == "tellend") {   // reaction weapon element b
        r->tellEnd(x(1), 0, uint8_t(x(2)), uint8_t(x(3)), int32_t(x(4)));
    } else if (verb == "life") {
        r->takeLife(int32_t(x(1)));
    } else if (verb == "tellstart") {   // reaction weapon element a
        r->tellStart(x(1), uint8_t(x(2)), uint8_t(x(3)), x(4));
    } else if (verb == "showhit") {
        Reactions::showHit(*e, r->blow);
    } else if (verb == "showhitat") {
        Reactions::showHitAt(*e, r->blow, x(1) ? gPlace : nullptr);
    } else if (verb == "guard") {
        Reactions::showGuard(*e, gPlace);
    } else if (verb == "begin") {
        r->begin();
    } else if (verb == "mark") {
        r->call2AED24();
    } else if (verb == "set1e2") {
        Reactions::set2AED68(*e, uint16_t(x(1)));
    } else if (verb == "guarded") {
        Reactions::showGuarded(*e, gPlace, int32_t(x(1)));
    } else if (verb == "set18c") {
        Reactions::set2AF5FC(*e, uint16_t(x(1)), int32_t(x(2)));
    } else if (verb == "color") {
        const Color& c = x(1) < 2 ? Reactions::tintFirst() : Reactions::tintSecond();   // each has two entries
        char four[12];
        std::snprintf(four, sizeof four, ",%02x%02x%02x%02x", c.a, c.b, c.g, c.r);   // as they lie
        return std::string(&c == &Reactions::tintFirst() ? "0" : &c == &Reactions::tintSecond() ? "1" : "?") + four;
    } else if (verb == "set2a4") {
        Reactions::set2AFEC4(*e, int32_t(x(1)), int32_t(x(2)));
    } else if (verb == "asblow") {
        r->startAsBlow(int32_t(x(1)), int32_t(x(2)));
    } else if (verb == "part") {
        r->set2B06B8(f(1), f(2), uint8_t(x(3)), uint8_t(x(4)), int32_t(x(5)), int32_t(x(6)), uint8_t(x(7)), uint16_t(x(8)));
    } else if (verb == "set1f4") {
        Reactions::set2B1440(*e, int32_t(x(1)), uint16_t(x(2)), uint8_t(x(3)));
    } else if (verb == "looks") {
        return hex(r->call2B1470());
    } else if (verb == "cut" || verb == "cut2") {
        Reactions::showCut(*e, gPlace, f(1));
    } else if (verb == "endblow") {
        r->endAsBlow(x(1), x(2));
    } else if (verb == "set158") {
        Reactions::set2B1FB4(*e, int32_t(x(1)), uint16_t(x(2)));
    } else if (verb == "set249") {
        Reactions::set2B1FDC(*e, int32_t(x(1)));
    } else if (verb == "own249") {
        r->set2B1FE4(int32_t(x(1)));
    } else if (verb == "set159") {
        Reactions::set2B1FF4(*e, int32_t(x(1)));
    } else if (verb == "two") {
        return hex(Reactions::call2B200C());
    } else if (verb == "run") {
        return hex(r->runState());
    } else if (verb == "heightfor") {
        const float h = e->heightFor(int32_t(x(1)));
        return hex(albw_f32_bits(h));
    } else {
        std::abort();
    }
    return "-";
}

}  // namespace objtest
