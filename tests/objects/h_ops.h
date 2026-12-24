// Start-up H1's ops on our side of startup_render.py ('r70a', 'rfaders', 'rfmk', 'rent', 'rfs', 'rts', 'rmtat',
// 'rtpar', 'rt61'): the singleton at 0x0070A500 and its set-up, the fader set, each fader task its factory makes, written in the
// 3DS layout (the bytes each writer marks are the ones the original writes), and the tasks' slots that put them in the
// method trees, answered by the nodes' links (docs/render-task.md, "Start-up H").
#ifndef ALBW_TESTS_OBJECTS_H_OPS_H
#define ALBW_TESTS_OBJECTS_H_OPS_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "block_image.h"
#include "e_image.h"
#include "e_ops.h"
#include "game/common/file_select.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/object_0070a500.h"
#include "game/common/scene_tasks.h"
#include "game/app/engine_singleton.h"
#include "game/app/main_singletons.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/viewport.h"
#include "game/player/player_host.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"
#include "game/sead/method_tree.h"
#include "game/sead/task_mgr.h"
#include "game/sead/task_scene.h"
#include "game_ui_image.h"
#include "gfx_image.h"
#include "layout_image.h"
#include "sound_image.h"
#include "tasks_image.h"

namespace objtest {
namespace h_ops {

using W = BlockImage::Writer;
using sound_image::a3;
using e_ops::print;

inline uint32_t p3(const void* p) { return p ? a3(p) : 0; }
inline std::string hx(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%x", v);
    return b;
}

// A name list: its three words, and each pair's number (the name's word is the text's address, compared as text in
// the op's answer).
inline void nameList(BlockImage& img, const albw::NameList* l) {
    if (!l)
        return;
    W w = img.block(l);
    w.u32(0, uint32_t(l->most));
    w.u32(4, uint32_t(l->count));
    w.u32(8, p3(l->pairs));
    if (l->pairs) {
        W p = img.block(l->pairs);
        for (int32_t i = 0; i < l->count; ++i)
            p.u32(8 * uint32_t(i) + 4, uint32_t(l->pairs[i].number));
    }
}

inline void linkFiles(BlockImage& img, const albw::LinkFiles* s) {
    if (!s)
        return;
    W w = img.block(s);
    w.u32(0, s->vtable);
    w.u32(4, uint32_t(s->count));
    w.u32(8, p3(s->files));
    w.u32(0xC, p3(s->owner));
    if (s->files) {
        W b = img.block(s->files);
        for (int32_t i = 0; i < s->count; ++i)
            b.u32(4 * uint32_t(i), s->files[i] ? p3(s->files[i]->data) : 0);
    }
}

// An array made with its cookie: the block's 3DS address holds the element's size and the count, the elements after.
template <class T, class F>
uint32_t cookieArray(BlockImage& img, const T* a, uint32_t count, F element) {
    if (!a)
        return 0;
    W b = img.at(a3(a));
    b.u32(0, T::k3dsSize);
    b.u32(4, count);
    for (uint32_t i = 0; i < count; ++i)
        element(b.sub(8 + T::k3dsSize * i), a[i]);
    return b.address() + 8;
}

inline void pool40(BlockImage& img, const albw::Pool40* p) {
    if (!p)
        return;
    W w = img.block(p);
    const uint32_t me = w.address();
    w.u32(0, 0x006F7E40);
    w.u32(4, me + 4);
    w.u32(8, me + 4);
    w.u32(0xC, uint32_t(p->users.count));
    w.u32(0x10, uint32_t(p->m10));
    w.u32(0x14, cookieArray(img, p->entries, uint32_t(p->count), [](W e, const albw::PoolEntry40& x) {
        e.u32(0, x.node.prev ? 1 : 0);   // in no list yet
        e.u32(4, x.node.next ? 1 : 0);
        e.u32(0x18, x.link ? 1 : 0);
        e.u32(0x1C, x.number);
        e.u32(0x20, x.set ? 1 : 0);
        for (uint32_t i = 0; i < 4; ++i)
            e.f32(0x28 + 4 * i, x.m28[i]);
        e.u32(0x38, x.m38);
        e.u32(0x3C, x.m3C);
    }));
    w.u32(0x18, uint32_t(p->count));
    w.u32(0x1C, uint32_t(p->next));
    w.u32(0x20, p3(p->system));
    w.u32(0x24, p->counters ? p3(p->counters) : 0);
    w.u32(0x28, p3(p->groups));
    w.u32(0x2C, p3(p->files));
    w.u32(0x30, p->m30);
    w.u32(0x38, p3(p->m38));
    w.u8(0x3C, p->m3C);
    linkFiles(img, p->files);
}

inline void pool48(BlockImage& img, const albw::Pool48* p) {
    if (!p)
        return;
    W w = img.block(p);
    const uint32_t me = w.address();
    w.u32(0, 0x006F7FE4);
    w.u32(4, me + 4);
    w.u32(8, me + 4);
    w.u32(0xC, uint32_t(p->list.count));
    w.u32(0x10, p->m10);
    w.u32(0x14, cookieArray(img, p->entries, uint32_t(p->count), [](W e, const albw::PoolEntry48& x) {
        e.u32(0, x.node.prev ? 1 : 0);
        e.u32(4, x.node.next ? 1 : 0);
        e.u32(8, x.start.m00);
        e.u32(0xC, x.start.a ? 1u : 0u);   // the pool's entries are as they were made: none has been started
        e.u32(0x10, x.start.b ? 1u : 0u);
        e.u32(0x14, x.start.m0C);
        e.u8(0x18, x.start.mode);
        e.u32(0x1C, x.link ? 1u : 0u);
        e.u32(0x20, x.object ? 1u : 0u);
        e.u8(0x24, x.state);
        e.u32(0x3C, x.serial);
        e.u32(0x40, x.m40);
        e.u32(0x44, x.handle.sound ? 1u : 0u);
    }));
    w.u32(0x18, uint32_t(p->count));
    w.u32(0x1C, p->m1C);
    w.u32(0x20, p3(p->files));
    w.u32(0x24, p->m24 ? 1u : 0u);
    linkFiles(img, p->files);
}

// The singleton at 0x0070A500 as its maker leaves it, and what its set-up made when `setUp` is set.
inline void object70A500(BlockImage& img, const albw::Object70A500& o) {
    W w = img.block(&o);
    const uint32_t me = w.address();
    sound_image::disposer(w, 0x006F8070, o.singletonDisposer);
    w.u32(0x28, 0x006E36FC);
    w.u32(0x3C, me + 0x3C);
    w.u32(0x40, me + 0x3C);
    w.u32(0x44, uint32_t(o.list.count));
    w.u32(0x48, me + 0x58);
    w.u32(0x4C, uint32_t(o.most));
    w.u32(0x50, uint32_t(o.first));
    w.u32(0x54, uint32_t(o.count));
    for (uint32_t i = 0; i < 0x18; ++i) {
        W s = w.sub(0x58 + 0x18 * i);
        s.f32(8, o.slots[i].color[0]);
        s.f32(0xC, o.slots[i].color[1]);
        s.f32(0x10, o.slots[i].color[2]);
        s.f32(0x14, o.slots[i].color[3]);
    }
    w.u8(0x298, o.m298);
}

inline void object70A500SetUp(BlockImage& img, const albw::Object70A500& o) {
    W w = img.block(&o);
    w.u32(0x10, p3(o.pool40));
    w.u32(0x14, p3(o.groups));
    w.u32(0x18, p3(o.materials));
    w.u32(0x1C, p3(o.options));
    w.u32(0x20, p3(o.lights));
    w.u32(0x24, p3(o.m24));
    w.u32(0x30, p3(o.pool48));
    w.u32(0x34, p3(o.materialsByNumber));
    w.u32(0x38, p3(o.optionsByNumber));
    pool40(img, o.pool40);
    pool48(img, o.pool48);
    for (const albw::NameList* l : {o.groups, o.materials, o.options, o.lights, o.materialsByNumber, o.optionsByNumber})
        nameList(img, l);
    if (o.m24)
        img.block(o.m24).u32(0, *o.m24);
}

// The six lists' names, as the answer gives them (the original's side reads the texts its pairs point at).
inline std::string names(const albw::Object70A500& o) {
    std::string out;
    for (const albw::NameList* l : {o.groups, o.materials, o.options, o.lights, o.materialsByNumber, o.optionsByNumber}) {
        out += ";";
        if (l && l->pairs)
            for (int32_t i = 0; i < l->count; ++i)
                out += std::string(l->pairs[i].name) + ",";
    }
    return out;
}

inline void faderSet(BlockImage& img, const albw::FaderSet& s) {
    W w = img.block(&s);
    const uint32_t me = w.address();
    sound_image::disposer(w, 0x006EF5C8, s.singletonDisposer);
    for (int i = 0; i < albw::FaderSet::kTasks; ++i)
        w.u32(0x10 + 4 * uint32_t(i), p3(s.tasks[i]));
    w.u32(0x4C, me + 0x4C);
    w.u32(0x50, me + 0x4C);
    w.u32(0x54, uint32_t(s.list.count));
    w.u32(0x58, uint32_t(s.m58));
    w.u8(0x5C, s.m5C);
}

// A handler of the loading fader's table (0x006A4AF4): none is virtual, so each is its address and 0.
inline uint32_t handlerAt(albw::StateMgr<albw::LoadingFader>::Func f) {
    using L = albw::LoadingFader;
    const struct {
        albw::StateMgr<L>::Func f;
        uint32_t at;
    } k[] = {{&L::executeMatAnim, 0x003AA098}, {&L::executeWait, 0x003AA594},     {&L::enterTopIn, 0x003AA104},
             {&L::executeTopIn, 0x003A9FB0},   {&L::enterInfoIn, 0x003AA130},     {&L::executeInfoIn, 0x003A9FF8},
             {&L::enterOut, 0x003AA080},       {&L::executeOut, 0x003AA540},      {&L::enterWipeOpen, 0x003AA2D4},
             {&L::executeWipeOpen, 0x003AA100}};
    if (!f)
        return 0;
    for (const auto& h : k)
        if (h.f == f)
            return h.at;
    std::fprintf(stderr, "h_ops: a loading fader handler with no address\n");
    std::exit(2);
}

// A handler of the first scene's table (0x006A48D0).
inline uint32_t handlerAt(albw::StateMgr<albw::TaskFileFormatCheck>::Func f) {
    using T = albw::TaskFileFormatCheck;
    const struct {
        albw::StateMgr<T>::Func f;
        uint32_t at;
    } k[] = {{&T::enterWait, 0x0037B080}, {&T::executeWait, 0x0037B2B8},
             {&T::enterPreparing, 0x0037B224}, {&T::executePreparing, 0x0037B124},
             {&T::enterPrepared, 0x0037B1F4}, {&T::executePrepared, 0x0037B0AC},
             {&T::enterAsk, 0x0037AFC4}, {&T::executeAsk, 0x0037B254},
             {&T::enterConfirm, 0x0037B1C0}, {&T::executeConfirm, 0x0037AF34},
             {&T::enterDeleteStart, 0x0037B234}, {&T::executeDeleteStart, 0x0037B174},
             {&T::enterDeleting, 0x0037B1F0}, {&T::executeDeleting, 0x0037B054},
             {&T::enterDeleted, 0x0037B1E0}, {&T::executeDeleted, 0x0037AF94},
             {&T::enterDeleteEnd, 0x0037B214}, {&T::executeDeleteEnd, 0x0037B0E8}};
    if (!f)
        return 0;
    for (const auto& h : k)
        if (h.f == f)
            return h.at;
    std::fprintf(stderr, "h_ops: a handler of the first scene with no address\n");
    std::exit(2);
}

uint32_t handlerAt(albw::StateMgr<albw::TaskFileSelect>::Func f);   // title_ops.h
uint32_t handlerAt(albw::StateMgr<albw::FileSelectRoom>::Func f);   // title_ops.h

// A state machine with its names and tables, no exit handler in it.
template <class T>
void stateMachine(BlockImage& img, W w, const albw::StateMgr<T>& s) {
    w.u32(0, s.count);
    w.u8(4, uint8_t(s.current));
    w.u8(5, uint8_t(s.previous));
    w.u8(6, s.stateCount);
    w.u32(8, uint32_t(s.nameNum));
    w.u32(0x10, 0);
    w.ptr(0x14, s.owner);
    const uint32_t n = s.stateCount;
    if (s.names) {
        W nb = img.at(a3(s.names));
        w.u32(0xC, nb.address() + 8);
        nb.u32(0, albw::StateMgrBase::kName3dsSize);
        nb.u32(4, uint32_t(s.nameNum));
        for (int32_t i = 0; i < s.nameNum; ++i) {
            W r = nb.sub(8 + albw::StateMgrBase::kName3dsSize * uint32_t(i));
            const char* text = s.names[i].buffer;
            r.u32(0, 0x006F5BBC);
            r.u32(4, r.address() + 0xC);
            r.u32(8, 24);
            r.u8(0xC + 23, uint8_t(text[23]));
            r.bytes(0xC, text, uint32_t(std::strlen(text)) + 1);
        }
    } else {
        w.u32(0xC, 0);
    }
    W t = img.at(a3(s.enter));
    w.u32(0x18, t.address());
    w.u32(0x1C, t.address() + 8 * n);
    for (uint32_t i = 0; i < n; ++i) {
        t.u32(8 * i, handlerAt(s.enter[i]));
        t.u32(8 * i + 4, 0);
        t.u32(8 * (n + i), handlerAt(s.execute[i]));
        t.u32(8 * (n + i) + 4, 0);
    }
    W x = img.at(a3(s.exit));
    w.u32(0x20, x.address());
    for (uint32_t i = 0; i < n; ++i) {
        x.u32(8 * i, 0);
        x.u32(8 * i + 4, 0);
    }
}

inline void captureFader(BlockImage& img, W w, const albw::CaptureFader& t) {
    w.u32(0x1EC, p3(t.capture));
    if (t.capture)
        game_ui_image::screenCapture(img, *t.capture);
    w.u8(0x1F0, t.m1F0);
    w.u8(0x1F1, t.m1F1);
    w.u8(0x1F2, t.m1F2);
    w.u32(0x1F4, p3(t.model));
    w.u32(0x1F8, p3(t.animator));
    w.u32(0x1FC, t.m1FC);
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x200 + 4 * i, t.pictures[i / 2][i % 2]);
}

// A task one of the 14 factories made, by its class.
inline void faderTask(BlockImage& img, const sead::Task* task) {
    using namespace albw;
    if (auto* t = dynamic_cast<const TaskCircleWipe*>(task)) {
        writeSeadTask(img, *t, 0x006E5AC4, 0x0037AD90);
    } else if (auto* t = dynamic_cast<const FaderNone*>(task)) {
        writeSeadTask(img, *t, 0x006D6AA0, 0x006882F4);
    } else if (auto* t = dynamic_cast<const BootLoadFader*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E3194, 0x0034B65C);
        gfx_image::renderStateAt(img, w.sub(0x1EC), t->renderState);
    } else if (auto* t = dynamic_cast<const SimpleFader*>(task)) {
        const bool white = dynamic_cast<const SimpleWhite*>(task) != nullptr;
        W w = writeSeadTask(img, *t, white ? 0x006EAB8C : 0x006EAB10, white ? 0x006886E8 : 0x00688684);
        for (uint32_t i = 0; i < 4; ++i)
            w.f32(0x1EC + 4 * i, t->color[i]);
        w.u32(0x1FC, uint32_t(t->m1FC));
        w.u32(0x200, uint32_t(t->m200));
        w.u32(0x204, uint32_t(t->m204));
    } else if (auto* t = dynamic_cast<const MosaicFader*>(task)) {
        const uint32_t vt[] = {0x006E904C, 0x006EAD94, 0x006EAA90, 0x006EB0CC};
        W w = writeSeadTask(img, *t, vt[t->kind], 0x006A48B8);
        w.u32(0x1EC, p3(t->capture));
        if (const MosaicCapture* c = t->capture) {
            game_ui_image::screenCapture(img, *c);
            W cw = img.block(c);
            cw.u32(0, 0x006DE82C);
            cw.u32(0x8C, c->m8C);
            cw.u8(0x92, c->m92);
            cw.u8(0x93, c->m93);
            cw.u8(0x94, c->m94);
        }
    } else if (auto* t = dynamic_cast<const LoadingFader*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E8994, 0x003AA90C);
        captureFader(img, w, *t);
        stateMachine(img, w.sub(0x210), t->state);
        gfx_image::renderStateAt(img, w.sub(0x234), t->renderState);
    } else if (auto* t = dynamic_cast<const TaskCircleWipeLayout*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E9F50, 0x003BCAEC);
        w.u32(0x1EC, p3(t->layout));
        if (t->layout)
            game_ui_image::wipeNode(img, *t->layout);
    } else if (auto* t = dynamic_cast<const LoadingFaderLayout*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E80B0, 0x003A05A4);
        w.u32(0x1EC, p3(t->layout));
        gfx_image::renderStateAt(img, w.sub(0x1F0), t->renderState);
        if (t->layout)
            game_ui_image::faderLoadIconNode(img, *t->layout);
    } else if (auto* t = dynamic_cast<const LoadingFaderSteps*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E0AA8, 0x00323D24);
        w.u32(0x1EC, p3(t->layout));
        gfx_image::renderStateAt(img, w.sub(0x1F0), t->renderState);
        w.u32(0x2D8, uint32_t(t->out));
        w.u32(0x2DC, uint32_t(t->wait));
        w.u32(0x2E0, uint32_t(t->in));
        if (t->layout)
            game_ui_image::faderLoadIconNode(img, *t->layout);
    } else if (auto* t = dynamic_cast<const LoadingFaderBattleOut*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E9EC4, 0x003BC8D4);
        captureFader(img, w, *t);
        gfx_image::renderStateAt(img, w.sub(0x210), t->renderState);
        w.u32(0x2F8, p3(t->materials));
    } else if (auto* t = dynamic_cast<const CapFaderUraOmote*>(task)) {
        W w = writeSeadTask(img, *t, 0x006E9E38, 0x00688588);
        captureFader(img, w, *t);
    } else {
        std::fprintf(stderr, "h_ops: a fader task of no class known\n");
        std::exit(2);
    }
}

// A method tree node's links as the tree keeps them (each the 3DS address of a TreeNode, +0x10 of its node), its lock
// and its pause flag.
inline uint32_t linkOf(const sead::TreeNode* t) {
    return t ? static_cast<const sead::TTreeNode<sead::MethodTreeNode*>*>(t)->data->objectAddress3ds + 0x10 : 0;
}
inline std::string node(const sead::MethodTreeNode& n) {
    const sead::TreeNode& t = n.treeNode;
    return hx(linkOf(t.parent)) + "," + hx(linkOf(t.child)) + "," + hx(linkOf(t.next)) + "," + hx(linkOf(t.prev)) + "," +
           hx(n.cs ? n.cs->objectAddress3ds : 0) + "," + hx(n.pauseFlag);
}
// The nodes the slots attach to: the manager's +0x130, then the method tree's SysCalc, AppCalc, TopAppDrawFinal,
// BtmAppDrawFinal and RightAppDrawFinal.
inline std::string trees(sead::TaskMgr* tm) {
    auto* m = static_cast<sead::MethodTreeMgr49546C*>(tm->framework->methodTreeMgr);
    std::string out = node(tm->node130);
    for (const sead::MethodTreeNode* n :
         {&m->sysCalc, &m->appCalc, &m->topAppDrawFinal, &m->btmAppDrawFinal, &m->rightAppDrawFinal})
        out += ";" + node(*n);
    return out;
}

// A fader with no method tree node of any kind, as a parent.
class NodelessFader : public albw::FaderNone {
public:
    using FaderNone::FaderNone;
    sead::MethodTreeNode* getMethodTreeNode(int32_t) override { return nullptr; }
};
// What a node's pause listener is told: the node and the flag.
class PauseLog : public sead::PauseEventDelegate {
public:
    void invoke(sead::MethodTreeNode* n, uint32_t flag) override {
        calls->push_back("P" + hx(n->objectAddress3ds) + ":" + hx(flag) + ":" + hx(n->pauseFlag));
    }
    std::vector<std::string>* calls = nullptr;
};
inline PauseLog gPauseLog;

inline albw::TaskFileFormatCheck* gScene = nullptr;   // the task 'rscene' made last
inline sead::Task* gFader = nullptr;   // the task 'rfmk' made last
inline std::vector<sead::TaskRoot*> gRoots;   // the root tasks 'rroot' made, and the one worked on
inline size_t gRootAt = 0;

inline std::string floats(const float* f, int n) {
    std::string out;
    for (int i = 0; i < n; ++i) {
        uint32_t b;
        std::memcpy(&b, &f[i], 4);
        out += (i ? "," : "") + hx(b);
    }
    return out;
}

// 'rstart''s answer (startup_render.py's _start_line is the original's).
inline std::string startLine() {
    using namespace albw::display;
    const RenderSingleton* const s = RenderSingleton::sInstance;
    const uint32_t rsAt = sead::Heap::address3ds(s);
    std::string out = hx(s->m2C18[6]);
    for (const ModelInstance* i : {s->surface, s->stencilSphere, s->stencilPlane}) {
        const uint32_t at = i ? sead::Heap::address3dsOf(dynamic_cast<const void*>(i)) : 0;
        out += ";" + hx(at);
        if (!i)
            continue;
        const uint32_t slot = i->poolSlot ? rsAt + 0x5C + 0x14 + 8 * uint32_t(i->poolSlot - s->poolA.slots) : 0;
        out += ";" + hx(i->bits.filled) + "," + hx(slot) + "," + hx(sead::Heap::address3ds(i->model)) + "," +
               hx(i->m134) + "," + hx(i->argFlags) + "," + hx(i->flags) + "," + hx(i->layer);
    }
    const CameraSet* sets[6] = {s->stereoSets[0], s->stereoSets[1], s->stereoSets[2],
                                s->cameraSets[0], s->cameraSets[1], s->cameraSets[2]};
    for (int k = 0; k < 6; ++k) {
        const CameraSet* const c = sets[k];
        if (!c) {
            out += ";0";
            continue;
        }
        const PerspectiveProjection& p = c->perspective;
        const float fields[9] = {p.nearZ, p.farZ, p.fovy, p.sinHalf, p.cosHalf, p.tanHalf, p.aspect, p.offset[0], p.offset[1]};
        float eye[9];
        std::memcpy(eye, c->lookAt.eye, 12);
        std::memcpy(eye + 3, c->lookAt.target, 12);
        std::memcpy(eye + 6, c->lookAt.up, 12);
        out += ";" + floats(c->lookAt.view, 12) + "|" + floats(eye, 9) + "|" + floats(c->inverseView, 12) + "|" +
               floats(c->direct.matrix, 12) + "|" + hx(p.dirty) + "," + hx(p.m05) + "|" + floats(fields, 9);
        if (k >= 3)
            out += "|" + floats(p.base, 16) + "," + floats(p.finished, 16);
        out += "|" + hx(c->directProjection.dirty) + "|" + floats(c->directProjection.matrix, 16);
    }
    return out;
}

inline albw::display::RenderViewport*& taskViewport(sead::TaskRender* task, uint32_t w) {
    return w ? task->m1B4 : task->m1B0;
}

// 'rpwire': what the prepare's start-up G-b and H calls made, read as 'rgui 0 1', 'r70a', 'rfaders' and 'rfmk' read a new
// one; the name lists' names are the answer's.
inline std::string wireBlocks(std::string& answer) {
    BlockImage image;
    if (const albw::Object70B800* o = albw::Object70B800::sInstance)
        game_ui_image::singleton(image, *o);
    if (const albw::Object70B898* lay = albw::Object70B898::sInstance; lay && lay->archives[0])
        layout_image::archiveLoad(image, *lay, 0, 1, true);   // the loading icon's, the ring's second
    game_ui_image::globals(image, true, false, false);
    answer += " ";
    if (const albw::Object70A500* o = albw::Object70A500::sInstance) {
        object70A500(image, *o);
        if (o->pool40) {
            object70A500SetUp(image, *o);
            answer += names(*o);
        }
    }
    e_image::words<albw::Object70A500>(image, 0x0070A500);
    if (const albw::FaderSet* s = albw::FaderSet::sInstance) {
        faderSet(image, *s);
        for (const sead::TaskBase* t : s->tasks)
            if (t)
                faderTask(image, static_cast<const sead::Task*>(t));
        // what a task's place in the manager's lists points at: the lists' heads and the tasks beside it
        if (const sead::TaskMgr* tm = s->tasks[0] ? s->tasks[0]->taskMgr : nullptr)
            for (uint32_t i = 0; i < 6; ++i) {
                image.name(&tm->lists[i], p3(tm) + 0x2C + 12 * i);
                for (const sead::ListNode* n = tm->lists[i].front(); n != tm->lists[i].end(); n = n->next)
                    image.name(n, p3(static_cast<const sead::TListNode<sead::TaskBase>*>(n)->data) + 0x34);
            }
    }
    e_image::words<albw::FaderSet>(image, 0x00712450);
    return print(image);
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, sead::Heap* heap, sead::TaskMgr* tm,
        sead::TaskRender* task, std::string& answer, std::string& blocks) {
    if (op == "r70a") {   // 0x004C8E10 with no heap, then 0x004C870C with the task's heap, that heap current
        const bool had = albw::Object70A500::sInstance != nullptr;
        const bool hadGuard = albw::gLightNamesGuard != 0;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            albw::Object70A500* o = albw::Object70A500::createInstance(nullptr);
            if (o)
                o->setUp(heap);
            answer = hx(p3(o));
        }
        BlockImage image;
        if (albw::Object70A500* o = albw::Object70A500::sInstance) {
            if (!had)
                object70A500(image, *o);
            object70A500SetUp(image, *o);
            answer += names(*o);
        }
        e_image::words<albw::Object70A500>(image, 0x0070A500);
        if (!hadGuard && albw::gLightNamesGuard)
            image.at(0x00709E18).u32(0, albw::gLightNamesGuard);
        blocks = print(image);
        return true;
    }
    if (op == "rfaders") {   // 0x0014A250 with no heap, the task's heap current
        const bool had = albw::FaderSet::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            answer = hx(p3(albw::FaderSet::createInstance(nullptr)));
        }
        BlockImage image;
        if (albw::FaderSet::sInstance && !had)
            faderSet(image, *albw::FaderSet::sInstance);
        e_image::words<albw::FaderSet>(image, 0x00712450);
        blocks = print(image);
        return true;
    }
    if (op == "rfmk") {   // factory i of the fader set's table, the task's heap in the make argument and current
        const uint32_t i = x(0);
        sead::TaskBase::MakeArg make;
        make.heaps[0] = heap;
        sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
        void* made;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            made = albw::kFaderFactories[i](&arg);
        }
        answer = hx(p3(made));
        BlockImage image;
        gFader = static_cast<sead::Task*>(made);
        if (made)
            faderTask(image, gFader);
        blocks = print(image);
        return true;
    }
    if (op == "rfexec") {   // the loading fader 'rfmk 4' made: its machine's per-frame handler of state i
        auto* t = static_cast<albw::LoadingFader*>(gFader);
        (t->*t->state.execute[x(0)])();
        answer = hx(t->state.count) + "," + hx(uint8_t(t->state.current)) + "," + hx(uint8_t(t->state.previous)) + "," +
                 hx(uint32_t(t->m1D8)) + "," + hx(t->m1E9);
        return true;
    }
    if (op == "rsenter") {   // the last 'rscene' task's enter handler of state i
        (gScene->*gScene->state.enter[x(0)])();
        answer = hx(gScene->state.count) + "," + hx(uint8_t(gScene->state.current)) + "," + hx(gScene->mBC) + "," +
                 hx(gScene->mBE);
        return true;
    }
    if (op == "rscene") {   // the first scene's task by its factory, the task's heap in the make argument and current
        sead::TaskBase::MakeArg make;
        make.heaps[0] = heap;
        sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
        albw::TaskFileFormatCheck* made;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            made = static_cast<albw::TaskFileFormatCheck*>(albw::createTaskFileFormatCheck(&arg));
        }
        answer = hx(p3(made)) + "," + hx(albw::EngineSingleton::sInstance->m25) + "," +
                 hx(albw::Singleton00712588::sInstance->m14[2]);
        gScene = made;
        BlockImage image;
        if (made) {
            W w = writeSceneTask(image, *made, 0x006E5B40, 0x0037B6B8);
            w.u16(0xBC, made->mBC);
            w.u16(0xBE, made->mBE);
            stateMachine(image, w.sub(0xC0), made->state);
        }
        blocks = print(image);
        return true;
    }
    if (op == "rfirst") {   // 0x0014ADB4, the engine's task manager set first
        albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        e->m18 = tm;
        e->startFirstScene();
        const auto* f = static_cast<const sead::Task*>(albw::FaderSet::sInstance->tasks[0]);
        const sead::TaskCreateRequestPool* p = tm->pool;
        const sead::TaskCreateArg& a = f->createArg;
        answer = hx(f->m1E9) + "," + hx(f->m1E8) + "," + hx(uint32_t(f->m1D4)) + "," + hx(f->state) + ";" + hx(a.m00) + "," +
                 hx(a.factory == albw::createTaskFileFormatCheck) + "," + hx(a.fader == f) + "," +
                 hx(a.linked == &e->listenerA) + ";" + hx(e->listenerA.connected) + "," + hx(uint32_t(p->requests.count));
        for (const sead::ListNode* n = p->requests.front(); n != p->requests.end(); n = n->next) {
            const auto* r = reinterpret_cast<const sead::TaskCreateRequest*>(reinterpret_cast<const char*>(n) -
                                                                             offsetof(sead::TaskCreateRequest, node));
            answer += "," + hx(uint32_t(r->event.slots.count)) + ":" + hx(uint32_t(r->arg.m00)) + ":" +
                      hx(r->arg.factory == albw::createTaskFileFormatCheck);
        }
        return true;
    }
    if (op == "rbefore") {   // the manager's beforeCalc, and the task its first request has
        tm->beforeCalc();
        const auto* r = reinterpret_cast<const sead::TaskCreateRequest*>(
            reinterpret_cast<const char*>(tm->pool->requests.front()) - offsetof(sead::TaskCreateRequest, node));
        const auto* t = dynamic_cast<const albw::TaskFileFormatCheck*>(r->task);
        answer = t ? hx(p3(t)) + "," + hx(t->m60) + "," + hx(t->m30) + "," + hx(uint8_t(t->state.current)) + "," +
                         hx(albw::EngineSingleton::sInstance->m25)
                   : "-";
        return true;
    }
    if (op == "rent") {   // the fader task 'rfmk' made entered as the task manager enters a task (0x0049F7D4)
        gFader->enterCommon();
        answer = hx(gFader->m1E9) + ";" + node(gFader->prepareNode) + ";" + node(gFader->calcNode) + ";" + trees(tm);
        return true;
    }
    if (op == "rfs") {   // the fader task's slot at vtable offset s, with the argument a
        const uint32_t slot = x(0), a = words.size() > 1 ? x(1) : 0;
        answer = "-";
        switch (slot) {
        case 0x10: albw::player::gameHost().entryCall10(gFader, a); break;
        case 0x14: gFader->pauseDraw(a != 0); break;
        case 0x30: gFader->enter(); break;
        case 0x3C: gFader->attachCalc(); break;
        case 0x40: gFader->attachDraw(); break;
        case 0x44: gFader->detachCalc(); break;
        case 0x48: gFader->detachDraw(); break;
        case 0x50: {
            const sead::MethodTreeNode* n = gFader->getMethodTreeNode(int32_t(a));
            answer = hx(n ? n->objectAddress3ds : 0);
            break;
        }
        default: std::fprintf(stderr, "h_ops: no slot %x\n", slot); std::exit(2);
        }
        answer += ";" + hx(gFader->m1E9) + ";" + node(gFader->prepareNode) + ";" + node(gFader->calcNode) + ";" + trees(tm);
        return true;
    }
    if (op == "rts") {   // the render task's slot at vtable offset s, with the argument a
        const uint32_t slot = x(0), a = words.size() > 1 ? x(1) : 0;
        answer = "-";
        switch (slot) {
        case 0x10: task->pauseCalc(a != 0); break;
        case 0x14: task->pauseDraw(a != 0); break;
        case 0x3C: task->attachCalc(); break;
        case 0x40: task->attachDraw(); break;
        case 0x50: {
            const sead::MethodTreeNode* n = task->getMethodTreeNode(int32_t(a));
            answer = hx(n ? n->objectAddress3ds : 0);
            break;
        }
        default: std::fprintf(stderr, "h_ops: no slot %x\n", slot); std::exit(2);
        }
        for (const sead::MethodTreeNode* n : {&task->node0, &task->node1, &task->node2, &task->node3})
            answer += ";" + node(*n);
        answer += ";" + trees(tm);
        return true;
    }
    if (op == "rmtat") {   // the render task's fourth node put in the method tree as kind k (slot +0x10)
        tm->framework->methodTreeMgr->attachMethod(int32_t(x(0)), &task->node3);
        answer = node(task->node3) + ";" + trees(tm);
        return true;
    }
    if (op == "rtpar") {   // the render task under the task 'rfmk' made last (0x0049FBC4), as the manager would put it
        gFader->treeNode.pushBackChild(&task->treeNode);
        return true;
    }
    if (op == "rt61") {   // the render task's +0x61
        task->m61 = uint8_t(x(0));
        return true;
    }
    if (op == "rroot") {   // a root task made by the run's factory (0x00103C10) in the task's heap
        sead::TaskBase::MakeArg make;
        make.heaps[0] = heap;
        sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
        sead::ScopedCurrentHeapSetter current(heap);
        auto* made = static_cast<sead::TaskRoot*>(albw::createTaskRoot(&arg));
        answer = hx(p3(made));
        gRoots.push_back(made);
        gRootAt = gRoots.size() - 1;
        BlockImage image;
        if (made)
            writeTask(image, *made);
        blocks = print(image);
        return true;
    }
    if (op == "rosel") {
        gRootAt = x(0);
        return true;
    }
    if (op == "ros") {   // the root task's slot at vtable offset s, with the argument a
        const uint32_t slot = x(0), a = words.size() > 1 ? x(1) : 0;
        sead::TaskRoot* const t = gRoots.at(gRootAt);
        answer = "-";
        switch (slot) {
        case 0x10: t->pauseCalc(a != 0); break;
        case 0x14: t->pauseDraw(a != 0); break;
        case 0x3C: t->attachCalc(); break;
        case 0x40: t->attachDraw(); break;
        case 0x44: t->detachCalc(); break;
        case 0x48: t->detachDraw(); break;
        case 0x50: {
            const sead::MethodTreeNode* n = t->getMethodTreeNode(int32_t(a));
            answer = hx(n ? n->objectAddress3ds : 0);
            break;
        }
        default: std::fprintf(stderr, "h_ops: no slot %x\n", slot); std::exit(2);
        }
        for (const sead::TaskRoot* r : gRoots)
            answer += ";" + node(r->node0) + ";" + node(r->node1);
        answer += ";" + trees(tm);
        const auto* m = static_cast<const sead::MethodTreeMgr49546C*>(tm->framework->methodTreeMgr);
        for (const sead::MethodTreeNode* n : {&m->topSysDraw, &m->topAppDraw, &m->topAppDrawFinal, &m->btmSysDraw,
                                              &m->btmAppDraw, &m->btmAppDrawFinal})
            answer += ";" + node(*n);
        return true;
    }
    if (op == "ropar") {   // the root task under another, or under the render task ("r")
        sead::TaskBase* above;
        if (words.at(0) == "f") {
            above = gFader;
        } else if (words.at(0) == "n") {
            sead::TaskBase::MakeArg make;
            make.heaps[0] = heap;
            const sead::TaskFactoryArg arg{&make, tm, nullptr};
            void* block = sead::allocFromHeap(albw::FaderNone::k3dsSize, heap, 4, sizeof(NodelessFader));
            above = new (block) NodelessFader(arg, sead::Heap::address3ds(block));
        } else {
            above = words.at(0) == "r" ? static_cast<sead::TaskBase*>(task) : gRoots.at(x(0));
        }
        above->treeNode.pushBackChild(&gRoots.at(gRootAt)->treeNode);
        return true;
    }
    if (op == "ropd") {
        for (sead::MethodTreeNode* n : {&gRoots.at(gRootAt)->node0, &gRoots.at(gRootAt)->node1})
            n->pauseEventDelegate = &gPauseLog;
        return true;
    }
    if (op == "ro61") {
        gRoots.at(gRootAt)->m61 = uint8_t(x(0));
        return true;
    }
    if (op == "rbot") {   // the bottom screen's viewport (layer 9, in VRAM) made as the prepare makes it, at +0x1B4
        using albw::display::RenderViewport;
        sead::ScopedCurrentHeapSetter current(heap);
        RenderViewport* v = nullptr;
        if (void* block = sead::allocFromCurrentHeap(RenderViewport::k3dsSize, sizeof(RenderViewport))) {
            const albw::display::ScreenTarget* t = static_cast<sead::GameFrameworkCtr*>(tm->framework)->screenTarget(9);
            albw::display::RenderViewport::checkTarget(t);
            v = new (block) RenderViewport(*t, true);
        }
        task->m1B4 = v;
        answer = hx(p3(v));
        return true;
    }
    if (op == "rvpf") {   // a viewport's corners given (float bits)
        albw::display::RenderViewport* v = taskViewport(task, x(0));
        const uint32_t b[4] = {x(1), x(2), x(3), x(4)};
        std::memcpy(v->min, b, 8);
        std::memcpy(v->max, b + 2, 8);
        return true;
    }
    if (op == "rvp0") {
        taskViewport(task, x(0)) = nullptr;
        return true;
    }
    if (op == "rsclr") {   // an instance word of the render singleton cleared
        albw::display::RenderSingleton* s = albw::display::RenderSingleton::sInstance;
        (x(0) == 0 ? s->surface : x(0) == 1 ? s->stencilSphere : s->stencilPlane) = nullptr;
        return true;
    }
    if (op == "rdpj") {   // 0x00493EE0 on the third camera set's direct projection, the fixed matrix in its perspective
        static const uint32_t kMatrix[16] = {0x3F800000, 0x40000000, 0x40400000, 0x40800000, 0x80000000, 0x7FC00000,
                                             0x40E00000, 0x41000000, 0x7F800000, 0x41200000, 0xC1300000, 0x41400000,
                                             0x41500000, 0x41600000, 0x41700000, 0x00000000};
        albw::display::CameraSet* c = albw::display::RenderSingleton::sInstance->cameraSets[2];
        std::memcpy(c->perspective.base, kMatrix, sizeof kMatrix);
        c->directProjection.set(c->perspective.base, x(0));
        answer = hx(c->directProjection.dirty) + ";" + floats(c->directProjection.matrix, 16);
        return true;
    }
    if (op == "rstart") {   // the render task's enter (0x0014B768), the task's heap current
        {
            sead::ScopedCurrentHeapSetter current(heap);
            task->enter();
        }
        answer = startLine();
        return true;
    }
    return false;
}

}  // namespace h_ops
}  // namespace objtest

#endif
