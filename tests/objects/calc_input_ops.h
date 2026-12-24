// Our side of startup_calc_input.py's ops: what the render task's calc does after the drawing.
#ifndef ALBW_TESTS_OBJECTS_CALC_INPUT_OPS_H
#define ALBW_TESTS_OBJECTS_CALC_INPUT_OPS_H

#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/common/fader_set.h"
#include "game/common/message_window.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_resource.h"
#include "game/effect/effect_system.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/shadow_shapes.h"
#include "game/layout/pane.h"
#include "game/sdk/h3d_model.h"
#include "h_ops.h"
#include "made_player.h"
#include "pose_ops.h"

namespace objtest {
namespace input_ops {

using albw::GameInput;
using albw::Object70A500;
using albw::Object70B850;
using albw::UiInput;
using albw::effect::EffectHolder;
using albw::effect::EffectSystem;
using albw::effect::Slot288;
using namespace albw::display;
using h_ops::floats;
using h_ops::hx;

struct Input {
    UiInput input;
    albw::UiNode node;
    // Its size, origin and matrix are all that is read, so none is built from a file.
    alignas(nw::lyt::Pane) unsigned char bytes[sizeof(nw::lyt::Pane)] = {};
    nw::lyt::Pane& pane() { return *reinterpret_cast<nw::lyt::Pane*>(bytes); }
};
inline albw::UiNode4B9A10* gNode = nullptr;
inline albw::UiCursor gCursor;
inline std::deque<Input> gInputs;
inline std::string gLog;
inline uint32_t gEach = 1;
inline FollowingView gView;
inline sead::TListNode<FollowingView> gViewNodes[4]{sead::TListNode<FollowingView>(&gView), sead::TListNode<FollowingView>(&gView),
                                                         sead::TListNode<FollowingView>(&gView), sead::TListNode<FollowingView>(&gView)};
inline char gNoThread;
inline int gObjects[0x20];
inline albw::effect::Slot288 gRing[0x18];

inline float real(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}

// A command pointer as its word in the block it is in, the second block's from 0x100000.
inline uint32_t place(const uint32_t* at) {
    const EffectHolder& h = *EffectHolder::sInstance;
    for (uint32_t k = 0; k < 2; ++k) {
        const intptr_t bytes = reinterpret_cast<intptr_t>(at) - reinterpret_cast<intptr_t>(h.blocks[k]);
        if (at && bytes >= 0 && bytes < 0x80000)
            return k << 20 | uint32_t(bytes / 4);
    }
    return 0xFFFFFFFFu;
}

inline std::string took() {
    std::string out;
    out.swap(gLog);
    return out;
}

inline std::string menu() {
    const Object70B850& s = *Object70B850::sInstance;
    std::string out = floats(s.m10, 2) + "," + hx(s.mA4) + "," + hx(s.mA5) + "," +
                      hx(uint32_t(uint16_t(gCursor.column)) | uint32_t(uint16_t(gCursor.row)) << 16);
    for (const Input& i : gInputs)
        out += "/" + hx(i.input.flags) + "," + hx(i.input.m08);
    return out;
}

inline std::string wrappers() {
    const GameInput& s = *GameInput::sInstance;
    std::string out = hx(s.m670);
    for (int i = 0; i < 4; ++i) {
        const sead::ControllerWrapperBase& w = *s.wrapper(i);
        out += "/" + hx(uint32_t(s.released[i])) + "," + hx(w.controller != nullptr) + "," + hx(w.base.padHold) + "," + hx(w.base.pointerFlag) + "," +
               floats(w.base.leftStick, 2) + "," + floats(w.base.rightStick, 2);
    }
    return out;
}

inline ModelInstance& plane(int k) { return *(k ? ShadowShapes::sInstance->plane2 : ShadowShapes::sInstance->plane); }

inline void standIn() {
    EffectHolder::sDraw = [](EffectSystem* system, uint32_t* at, Slot288* set, int32_t hidden) {
        const EffectHolder& h = *EffectHolder::sInstance;
        const uint32_t number = uint32_t(set - system->slots288);
        gLog += ";D" + hx(uint32_t(at - static_cast<uint32_t*>(h.blocks[h.m9C]))) + "," + hx(number) + "," + hx(uint32_t(hidden));
        if (gEach < 0x100)
            for (uint32_t i = 0; i < gEach; ++i)
                at[i] = number + 1;
        return at + gEach;
    };
    Object70A500::sLinkParts.step = [](albw::ActorEffects* o) { gLog += ";s" + hx(uint32_t(reinterpret_cast<int*>(o) - gObjects)); };
    Object70A500::sLinkParts.light = [](albw::ActorEffects* effects, albw::effect::Slot288* set, const float* color) {
        gLog += ";p" + hx(uint32_t(reinterpret_cast<uintptr_t>(effects))) + "," + hx(uint32_t(set - gRing)) + "," + floats(color, 4);
    };
}

inline std::string drawn() {
    const ShadowShapes& s = *ShadowShapes::sInstance;
    const sead::ListImpl& list = RenderSingleton::sInstance->lists[0];
    std::string out = "/" + hx(uint32_t(list.count));
    for (const ShadowDraw* d : s.draws)
        out += "," + hx(d->m95);
    for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next) {
        uint32_t at = 9;
        for (uint32_t k = 0; k < 4; ++k)
            if (n == &s.draws[k]->slots[0])
                at = k;
        out += "," + hx(at);
    }
    for (int k = 0; k < 2; ++k)
        out += "/" + pose_ops::placed(plane(k));
    return out;
}

inline std::string views(uint32_t count) {
    Holder2C3034& h = *Holder2C3034::sInstance;
    while (h.list.count)
        h.list.popFront();
    for (uint32_t k = 0; k < count; ++k)
        h.list.pushBack(&gViewNodes[k]);
    Holder2C3034::step(&h);
    return hx(gView.flags) + "," + floats(gView.inverse, 12) + "," + floats(gView.camera.view, 12) + "," + floats(gView.camera.eye, 3) + "," +
           floats(gView.camera.target, 3) + "," + floats(gView.camera.up, 3) + "," + floats(gView.projection, 16);
}

inline std::string shadows() {
    const ShadowShapes& s = *ShadowShapes::sInstance;
    std::string out = took();
    for (int k = 0; k < 2; ++k) {
        const ModelInstance& m = plane(k);
        out += "/" + hx(m.flags) + "," + hx(m.bits.filled) + "," + hx(m.states->states[0].m50) + "," + floats(m.matrix80, 12);
    }
    return out + drawn();
}

template <class X>
inline bool op(const std::string& op, const std::vector<std::string>& words, X x, std::string& answer) {
    if (op.size() < 3 || op[0] != 'r' || op[1] != 'k')
        return false;
    GameInput* const input = GameInput::sInstance;
    Object70B850* const stack = Object70B850::sInstance;
    EffectHolder* const holder = EffectHolder::sInstance;
    if (op == "rkion") {
        standIn();
    } else if (op == "rkinode") {
        gInputs.clear();
        gNode = new albw::UiNode4B9A10(uint8_t(x(2)), 0);   // left where it is: a node is never taken down here
        gNode->m18 = x(0);
        gNode->m68 = x(1);
        gNode->m6C = x(3) ? &gCursor : nullptr;
        stack->m18.ptrs[0] = gNode;
        stack->m18.ptrNum = 1;
    } else if (op == "rkiin") {
        gInputs.emplace_back();
        Input& i = gInputs.back();
        i.node.state = int8_t(x(4));
        i.node.next = int8_t(x(5));
        i.input.node = x(6) == 2 ? nullptr : &i.node;
        i.input.pane = x(6) == 1 ? &i.pane() : nullptr;
        i.input.buttons = x(0);
        i.input.m10 = x(1);
        i.input.level = int8_t(x(2));
        i.input.flags = uint16_t(x(3));
        i.pane().basePosition = uint8_t(x(7));
        i.pane().size[0] = real(x(8));
        i.pane().size[1] = real(x(9));
        for (size_t k = 0; k < 12; ++k)
            i.pane().mtx[k] = k < 8 ? real(x(10 + k)) : k == 10 ? 1.0f : 0.0f;
        gNode->m58.pushBack(&i.input.link);
    } else if (op == "rkicur") {
        gCursor.columns = uint8_t(x(0));
        gCursor.columnRule = uint8_t(x(1));
        gCursor.rows = uint8_t(x(2));
        gCursor.rowRule = uint8_t(x(3));
        gCursor.startColumn = int16_t(x(4));
        gCursor.startRow = int16_t(x(5));
        gCursor.column = int16_t(x(6));
        gCursor.row = int16_t(x(7));
        gCursor.flags = uint8_t(x(8));
    } else if (op == "rkipad") {
        sead::ControllerWrapperBase& w = *input->wrapper(int(x(0)));
        w.base.padTrig = x(1);
        w.base.padRepeat = x(2);
        w.base.pointerFlag = x(3);
        w.base.pointer[0] = real(x(4));
        w.base.pointer[1] = real(x(5));
        w.base.padHold = x(6);
        w.controller = x(7) ? sead::ControllerMgr::sInstance->controllers.at(0) : nullptr;
    } else if (op == "rkistate") {
        stack->mA4 = uint8_t(x(0));
        stack->mA5 = uint8_t(x(1));
        stack->m18.ptrNum = int32_t(x(2));
    } else if (op == "rkistep") {
        stack->step();
        answer = menu();
    } else if (op == "rkicalc") {
        GameInput::step();
        answer = menu() + "|" + wrappers();
    } else if (op == "rkifollow") {
        input->follow(int32_t(x(0)));
        answer = wrappers() + "|" + hx(stack->mA5);
    } else if (op == "rkimove") {
        const bool moved = gCursor.move(input->wrapper(0)->base);
        answer = hx(moved) + "," + hx(uint32_t(uint16_t(gCursor.column)) | uint32_t(uint16_t(gCursor.row)) << 16);
    } else if (op == "rkiset") {
        static albw::Object0070B728 game;
        static albw::Object0070B728Part44 part;
        static albw::Object0070FB60 link;
        static objtest::MadeMachine state;
        const uint32_t a = uint32_t(std::stoul(words[1], nullptr, 16)), b = uint32_t(std::stoul(words[2], nullptr, 16));
        if (words[0] == "rel") {
            input->released[a] = int32_t(b);
        } else if (words[0] == "m22") {
            albw::EngineSingleton::sInstance->m22 = uint8_t(a);
        } else if (words[0] == "game") {
            game.m44 = a == 2 ? &part : nullptr;
            albw::Object0070B728::sInstance = a ? &game : nullptr;
        } else if (words[0] == "link") {
            link.m14 = &state.renew();
            state->current = int16_t(b);
            albw::Object0070FB60::sInstance = a ? &link : nullptr;
        } else if (words[0] == "menu") {
            stack->m18.ptrs[0] = a ? gNode : nullptr;
        } else if (words[0] == "ctl") {
            sead::ControllerMgr::sInstance->controllers.ptrNum = int32_t(a);
        } else if (words[0] == "fader") {
            static_cast<sead::Task*>(albw::FaderSet::sInstance->tasks[a])->m1E9 = uint8_t(b);
        } else {
            albw::FaderSet::sInstance->list.count = int32_t(a);
        }
    } else if (op == "rkiwrap") {
        sead::ControllerBase& w = input->wrapper(int(x(0)))->base;
        w.padHold = x(1);
        w.leftStick[0] = real(x(2));
        w.leftStick[1] = real(x(3));
    } else if (op == "rksh") {
        ShadowShapes& s = *ShadowShapes::sInstance;
        s.lists[0].count = int32_t(x(0));
        s.lists[1].count = int32_t(x(1));
        s.m151 = uint8_t(x(2));
        s.ready = uint8_t(x(3));
        ShadowShapes::step(&s);
        answer = shadows();
    } else if (op == "rkscol") {
        EnvColors& c = AssetSingleton::sInstance->colors;
        c.counts[2] = int32_t(x(0));
        c.list(2)[0] = x(1);
        c.list(2)[1] = x(2);
    } else if (op == "rkvm") {
        for (size_t k = 0; k < 12; ++k)
            plane(0).matrix104[k] = real(x(k));
    } else if (op == "rkv") {
        const bool none = words[7] == "-";
        gView.~FollowingView();
        new (&gView) FollowingView();
        std::memset(gView.camera.view, 0, sizeof gView.camera.view);
        for (float* v : {gView.camera.eye, gView.camera.target, gView.camera.up})
            v[0] = v[1] = v[2] = 0.0f;
        std::memset(gView.inverse, 0, sizeof gView.inverse);
        static const float kSize[2] = {1.0f, 1.0f};
        static albw::display::Viewport rectangle{albw::display::ScreenTarget(0.0f, 0.0f, 1.0f, 1.0f, kSize, sead::ScreenSetup())};
        gView.viewport = none ? nullptr : &rectangle;
        if (!none) {
            for (size_t k = 0; k < 2; ++k) {
                rectangle.min[k] = real(x(7 + k));
                rectangle.max[k] = real(x(9 + k));
            }
        }
        gView.m164 = real(x(6));
        gView.turn = x(1);
        for (size_t k = 0; k < 3; ++k)
            gView.offset[k] = real(x(2 + k));
        gView.instance = x(5) ? &plane(0) : nullptr;
        gView.flags = x(0);
        answer = views(1);
    } else if (op == "rkcalc") {
        sead::TaskRender& t = *sead::TaskRender::sInstance;
        t.m214 = x(0);
        t.slot58();
        answer = hx(t.m210) + "," + hx(uint32_t(stack->m18.ptrNum)) + "," + hx(stack->mA4) + "," + hx(stack->mA5) + "," + hx(holder->m18) + "," +
                 hx(uint32_t(holder->m9C)) + "," + hx(plane(0).bits.filled) + "," + hx(plane(1).bits.filled) + "," + floats(stack->m10, 2) + "|" +
                 wrappers() + drawn();
    } else if (op == "rkgive") {
        ShadowShapes::sInstance->lists[0].count = int32_t(x(0));
        ShadowShapes::sInstance->lists[1].count = int32_t(x(1));
        gView.flags = x(2);
    } else if (op == "rkseen") {
        answer = hx(gView.flags) + took();
    } else if (op == "rkwork") {
        answer.clear();
        for (const albw::MessageButton* b : albw::SystemMessage::sInstance->window->buttons)
            answer += (b ? hx(b->state.count) + "," + hx(uint8_t(b->state.current)) : "-") + ";";
        for (uint32_t h = 0; h < 2; ++h) {
            const Half2334E0& half = Holder2330F8::sInstance->halves[h];
            for (uint32_t v : {uint32_t(half.m7C), uint32_t(half.m7D), uint32_t(half.m1608), uint32_t(half.m1609), half.m5C18})
                answer += hx(v) + ",";
        }
    } else if (op == "rkvn") {
        answer = views(x(0));
    } else if (op == "rkdraw") {
        RenderSingleton& r = *RenderSingleton::sInstance;
        ShadowDraw* const draw = ShadowShapes::sInstance->draws[0];
        if (x(2))
            draw->slots[0].list = x(2) == 1 ? &r.lists[0] : nullptr;
        r.lockA->cs.owner = &gNoThread;
        if (x(0))
            RenderSingleton::listDraw(&r, draw, x(1));
        else
            RenderSingleton::unlistDraw(&r, draw, x(1));
        answer = hx(r.lockA->cs.owner != &gNoThread) + "," + hx(draw->slots[0].list == &r.lists[0]) + "," + hx(!draw->slots[0].list) + drawn();
        r.lockA->cs.owner = nullptr;
        if (x(2) == 2)
            draw->slots[0].list = &r.lists[0];
    } else if (op == "rkeset") {
        Slot288& s = holder->system->slots288[x(0)];
        s.resource = int32_t(x(2));
        s.record = int32_t(x(3));
        s.group = (words.size() > 7 ? x(7) : x(1)) | 0xAB00;
        for (size_t k = 0; k < 3; ++k)
            s.matrixScaled[4 * k + 3] = real(x(4 + k));
        s.next = holder->system->drawn[x(1)];
        holder->system->drawn[x(1)] = &s;
    } else if (op == "rkeclear") {
        for (Slot288*& head : holder->system->drawn)
            head = nullptr;
    } else if (op == "rkerec") {
        holder->system->resources[0]->sets[x(0)].m0C = x(1);
    } else if (op == "rkecap") {
        holder->pools[x(0)].count = int32_t(x(1));
    } else if (op == "rkeuse") {
        holder->uses[x(0)].flag = uint8_t(x(1));
    } else if (op == "rkestep") {
        EffectSystem& s = *holder->system;
        albw::Singleton00712588::sInstance->m14[2] = uint8_t(x(0));
        albw::EngineSingleton::sInstance->m22 = uint8_t(x(1));
        holder->bA0 = uint8_t(x(2));
        holder->bA1 = uint8_t(x(3));
        EffectHolder::sHold = x(4);
        gEach = x(5);
        s.particlesTaken = 0x55;
        s.m460 = s.m464 = s.m468 = s.m46C = s.m470 = s.m47C = s.m480 = s.m488 = s.m48C = s.m4E0 = 0x55;
        for (void* b : holder->blocks)
            std::memset(b, 0, 0x400);
        EffectHolder::step(holder);
        albw::EngineSingleton::sInstance->m22 = 0;
        const uint32_t* const block = static_cast<const uint32_t*>(holder->blocks[holder->m9C]);
        answer = took() + "/" + hx(holder->m18) + "," + hx(holder->m9C);
        for (uint32_t v : {s.m460, s.m464, s.m468, s.m46C, s.m470, uint32_t(s.particlesTaken), s.m47C, s.m480, s.m488, s.m48C, s.m4E0})
            answer += "," + hx(v);
        for (const albw::effect::EffectPool& p : holder->pools)
            answer += "/" + hx(uint32_t(p.used)) + "," + hx(place(p.commands)) + "," + hx(uint32_t(p.words));
        answer += "/" + floats(reinterpret_cast<const float*>(block), 0x80);
    } else if (op == "rkl") {
        Object70A500& s = *Object70A500::sInstance;
        std::deque<sead::TListNode<albw::ActorEffects>> nodes;
        for (uint32_t k = 0; k < x(1); ++k)
            s.list.pushBack(&nodes.emplace_back(reinterpret_cast<albw::ActorEffects*>(&gObjects[k])));
        const uint32_t count = uint32_t(words.size()) - 3;
        for (Object70A500::Slot& e : s.slots)
            e.effects = nullptr;   // the maker leaves it as the heap had it, and every one is printed
        for (uint32_t k = 0; k < count; ++k) {
            gRing[k].liveEmitters = int32_t(x(3 + k));
            Object70A500::Slot& e = s.slots[(x(2) + k) % 0x18];
            e.effects = reinterpret_cast<albw::ActorEffects*>(uintptr_t(0x70 + k));
            e.set = &gRing[k];
            e.color[0] = real(0x3F800000 + k);
            e.color[1] = 2.0f;
            e.color[2] = 0.0f;
            e.color[3] = 1.0f;
        }
        s.first = int32_t(x(2));
        s.count = int32_t(count);
        s.m298 = uint8_t(x(0));
        Object70A500::stepLinks(&s);
        answer = took() + "/" + hx(uint32_t(s.first)) + "," + hx(uint32_t(s.count)) + ",";
        for (uint32_t k = 0; s.count && k < 0x18; ++k)
            answer += (k ? "," : "") + hx(uint32_t(reinterpret_cast<uintptr_t>(s.slots[k].effects)));
        while (s.list.count)
            s.list.popFront();
        s.count = 0;
        s.m298 = 0;
        for (Object70A500::Slot& e : s.slots) {
            e = Object70A500::Slot();
            e.effects = nullptr;
            e.set = nullptr;
            e.color[3] = 0.0f;
        }
    } else {
        return false;
    }
    return true;
}

}  // namespace input_ops
}  // namespace objtest

#endif
