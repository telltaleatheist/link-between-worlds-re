// Our side of startup_first.py's ops: the first scene's own slots and what they call (docs/render-task.md, "The first
// scene").
#ifndef ALBW_TESTS_OBJECTS_FIRST_OPS_H
#define ALBW_TESTS_OBJECTS_FIRST_OPS_H

#include <cstdlib>
#include <cstring>
#include <string>
#include <type_traits>
#include <vector>

#include "game/app/app_framework.h"
#include "game/app/game_input.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/graphics/gx_allocator.h"
#include "game/sdk/cec.h"
#include "fade_ops.h"
#include "h_ops.h"
#include "message_window_image.h"

namespace objtest {
void writeThreadBase(BlockImage& image, const sead::Thread& thread, uint32_t vtable, uint32_t vtable18);

namespace first_ops {

using h_ops::hx;
using W = BlockImage::Writer;
using h_ops::p3;

inline albw::Object00709DF8 gObject;
inline albw::MessageWindow* gWindow = nullptr;   // the last 'rzwin'
inline albw::MessageWindowBase* gBase = nullptr;   // the last 'rzwbase'

// Where the last window's text pane hangs: its parent's name, its place and the places' children counted, and the window's
// own words.
inline std::string windowPane() {
    const nw::lyt::Pane* const p = gWindow->m1C->findPane(sead::SafeString("N_Window_00"));
    std::string out = p && p->parent ? p->parent->name : "-";
    for (const char* n : {"N_PosB_00", "N_PosC_00", "N_PosT_00"}) {
        const nw::lyt::Pane* const under = gWindow->m1C->findPane(sead::SafeString(n));
        out += "," + (under ? hx(under->childCount) : std::string("-"));
    }
    return out + ";" + hx(gWindow->textPlace) + "," + hx(gWindow->m1C->flags) + "," + hx(p ? p->flags : 0);
}

inline const char* gStopText = nullptr;   // then, a text it is told with, when set
inline sead::TaskMgr* gStopState = nullptr;   // while an op runs: a stop answers with its name and state()

// The scenes' factories by number, with their addresses.
struct Scene {
    void* (*factory)(void*);
    uint32_t address;
};
inline const Scene kScenes[] = {{albw::createTask00688340, 0x00688340}, {albw::createTask00688308, 0x00688308},
                                {albw::createTask00688378, 0x00688378}, {albw::createTask00688254, 0x00688254},
                                {albw::createTaskFileFormatCheck, 0x00688458}, {sead::createTaskRender, 0x0068821C}};
inline uint32_t sceneAddress(void* (*factory)(void*)) {
    for (const Scene& s : kScenes)
        if (s.factory == factory)
            return s.address;
    return factory ? 1 : 0;
}

// A class of kind `kind`: 2 scene number `what`; 3 the text `what`, a copy of its own; else the number itself.
inline sead::TaskClassId classId(uint32_t kind, const std::string& what) {
    sead::TaskClassId id;
    id.kind = uint8_t(kind);
    if (kind == 3) {
        static std::vector<std::string*> texts;
        texts.push_back(new std::string(what));
        id.factory = reinterpret_cast<void* (*)(void*)>(reinterpret_cast<uintptr_t>(texts.back()->c_str()));
    } else {
        const uint32_t n = uint32_t(std::stoul(what, nullptr, 16));
        id.factory = kind == 2 ? kScenes[n].factory : reinterpret_cast<void* (*)(void*)>(uintptr_t(n));
    }
    return id;
}

// The scene that went ('rzbye') and the address it had: the next scene's request still names it.
inline const sead::TaskBase* gGone = nullptr;
inline uint32_t gGoneAt = 0;

inline std::string state(sead::TaskMgr* tm) {
    const albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
    std::string out;
    if (e) {
        const auto* fw = static_cast<const albw::AppFramework*>(tm->framework);
        out += hx(e->m20) + "," + hx(e->m21) + "," + hx(e->m22) + "," + hx(e->m23) + "," + hx(p3(e->m28)) + "," +
               hx(fw->createArg.m20) + "," + hx(fw->m18B);
    }
    if (const albw::Singleton00712588* s = albw::Singleton00712588::sInstance)
        out += ";" + hx(s->m14[2]) + "," + hx(s->m14[3]);
    if (const albw::SaveData* s = albw::SaveData::sInstance)
        out += ";" + hx(s->thread != nullptr) + "," + hx(s->m9B8[0]) + "," + hx(s->m9C0);
    if (const albw::TaskFileFormatCheck* t = h_ops::gScene)
        out += ";" + hx(t->state.count) + "," + hx(uint8_t(t->state.current)) + "," + hx(uint8_t(t->state.previous)) +
               "," + hx(uint16_t(t->mBC)) + "," + hx(t->mBE) + "," + hx(t->m30) + "," + hx(t->m60);
    for (const sead::TaskRoot* r : h_ops::gRoots)
        out += ";" + hx(r->m10C);
    if (const albw::FaderSet* s = albw::FaderSet::sInstance)
        for (const sead::TaskBase* b : s->tasks) {
            const auto* f = static_cast<const sead::Task*>(b);
            const sead::TaskCreateArg& a = f->createArg;
            uint32_t covered;
            std::memcpy(&covered, &f->m1E4, 4);
            out += ";" + hx(f->m1E9) + "," + hx(f->m1E8) + "," + hx(f->state) + "," + hx(uint32_t(f->m1D4)) + "," +
                   hx(covered) + "," + hx(p3(f->m70));
            if (f->m1E9)
                out += "," + hx(a.m00) + "," + hx(sceneAddress(a.factory)) + "," + hx(p3(a.fader)) + "," + hx(a.from && a.from == gGone ? gGoneAt : p3(a.from)) +
                       "," + hx(e && a.linked == &e->listenerA);
        }
    return out;
}

inline std::string region(const albw::VramRegion* r) {
    return r ? hx(p3(r)) + ":" + hx(r->base) + ":" + hx(r->size) + ":" + hx(r->cursor) + ":" + hx(r->mark) + ":" +
                   hx(r->bank)
             : std::string("-");
}

inline std::string heapAt(const sead::Heap* h) { return hx(h ? h->objectAddress3ds : 0); }

// The three heaps 0x001E1750 made last, with their addresses: closing slot 1 destroys them and leaves the pointers. The
// fourth is slot 0's when level 7 closes (past the seven, so slot 0 is taken for it).
inline const sead::Heap* gSceneHeaps[4];
inline uint32_t gSceneHeapAt[4];

inline void keepSceneHeaps() {
    const albw::ResourceRoot* const r = albw::ResourceRoot::sInstance;
    if (!r || !r->slots[1].heap)   // closed: what they point at is gone
        return;
    const albw::ResourceSlot* const made[3] = {&r->m1628, &r->m1950, &r->m1C78};
    const char* const names[3] = {"Res:Get", "Res:PlayerItem", "Res:LinkAnm2"};
    // Slot 1 opened again without them leaves the old pointers, and a new heap may lie where one pointed: only a heap in slot 1's
    // with the right name is read.
    const sead::ListImpl& live = r->slots[1].heap->children;
    for (const sead::ListNode* n = live.front(); n != live.end(); n = n->next) {
        const sead::Heap* const heap = static_cast<const sead::TListNode<sead::Heap>*>(n)->data;
        for (int i = 0; i < 3; ++i)
            if (heap == made[i]->heap && std::strcmp(heap->name, names[i]) == 0) {
                gSceneHeaps[i] = heap;
                gSceneHeapAt[i] = heap->objectAddress3ds;
            }
    }
}

inline uint32_t sceneHeapAddress(const sead::Heap* h) {
    keepSceneHeaps();   // the scene's three may have been made since, on the prepare thread
    for (int i = 0; i < 4; ++i)
        if (h && h == gSceneHeaps[i])
            return gSceneHeapAt[i];
    return h ? h->objectAddress3ds : 0;
}

inline std::string rootState() {
    const albw::ResourceRoot& r = *albw::ResourceRoot::sInstance;
    std::string out = hx(uint32_t(r.current)) + "," + heapAt(r.currentHeap);
    const albw::ResourceSlot* all[10];
    for (int i = 0; i < 7; ++i)
        all[i] = &r.slots[i];
    all[7] = &r.m1628;
    all[8] = &r.m1950;
    all[9] = &r.m1C78;
    for (int i = 0; i < 10; ++i)
        out += ";" + (i >= 7 || i == 0 ? hx(sceneHeapAddress(all[i]->heap)) : heapAt(all[i]->heap)) + "," + heapAt(all[i]->subHeap) + "," + heapAt(all[i]->archiveHeap) + "," +
               hx(uint32_t(all[i]->resources.ptrNum)) + "," + hx(r.currentResources == &all[i]->resources);
    out += ";" + hx(uint32_t(r.vramSlots->current));
    for (const albw::VramSlot& s : r.vramSlots->slots)
        out += ";" + region(s.a) + "," + region(s.b);
    const albw::GxAllocator* g = albw::GxAllocator::sInstance;
    return out + ";" + hx(p3(g->currentA)) + "," + hx(p3(g->currentB));
}

inline std::string boxState(const albw::CecBox& b) {
    std::string out = hx(b.m004) + "," + hx(b.m008) + "," + hx(b.m009) + "," + hx(b.m00A) + "," + hx(b.m00B) + "," +
                      hx(b.m1FC) + "," + hx(b.m3AC) + "," + hx(b.m55C) + "," + hx(b.m8BC);
    for (uint32_t w : b.m87C)
        out += "," + hx(w);
    return out + "," + hx(albw::CecBox::sFlags00714933[0]) + "," + hx(albw::CecBox::sFlags00714933[1]);
}

inline void streetPass(BlockImage& image, const albw::StreetPass& s) {
    const W w = image.block(&s);
    w.u32(0, 0x006DAF94);
    for (uint32_t i = 0; i < 20; ++i)
        w.bytes(4 + 0x40 * i, &s.defaults[i], 0x40);
    sound_image::disposer(w.sub(0x504), 0x006EF6DC, s.singletonDisposer);
    w.ptr(0x514, s.receiver);
    const albw::StreetPassReceiver* r = s.receiver;
    if (!r)
        return;
    const W o = image.block(r);
    sound_image::disposer(o, 0x006C7F9C, *r);
    o.u32(0x10, r->m10);
    o.u8(0x14, r->m14);
    o.u32(0x18, 0x006CE244);
    o.u32(0x1C, r->cecHeap ? r->cecHeap->objectAddress3ds : 0);
    const W b = o.sub(0x20);
    b.u32(0, 0x006EFC04);
    b.u8(8, r->box.m008);
    b.u8(0xA, r->box.m00A);
    b.u8(0xB, r->box.m00B);
    for (uint32_t i = 0; i < 16; ++i)
        b.u32(0x87C + 4 * i, r->box.m87C[i]);
    b.u8(0x8BC, r->box.m8BC);
    o.u8(0x8E0, r->record.m00);
    for (uint32_t i = 0; i < 15; ++i)
        o.u32(0x8E4 + 4 * i, r->record.words[i]);
    o.u32(0x920, r->ring == r->received ? o.address() + 0x930 : 1);
    o.u32(0x924, uint32_t(r->ringSize));
    o.u32(0x928, r->ringFirst);
    o.u32(0x92C, r->ringCount);
    for (uint32_t i = 0; i < 20; ++i)
        for (uint32_t k = 0; k < 15; ++k)
            o.u32(0x930 + 0x3C * i + 4 * k, r->received[i].words[k]);
    o.u8(0xDE0, r->mDE0);
    o.u32(0xDE4, r->mDE4);
    o.u32(0xDE8, r->mDE8);
    o.u8(0xDEC, r->mDEC);
    o.u32(0xDF0, r->crossHeap ? r->crossHeap->objectAddress3ds : 0);
    o.ptr(0xDF4, r->thread);
    if (const albw::CrossThread* t = r->thread) {
        writeThreadBase(image, *t, 0x006DA4E4, 0x006DA4E4 + 0x4C);
        const W c = image.block(t);
        c.ptr(0x8C, t->owner);
        c.u8(0x90, t->m90);
    }
}

// What clearing the effects clears: with counts given (emitters, particles, sets, slots), those counts set and all of it
// filled first; then what is not zero, and the render task's four words.
inline std::string effects(const std::vector<std::string>* counts) {
    albw::effect::EffectSystem& s = *albw::effect::EffectHolder::sInstance->system;
    sead::TaskRender* r = sead::TaskRender::sInstance;
    const auto junk = [](auto*& p) { p = reinterpret_cast<std::remove_reference_t<decltype(p)>>(uintptr_t(8)); };
    if (counts) {
        int32_t* const at[4] = {&s.emitterMax, &s.particleMax, &s.setMax, &s.slotsC};
        for (int i = 0; i < 4; ++i)
            *at[i] = int32_t(std::stoul(counts->at(size_t(i)), nullptr, 16));
        for (int i = 0; i < 64; ++i) {
            junk(s.emitterLists[i]);
            junk(s.setLists[i]);
        }
        for (auto*& head : s.drawn)
            junk(head);
        for (auto*& tail : s.drawnLast)
            junk(tail);
        for (int i = 0; i < 4; ++i) {
            junk(s.emitters[i].handler);
            junk(s.particles[i].data);
            junk(s.sets[i].data);
        }
        for (int i = 0; i < 2; ++i)
            s.slots288[i].liveEmitters = 8;
        s.m474 = s.emitterCount = 0x77;
        s.m330 = 0x77;
        if (r)
            r->m214 = r->m218[0] = r->m218[1] = r->m218[2] = 0x77;
    }
    uint32_t left[4] = {};
    for (int i = 0; i < 64; ++i) {
        left[0] += s.emitterLists[i] != nullptr;
        left[1] += s.setLists[i] != nullptr;
    }
    for (size_t i = 0; i < 0x100; ++i) {
        left[2] += s.drawn[i / 4] != nullptr;
        left[3] += s.drawnLast[i / 4] != nullptr;
    }
    std::string out;
    for (uint32_t v : left)
        out += hx(v) + ",";
    for (int i = 0; i < 4; ++i)
        out += hx(s.emitters[i].handler != nullptr) + hx(s.particles[i].data != nullptr) + hx(s.sets[i].data != nullptr);
    out += "," + hx(uint32_t(s.slots288[0].liveEmitters)) + "," + hx(uint32_t(s.slots288[1].liveEmitters)) + "," + hx(uint32_t(s.m474)) + "," +
           hx(uint32_t(s.emitterCount)) + "," + hx(s.m330);
    if (r)
        out += "," + hx(r->m214) + "," + hx(r->m218[0]) + "," + hx(r->m218[1]) + "," + hx(r->m218[2]);
    return out;
}

// What a scene leaves behind: the StreetPass object's and the messages' two words each, the open menus and the interface's
// nodes, the resource root's slots and the trees.
inline uint32_t gKept[2];   // 'rzother': the address of an object whose pointer outlives it
inline std::string left(sead::TaskMgr* tm) {
    const auto word = [](uint32_t kept, const auto* p) { return hx(kept ? kept : p && !p3(p) ? 1 : p3(p)); };   // 1: what it points at is gone
    std::string out = word(gKept[0], albw::StreetPass::sInstance) + "," + hx(albw::StreetPass::sSingletonDisposer_ != nullptr) + "," +
                      word(gKept[1], albw::SystemMessage::sInstance) + "," + hx(albw::SystemMessage::sSingletonDisposer_ != nullptr);
    const auto nodes = [&](const sead::PtrArrayImpl& a) {
        out += ";" + hx(uint32_t(a.ptrNum));
        for (int32_t i = 0; i < a.ptrNum; ++i)
            out += "," + hx(p3(static_cast<const albw::UiNode*>(a.ptrs[i])));
    };
    nodes(albw::Object70B850::sInstance->m18);
    out += "," + hx(albw::Object70B850::sInstance->mA5);
    nodes(albw::Object70B800::sInstance->mE10.array);
    return out + ";" + rootState() + ";" + h_ops::trees(tm);
}

// The StreetPass service, its closes counted.
struct CloseCount final : albw::CecService {
    void start() override {}
    void restart() override {}
    uint32_t open(uint32_t, uint32_t, uint32_t*) override { return 0; }
    uint32_t deleteBox() override { return 0; }
    void close() override { ++count; }
    void finalize() override {}
    uint32_t count = 0;
};

// A change of state made up: from state a to state b, b with no enter handler (n) or one of the test's (e), a with an
// exit handler of the test's (x), a logger set (l). Each of the test's handlers notes whether it was called on the
// machine's owner, and the exit handler the state it was given.
inline std::string gNotes;
inline const void* gOwner = nullptr;
template <class Owner>
struct StandIns : Owner {
    void enter() { gNotes += static_cast<Owner*>(this) == gOwner ? ";e1" : ";e0"; }
    void exit(int32_t next) {
        gNotes += static_cast<Owner*>(this) == gOwner ? ";x1," : ";x0,";
        gNotes += std::to_string(next);
    }
};
template <class Owner>
void changeMadeUp(albw::StateMgr<Owner>& m, int8_t a, int8_t b, const std::string& how) {
    static albw::StateTimeline logger;   // never read: ours stops at a logger's change
    const auto has = [&](char c) { return how.find(c) != std::string::npos; };
    gNotes.clear();
    gOwner = m.owner;
    m.current = a;
    m.timeline = has('l') ? &logger : nullptr;
    const auto enter = has('n') || has('e') ? m.enter[b] : nullptr;
    const auto exit = has('x') ? m.exit[a] : nullptr;
    if (has('n'))
        m.enter[b] = nullptr;
    if (has('e'))
        m.enter[b] = static_cast<typename albw::StateMgr<Owner>::Func>(&StandIns<Owner>::enter);
    if (has('x'))
        m.exit[a] = static_cast<typename albw::StateMgr<Owner>::ExitFunc>(&StandIns<Owner>::exit);
    m.changeState(b);
    if (has('n') || has('e'))
        m.enter[b] = enter;
    if (has('x'))
        m.exit[a] = exit;
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& words, X x, sead::Heap* heap, sead::TaskMgr* tm,
        std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
    albw::TaskFileFormatCheck* t = h_ops::gScene;
    if (op == "rzinit")
        return true;
    sead::Heap* const before = sead::HeapMgr::getCurrentHeap();
    sead::ScopedCurrentHeapSetter during(op == "rzslot" || op == "rzexec" || op == "rzto" || op == "rzcap" || op == "rznext" || op == "rzask" ||
                                                 op == "rzfrom" || op == "rzroot"
                                             ? heap
                                             : before);
    if (op == "rzframe") {
        tm->beforeCalc();
        if (tm->pool->requests.count > 0) {
            auto* r = reinterpret_cast<sead::TaskCreateRequest*>(reinterpret_cast<char*>(tm->pool->requests.front()) -
                                                                 offsetof(sead::TaskCreateRequest, node));
            if (auto* made = dynamic_cast<albw::TaskFileFormatCheck*>(r->task))
                h_ops::gScene = made;
        }
        tm->afterCalc();
        if (h_ops::gScene)
            keepSceneHeaps();
        answer = state(tm) + ";" + hx(p3(h_ops::gScene));
        return true;
    }
    if (op == "rzbye") {   // the scene is about to go: not looked at from here on
        gGone = t;
        gGoneAt = p3(t);
        h_ops::gScene = nullptr;
        return true;
    }
    if (op == "rzleft") {
        answer = left(tm);
        heaps.push_back(sead::HeapMgr::sRootHeaps.items[0]);
        return true;
    }
    if (op == "rzdrop") {   // the window's node taken out of a list made up: startup_first.py
        static char others[0x40];
        sead::PtrArrayImpl& a = x(0) ? albw::Object70B800::sInstance->mE10.array : albw::Object70B850::sInstance->m18;
        albw::UiNode4B9A10* const node = albw::SystemMessage::sInstance->window;
        void* kept[0x40];
        const int32_t had = a.ptrNum;
        std::memcpy(kept, a.ptrs, size_t(a.ptrNumMax) * sizeof(void*));
        a.ptrNum = int32_t(x(1));
        for (uint32_t i = 0; i < x(1); ++i)
            a.ptrs[i] = words.at(2) != "-" && i == x(2) ? static_cast<void*>(node) : &others[i];
        albw::Object70B850::sInstance->mA5 = 0;
        x(0) ? albw::Object70B800::sInstance->removeNode(node) : albw::Object70B850::sInstance->remove(node);
        answer = hx(uint32_t(a.ptrNum)) + "," + hx(albw::Object70B850::sInstance->mA5);
        for (int32_t i = 0; i < a.ptrNum; ++i)
            answer += "," + (a.ptrs[i] == node ? std::string("n") : hx(uint32_t(static_cast<char*>(a.ptrs[i]) - others)));
        a.ptrNum = had;
        std::memcpy(a.ptrs, kept, size_t(a.ptrNumMax) * sizeof(void*));
        return true;
    }
    if (op == "rzother") {   // a singleton whose disposer isn't the one the game knows
        if (x(0)) {
            gKept[1] = p3(albw::SystemMessage::sInstance);
            albw::SystemMessage::sSingletonDisposer_ = nullptr;
        } else {
            gKept[0] = p3(albw::StreetPass::sInstance);
            albw::StreetPass::sSingletonDisposer_ = nullptr;
        }
        return true;
    }
    if (op == "rzwgone") {   // the window's disposer as its heap calls it, the menus' (1) or the interface's (2) object gone
        albw::UiNode4B9A10* const node = albw::SystemMessage::sInstance->window;
        if (x(0) == 1)
            albw::Object70B850::sInstance = nullptr;
        else if (x(0) == 2)
            albw::Object70B800::sInstance = nullptr;
        node->disposer.~Disposer();
        answer = left(tm);
        return true;
    }
    if (op == "rzcross") {   // the StreetPass object's own thread
        albw::CrossThread* const c = albw::StreetPass::sInstance->receiver->thread;
        const std::string& what = words.at(0);
        if (what == "start") c->start();
        else if (what == "quit") c->quit(false);
        else if (what == "wait") c->waitDone();
        else if (what == "as") c->m78 = x(1);
        else if (what == "gone") c->~CrossThread();
        const auto* const after = reinterpret_cast<const volatile albw::CrossThread*>(c);   // destroyed, its block still there
        answer = hx(uint32_t(after->m78)) + "," + hx(uint32_t(after->messageQueue.queue.count));
        return true;
    }
    if (op == "rzboxgone") {   // a message box destroyed: an open one, one asked for, the SDK's two flags
        alignas(albw::CecBox) unsigned char at[sizeof(albw::CecBox)];
        auto* const b = new (at) albw::CecBox(true);
        b->m004 = x(0) ? 0xEC300 : 0;
        b->m008 = uint8_t(x(1));
        albw::CecBox::sFlags00714933[0] = uint8_t(x(2));
        albw::CecBox::sFlags00714933[1] = uint8_t(x(3));
        CloseCount closes;
        albw::CecService* const service = &albw::cecService();
        albw::setCecService(&closes);
        b->~CecBox();
        albw::setCecService(service);
        const auto* const gone = reinterpret_cast<const volatile albw::CecBox*>(at);
        answer = hx(closes.count) + "," + hx(gone->m004) + "," + hx(gone->m008) + "," + hx(albw::CecBox::sFlags00714933[0]) + "," +
                 hx(albw::CecBox::sFlags00714933[1]);
        return true;
    }
    if (op == "rzattach") {   // the scene's slot +0x3C, under the root task first (1) or as it is (0)
        if (x(0))
            h_ops::gRoots.at(0)->treeNode.pushBackChild(&t->treeNode);
        t->attachCalc();
        answer = h_ops::node(t->node) + ";" + h_ops::trees(tm);
        return true;
    }
    if (op == "rzput") {
        const std::string& what = words.at(0);
        const uint32_t v = x(1);
        if (what == "e20") e->m20 = uint8_t(v);
        else if (what == "e21") e->m21 = uint8_t(v);
        else if (what == "e22") e->m22 = uint8_t(v);
        else if (what == "e23") e->m23 = uint8_t(v);
        else if (what == "e14") e->rootTask = v ? h_ops::gRoots.at(v - 1) : nullptr;
        else if (what == "e18") e->m18 = v ? tm : nullptr;
        else if (what == "e28") e->m28 = v ? t : nullptr;
        else if (what == "s16") albw::Singleton00712588::sInstance->m14[2] = uint8_t(v);
        else if (what == "s17") albw::Singleton00712588::sInstance->m14[3] = uint8_t(v);
        else if (what == "r10c") h_ops::gRoots.at(0)->m10C = uint8_t(v);
        else if (what == "tbc") t->mBC = int16_t(v);
        else if (what == "td0") {   // a state logger with nothing to tell (0x00352210 returns at once)
            static albw::StateTimeline quiet;
            t->state.timeline = v ? &quiet : nullptr;
        }
        else if (what == "t30") t->m30 = v;
        else if (what == "t60") t->m60 = uint8_t(v);
        else if (what == "t61") t->m61 = uint8_t(v);
        else if (what == "save") albw::SaveData::createInstance(heap);
        else if (what == "input") albw::GameInput::createInstance(heap);
        else if (what == "9c0") albw::SaveData::sInstance->m9C0 = v;
        else if (what == "hold") albw::GameInput::sInstance->wrapper(3)->base.padHold = v;
        else if (what == "i670") albw::GameInput::sInstance->m670 = uint8_t(v);
        else if (what == "room") {   // the room's kind
            albw::Object00709DF8::sInstance = &gObject;
            gObject.room.kind = int8_t(v);
        } else if (what == "o60" || what == "o61") {
            albw::Object00709DF8::sInstance = &gObject;
            gObject.m60 = gObject.m61 = 0;
            (what == "o60" ? gObject.m60 : gObject.m61) = uint8_t(v);
        } else if (what == "cec") {
            albw::CecBox::sStarted00714928 = uint8_t(v);
            albw::CecBox::sStarted0071589C = int8_t(x(2));
        } else {
            std::fprintf(stderr, "first_ops: nothing called %s\n", what.c_str());
            std::exit(2);
        }
        return true;
    }
    if (op == "rzslot") {   // the scene's slot at vtable offset s
        switch (x(0)) {
        case 0x28: t->prepare(); break;
        case 0x30: t->enter(); break;
        case 0x34: t->exit(); break;
        case 0x58: t->slot58(); break;
        case 0x5C: t->prepareScene(); break;
        case 0x60: t->enterScene(); break;
        case 0x64: t->calcScene(); break;
        case 0x68: t->exitScene(); break;
        default: std::fprintf(stderr, "first_ops: no slot %x\n", x(0)); std::exit(2);
        }
        answer = state(tm);
        return true;
    }
    if (op == "rzexec") {
        (t->*t->state.execute[x(0)])();
        answer = state(tm);
        return true;
    }
    if (op == "rzto") {   // 'rzto b', or 'rzto a b how': a change made up
        if (words.size() > 1) {
            changeMadeUp(t->state, int8_t(x(0)), int8_t(x(1)), words.size() > 2 ? words[2] : "");
            answer = state(tm) + gNotes;
        } else {
            t->state.changeState(int8_t(x(0)));
            answer = state(tm);
        }
        return true;
    }
    if (op == "rzcap") {   // the screen capture's change made up ('rgui'), 0x0065EDC8
        albw::ScreenCapture& c = *albw::Object70B800::sInstance->capture->capture;
        changeMadeUp(c.state, int8_t(x(0)), int8_t(x(1)), words.size() > 2 ? words[2] : "");
        answer = hx(c.state.count) + "," + hx(uint8_t(c.state.current)) + "," + hx(uint8_t(c.state.previous)) + gNotes;
        return true;
    }
    if (op == "rzstate") {
        answer = state(tm);
        return true;
    }
    if (op == "rznext") {
        e->requestNextScene();
        answer = state(tm);
        return true;
    }
    if (op == "rzask") {
        const bool asked = e->requestScene(classId(x(0), words.at(1)), int32_t(x(2)));
        answer = hx(asked) + ";" + state(tm);
        return true;
    }
    if (op == "rzfrom") {   // 0x0049D884 with fader i of the set (none when 0) and the scene (none when 0)
        albw::RunArg arg(2, kScenes[0].factory);
        arg.fader = x(0) ? static_cast<sead::Task*>(albw::FaderSet::sInstance->tasks[x(0) - 1]) : nullptr;
        arg.from = x(1) ? t : nullptr;
        const bool asked = tm->requestTaskFrom(arg);
        answer = hx(asked) + ";" + hx(tm->nullFader->m1E9) + "," + hx(p3(tm->nullFader->m70)) + ";" + state(tm);
        return true;
    }
    if (op == "rzsame") {
        answer = hx(classId(x(0), words.at(1)).isEqual(classId(x(2), words.at(3))));
        return true;
    }
    if (op == "rzone") {   // a class against itself: the same text, by its pointer
        const sead::TaskClassId id = classId(x(0), words.at(1));
        answer = hx(id.isEqual(id));
        return true;
    }
    if (op == "rzkind") {   // the class of the scene, or of task i of 'fk', changed
        const sead::TaskClassId id = classId(x(0), words.at(1));
        sead::TaskBase* const of = words.size() > 2 ? static_cast<sead::TaskBase*>(fade_ops::gMade.at(x(2))) : t;
        of->m64 = id.kind;
        of->factory = id.factory;
        return true;
    }
    if (op == "rzfind") {
        answer = hx(p3(tm->findTask(classId(x(0), words.at(1)))));
        return true;
    }
    if (op == "rzself") {   // by the class of task i of 'fk' itself: the same words
        const sead::TaskBase* of = fade_ops::gMade.at(x(0));
        sead::TaskClassId id;
        id.kind = uint8_t(of->m64);
        id.factory = of->factory;
        answer = hx(p3(tm->findTask(id)));
        return true;
    }
    if (op == "rzeff") {
        answer = effects(words.empty() ? nullptr : &words);
        return true;
    }
    if (op == "rzown") {   // 0x0049F734
        t->adjustOwnHeap();
        answer = hx(t->made.heapAdjusted[0]);
        heaps.push_back(heap);
        return true;
    }
    if (op == "rzroot") {
        albw::ResourceRoot& r = *albw::ResourceRoot::sInstance;
        const std::string& what = words.at(0);
        if (what == "o") r.openSlots(int32_t(x(1)));
        else if (what == "c") {
            if (x(1) == 7) {
                gSceneHeaps[3] = r.slots[0].heap;
                gSceneHeapAt[3] = r.slots[0].heap->objectAddress3ds;
            }
            r.closeSlots(int32_t(x(1)));
        }
        else if (what == "x") r.closeScene();
        else if (what == "s") {
            r.openScene();
            const albw::ResourceSlot* made[3] = {&r.m1628, &r.m1950, &r.m1C78};
            for (int i = 0; i < 3; ++i) {
                gSceneHeaps[i] = made[i]->heap;
                gSceneHeapAt[i] = made[i]->heap ? made[i]->heap->objectAddress3ds : 0;
            }
        }
        else if (what == "a") {   // something in slot n's array, sub heap and archive heap, to be forgotten
            albw::ResourceSlot& s = r.slots[x(1)];
            s.resources.ptrNum = 3;
            s.subHeap = s.archiveHeap = s.heap;
        } else if (what == "v") {   // n bytes of VRAM taken from the current region of bank m
            albw::GxAllocator* g = albw::GxAllocator::sInstance;
            (x(1) ? g->currentB : g->currentA)->cursor += x(2);
        } else if (what == "p") r.vramSlots->push(int32_t(x(1)));
        else if (what == "q") r.vramSlots->pop(int32_t(x(1)));
        answer = rootState();
        if ((what != "c" || x(1) != 7) && r.slots[0].heap)
            heaps.push_back(r.slots[0].heap);
        return true;
    }
    if (op == "rzstreet") {
        const bool had = albw::StreetPass::sInstance != nullptr;
        BlockImage image;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            answer = hx(p3(albw::StreetPass::createInstance(nullptr)));
        }
        if (albw::StreetPass::sInstance && !had)
            streetPass(image, *albw::StreetPass::sInstance);
        e_image::words<albw::StreetPass>(image, 0x00709EC0);
        blocks = h_ops::print(image);
        heaps.push_back(heap);
        return true;
    }
    if (op == "rzwin") {   // the messages' window as the scene makes it, or with a kind that kind's by its constructor
        BlockImage image;
        sead::ScopedCurrentHeapSetter current(heap);
        if (words.empty()) {
            const bool first = !albw::SystemMessage::sInstance;
            answer = hx(p3(albw::SystemMessage::createInstance(nullptr)));
            albw::SystemMessage::sInstance->makeWindow();
            gWindow = albw::SystemMessage::sInstance->window;
            answer += "," + hx(p3(gWindow));
            if (first)
                message_window_image::systemMessage(image, *albw::SystemMessage::sInstance);
            else
                message_window_image::systemWindow(image, *albw::SystemMessage::sInstance->window);
            e_image::words<albw::SystemMessage>(image, 0x00714248);
        } else {
            void* const block = sead::allocFromCurrentHeap(0x154, sizeof(albw::MessageWindow));
            gWindow = new (block) albw::MessageWindow(x(0), sead::Heap::address3ds(block));
            answer = hx(p3(gWindow));
            message_window_image::window(image, *gWindow, 0x006F4138, 0x006F41E4);
        }
        blocks = h_ops::print(image);
        heaps.push_back(heap);
        return true;
    }
    if (op == "rzwex" || op == "rzwto") {
        auto run = [&](auto& m, auto* owner) {
            const uint32_t k = x(1), i = x(2);
            if (op == "rzwto") {
                static albw::StateTimeline* const logger = reinterpret_cast<albw::StateTimeline*>(&m);   // never called
                const bool bare = words.size() > 3 && words[3] == "n";
                m.current = int8_t(k);
                m.timeline = words.size() > 3 && words[3] == "l" ? logger : nullptr;
                const auto enter = m.enter[bare ? i : 0];
                if (bare)
                    m.enter[i] = nullptr;
                m.changeState(int8_t(i));
                m.enter[bare ? i : 0] = enter;
            } else if (k == 2) {
                (owner->*m.exit[i])(0);
            } else {
                (owner->*(k ? m.execute : m.enter)[i])();
            }
            answer = hx(m.count) + "," + hx(uint8_t(m.current)) + "," + hx(uint8_t(m.previous));
        };
        sead::ScopedCurrentHeapSetter current(heap);
        if (words[0] == "w")
            run(gWindow->state, gWindow);
        else if (words[0] == "B")
            run(gWindow->baseState, static_cast<albw::MessageWindowBase*>(gWindow));
        else
            run(gWindow->buttons[0]->state, gWindow->buttons[0]);
        return true;
    }
    if (op == "rzwslot") {
        albw::UiNode* const n = words[0] == "B" ? static_cast<albw::UiNode*>(gBase)
                                : words[0] == "w" ? static_cast<albw::UiNode*>(gWindow)
                                : words[0] == "i" ? static_cast<albw::UiNode*>(gWindow->icon) : gWindow->buttons[0];
        sead::ScopedCurrentHeapSetter current(heap);
        switch (x(1)) {
        case 0x14: n->startIn(); break;
        case 0x24: n->startShown(); break;
        case 0x28: n->shown(); break;
        case 0x2C: n->startOut(); break;
        case 0x30: n->outEnded(); break;
        case 0x34: n->hide(); break;
        default: std::fprintf(stderr, "rzwslot: no slot %x\n", x(1)); std::exit(2);
        }
        return true;
    }
    if (op == "rzwstep") {
        albw::MessageButton& b = *gWindow->buttons[0];
        static albw::StateTimeline log;
        static albw::StateLogA logA;
        static albw::StateLogB logB;
        static albw::StateLogLine lines[4];
        for (albw::StateLogLine& line : lines)
            line.frame = 0;
        logA.lines = lines;
        logB.lines = lines + 2;
        b.state.current = int8_t(x(0));
        b.state.count = x(1);
        auto& handler = b.state.execute[x(0)];
        const auto own = handler;
        switch (x(2)) {
        case 0: handler = nullptr; break;
        case 2: handler = &albw::MessageButton::startOut; break;   // virtual members, by their slots
        case 3: handler = &albw::MessageButton::hide; break;
        }
        const bool logged = words.size() > 3;
        if (logged) {
            log.m20 = x(3) ? &logA : nullptr;
            log.m24 = x(4) ? &logB : nullptr;
            log.m3B = uint8_t(x(5));
            log.m3C = uint8_t(x(6));
        }
        b.state.timeline = logged ? &log : nullptr;
        {
            sead::ScopedCurrentHeapSetter current(heap);
            static_cast<albw::UiNode&>(b).shown();
        }
        handler = own;
        b.state.timeline = nullptr;
        answer = hx(b.state.count) + "," + hx(uint8_t(b.state.current)) + "," + hx(uint8_t(b.state.previous));
        for (const albw::StateLogLine& line : lines)
            answer += "," + hx(uint32_t(line.frame));
        return true;
    }
    if (op == "rzwhold") {
        albw::LayoutHolder& h = *gWindow->m1C;
        for (uint32_t i = 0; i < h.animCount; ++i)
            h.anims[i].frame = h.anims[i].anim->frame = float(i + 1);
        albw::LayoutPlay p;
        p.index = words[0] == "-" ? int16_t(0) : int16_t(x(0));
        p.layout = words[0] == "-" ? nullptr : &h;
        p.holdAtStart();
        answer.clear();
        for (uint32_t i = 0; i < h.animCount; ++i)
            answer += (i ? "," : "") + hx(albw_f32_bits(h.anims[i].frame)) + ":" + hx(albw_f32_bits(h.anims[i].anim->frame));
        return true;
    }
    if (op == "rzwchild") {
        sead::ScopedCurrentHeapSetter current(heap);
        albw::MessageWindowBase* const w = words[2] == "B" ? gBase : gWindow;
        const uint32_t longer = words.size() > 3 ? x(3) : 0;
        char* const text = longer ? const_cast<char*>(w->icon->m1C->layout->name.text(0, 0)) : nullptr;
        const std::string kept = longer ? std::string(text, longer + 1) : std::string();
        if (longer) {
            std::memset(text, 'L', longer);
            text[longer] = 0;
        }
        void* const block = sead::allocFromCurrentHeap(albw::MessageNextIcon::k3dsSize, sizeof(albw::MessageNextIcon));
        auto* const icon = new (block) albw::MessageNextIcon(
            words[2] == "b" ? gWindow->buttons[0]->m1C : w->m1C, sead::SafeString(words[1].c_str()));
        if (longer)
            std::memcpy(text, kept.data(), kept.size());
        if (words[0] == "-")
            icon->input = nullptr;
        else
            icon->input->level = int8_t(x(0));
        w->addChild(icon);
        answer = hx(p3(icon)) + ";" + icon->m1C->name.cstr() + ";" + hx(uint32_t(w->m48.count)) + ",";
        for (sead::ListNode* l = w->m48.front(); l != w->m48.end(); l = l->next) {
            const albw::UiNode* const n = static_cast<albw::UiNodeLink*>(l)->owner;
            answer += (l == w->m48.front() ? "" : ",") + hx(p3(n)) + ":" + hx(n->m0F);
        }
        answer += ";" + hx(uint32_t(w->m58.count)) + ",";
        for (sead::ListNode* l = w->m58.front(); l != w->m58.end(); l = l->next) {
            const albw::UiInput* const n = static_cast<sead::TListNode<albw::UiInput>*>(l)->data;
            answer += (l == w->m58.front() ? "" : ",") + hx(p3(n)) + ":" + hx(uint8_t(n->level));
        }
        return true;
    }
    if (op == "rzwbase") {
        BlockImage image;
        sead::ScopedCurrentHeapSetter current(heap);
        void* const block = sead::allocFromCurrentHeap(0xE4, sizeof(albw::MessageWindowBase));
        const std::string name = words.empty() ? "Cm_MessageWindowSystemT" : words[0] == "#" ? std::string(x(1), 'L') : words[0];
        gStopText = reinterpret_cast<albw::MessageWindowBase*>(block)->layoutName.buffer;
        auto* const w = new (block) albw::MessageWindowBase(sead::SafeString(name.c_str()), sead::SafeString("T_3lines_00"),
                                                            sead::SafeString(""), sead::Heap::address3ds(block));
        gStopText = nullptr;
        answer = hx(p3(w));
        gBase = w;
        message_window_image::windowBase(image, *w, 0x006F1758, 0x006F1804);
        blocks = h_ops::print(image);
        return true;
    }
    if (op == "rzwinput") {
        sead::ScopedCurrentHeapSetter current(heap);
        albw::LayoutHolder* const h = x(0) == 3 ? gWindow->m1C : gWindow->buttons[0]->m1C;
        auto* const i = new (sead::allocFromCurrentHeap(albw::UiInput::k3dsSize, sizeof(albw::UiInput))) albw::UiInput;
        nw::lyt::Pane* const root = h->layout->rootPane;
        const auto children = root->childCount;
        if (x(0) == 1)
            h->layout->rootPane = nullptr;
        if (x(0) == 3)
            root->childCount = 0;
        for (uint32_t k = 0; k < (x(0) == 2 ? 2u : 1u); ++k)
            i->setUp(gWindow, x(0) ? h : nullptr);
        h->layout->rootPane = root;
        root->childCount = children;
        answer = hx(p3(i->node)) + "," + hx(p3(i->pane)) + "," + hx(i->flags);
        return true;
    }
    if (op == "rzwpart") {
        albw::LayoutHolder& h = *gWindow->icon->m1C;
        const auto before = h.flags;
        h.flags = 0xFF;
        nw::lyt::ResPtr& name = h.layout->name;
        const nw::lyt::ResPtr kept = name;
        const std::string text(words.empty() ? 0 : x(0), 'L');
        nw::lyt::ArcExtractor longer;
        longer.archive = reinterpret_cast<const uint8_t*>(text.c_str());
        longer.archiveSize = uint32_t(text.size() + 1);
        if (!text.empty())
            name = nw::lyt::ResPtr(&longer, 0);
        h.attach(gWindow->m1C, sead::SafeString("L_ArrowIcon_00"));
        name = kept;
        answer = h.name.cstr() + std::string(",") + hx(uint8_t(h.flags));
        h.flags = before;
        nw::lyt::Pane* const pane = gWindow->m1C->findPane(sead::SafeString("N_Window_00"));
        nw::lyt::Pane* const above = pane->parent;
        above->removeChild(pane);
        answer += "," + hx(p3(pane->parent)) + "," + hx(uint32_t(above->childCount));
        above->appendChild(pane);
        return true;
    }
    if (op == "rzwtext") {
        BlockImage image;
        sead::ScopedCurrentHeapSetter current(heap);
        void* const block = sead::allocFromCurrentHeap(albw::MessageText::k3dsSize, sizeof(albw::MessageText));
        auto* const t = new (block) albw::MessageText(uint16_t(x(0)), nullptr, uint8_t(x(1)));
        answer = hx(p3(t));
        message_window_image::messageText(image, *t);
        blocks = h_ops::print(image);
        return true;
    }
    if (op == "rzplace") {   // 0x00487AFC on the last 'rzwin'
        gWindow->placeText(uint8_t(x(0)));
        answer = windowPane();
        return true;
    }
    if (op == "rztext") {   // a default Shadow Link's name (0) or comment (1) set to the text of the units given
        std::u16string text;
        for (size_t i = 1; i < words.size(); ++i)
            text.append(x(i) >> 16 ? x(i) >> 16 : 1, char16_t(x(i)));
        albw::DefaultShadowLink s;
        std::memset(static_cast<void*>(&s), 0x5A, sizeof s);
        x(0) ? s.setComment(text.c_str()) : s.setName(text.c_str());
        const auto* b = reinterpret_cast<const uint8_t*>(&s);
        answer.clear();
        for (size_t i = 0; i < sizeof s; ++i)
            answer += hx(b[i]) + ",";
        return true;
    }
    if (op == "rzbox") {   // the SDK's message box made (0x003D0ECC), 0 at once, 1 deferred
        const albw::CecBox b(x(0) != 0);
        answer = boxState(b);
        return true;
    }
    if (op == "rzrel") {   // 0x0019AA9C
        albw::GameInput* g = albw::GameInput::sInstance;
        const sead::Controller* c = g->wrapper(int32_t(x(0)))->controller;
        g->wrapper(2)->base.padHold = 0xFFF;
        g->release(int32_t(x(0)), int32_t(x(1)));
        answer.clear();
        for (int32_t i = 0; i < 4; ++i)
            answer += hx(uint32_t(g->released[i])) + "," + hx(g->wrapper(i)->controller != nullptr) + "," +
                      hx(g->wrapper(i)->base.padHold) + ";";
        answer += hx(c ? uint32_t(c->wrappers.count) : 0);
        return true;
    }
    return false;
}

}  // namespace first_ops
}  // namespace objtest

#endif
