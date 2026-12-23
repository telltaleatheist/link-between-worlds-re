// The layout animations' ops on our side of startup_layout_anim.py ('ranim', which says what the words are): the curve
// reader by itself, layout holders with their animations, interface nodes made by hand or by the interface object, and
// that object's steps. Each answers with what the call gave and the state of all of them.
#ifndef ALBW_TESTS_OBJECTS_LAYOUT_ANIM_OPS_H
#define ALBW_TESTS_OBJECTS_LAYOUT_ANIM_OPS_H

#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "crt/arm_float.h"
#include "calc_ops.h"
#include "e_ops.h"
#include "made_player.h"
#include "game/app/engine_singleton.h"
#include "game/common/layout_holder.h"
#include "game/common/object_0070b800.h"
#include "game/common/world_objects.h"
#include "game/graphics/model_instance.h"
#include "game/layout/animation.h"
#include "game/layout/material.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"
#include "game/sound/sound_system.h"

namespace objtest {
namespace anim_ops {

using e_ops::addr;
using e_ops::hex;

inline std::vector<albw::LayoutHolder*> gHolders;
struct Node {
    albw::UiNode* node;
    albw::LayoutPlay* extra;   // its +0x74
    uint32_t* stage;           // its +0x80
};
inline std::vector<Node> gNodes;
inline albw::StateLogLine* gLines[2];   // the last log's two, four lines each

inline std::vector<uint8_t> bytesOf(const std::string& h) {
    std::vector<uint8_t> b;
    for (size_t i = 0; i + 1 < h.size(); i += 2)
        b.push_back(uint8_t(std::stoul(h.substr(i, 2), nullptr, 16)));
    return b;
}
inline std::string textOf(const std::string& h) {
    const std::vector<uint8_t> b = bytesOf(h);
    return std::string(b.begin(), b.end());
}

inline void words(std::string& out, const void* p, uint32_t n) {
    for (uint32_t i = 0; i < n; ++i) {
        uint32_t w;
        std::memcpy(&w, static_cast<const uint8_t*>(p) + 4 * i, 4);
        out += "," + hex(w);
    }
}

inline void materialState(std::string& out, const nw::lyt::Material& m) {
    out += ";m" + hex(m.m9E);
    words(out, m.colors, 2);
    const nw::lyt::MaterialCounts& c = m.cap;
    for (uint32_t i = 0; i < c.texMap(); ++i) {
        const uint8_t* const map = m.mem + 0x20 * i;
        words(out, map, 2);
        uint32_t settings;   // no one writes its bits above 17: they are what the heap had there
        std::memcpy(&settings, map + 8, 4);
        out += "," + hex(settings & 0x3FFFF);
        words(out, map + 0xC, 4);
        if (map[9] < 12 || map[9] == 18 || map[9] == 19)   // the format's word is written for these only
            words(out, map + 0x1C, 1);
    }
    words(out, m.mem + c.texSRTAt(), 5 * c.texSRT());
    if (c.alphaCompare()) {
        out += "," + hex(m.mem[c.alphaCompareAt()]);   // the function's byte alone: what is above it is left over
        words(out, m.mem + c.alphaCompareAt() + 4, 1);
    }
    words(out, m.mem + c.indirectAt(), 3 * c.indirect());
    words(out, m.mem + c.fontShadowAt(), 2 * c.fontShadow());
}

inline void layoutState(std::string& out, const nw::lyt::Layout& layout) {
    std::vector<const nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        const nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        out += ";p" + hex(p->flags) + "," + hex(p->alpha) + "," + hex(p->globalAlpha);
        words(out, p->translate, 3);
        words(out, p->rotate, 3);
        words(out, p->scale, 2);
        words(out, p->size, 2);
        words(out, p->mtx, 12);
        if (auto* const picture = dynamic_cast<const nw::lyt::Picture*>(p)) {
            words(out, picture->vtxColors, 4);
            if (picture->material)
                materialState(out, *picture->material);
        }
        if (auto* const window = dynamic_cast<const nw::lyt::Window*>(p)) {
            words(out, window->contentColors, 4);
            for (uint32_t i = 0; i < window->getMaterialNum(); ++i)
                if (const nw::lyt::Material* const m = window->getMaterial(i))
                    materialState(out, *m);
        }
        for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
}

inline void playState(std::string& out, const albw::LayoutPlay& p) {
    out += "/" + hex(uint16_t(p.mode)) + "," + hex(uint16_t(p.index)) + "," + hex(albw_f32_bits(p.from)) + "," +
           hex(addr(p.layout));
}

// The wipe's own words, and the cameras' set it looks through when there is one (startup_calc.py's line of set 0).
inline void wipeState(std::string& out, const albw::WipeNode& n) {
    for (float v : {n.centerX, n.centerY, n.depth, n.inFrames, n.shownFrames, n.outFrames})
        out += "," + hex(albw_f32_bits(v));
    out += "," + hex(n.onLink) + "," + hex(n.follow) + "," + hex(n.byPlace) + "," + hex(n.frame) + "," + hex(addr(n.wipe));
    if (albw::display::RenderSingleton::sInstance)
        out += ":" + calc_ops::setLine(0);
}

inline void captureState(std::string& out, const albw::CaptureNode& n) {
    const albw::ScreenCapture& c = *n.capture;
    out += "/" + hex(c.state.count) + "," + hex(uint8_t(c.state.current));
    if (c.state.timeline)
        for (const albw::StateLogLine* l : {gLines[0], gLines[1]})
            words(out, l, 12);
    for (uint32_t v : {n.frame, n.frames, albw_f32_bits(n.perFrame), albw_f32_bits(n.left), uint32_t(n.m8C), uint32_t(n.m8E),
                       c.heap ? c.heap->objectAddress3ds : 0, uint32_t(c.mode), uint32_t(c.taken), uint32_t(c.m82)})
        out += "," + hex(v);
    for (const auto& screen : c.images)
        for (int k = 0; k < 2; ++k) {
            const albw::CaptureImage* const i = k && !c.mode ? nullptr : screen[k];
            out += ":" + hex(addr(i));
            if (i)
                out += "," + hex(i->width) + "," + hex(i->height) + "," + hex(addr(i->data));
        }
    const sead::TaskRender* const t = sead::TaskRender::sInstance;
    if (!t)
        return;
    out += ":" + hex(uint32_t(t->m1CC)) + "," + hex(uint32_t(t->m1D0)) + "," + hex(t->m214);
    words(out, t->m218, 3);
    for (const auto& r : t->captures)
        out += ":" + hex(addr(r.images[0])) + "," + hex(addr(r.images[1])) + "," + hex(r.width | uint32_t(r.height) << 16) + "," +
               hex(r.given | uint32_t(r.screen) << 8 | uint32_t(r.two) << 16) + "," +
               hex(r.taken == &c.taken ? addr(&c) + 0x81 : 0);
    for (sead::Heap* h : {t->captureFader, c.heap})
        out += ":" + (h ? hex(h->size) + "," + hex(h->getFreeSize()) : "0");
}

inline std::string state() {
    std::string out;
    for (const albw::LayoutHolder* h : gHolders) {
        out += "|h" + hex(h->flags) + "," + hex(addr(h->parent)) + "," + hex(h->m10);
        for (uint32_t i = 0; i < h->animCount; ++i) {
            const albw::LayoutAnim& a = h->anims[i];
            out += ";a" + hex(addr(a.anim)) + "," + hex(a.turns) + "," + hex(a.loop) + "," + hex(a.started) + "," + hex(a.playing);
            for (float v : {a.frame, a.lastFrame, a.speed, a.frames, a.sentFrame})
                out += "," + hex(albw_f32_bits(v));
            if (a.anim)
                out += "," + hex(albw_f32_bits(a.anim->frame)) + "," + hex(a.anim->enabled);
        }
        if (h->layout && h->layout->rootPane)
            layoutState(out, *h->layout);
    }
    for (const Node& n : gNodes) {
        const albw::UiNode& u = *n.node;
        out += "|n" + hex(uint8_t(u.before)) + "," + hex(uint8_t(u.state)) + "," + hex(uint8_t(u.next)) + "," + hex(u.m18);
        if (auto* const b = dynamic_cast<const albw::UiNode1B6E04*>(n.node)) {
            playState(out, b->in);
            playState(out, b->out);
        }
        if (n.extra)
            playState(out, *n.extra);
        if (auto* const v = dynamic_cast<const albw::WipeNode*>(n.node))
            wipeState(out, *v);
        if (n.stage)
            out += "/" + hex(*n.stage) + "," + hex(static_cast<const albw::TitleLogoNode*>(n.node)->m84);
        if (auto* const c = dynamic_cast<const albw::CaptureNode*>(n.node))
            captureState(out, *c);
    }
    if (const albw::Object70B800* const ui = albw::Object70B800::sInstance)
        for (const auto& list : ui->mF1C) {
            out += "|l" + hex(uint32_t(list.array.ptrNum));
            for (int32_t i = 0; i < list.array.ptrNum && i < 8; ++i)
                out += "," + hex(addr(list.array.ptrs[i]));
        }
    return out;
}

// The holder a word names: 0 none, else its place from 1.
inline albw::LayoutHolder* holderOf(uint32_t v) { return v ? gHolders.at(v - 1) : nullptr; }

inline void setPlay(albw::LayoutPlay& p, uint32_t at, uint32_t v) {
    switch (at) {
    case 0: p.mode = int16_t(v); break;
    case 2: p.index = int16_t(v); break;
    case 4: p.from = albw_f32_from_bits(v); break;
    default: p.layout = holderOf(v); break;
    }
}

inline bool op(const std::string& name, const std::vector<std::string>& w, sead::Heap* heap, std::string& answer) {
    if (name != "ranim")
        return false;
    const std::string& verb = w[0];
    auto x = [&](size_t i) { return i < w.size() ? uint32_t(std::stoul(w[i], nullptr, 16)) : 0u; };
    auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    if (verb == "curve") {
        const std::vector<uint8_t> keys = bytesOf(w[1]);
        nw::lyt::ArcExtractor file;
        file.archive = keys.data();
        file.archiveSize = uint32_t(keys.size());
        answer.clear();
        for (size_t i = 3; i < w.size(); ++i)
            answer += "," + hex(albw_f32_bits(nw::lyt::curveValue(nw::lyt::ResPtr(&file, 0), x(2), f(i))));
        return true;
    }
    sead::ScopedCurrentHeapSetter current(heap);
    albw::Object70B800* const ui = albw::Object70B800::sInstance;
    uint32_t got = 0;
    std::string found;
    if (verb == "hold") {
        void* const block = sead::allocFromCurrentHeap(albw::LayoutHolder::k3dsSize, sizeof(albw::LayoutHolder));
        auto* const h = new (block) albw::LayoutHolder();
        h->load(sead::SafeString(textOf(w[1]).c_str()), nullptr);
        h->allocAnims(int32_t(w.size()) - 2);
        for (size_t i = 2; i < w.size(); ++i)
            if (w[i] != "-")
                h->bindAnim(int32_t(i) - 2, sead::SafeString(textOf(w[i]).c_str()), nullptr);
        gHolders.push_back(h);
        got = addr(h);
    } else if (verb == "ui") {
        gNodes.push_back({ui->m1844, nullptr, nullptr});
        gNodes.push_back({ui->m1848, &ui->m1848->turning, nullptr});
        gNodes.push_back({ui->capture, nullptr, nullptr});
        gHolders.push_back(ui->m1844->m1C);
        gHolders.push_back(ui->m1848->m1C);
    } else if (verb == "theirs") {
        for (auto* const task : albw::FaderSet::sInstance->tasks) {
            auto* const t = static_cast<sead::Task*>(task);
            auto* const steps = dynamic_cast<albw::LoadingFaderSteps*>(t);
            auto* const plain = dynamic_cast<albw::LoadingFaderLayout*>(t);
            if (auto* const n = steps ? steps->layout : plain ? plain->layout : nullptr) {
                gNodes.push_back({n, &n->turning, nullptr});
                gHolders.push_back(n->m1C);
            } else if (auto* const circle = dynamic_cast<albw::TaskCircleWipeLayout*>(t)) {
                gNodes.push_back({circle->layout, nullptr, nullptr});
                gHolders.push_back(circle->layout->m1C);
            }
        }
    } else if (verb == "values" || verb == "past") {   // the holder's transform i alone, at each frame
        albw::LayoutHolder& h = *gHolders.at(x(1));
        answer.clear();
        for (uint32_t i = 0; i < h.animCount; ++i)
            h.anims[i].anim->setEnable(i == x(2));
        for (size_t i = 3; i < w.size(); ++i) {
            h.anims[x(2)].anim->frame = f(i);
            h.layout->animate();
            layoutState(answer, *h.layout);
        }
        return true;
    } else if (verb == "play") {
        gHolders.at(x(1))->play(int32_t(x(2)), f(3), f(4));
    } else if (verb == "stop") {
        gHolders.at(x(1))->stop(int32_t(x(2)));
    } else if (verb == "animate") {
        gHolders.at(x(1))->layout->animate();
    } else if (verb == "stopall") {
        gHolders.at(x(1))->stopAll();
    } else if (verb == "update") {
        got = gHolders.at(x(1))->update();
    } else if (verb == "step") {
        gHolders.at(x(1))->step();
    } else if (verb == "hset") {
        albw::LayoutHolder& h = *gHolders.at(x(1));
        if (x(2) == 0)
            h.layout = nullptr;
        else if (x(2) == 4)
            h.parent = holderOf(x(3));
        else if (x(2) == 0x10)
            h.m10 = x(3);
        else
            h.flags = uint8_t(x(3));
    } else if (verb == "aset") {
        albw::LayoutAnim& a = gHolders.at(x(1))->anims[x(2)];
        if (x(3) == 0x20)
            a.frames = f(4);
        else if (x(3) == 0x28)
            a.loop = uint8_t(x(4));
        else
            a.anim->frame = f(4);
    } else if (verb == "room") {
        nw::lyt::AnimTransformBasic& t = *gHolders.at(x(1))->anims[x(2)].anim;
        for (uint32_t i = 0; i < t.bindCount; ++i)
            if (nw::lyt::Material* const m = t.links[i].material) {
                for (uint32_t k = 0; k < m->cap.texMap(); ++k) {   // the bits its maps' making leaves unset: it may count as another part
                    m->mem[0x20 * k + 0xA] &= 3;
                    m->mem[0x20 * k + 0xB] = 0;
                }
                m->cap.word = x(3);
            }
    } else if (verb == "lost") {
        const_cast<nw::lyt::TexInfo*>(gHolders.at(x(1))->anims[x(2)].anim->textures[x(3)])->physical = 0;
    } else if (verb == "node") {
        static const uint32_t kSize[] = {0x74, 0x80, 0x88, 0x20, 0x38, 0x1C, 0x8C, 0x98};
        const uint32_t k = x(1);
        void* const block = sead::allocFromCurrentHeap(kSize[k], sizeof(albw::WipeNode));
        switch (k) {
        case 0: gNodes.push_back({new (block) albw::UiNode4B9A10(0, addr(block)), nullptr, nullptr}); break;
        case 1: {
            auto* const n = new (block) albw::UiNode6F4070(0, addr(block));
            gNodes.push_back({n, &n->held, nullptr});
            break;
        }
        case 2: {
            auto* const n = new (block) albw::TitleLogoNode(0, addr(block));
            gNodes.push_back({n, &n->flash, &n->stage});
            break;
        }
        case 3: gNodes.push_back({new (block) albw::UiNode232540(), nullptr, nullptr}); break;
        case 4: gNodes.push_back({new (block) albw::UiNode1B6E04(), nullptr, nullptr}); break;
        case 6: {
            auto* const n = new (block) albw::FaderLoadIconNode(addr(block));
            gNodes.push_back({n, &n->turning, nullptr});
            gHolders.push_back(n->m1C);
            break;
        }
        case 7: {
            auto* const n = new (block) albw::WipeNode(addr(block));
            gNodes.push_back({n, nullptr, nullptr});
            gHolders.push_back(n->m1C);
            break;
        }
        default: gNodes.push_back({new (block) albw::UiNode(), nullptr, nullptr}); break;
        }
        got = addr(block);
    } else if (verb == "nset") {
        const Node& n = gNodes.at(x(1));
        const uint32_t at = x(2), v = x(3);
        auto* const u = dynamic_cast<albw::UiNode232540*>(n.node);
        auto* const b = dynamic_cast<albw::UiNode1B6E04*>(n.node);
        auto* const c = dynamic_cast<albw::UiNode4B9A10*>(n.node);
        if (auto* const z = dynamic_cast<albw::WipeNode*>(n.node); z && at >= 0x74) {
            switch (at) {
            case 0x80: z->onLink = uint8_t(v); break;
            case 0x81: z->follow = uint8_t(v); break;
            case 0x82: z->byPlace = uint8_t(v); break;
            case 0x84: z->inFrames = f(3); break;
            case 0x88: z->shownFrames = f(3); break;
            case 0x8C: z->outFrames = f(3); break;
            case 0x90: z->frame = v; break;
            default: z->wipe = nullptr; break;
            }
        } else if (auto* const s = dynamic_cast<albw::CaptureNode*>(n.node); s && at >= 0x7C) {
            switch (at) {
            case 0x7C: s->frame = v; break;
            case 0x80: s->frames = v; break;
            case 0x84: s->perFrame = f(3); break;
            case 0x88: s->left = f(3); break;
            default: s->m8E = uint8_t(v); break;
            }
        } else if (auto* const l = dynamic_cast<albw::TitleLogoNode*>(n.node); l && at == 0x84)
            l->m84 = uint8_t(v);
        else if (at == 0xD)
            n.node->state = int8_t(v);
        else if (at == 0xE)
            n.node->next = int8_t(v);
        else if (at == 0xF)
            n.node->m0F = uint8_t(v);
        else if (at == 0x18)
            n.node->m18 = v;
        else if (at == 0x1C)
            u->m1C = holderOf(v);
        else if (at < 0x2C)
            setPlay(b->in, at - 0x20, v);
        else if (at < 0x38)
            setPlay(b->out, at - 0x2C, v);
        else if (at == 0x68)
            c->m68 = v;
        else if (at == 0x80)
            *n.stage = v;
        else
            setPlay(*n.extra, at - 0x74, v);
    } else if (verb == "under") {
        dynamic_cast<albw::UiNode4B9A10&>(*gNodes.at(x(1)).node).m48.pushBack(&gNodes.at(x(2)).node->link);
    } else if (verb == "list") {
        ui->addNode(dynamic_cast<albw::UiNode4B9A10*>(gNodes.at(x(1)).node));
    } else if (verb == "lplay") {
        const Node& n = gNodes.at(x(1));
        auto* const b = dynamic_cast<albw::UiNode1B6E04*>(n.node);
        albw::LayoutPlay& p = x(2) == 0x20 ? b->in : x(2) == 0x2C ? b->out : *n.extra;
        switch (x(3)) {
        case 0: p.play(f(4)); break;
        case 1: p.holdAtEnd(); break;
        case 2: p.stop(); break;
        case 3: got = p.ended(); break;
        default: got = p.playing(); break;
        }
    } else if (verb == "call") {
        albw::UiNode& n = *gNodes.at(x(1)).node;
        switch (x(2)) {
        case 0x08: n.update(); break;
        case 0x0C: n.step(); break;
        case 0x14: n.startIn(); break;
        case 0x18: got = n.inEnded(); break;
        case 0x1C: n.startBack(); break;
        case 0x20: got = n.backEnded(); break;
        case 0x24: n.startShown(); break;
        case 0x28: n.shown(); break;
        case 0x2C: n.startOut(); break;
        case 0x30: got = n.outEnded(); break;
        default: n.hide(); break;
        }
    } else if (verb == "under7f8") {
        dynamic_cast<albw::UiNode4B9A10&>(*gNodes.at(x(1)).node).albw::UiNode4B9A10::step();
    } else if (verb == "frame") {
        ui->stepNodes();
    } else if (verb == "late") {
        ui->stepLateNodes();
    } else if (verb == "full") {
        sead::PtrArrayImpl& a = ui->mF1C[x(1)].array;
        a.ptrNum = x(2) ? a.ptrNumMax : 0;
        for (int32_t i = 0; i < a.ptrNum; ++i)   // else what the heap was left with
            a.ptrs[i] = nullptr;
    } else if (verb == "moved") {
        sead::PtrArrayImpl& a = ui->mF1C[x(1)].array;
        a.ptrs[a.ptrNum++] = gHolders.at(x(2));
    } else if (verb == "sound") {
        albw::sound::SoundSystem* const s = albw::sound::SoundSystem::sInstance;
        got = albw::sound::SoundSystem::startChecked(s, sead::SafeString(textOf(w[2]).c_str()),
                                                     x(1) ? &s->machine1->part78 : nullptr);
    } else if (verb == "find" || verb == "strip") {
        std::vector<uint8_t> name = verb == "find" ? bytesOf(w[3]) : std::vector<uint8_t>();
        name.resize(0x1C);
        nw::lyt::ArcExtractor file;
        file.archive = name.data();
        file.archiveSize = uint32_t(name.size());
        std::vector<nw::lyt::Pane*> todo{gHolders.at(x(1))->layout->rootPane};
        while (!todo.empty()) {
            nw::lyt::Pane* const p = todo.back();
            todo.pop_back();
            if (auto* const window = dynamic_cast<nw::lyt::Window*>(p)) {
                if (verb == "find")
                    found += (found.empty() ? "" : ",") +
                             hex(addr(window->findMaterialByName(nw::lyt::ResPtr(&file, 0), x(2) != 0)));
                else if (x(2) == 2)
                    window->frameNum = 0;
                else
                    (x(2) ? window->frames[0].material : window->contentMaterial) = nullptr;
            }
            for (nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
                todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
    } else if (verb == "empty") {
        ui->mE10.array.ptrNum = 0;
    } else if (verb == "capture") {
        albw::StateMgrBase& s = dynamic_cast<albw::CaptureNode&>(*gNodes.at(x(1)).node).capture->state;
        s.current = int8_t(x(2));
        if (w.size() > 3) {
            auto* const log = new (sead::allocFromCurrentHeap(0x40, sizeof(albw::StateTimeline))) albw::StateTimeline();
            static albw::StateLogA a;
            static albw::StateLogB b;
            for (albw::StateLogLine*& l : gLines)
                l = new (sead::allocFromCurrentHeap(0x30, 4 * sizeof(albw::StateLogLine))) albw::StateLogLine[4];
            a.lines = gLines[0];
            b.lines = gLines[1];
            log->m20 = x(3) ? &a : nullptr;
            log->m24 = x(4) ? &b : nullptr;
            log->m3B = uint8_t(x(5));
            log->m3C = uint8_t(x(6));
            s.timeline = log;
        }
    } else if (verb == "link") {
        using Link = albw::Object0070FB60;
        static Link link;
        static albw::player::Player& body = *::new albw::player::Player;   // never taken out: his end tells the sound system
        static objtest::Bare<albw::LinkModel> model;
        alignas(albw::display::ModelInstance) static uint8_t zeros[sizeof(albw::display::ModelInstance)];   // only its skeleton is read
        auto& instance = *reinterpret_cast<albw::display::ModelInstance*>(zeros);
        static albw::display::BchSkeleton skeleton;
        static float place[3];
        static float matrices[3][12];
        const uint32_t has = x(1);
        for (int i = 0; i < 36; ++i)
            matrices[i / 12][i % 12] = float(i);
        for (int i = 0; i < 3; ++i)
            place[i] = f(3 + size_t(i));
        for (int i = 0; i < 3; ++i)
            matrices[x(2)][4 * i + 3] = f(3 + size_t(i));
        skeleton.inverses = has & 0x40 ? matrices : nullptr;
        instance.skeleton = has & 0x20 ? &skeleton : nullptr;
        model->instance = has & 0x10 ? &instance : nullptr;
        model->joints.center = uint32_t(x(2));
        body.model = has & 8 ? &model.get() : nullptr;
        link.m10 = has & 4 ? &body : nullptr;
        link.m1C = has & 2 ? place : nullptr;
        Link::sInstance = has & 1 ? &link : nullptr;
    } else if (verb == "tset") {
        nw::lyt::Material& m = *dynamic_cast<albw::WipeNode&>(*gNodes.at(x(1)).node).wipe->getMaterial(0);
        const float moved[2] = {f(2), f(3)};
        std::memcpy(m.mem + m.cap.texSRTAt(), moved, 8);
        m.m9E |= 4;
    } else if (verb == "turn") {
        auto& n = dynamic_cast<albw::FaderLoadIconNode&>(*gNodes.at(gNodes.size() - x(1)).node);
        for (nw::lyt::Pane* p : {n.front, n.back, n.frontBack})
            p->flags ^= 1;
    } else if (verb == "cset") {
        albw::ScreenCapture& c = *dynamic_cast<albw::CaptureNode&>(*gNodes.at(x(1)).node).capture;
        if (x(2) == 0x4C)
            c.state.count = x(3);
        else
            (x(2) == 0x81 ? c.taken : c.m82) = uint8_t(x(3));
    } else if (verb == "make") {
        sead::Heap* const h =
            dynamic_cast<albw::CaptureNode&>(*gNodes.at(x(1)).node).capture->make(uint8_t(x(2)), uint8_t(x(3)), x(4) != 0);
        got = h ? h->objectAddress3ds : 0;
    } else if (verb == "froom") {
        sead::TaskRender::sInstance->captureFader = sead::ExpHeap::create(x(1), "CaptureFader", heap, 1, false);
    } else if (verb == "ring") {
        sead::TaskRender::sInstance->m1CC = int32_t(x(1));
        sead::TaskRender::sInstance->m1D0 = int32_t(x(2));
        for (auto& r : sead::TaskRender::sInstance->captures)
            r = {};
    } else if (verb == "leave") {
        sead::TaskRender& t = *sead::TaskRender::sInstance;
        t.m214 = t.m218[0] = t.m218[1] = t.m218[2] = x(3);
        t.leaveOut(x(1) != 0, x(2) != 0);
    } else if (verb == "pause") {
        albw::EngineSingleton::sInstance->m22 = uint8_t(x(1));
    } else {
        return false;
    }
    answer = hex(got) + found + state();
    return true;
}

}  // namespace anim_ops
}  // namespace objtest

#endif
