// Our side of startup_fade.py's ops: tasks made up of the game's plainest fader class (FaderNone), each call of theirs
// a fader's calc makes logged, and the fader set with every fader it can hold.
#ifndef ALBW_TESTS_OBJECTS_FADE_OPS_H
#define ALBW_TESTS_OBJECTS_FADE_OPS_H

#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "game/app/app_framework.h"
#include "h_ops.h"

namespace objtest {
namespace fade_ops {

using h_ops::hx;

inline std::vector<std::string>* gLog = nullptr;

inline std::vector<sead::Task*> gMade;   // in the order they were made; 'ftake' adds the set's own
inline std::vector<bool> gDead;

inline std::string indexOf(const void* p) {
    if (!p)
        return "-";
    for (size_t i = gMade.size(); i-- > 0;)
        if (static_cast<const void*>(gMade[i]) == p)
            return hx(uint32_t(i));
    return "?";
}

// A stand-in for any scene task or fader: FaderNone with its calls logged. The original's side makes FaderNone itself
// and logs the same functions' calls.
class TestFader : public albw::FaderNone {
public:
    using FaderNone::FaderNone;
    void pauseCalc(bool p) override { log("p" + hx(p)); FaderNone::pauseCalc(p); }
    void pauseDraw(bool p) override { log("d" + hx(p)); FaderNone::pauseDraw(p); }
    void exit() override {
        log("x");
        for (size_t i = 0; i < gMade.size(); ++i)
            if (gMade[i] == this)
                gDead[i] = true;
        FaderNone::exit();
    }
    void attachCalc() override { log("a"); FaderNone::attachCalc(); }
    void attachDraw() override { log("b"); FaderNone::attachDraw(); }
    void detachCalc() override { log("e"); FaderNone::detachCalc(); }
    void detachDraw() override { log("f"); FaderNone::detachDraw(); }
    void onFade(const sead::TaskFadeEvent& e) override { log("n" + hx(e.kind)); }
    void onStep(const int32_t& s) override { log("s" + hx(uint32_t(s))); }

private:
    void log(const std::string& what) { gLog->push_back("F" + indexOf(this) + ":" + what); }
};

inline void* makeTestFader(void* a) {
    auto* arg = static_cast<sead::TaskFactoryArg*>(a);
    void* block = sead::allocFromHeap(albw::FaderNone::k3dsSize, arg->make->heapForIndex(), 4, sizeof(TestFader));
    if (!block)
        return nullptr;
    auto* t = new (block) TestFader(*arg, sead::Heap::address3ds(block));
    gMade.push_back(t);
    gDead.push_back(false);
    return t;
}

inline sead::Task* taskAt(const std::string& w) {
    return w == "-" ? nullptr : gMade.at(size_t(std::stoul(w, nullptr, 16)));
}

inline sead::TaskCreateArg testArg(sead::Heap* heap) {
    sead::TaskCreateArg arg;
    arg.m00 = 2;
    arg.factory = makeTestFader;
    arg.entries[0].parentHeap = heap;
    arg.entries[0].size = 0x1000;
    for (int i = 1; i < 4; ++i)
        arg.entries[i].none = 1;
    return arg;
}

// The request whose event the slot's list is: its place in the pool.
inline std::string eventOf(sead::TaskMgr* tm, const sead::ListImpl* list) {
    if (!list)
        return "-";
    for (int32_t i = 0; i < tm->pool->capacity; ++i)
        if (list == &tm->pool->buffer[i].event.slots)
            return hx(uint32_t(i));
    return "?";
}

inline std::string state(sead::TaskMgr* tm) {
    std::string out;
    for (size_t i = 0; i < gMade.size(); ++i) {
        if (gDead[i]) {
            out += ";x";
            continue;
        }
        const sead::Task& t = *gMade[i];
        uint32_t covered;
        std::memcpy(&covered, &t.m1E4, 4);
        const auto* above = static_cast<const sead::TTreeNode<sead::TaskBase*>*>(t.treeNode.parent);
        out += ";" + hx(t.m30) + "," + hx(t.m60) + "," + indexOf(above ? above->data : nullptr) + "," + hx(t.state) + "," +
               indexOf(t.m70) + "," + indexOf(t.mF4) + "," + hx(uint32_t(t.m1D4)) + "," + hx(uint32_t(t.m1D8)) + "," +
               hx(uint32_t(t.m1DC)) + "," + hx(uint32_t(t.m1E0)) + "," + hx(covered) + "," + hx(t.m1E8) + "," +
               hx(t.m1E9) + "," + hx(t.holder.connected) + "," + eventOf(tm, t.holder.node.list) + "," +
               hx(t.createArg.m00) + "," + indexOf(t.createArg.fader) + "," + h_ops::node(t.prepareNode) + "," +
               h_ops::node(t.calcNode);
    }
    const sead::TaskCreateRequestPool* p = tm->pool;
    uint32_t freeCount = 0;
    for (const sead::TaskCreateRequest* r = p->freeHead; r; r = r->freeNext)
        ++freeCount;
    out += ";P" + hx(uint32_t(p->requests.count)) + "," + hx(freeCount);
    for (const sead::ListNode* n = p->requests.front(); n != p->requests.end(); n = n->next) {
        const auto* r = reinterpret_cast<const sead::TaskCreateRequest*>(reinterpret_cast<const char*>(n) -
                                                                         offsetof(sead::TaskCreateRequest, node));
        out += "," + hx(uint32_t(r - p->buffer)) + ":" + indexOf(r->task) + ":" + hx(uint32_t(r->event.slots.count));
    }
    out += ";L" + hx(uint32_t(tm->lists[0].count)) + "," + hx(uint32_t(tm->lists[2].count)) + "," +
           hx(uint32_t(tm->lists[5].count)) + ";" + h_ops::node(tm->node130);
    return out;
}

// Task k's holder's handler while a test has it touch the slot it is called through: its own, after the slot's flag
// (1) or list (2) is cleared.
class TouchingHandler : public sead::IDelegate1<sead::TaskBase*> {
public:
    TouchingHandler(sead::Task* t, uint32_t how_) : task(t), how(how_) {}
    void invoke(sead::TaskBase* made) override {
        if (how == 1)
            task->holder.connected = false;
        else
            task->holder.node.list = nullptr;
        task->taskMade(made);
    }

private:
    sead::Task* task;
    uint32_t how;
};

// startup_fade.py's ops; `heap` is the heap 'rtask' made.
inline bool op(const std::string& op, const std::vector<std::string>& w, sead::Heap* heap, sead::TaskMgr* tm,
               std::vector<std::string>& calls, std::string& answer) {
    gLog = &calls;
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    if (op == "fk") {   // a task made at once (0x0049D4A8) under task p, its argument's slot task k's holder
        sead::TaskCreateArg arg = testArg(heap);
        arg.parent = taskAt(w.at(0));
        if (sead::Task* k = taskAt(w.at(1)))
            arg.linked = &k->holder;
        answer = hx(h_ops::p3(tm->createTask(arg))) + state(tm);
        return true;
    }
    if (op == "fs") {
        sead::Task* t = taskAt(w.at(0));
        t->state = uint8_t(x(1));
        t->m1D4 = int32_t(x(2));
        t->m1D8 = int32_t(x(3));
        t->m1DC = int32_t(x(4));
        t->m1E0 = int32_t(x(5));
        t->m1E8 = uint8_t(x(6));
        t->m1E9 = uint8_t(x(7));
        return true;
    }
    if (op == "fo") {
        taskAt(w.at(0))->m70 = taskAt(w.at(1));
        taskAt(w.at(0))->mF4 = taskAt(w.at(2));
        return true;
    }
    if (op == "ff") {
        taskAt(w.at(0))->m30 = x(1);
        return true;
    }
    if (op == "f60") {
        taskAt(w.at(0))->m60 = uint8_t(x(1));
        return true;
    }
    if (op == "fc") {
        taskAt(w.at(0))->calc();
        answer = state(tm);
        return true;
    }
    if (op == "fr") {   // 0x0049DBDC: a task asked for, with fader i and task k's holder as the argument's slot
        sead::TaskCreateArg arg = testArg(heap);
        arg.fader = taskAt(w.at(0));
        if (sead::Task* k = taskAt(w.at(1)))
            arg.linked = &k->holder;
        answer = hx(tm->requestTask(arg)) + state(tm);
        return true;
    }
    if (op == "fb") {
        tm->beforeCalc();
        answer = state(tm);
        return true;
    }
    if (op == "fst") {
        answer = hx(tm->changeTaskState(taskAt(w.at(0)), int32_t(x(1)))) + state(tm);
        return true;
    }
    if (op == "fdrop") {   // main's request for the root task back among the free ones
        sead::TaskCreateRequestPool* p = tm->pool;
        auto* r = reinterpret_cast<sead::TaskCreateRequest*>(reinterpret_cast<char*>(p->requests.front()) -
                                                             offsetof(sead::TaskCreateRequest, node));
        p->requests.erase(&r->node);
        r->freeNext = p->freeHead;
        p->freeHead = r;
        return true;
    }
    if (op == "fhand") {
        sead::Task* t = taskAt(w.at(0));
        t->holder.handler = x(1) ? new TouchingHandler(t, x(1)) : nullptr;
        return true;
    }
    if (op == "fslot") {
        sead::Task* t = taskAt(w.at(0));
        t->holder.connected = x(1) != 0;
        if (!x(2))
            t->holder.node.list = nullptr;
        return true;
    }
    if (op == "fempty") {
        tm->pool->freeHead = nullptr;
        return true;
    }
    if (op == "fcl") {   // the calc with the manager's lock another thread's
        nn::os::CriticalSection& lock = tm->cs.cs;
        const nn::os::CriticalSection before = lock;
        static const int other = 0;
        lock.counter = -1;
        lock.owner = &other;
        lock.count = 0;
        taskAt(w.at(0))->calc();
        const bool same = lock.counter == -1 && lock.owner == &other && lock.count == 0;
        lock = before;
        answer = hx(same) + state(tm);
        return true;
    }
    if (op == "fpool") {
        tm->pool->requests.count = int32_t(x(0));
        return true;
    }
    if (op == "fset") {   // the fader set, filled with its own classes; FaderNone for the three with layouts unless told
        sead::ScopedCurrentHeapSetter current(heap);
        const bool real = !w.empty() && x(0);
        albw::FaderSet* set = albw::FaderSet::createInstance(nullptr);
        for (int i = 0; i < albw::FaderSet::kTasks; ++i) {
            sead::TaskBase::MakeArg make;
            make.heaps[0] = heap;
            sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
            set->tasks[i] = static_cast<sead::Task*>(albw::kFaderFactories[!real && (i == 0 || i == 2 || i == 3) ? 12 : i](&arg));
            answer += (i ? "," : "") + hx(h_ops::p3(set->tasks[i]));
        }
        return true;
    }
    if (op == "ftake") {
        gMade.push_back(static_cast<sead::Task*>(albw::FaderSet::sInstance->tasks[x(0)]));
        gDead.push_back(false);
        return true;
    }
    if (op == "fsbusy") {
        static_cast<sead::Task*>(albw::FaderSet::sInstance->tasks[x(0)])->m1E9 = uint8_t(x(1));
        return true;
    }
    if (op == "fsnone") {
        albw::FaderSet::sInstance->tasks[x(0)] = nullptr;
        return true;
    }
    if (op == "fslist") {
        albw::FaderSet::sInstance->list.count = int32_t(x(0));
        return true;
    }
    if (op == "fsgo") {   // 0x0014A354 with the framework's +0x168 set to v
        albw::FaderSet* set = albw::FaderSet::sInstance;
        auto* fw = static_cast<albw::AppFramework*>(tm->framework);
        fw->m168 = int32_t(x(1));
        answer = hx(h_ops::p3(set->start(int32_t(x(0))))) + "," + hx(uint32_t(fw->m168));
        for (sead::TaskBase* b : set->tasks) {
            const auto* t = static_cast<const sead::Task*>(b);
            answer += ";" + hx(uint32_t(t->m1D8)) + "," + hx(uint32_t(t->m1DC)) + "," + hx(uint32_t(t->m1E0));
            if (const auto* l = dynamic_cast<const albw::LoadingFader*>(t))
                answer += "," + hx(uint8_t(l->state.current)) + "," + hx(uint8_t(l->state.previous));
        }
        return true;
    }
    return false;
}

}  // namespace fade_ops
}  // namespace objtest

#endif
