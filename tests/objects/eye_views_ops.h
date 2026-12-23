// Our side of startup_eye_views.py's ops: the pictures drawn beforehand, made, drawn and let go.
#ifndef ALBW_TESTS_OBJECTS_EYE_VIEWS_OPS_H
#define ALBW_TESTS_OBJECTS_EYE_VIEWS_OPS_H

#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "cull_ops.h"
#include "frame_draw_ops.h"
#include "game/app/resource_root.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2c3034.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_scene.h"
#include "render_image.h"

namespace objtest {
namespace eye_views_ops {

using namespace albw::display;
using h_ops::hx;
using W = BlockImage::Writer;

// 0 and 1 are the render singleton's, which are eyes' views; the test's own from 2 on.
inline FollowingView* gMade[8] = {};
inline FollowingView* view(uint32_t i) { return i < 2 && RenderSingleton::sInstance ? RenderSingleton::sInstance->eyeViews[i] : gMade[i]; }
inline bool isEye(const FollowingView* v) { return dynamic_cast<const EyeView*>(v) != nullptr; }

struct FakeInstance {   // of an instance only its world pair and its flags are read
    alignas(ModelInstance) uint8_t bytes[sizeof(ModelInstance)] = {};
    ModelInstance& it() { return *reinterpret_cast<ModelInstance*>(bytes); }
    WorldPair pair;
    sead::TListNode<ModelInstance> node{nullptr};
};
inline FakeInstance gInstances[8];
struct Again {
    sead::TListNode<FollowingView> node{nullptr};
};
inline Again gAgain[4];

inline sead::Heap* rootHeap() { return sead::HeapMgr::sRootHeaps.items[0]; }

// `of` is the setup a copy was made of, which its pointers to itself may still point to; at `ofAt` on the 3DS.
inline void setupAt(W w, const sead::ScreenSetup& s, const sead::ScreenSetup& of, uint32_t ofAt, bool padded) {
    const auto at = [&](const sead::ScreenSetup* p) { return p == &s ? w.address() : p == &of ? ofAt : 1; };
    w.u32(0x00, s.m00);
    w.u8(0x04, s.m04);
    w.u8(0x05, s.m05);
    if (padded)   // the target's is a copy, padding and all
        for (const uint32_t off : {0x06, 0x07, 0x29, 0x2A, 0x2B, 0x39, 0x3A, 0x3B})
            w.u8(off, 0);
    w.u32(0x08, uint32_t(s.m08));
    w.u32(0x0C, uint32_t(s.m0C));
    for (uint32_t i = 0; i < 4; ++i)
        w.f32(0x10 + 4 * i, (&s.m10)[i]);
    w.u32(0x20, at(s.m20));
    w.u32(0x24, s.m24);
    w.u8(0x28, s.m28);
    w.u32(0x2C, uint32_t(s.m2C));
    w.u32(0x30, uint32_t(s.m30));
    w.f32(0x34, s.m34);
    w.u8(0x38, s.m38);
    w.u32(0x3C, at(s.m3C));
    w.u32(0x40, uint32_t(s.m40));
    w.u32(0x44, uint32_t(s.m44));
}

inline void wordsAt(BlockImage& img, W w, uint32_t off, const FollowingView::Words& made) {
    w.u32(off, made.count);
    w.u32(off + 4, made.most);
    w.ptr(off + 8, made.words);
    if (!made.words)
        return;
    const W block = img.block(made.words);
    for (uint32_t i = 0; i < made.count; ++i)
        block.u32(4 * i, made.words[i]);
}

inline void image(BlockImage& img, const FollowingView& v) {
    const W w = img.block(&v);
    sound_image::disposer(w, isEye(&v) ? 0x006EAA48 : 0x006DE858, v);
    w.ptr(0x10, v.node.prev, 1);
    w.ptr(0x14, v.node.next, 1);
    w.ptr(0x18, &v);
    w.ptr(0x1C, v.node.list);
    img.name(static_cast<const sead::ListNode*>(&v.node), w.address() + 0x10, 1);
    wordsAt(img, w, 0x20, v.texture);
    wordsAt(img, w, 0x2C, v.screen);
    w.ptr(0x38, v.target);
    setupAt(w.sub(0x3C), v.setup, v.setup, 0, false);
    if (v.target) {   // set up: the constructor leaves its size
        w.u32(0x84, v.pictureBytes);
        const W t = img.block(v.target);
        t.u32(0, 0x006F5880);
        t.f32(4, v.target->m04);
        t.f32(8, v.target->m08);
        for (uint32_t i = 0; i < 4; ++i)
            t.f32(0xC + 4 * i, v.target->rect[i]);
        setupAt(t.sub(0x1C), v.target->setup, v.setup, w.address() + 0x3C, true);
        for (uint32_t i = 0; i < 16; ++i)
            w.f32(0x124 + 4 * i, v.projection[i]);
    }
    for (uint32_t i = 0; i < 4; ++i)
        w.f32(0x88 + 4 * i, v.m88[i]);
    w.ptr(0x98, v.viewport);
    if (v.viewport)
        render_image::viewport(img, static_cast<const RenderViewport&>(*v.viewport));
    for (uint32_t i = 0; i < 12; ++i)
        w.f32(0x9C + 4 * i, v.inverse[i]);
    render_image::camera(w.sub(0xCC), 0x006F5108, v.camera);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0x100 + 4 * i, v.camera.eye[i]);
        w.f32(0x10C + 4 * i, v.camera.target[i]);
        w.f32(0x118 + 4 * i, v.camera.up[i]);
        w.f32(0x16C + 4 * i, v.offset[i]);
    }
    w.f32(0x164, v.m164);
    w.u32(0x168, v.turn);
    w.u32(0x178, uint32_t(v.m178.ptrNum));
    w.u32(0x17C, uint32_t(v.m178.ptrNumMax));
    w.ptr(0x180, v.m178.ptrs);
    if (v.m178.ptrs)
        img.block(v.m178.ptrs);
    w.ptr(0x184, v.instance);
    w.u32(0x188, v.flags);
    if (isEye(&v)) {
        const EyeView& e = static_cast<const EyeView&>(v);
        w.u8(0x18C, e.leftEye);
        w.u8(0x18D, e.under);
        w.u8(0x18E, e.toDraw);
    }
}

inline std::string allViews() {
    BlockImage img;
    const Holder2C3034* const h = Holder2C3034::sInstance;
    if (h) {
        img.name(&h->list, sead::Heap::address3ds(h) + 0x10);
        img.name(static_cast<const sead::ListNode*>(&h->list.startEnd), sead::Heap::address3ds(h) + 0x10, 1);
    }
    for (uint32_t i = 0; i < 4; ++i)
        img.name(static_cast<const sead::ListNode*>(&gAgain[i].node), 0x2C841D00 + 0x10 * i, 1);
    for (uint32_t i = 0; i < 8; ++i)
        if (view(i))
            image(img, *view(i));
    std::ostringstream out;
    img.print(out);
    return out.str();
}

// The holder's list, the instances' flags, and where the heap for the views is.
inline std::string state() {
    std::string out = "[";
    if (const Holder2C3034* const h = Holder2C3034::sInstance) {
        for (const sead::ListNode* n = h->list.front(); n != h->list.end(); n = n->next) {
            const FollowingView* const v = static_cast<const sead::TListNode<FollowingView>*>(n)->data;
            for (uint32_t i = 0; i < 8; ++i)
                if (v == view(i))
                    out += hx(i) + (n == &v->node ? "" : "r");
        }
        out += "]" + hx(uint32_t(h->list.count));
    }
    for (FakeInstance& f : gInstances)
        out += "," + hx(f.it().flags);
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    return out + ";" + (rs ? hx(rs->eyeHeap ? rs->eyeHeap->objectAddress3ds : 0) : "-");
}

inline void put(const std::string& what, const std::vector<uint32_t>& v) {
    if (what == "node") {
        albw::UiNode& node = *albw::Object70B800::sInstance->capture;
        (v.at(0) == 0xD ? node.state : node.next) = int8_t(v.at(1));
    } else if (what == "list") {
        sead::ListImpl& list = RenderSingleton::sInstance->list50;
        list.startEnd.prev = list.startEnd.next = &list.startEnd;
        list.count = 0;
    } else if (what == "nonode") albw::Object70B800::sInstance->capture = nullptr;
    else if (what == "ui") albw::Object70B800::sInstance = nullptr;
    else if (what == "nocap") sead::TaskRender::sInstance->captureFader = nullptr;
    else if (what == "gx") albw::GxAllocator::sInstance = nullptr;
    else if (what == "root") albw::ResourceRoot::sInstance = nullptr;
    else if (what == "actors") albw::Object00706E20::sInstance = nullptr;
    else if (what == "vram") {
        albw::GxAllocator& gx = *albw::GxAllocator::sInstance;
        for (albw::VramRegion* const r : {v.at(0) & 1 ? gx.currentA : nullptr, v[0] & 2 ? gx.currentB : nullptr})
            if (r)
                r->cursor = r->base + r->size - v.at(1);
    } else {
        std::abort();
    }
}

template <class Screens>
bool op(const std::string& line, albw::AppFramework& fw, const Screens& screens, std::string& out, std::string& blocks,
        std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(line);
    std::string kind, what;
    in >> kind;
    if (kind.compare(0, 2, "ey") != 0)
        return false;
    if (kind == "eyput")
        in >> what;
    std::vector<uint32_t> v;
    for (std::string w; in >> w;)
        v.push_back(uint32_t(std::strtoul(w.c_str(), nullptr, 16)));
    static RenderSingleton* const rs = RenderSingleton::sInstance;   // still there when its pointer is taken away
    out = "-";
    if (kind == "eymake") {
        for (FollowingView*& made : gMade)
            made = nullptr;
        out = hx(rs->makeEyeViews());
    } else if (kind == "eydrop") {
        rs->dropEyeViews();
    } else if (kind == "eyput") {
        put(what, v);
    } else if (kind == "eyheap") {
        static sead::Heap* const room = sead::TaskRender::sInstance->captureFader;
        sead::Heap* const made = sead::ExpHeap::create(v.at(1), "TestHeap", room, 1, false);
        if (v[0] == 0)
            sead::TaskRender::sInstance->captureFader = made;
        else if (v[0] == 1)
            sead::HeapMgr::setCurrentHeap_(v[1] ? made : nullptr);
        else
            albw::ResourceRoot::sInstance->currentHeap = v[1] ? made : nullptr;
        out = hx(made ? made->objectAddress3ds : 0);
    } else if (kind == "eyactors") {
        cull_ops::World& w = cull_ops::world();
        w.object.begin = w.places;
        w.object.end = w.places + 8;
        w.object.slotCount = 8;
        albw::Object00706E20::sInstance = &w.object;
    } else if (kind == "eyactor") {
        cull_ops::World& w = cull_ops::world();
        w.actors[v.at(0)].m2CC = v[0] << 22 | 1;
        w.actors[v[0]].m2D7 = uint8_t(v.at(2));
        w.infos[v[0]].id = v.at(1);
        w.actors[v[0]].profile = &w.infos[v[0]];
        w.places[v[0]] = &w.actors[v[0]];
    } else if (kind == "eyinst") {
        FakeInstance& f = gInstances[v.at(0)];
        f.pair.m04 = v.at(2);
        f.it().world = v.at(1) == 2 ? &f.pair : nullptr;
        f.it().flags = v.at(3);
        f.node.data = v[1] ? &f.it() : nullptr;
        rs->list50.pushBack(&f.node);
    } else if (kind == "eynew") {
        FollowingView*& made = gMade[v.at(0)];
        void* const block = sead::allocFromCurrentHeap(EyeView::k3dsSize, sizeof(EyeView));
        if (!v.at(1)) {
            made = new (block) FollowingView(sead::Heap::address3ds(block));
        } else {
            made = new (block) EyeView(sead::Heap::address3ds(block));
        }
    } else if (kind == "eyset") {
        FollowingView::setUp(v.at(0) == 0xFF ? nullptr : view(v[0]), int32_t(v.at(1)), int32_t(v.at(2)), int32_t(v.at(3)), v.at(4) != 0,
                             v.at(5) ? sead::TaskRender::sInstance->captureFader : nullptr, v.at(6));
    } else if (kind == "eypoke") {
        FollowingView& it = *view(v.at(0));
        EyeView& eye = static_cast<EyeView&>(it);
        switch (v.at(1)) {
        case 0x18C: eye.leftEye = uint8_t(v.at(2)); break;
        case 0x18D: eye.under = uint8_t(v.at(2)); break;
        case 0x18E: eye.toDraw = uint8_t(v.at(2)); break;
        case 0x188: it.flags = v.at(2); break;
        case 0x98: it.viewport = nullptr; break;
        case 0x18: const_cast<RenderViewport&>(static_cast<const RenderViewport&>(*it.viewport)).commands = nullptr; break;
        case 0x3C: it.setup.m00 = 0; it.picture = nullptr; break;
        default: std::abort();
        }
    } else if (kind == "eyadd") {
        Holder2C3034::add(Holder2C3034::sInstance, v.at(0) == 0xFF ? nullptr : view(v[0]));
    } else if (kind == "eyremove") {
        Holder2C3034::remove(Holder2C3034::sInstance, v.at(0) == 0xFF ? nullptr : view(v[0]));
    } else if (kind == "eyagain") {
        gAgain[v.at(0)].node.data = view(v.at(1));
        Holder2C3034::sInstance->list.pushBack(&gAgain[v[0]].node);
    } else if (kind == "eyrepeats") {
        sead::ListImpl& list = Holder2C3034::sInstance->list;
        list.count = int32_t(v.at(0));
        if (v.at(1))
            (v[1] == 1 ? gAgain[0].node.prev : gAgain[0].node.next) = nullptr;
        Holder2C3034::dropRepeats(list);
    } else if (kind == "eyclear") {
        FollowingView& it = *view(v.at(0));
        const std::string before = it.picture ? std::string(reinterpret_cast<char*>(it.picture), it.pictureBytes) : "";
        it.clear(v.at(1) != 0);
        out = frame_draw_ops::answer(fw, screens);
        if (it.picture) {
            const std::string after(reinterpret_cast<char*>(it.picture), it.pictureBytes);
            out += after == std::string(it.pictureBytes, char(0xFF)) ? ";full" : after == before ? ";as it was" : ";other";
        }
    } else if (kind == "eydraw") {
        GpuMemoryObject& g = *rs->gpuMemory[v.at(1)];
        CursorCheck told(g.cursor, kMarks);
        view(v.at(0))->draw(g.cursor);
        out = frame_draw_ops::kept(g, fw, screens);
        told.finish(out);
    } else if (kind == "eystep") {
        view(v.at(0))->step();
    } else if (kind != "eylook") {
        std::abort();
    }
    out += ";" + state();
    blocks = allViews();
    heaps.push_back(rootHeap());
    return true;
}

}  // namespace eye_views_ops
}  // namespace objtest

#endif
