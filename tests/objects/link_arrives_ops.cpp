// Our side of link_arrives_read.py's operation, run from startup_cli.cpp.
#include "link_arrives_ops.h"

#include <cstdlib>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "course_ops.h"
#include "game/app/resource_root.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/link_models.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "game/sead/heap.h"
#include "link_body_ops.h"
#include "link_made_ops.h"
#include "made_player.h"

namespace objtest {

namespace {

using namespace albw::player;
using namespace albw::display;
using albw::Object00709DF8;
using albw::Object00711010;
using albw::ResourceRoot;
using cull_ops::words;
using h_ops::hx;

Player& him() { return *linkMade(); }
FlatLink* flat() { return him().m604 ? him().m604->m28 : nullptr; }

std::string viewText(const FollowingView& v, uint32_t (*name)(const ModelInstance*)) {
    std::string out = hx(uint32_t(v.m178.ptrNum));
    for (int32_t i = 0; i < v.m178.ptrNum; ++i)
        out += "," + hx(name(static_cast<const ModelInstance*>(v.m178.ptrs[i])));
    return out + ":" + hx(name(v.instance));
}

std::string addressWord(const ModelInstance2* painting) {
    if (!painting || !painting->texAddress.file)
        return "0";
    const BchWordAt& w = painting->texAddress;
    return hx(w.file->sections[w.at.section].address3ds + w.at.offset) + ":" + hx(bchWordAsRead(*w.file, w.at, 0));
}

void state(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    const Player& p = him();
    std::vector<std::string> lines;
    if (p.model)
        lines = {animatorText(p.model->upper.animator), animatorText(p.model->lower.animator)};
    if (const FlatLink* const f = flat()) {
        for (const FlatLink::Body& b : f->bodies) {
            lines.push_back(b.instance ? instanceText(*p.model, b.instance) + "," + hx(uint32_t(int32_t(b.instance->m15C))) : "-");
            for (const ModelAnimator* const a : b.animators)
                lines.push_back(b.instance ? animatorText(a) : "-");
        }
        lines.push_back(addressWord(f->painting));
        if (f->picture)
            lines.push_back(viewText(*f->picture, instance3) + "/" + words(f->picture->m88, 4));
    }
    const Object00711010* const links = Object00711010::sInstance;
    lines.push_back(links && links->models ? hx(uint8_t(links->models->m430)) : "-");
    lines.push_back(hx(sead::Heap::address3dsOf(sead::HeapMgr::getCurrentHeap())));
    answer.clear();
    for (const std::string& line : lines)
        answer += (&line == &lines[0] ? "" : ";") + line;
    linkMadeState(blocks, heaps);
    if (const ResourceRoot* const r = ResourceRoot::sInstance)
        for (const sead::Heap* h : {r->m1950.heap, r->m1C78.heap})
            if (h)
                heaps.push_back(h);
}

void gone(const std::string& what, uint32_t i) {
    Player& p = him();
    if (what == "links")
        Object00711010::sInstance = nullptr;
    else if (what == "models")
        Object00711010::sInstance->models = nullptr;
    else if (what == "world")
        Object00709DF8::sInstance = nullptr;
    else if (what == "root")
        ResourceRoot::sInstance = nullptr;
    else if (what == "m604")
        p.m604 = nullptr;
    else if (what == "flat")
        p.m604->m28 = nullptr;
    else if (what == "picture")
        p.m604->picture = nullptr;
    else if (what == "shown")
        flat()->picture = nullptr;
    else if (what == "painting")
        flat()->painting = nullptr;
    else if (what == "bow")
        flat()->bow = nullptr;
    else if (what == "address")
        flat()->painting->texAddress = {};
    else if (what == "model")
        p.model = nullptr;
    else if (what == "animator")
        p.model->upper.animator = nullptr;
    else if (what == "machine")
        p.m614 = nullptr;
    else if (what == "slot")
        p.m630[i] = nullptr;
    else
        std::abort();
}

// A view of the test's, in no heap, whose instances are numbers.
void onView(FollowingView* view, const std::string& what) {
    const auto* const of = what.size() > 1 ? reinterpret_cast<const ModelInstance*>(uintptr_t(std::stoul(what.substr(1), nullptr, 16))) : nullptr;
    if (what == "c")
        FollowingView::clearInstances(view);
    else if (what[0] == '-')
        FollowingView::dropInstance(view, of);
    else
        FollowingView::addInstance(view, of, what[0] == '*');
}

}  // namespace

bool linkArrivesOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lar")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    const auto world = [] { return &Object00709DF8::sInstance->room; };
    if (verb == "view") {
        if (w.at(0) == "x") {
            onView(nullptr, w.at(1));
            return true;
        }
        void* room[8] = {};
        FollowingView view;
        view.m178 = sead::PtrArrayImpl{0, int32_t(x(0)), room};
        answer.clear();
        for (size_t i = 1; i < w.size(); ++i) {
            onView(&view, w[i]);
            answer += (i > 1 ? " " : "") + viewText(view, [](const ModelInstance* n) { return uint32_t(reinterpret_cast<uintptr_t>(n)); });
        }
        return true;
    }
    if (verb == "mark") {
        Bare<StateMachine> machine;
        machine.clear().takeStage();
        answer = hx(machine->mBC[0x14]);
        return true;
    }
    if (verb == "places") {
        Bare<StateMachine> machine;
        answer.clear();
        for (int32_t k = -1; k <= int32_t(x(0)); ++k) {
            for (int32_t n = -1; n <= int32_t(x(1)); ++n) {
                world()->kind = int8_t(k);
                world()->number = n;
                machine.clear().mBC[0x14] = 0x55;
                machine->takeStage();
                answer += hx(machine->mBC[0x14]);
            }
        }
        return true;
    }
    Player& p = him();
    if (verb == "room") {
        world()->kind = int8_t(x(0));
        world()->number = int32_t(x(1));
        return true;
    }
    if (verb == "level") {
        p.part40C.m28[x(0)] = int32_t(x(1));
        return true;
    }
    if (verb == "read") {
        Object00711010::sInstance->models->m430 = int8_t(x(0));
        return true;
    }
    if (verb == "heap") {
        ResourceRoot::sInstance->m1950.heap = nullptr;
        return true;
    }
    if (verb == "has") {
        flat()->body = uint8_t(x(0));
        return true;
    }
    if (verb == "gone") {
        gone(w.at(0), w.size() > 1 ? x(1) : 0);
        return true;
    }
    {
        const sead::ScopedCurrentHeapSetter current(courseHeap());
        if (verb == "make")
            Object00711010::makeModels(w.empty() ? Object00711010::sInstance : nullptr);
        else if (verb == "link")
            Player::makeModels(nullptr);
        else if (verb == "flat")
            PlayerPart604::readFlat(w.size() > 1 ? nullptr : p.m604, x(0) != 0);
        else if (verb == "body")
            flat()->readBody(int32_t(x(0)), x(1) ? courseHeap() : nullptr);
        else if (verb == "stage")
            flat()->readStageBody();
        else if (verb == "motions")
            (x(0) ? p.model->upper : p.model->lower).takeMotions();
        else if (verb != "look")
            std::abort();
    }
    state(answer, blocks, heaps);
    return true;
}

}  // namespace objtest
