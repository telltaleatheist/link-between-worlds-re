// Our side of link_motion_read.py's operation, run from startup_cli.cpp.
#include "link_motion_ops.h"

#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "area_ops.h"
#include "game/common/game_tables.h"
#include "game/common/object_00709df8.h"
#include "game/common/way_math.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/effect/sound_links.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "link_body_ops.h"
#include "made_player.h"

namespace objtest {

namespace {

using albw::ActorEffects;
using albw::LinkModel;
using albw::Object00709DF8;
using albw::Object0070B728;
using albw::player::StateMachine;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

// The test's Player, his machine and his effects. None of what is tested calls the machine's host.
struct Him {
    albw::player::Player player;
    albw::player::PlayerPart604 stands;
    MadeMachine other, own;   // the one he has, and the one that asks
    StateMachine& machine = own.renew();
    ActorEffects effects;
    alignas(albw::EffectLink) unsigned char link[sizeof(albw::EffectLink)] = {};
    alignas(albw::SoundLink) unsigned char sounds[sizeof(albw::SoundLink)] = {};
    albw::EffectLinkList lists[2] = {};
    albw::SoundLinkList soundLists[2];
    LinkModel* of = nullptr;
    ~Him() {   // its links are not in anything they could leave
        effects.m20 = nullptr;
        effects.m24 = nullptr;
    }
};
std::unique_ptr<Him> gHim;
std::string gPlayed;
int32_t gKind = 0, gBusy = 0;   // -1: the object is not there

Him& him() {
    if (!gHim)
        gHim = std::make_unique<Him>();
    if (gHim->of != linkBody()) {
        gHim = std::make_unique<Him>();
        Him& h = *gHim;
        h.of = linkBody();
        h.player.m604 = &h.stands;
        h.player.m614 = &h.other.renew();
        for (albw::player::ButtonSlot& b : h.player.m694)
            b.m05 = 0;
        std::memset(h.machine.mBC, 0, sizeof h.machine.mBC);
        h.machine.player = &h.player;
        for (albw::SoundLinkList& l : h.soundLists)
            l = {0, 0, 0};
        h.of->upper.owner = h.of->lower.owner = &h.machine;
    }
    return *gHim;
}

void note(char what, const char* name, int32_t frame, int32_t how) {
    gPlayed += std::string(" ") + what + "," + name + "," + hx(uint32_t(frame)) + "," + hx(uint32_t(how));
}

// `what` with the effects' and sounds' playing answered; what was played, and the links' lists.
template <class F>
std::string played(F what) {
    const albw::EffectLinkParts kept = albw::gEffectLinkParts;
    albw::gEffectLinkParts.play = [](albw::EffectLink*, const char* name, int32_t frame, int32_t how) { note('e', name, frame, how); };
    albw::gEffectLinkParts.playSounds = [](albw::SoundLink*, const char* name, int32_t frame, int32_t how) { note('s', name, frame, how); };
    gPlayed.clear();
    what();
    albw::gEffectLinkParts = kept;
    const Him& h = him();
    std::string out = gPlayed + " ";
    for (const albw::EffectLinkList& l : h.lists)
        out += "0," + hx(uint32_t(l.frame)) + "," + hx(uint32_t(l.last)) + ",";
    for (const albw::SoundLinkList& l : h.soundLists)
        out += hx(l.m00 ? 1u : 0u) + "," + hx(uint32_t(l.m04)) + "," + hx(uint32_t(l.m08)) + (&l == h.soundLists ? "," : "");
    return out;
}

void give(const std::string& name, uint32_t v) {
    Him& h = him();
    if (name == "sword") h.player.part40C.m28[0] = int32_t(v);
    else if (name == "shield") h.player.part40C.m28[1] = int32_t(v);
    else if (name == "item24") h.player.part40C.m28[0x24] = int32_t(v);
    else if (name == "wall") h.player.m5AC.m04 = toFloat(v);
    else if (name == "held") h.player.m620 = v;
    else if (name == "b0") h.player.m694[0].m05 = int8_t(v);
    else if (name == "b1") h.player.m694[1].m05 = int8_t(v);
    else if (name == "b2") h.player.m694[2].m05 = int8_t(v);
    else if (name == "ready") h.player.m6BD = uint8_t(v);
    else if (name == "hearts") h.player.m598 = uint8_t(v);
    else if (name == "most") h.player.m599 = uint8_t(v);
    else if (name == "water") h.stands.ground.m04 = v;
    else if (name == "deep") h.stands.ground.kind = uint8_t(v);
    else if (name == "state") h.machine.current = int16_t(v);
    else if (name == "now") h.other->current = int16_t(v);
    else if (name == "item") h.machine.m84 = uint8_t(v);
    else if (name == "c3") h.machine.mBC[7] = uint8_t(v);
    else if (name == "c4") h.machine.mBC[8] = uint8_t(v);
    else if (name == "c5") h.machine.mBC[9] = uint8_t(v);
    else if (name == "c9") h.machine.mBC[0xD] = uint8_t(v);
    else std::abort();
}

void put(LinkModel& m, uint32_t at, uint32_t v) {
    float* const floats[] = {m.mB0, m.mBC, m.mD0, m.headUp, m.mE8, m.shoulderUp, m.handOut, &m.mFC, m.m11C};
    const uint32_t places[] = {0xB0, 0xBC, 0xD0, 0xDC, 0xE8, 0x12C, 0x138, 0xFC, 0x11C}, counts[] = {3, 3, 3, 3, 3, 3, 3, 1, 2};
    for (uint32_t i = 0; i < 9; ++i)
        if (at >= places[i] && at < places[i] + 4 * counts[i]) {
            floats[i][(at - places[i]) / 4] = toFloat(v);
            return;
        }
    switch (at) {
    case 0x41: m.upper.m05 = uint8_t(v); return;
    case 0x42: m.upper.m06 = uint8_t(v); return;
    case 0x50: m.upper.m14 = int16_t(v); return;
    case 0x52: m.upper.number = int16_t(v); return;
    case 0x61: m.lower.m05 = uint8_t(v); return;
    case 0x62: m.lower.m06 = uint8_t(v); return;
    case 0x70: m.lower.m14 = int16_t(v); return;
    case 0x72: m.lower.number = int16_t(v); return;
    case 0xAC: m.mAC = v; return;
    case 0xC8: m.mC8 = uint8_t(v); return;
    case 0xCA: m.mCA = uint8_t(v); return;
    case 0xCB: m.mCB = uint8_t(v); return;
    case 0xCC: m.mCC = uint8_t(v); return;
    case 0xCD: m.mCD = uint8_t(v); return;
    case 0xF4: m.mF4 = v; return;
    case 0xF8: m.mF8 = int32_t(v); return;
    case 0x100: m.m100 = toFloat(v); return;
    case 0x104: m.m104 = toFloat(v); return;
    case 0x114: m.m114 = v; return;
    case 0x118: m.m118 = v; return;
    case 0x124: m.m124 = v; return;
    case 0x128: m.m128 = int32_t(v); return;
    default: std::abort();
    }
}

std::string motionWords(const LinkModel::Motion& c) {
    return hx(uint32_t(c.upper) | uint32_t(c.m05) << 8 | uint32_t(c.m06) << 16) + "," + hx(uint32_t(c.m08)) + "," +
           hx(uint32_t(uint16_t(c.m14)) | uint32_t(uint16_t(c.number)) << 16) + "," + hx(c.m18);
}
std::string motionText(const LinkModel& m, const LinkModel::Motion& c) {
    return motionWords(c) + ";" + anim_ops::whole(*c.animator) + "&" + area_ops::animator(*c.animator) + ";" + anim_ops::model(*m.instance);
}

}  // namespace

bool linkMotionOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lo")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    LinkModel& m = *linkBody();
    const auto motion = [&]() -> LinkModel::Motion& { return w.at(0) == "upper" ? m.upper : m.lower; };
    float v[12] = {};
    const auto floats = [&](size_t from, size_t n) {
        for (size_t i = 0; i < n; ++i)
            v[i] = toFloat(x(from + i));
    };
    answer = "-";
    if (verb == "him") {
        him();
        for (size_t i = 0; i + 1 < w.size(); i += 2)
            give(w[i], x(i + 1));
    } else if (verb == "world") {
        gKind = w.at(0) == "-" ? -1 : int32_t(x(0));
        gBusy = w.at(1) == "-" ? -1 : int32_t(x(1));
    } else if (verb == "gone") {
        Him& h = him();
        if (w.at(0) == "player")
            h.machine.player = nullptr;
        else if (w[0] == "stands")
            h.player.m604 = nullptr;
        else if (w[0] == "machine")
            h.player.m614 = nullptr;
        else
            m.upper.owner = m.lower.owner = nullptr;
    } else if (verb == "effects") {
        Him& h = him();
        auto* const link = reinterpret_cast<albw::EffectLink*>(h.link);
        auto* const sounds = reinterpret_cast<albw::SoundLink*>(h.sounds);
        link->lists = h.lists;
        link->listCount = 2;
        sounds->lists = h.soundLists;
        sounds->listCount = 2;
        h.effects.m20 = x(0) ? link : nullptr;
        h.effects.playsEffects = uint8_t(x(1));
        h.effects.m24 = x(2) ? sounds : nullptr;
        h.effects.playsSounds = uint8_t(x(3));
        m.upper.effects = m.lower.effects = &h.effects;
    } else if (verb == "put") {
        put(m, x(0), x(1));
    } else if (verb == "play") {
        albw::display::AnimatorPlay& play = *motion().animator->plays0.ptr;
        play.m08 = toFloat(x(1));
        play.m10 = toFloat(x(2));
        play.m14 = toFloat(x(3));
        play.m1C = uint8_t(x(4));
    } else if (verb == "rate") {
        motion().animator->plays0.ptr->m10 = toFloat(x(1));
    } else if (verb == "name") {
        std::strncpy(const_cast<albw::GameTables&>(albw::gameTables()).linkMotionNames[x(0)], w.size() > 1 ? w[1].c_str() : "", 63);
    } else if (verb == "ask") {
        motion().ask(int32_t(x(1)), uint8_t(x(2)), uint8_t(x(3)), int32_t(x(4)));
        answer = motionWords(motion());
    } else if (verb == "step") {
        const std::string log = played([&] { motion().step(toFloat(x(1)), x(2) != 0); });
        answer = motionText(m, motion()) + log;
    } else if (verb == "endfade") {
        motion().endFade();
        answer = motionText(m, motion());
    } else if (verb == "frame") {
        albw::player::gameHost().call28D700(&motion(), toFloat(x(1)), toFloat(x(2)));
        answer = motionText(m, motion());
    } else if (verb == "ended") {
        answer = hx(motion().ended());
    } else if (verb == "standing") {
        Object0070B728 events;
        Object00709DF8 place;
        events.m44 = gBusy > 0 ? reinterpret_cast<albw::Object0070B728Part44*>(&events) : nullptr;   // asked for null alone
        place.room.kind = int8_t(gKind);
        Object0070B728* const keptEvents = Object0070B728::sInstance;
        Object00709DF8* const keptPlace = Object00709DF8::sInstance;
        Object0070B728::sInstance = gBusy < 0 ? nullptr : &events;
        Object00709DF8::sInstance = gKind < 0 ? nullptr : &place;
        answer = hx(uint32_t(m.standing(him().machine)));
        Object0070B728::sInstance = keptEvents;
        Object00709DF8::sInstance = keptPlace;
        events.m44 = nullptr;
    } else if (verb == "is") {
        const StateMachine& machine = him().machine;
        const std::string& what = w.at(0);
        const bool is = what == "shield"    ? machine.shieldInHand()
                        : what == "item24"  ? machine.item24InHand()
                        : what == "lamp"    ? machine.lampAtHand()
                        : what == "follows" ? machine.shieldMayFollow()
                        : what == "carries" ? StateMachine::carries(him().player, int32_t(x(1)))
                                            : machine.getsThing(int32_t(x(1)));
        answer = hx(is);
    } else if (verb == "joint") {
        const LinkModel::Joints& j = m.joints;
        const uint32_t numbers[] = {j.chest, j.head, j.leftHand, j.leftShoulder, j.neck};
        const uint32_t joint = numbers[x(0)];
        float(&place)[12] = m.instance->skeleton->inverses[joint];
        if (w.size() > 1)
            for (uint32_t i = 0; i < 12; ++i)
                place[i] = toFloat(x(1 + i));
        answer = hx(uint32_t(m.jointCall.placed(*m.instance->skeleton, int32_t(joint)))) + ";" + words(place, 12) + ";" + words(m.headUp, 3) + "," + words(m.mE8, 3) +
                 ";" + words(m.shoulderUp, 3) + "," + words(m.handOut, 3) + ";" + hx(m.mC8 | m.mC9 << 8 | m.mCA << 16 | uint32_t(m.mCB) << 24) + "," +
                 hx(m.mCC | m.mCD << 8);
    } else if (verb == "face" || verb == "show" || verb == "glow" || verb == "lit" || verb == "plain" || verb == "flash" || verb == "light") {
        if (verb == "face")
            m.face(x(0));
        else if (verb == "show")
            m.show();
        else if (verb == "glow")
            m.glow(x(0) != 0);
        else if (verb == "flash")
            m.flash();
        else if (verb == "light")
            m.stepGlow();
        else if (verb == "lit")
            m.setLit(x(0) != 0);
        else
            m.plainColor(int32_t(x(0)));
        if (m.instance->states->states)
            linkBodyState(answer, blocks, heaps);
        else
            answer = hx(m.instance->flags) + "," + hx(m.mF4);
    } else if (verb == "bare") {
        m.instance->states->states = nullptr;
        m.instance->states->count = x(0);
    } else if (verb == "spring") {
        floats(0, 9);
        albw::spring(v, v + 3, v + 6, toFloat(x(9)), toFloat(x(10)));
        answer = words(v, 6);
        floats(0, 9);
        const bool rests = albw::spring(v, v + 3, v + 6, toFloat(x(9)), toFloat(x(10)), toFloat(x(11)));
        answer += ";" + hx(rests) + ";" + words(v, 6);
    } else if (verb == "stand") {
        floats(2, 3);
        float out[12];
        albw::mtx34_standing(out, x(0), x(1), v);
        answer = words(out, 12);
    } else if (verb == "whole") {
        floats(0, 3);
        const float position[3] = {toFloat(x(4)), toFloat(x(5)), toFloat(x(6))};
        const std::string log = played([&] { m.step(v, x(3), position, toFloat(x(7))); });
        linkBodyState(answer, blocks, heaps);
        answer += log;
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
