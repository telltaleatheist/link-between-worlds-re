#include "tasks_image.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/common/world_kind.h"
#include "game/common/world_start.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/common/fader_set.h"
#include "game/common/object_00709df8.h"
#include "game/sdk/kernel.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/exp_heap.h"
#include "game/sead/task_mgr.h"
#include "game/sead/task_scene.h"

namespace objtest {

namespace {

using Writer = BlockImage::Writer;
std::map<std::string, uint32_t> sLiterals;

uint32_t literal(const std::string& text) {
    auto it = sLiterals.find(text);
    if (it == sLiterals.end()) {
        std::fprintf(stderr, "tasks_image: the 3DS address of the text \"%s\" was not given\n", text.c_str());
        std::exit(2);
    }
    return it->second;
}

uint32_t blockAddr(const void* block) { return block ? sead::Heap::address3ds(block) : 0; }
// A word that is a number or an object of the game's: below 0x100000 it is a number.
uint32_t wordOf(const void* p) {
    return reinterpret_cast<uintptr_t>(p) < 0x100000 ? uint32_t(reinterpret_cast<uintptr_t>(p)) : blockAddr(p);
}
// The 3DS address of a factory (0x0049D3D8 keeps it at +0x68 of the task): ours are host functions.
void* (*gTestFactory)(void*) = nullptr;
uint32_t gTestFactoryAddr = 0;
uint32_t factoryAddr(void* (*f)(void*)) {
    if (!f)
        return 0;
    if (f == gTestFactory)
        return gTestFactoryAddr;
    if (f == sead::createAudioTask)
        return 0x006887E0;
    if (f == sead::createTaskRender)
        return 0x0068821C;
    if (f == albw::createTaskRoot)
        return 0x00103C10;
    if (f == albw::createTaskStage)
        return 0x00688770;
    if (f == albw::createTaskCourse)
        return 0x006881E4;
    // the fader set's, by their place in its table (0x00796774)
    static const uint32_t kFaders[] = {0x006883B0, 0x00688420, 0x006885D8, 0x00688490, 0x006884C8,
                                       0x00688648, 0x00688690, 0x00688500, 0x00688700, 0x00688610,
                                       0x00688738, 0x00688538, 0x0068828C, 0x006885A0, 0x006883E8};
    for (int i = 0; i < albw::FaderSet::kTasks; ++i)
        if (f == albw::kFaderFactories[i])
            return kFaders[i];
    return 1;
}
uint32_t objectAddr(const sead::IDisposer* d) { return d ? d->objectAddress3ds : 0; }

// A disposer list node: another disposer's node (+0x08 of it), or the head in its heap (+0x40 of the heap).
uint32_t nodeAddr(const sead::ListNode* n, const sead::Heap* heap) {
    if (!n)
        return 0;
    if (heap && n == &heap->disposers.startEnd)
        return heap->objectAddress3ds + 0x40;
    return static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data->objectAddress3ds + 8;
}

// sead::IDisposer's 0x10 bytes with the vtable of the class it ended up as.
void writeDisposer(const Writer& w, const sead::IDisposer& d, uint32_t vtable) {
    w.u32(0, vtable);
    w.u32(4, objectAddr(d.disposerHeap));
    w.u32(8, nodeAddr(d.listNode.prev, d.disposerHeap));
    w.u32(0xC, nodeAddr(d.listNode.next, d.disposerHeap));
}


// nn::os's critical section words. A lock is never held where the tests take their images (between operations main
// runs, with every other game thread waiting): an owner there stops the test.
uint32_t gTlsBase = 0, gTlsStep = 0, gTlsHandleBase = 0;

// The owner as the 3DS names it: the holding thread's thread-local block.
uint32_t ownerAddr(const void* owner) {
    if (!owner)
        return 0;
    if (!gTlsBase) {
        std::fprintf(stderr, "tasks_image: a lock held at an image, with no thread-local blocks given\n");
        std::exit(2);
    }
    const uint32_t handle = albw::sdk::kernel::handleOfToken(owner);
    return handle ? gTlsBase + gTlsStep * (handle - gTlsHandleBase) : gTlsBase;
}

void writeOsLock(const Writer& w, const nn::os::CriticalSection& cs) {
    w.u32(0, uint32_t(cs.counter));
    w.u32(4, ownerAddr(cs.owner));
    w.u32(8, uint32_t(cs.count));
}

void writeSemaphore(const Writer& w, const nn::os::LightSemaphore& s) {
    w.u32(0, uint32_t(s.value));
    w.u16(4, uint16_t(s.waiting));
    w.u16(6, uint16_t(s.max));
}

void writeCriticalSection(const Writer& w, const sead::CriticalSection& cs) {   // 0x0010B830
    writeDisposer(w, cs, 0x006F5B20);
    writeOsLock(w.sub(0x10), cs.cs);
}

uint32_t treeAddr(const sead::TreeNode* t) {
    return t ? static_cast<const sead::TTreeNode<sead::MethodTreeNode*>*>(t)->data->objectAddress3ds + 0x10 : 0;
}

// The 3DS's words for a native delegate: its vtable (given by where it sits), the object, and the pointer to member as
// the ARM ABI's pair (a function's address; or a vtable offset with the adjust word's low bit set). Only here do the
// original's numbers appear: the game's delegates hold a real object and a real member pointer.
struct PmfWords {
    uint32_t first, adjust;
};
PmfWords pmfWords(void (sead::Task::*m)()) {
    if (m == &sead::Task::prepareMethod)
        return {0x60, 1};   // slot +0x60 of the task's vtable
    if (m == &sead::Task::calc)
        return {0x0048DD08, 0};
    std::fprintf(stderr, "tasks_image: a member function of a task with no 3DS address given\n");
    std::exit(2);
}
PmfWords pmfWords(void (sead::Task::*m)(sead::TaskBase*)) {
    if (m == &sead::Task::taskMade)
        return {0x0048D934, 0};
    std::fprintf(stderr, "tasks_image: a task slot's member function with no address\n");
    std::exit(2);
}
PmfWords pmfWords(void (sead::TaskMgr::*m)(sead::Thread*, sead::MessageQueue::Element)) {
    if (m == &sead::TaskMgr::prepareThreadMain)
        return {0x0049E3C8, 0};
    std::fprintf(stderr, "tasks_image: a member function of the task manager with no 3DS address given\n");
    std::exit(2);
}

// A delegate's 0x10 bytes at `w`: `vtable` (0x006F7810 for a task's, 0x006F7C08 for its holder's, 0x006F7D28 for the
// task manager's), or the empty one (0x006F7830) for none.
template <class D>
void writeDelegate(const Writer& w, const D* d, uint32_t vtable) {
    w.u32(0, vtable);
    w.u32(4, blockAddr(d->object));
    const PmfWords p = pmfWords(d->method);
    w.u32(8, p.first);
    w.u32(0xC, p.adjust);
}
void writeEmptyDelegate(const Writer& w) {
    w.u32(0, 0x006F7830);
    w.u32(4, 0);
    w.u32(8, 0);
    w.u32(0xC, 0);
}

// A method tree node (0x50 bytes; 0x001096AC), its name's text at `nameAddr`.
void writeNode(const Writer& w, const sead::MethodTreeNode& n, uint32_t nameAddr, uint32_t csAddr,
               const sead::Delegate<sead::Task>* method = nullptr) {
    writeDisposer(w, n, 0x006F5930);
    w.u32(0x10, treeAddr(n.treeNode.parent));
    w.u32(0x14, treeAddr(n.treeNode.child));
    w.u32(0x18, treeAddr(n.treeNode.next));
    w.u32(0x1C, treeAddr(n.treeNode.prev));
    w.u32(0x20, n.objectAddress3ds);
    w.u32(0x24, 0x006F5988);
    w.u32(0x28, nameAddr);
    if (method) {
        if (n.method != method) {
            std::fprintf(stderr, "tasks_image: the node's method is not the delegate given\n");
            std::exit(2);
        }
        writeDelegate(w.sub(0x2C), method, 0x006F7810);
    } else {
        if (n.method) {
            std::fprintf(stderr, "tasks_image: a node with a method but no delegate given\n");
            std::exit(2);
        }
        writeEmptyDelegate(w.sub(0x2C));
    }
    w.u32(0x3C, csAddr ? csAddr : n.cs ? n.cs->objectAddress3ds : 0);   // a task's nodes take their tree's lock
    w.u32(0x44, n.pauseFlag);
    w.u32(0x48, 0);
    w.u32(0x4C, 0);
}

void writeMethodTreeMgr(BlockImage& img, const sead::MethodTreeMgr49546C& m) {
    const Writer w = img.block(&m);
    const uint32_t base = w.address();
    w.u32(0, 0x006F6A34);
    writeCriticalSection(w.sub(4), m.cs);
    const uint32_t cs = base + 4;
    struct Item {
        const sead::MethodTreeNode* node;
        uint32_t offset;
        const char* name;
    };
    const Item items[] = {{&m.rootCalc, 0x020, "sead::RootCalc"},
                          {&m.sysCalc, 0x070, "sead::SysCalc"},
                          {&m.appCalc, 0x0C0, "sead::AppCalc"},
                          {&m.topRootDraw, 0x110, "sead::TopRootDraw"},
                          {&m.topSysDraw, 0x160, "sead::TopSysDraw"},
                          {&m.topAppDraw, 0x1B0, "sead::TopAppDraw"},
                          {&m.topAppDrawFinal, 0x200, "sead::TopAppDrawFinal"},
                          {&m.btmRootDraw, 0x250, "sead::BtmRootDraw"},
                          {&m.btmSysDraw, 0x2A0, "sead::BtmSysDraw"},
                          {&m.btmAppDraw, 0x2F0, "sead::BtmAppDraw"},
                          {&m.btmAppDrawFinal, 0x340, "sead::BtmAppDrawFinal"},
                          {&m.rightRootDraw, 0x394, "sead::RightRootDraw"},
                          {&m.rightSysDraw, 0x3E4, "sead::RightSysDraw"},
                          {&m.rightAppDraw, 0x434, "sead::RightAppDraw"},
                          {&m.rightAppDrawFinal, 0x484, "sead::RightAppDrawFinal"}};
    for (const Item& i : items)
        writeNode(w.sub(i.offset), *i.node, literal(i.name), cs);
    w.u8(0x390, m.m390);
    w.u8(0x391, m.m391);
}

// A task's place in one of the manager's lists (+0x34): the nodes beside it (a list's head or another task's node),
// the task, the list.
void writeMember(BlockImage& img, const Writer& w, const sead::TListMember<sead::TaskBase>& n) {
    img.name(&n, w.address());
    w.ptr(0, n.prev);
    w.ptr(4, n.next);
    w.ptr(8, n.data);
    w.ptr(0xC, n.list);
}

// sead::MessageQueue (0x38 bytes): its buffer, then nn::os's blocking queue over it, and the messages in the buffer.
void writeMessageQueue(BlockImage& img, const Writer& q, const sead::MessageQueue& m) {
    const nn::os::BlockingQueue& b = m.queue;
    q.u32(0, blockAddr(m.buffer));
    q.u32(4, blockAddr(b.buffer));
    writeSemaphore(q.sub(8), b.notEmpty);
    writeSemaphore(q.sub(0x10), b.notFull);
    writeOsLock(q.sub(0x18), b.lock);
    q.u32(0x24, b.capacity);
    q.u32(0x28, b.first);
    q.u32(0x2C, uint32_t(b.count));
    q.u32(0x30, uint32_t(b.receiversWaiting));
    q.u32(0x34, uint32_t(b.sendersWaiting));
    if (m.buffer) {
        const Writer w = img.block(m.buffer);
        for (uint32_t i = 0; i < b.capacity; ++i)
            if (m.buffer[i] != 0)
                w.u32(4 * i, uint32_t(m.buffer[i]));
    }
}

// The list a test puts a task in (a head of the test's own at a 3DS address of its own).
const sead::ListImpl* sTestList = nullptr;
uint32_t sTestListAddr = 0;

uint32_t treeAddrTask(const sead::TreeNode* t) {
    return t ? blockAddr(static_cast<const sead::TTreeNode<sead::TaskBase*>*>(t)->data) + 0x10 : 0;
}
uint32_t mgrNodeAddr(const sead::ListNode* n) {
    if (!n)
        return 0;
    if (sTestList && n == &sTestList->startEnd)
        return sTestListAddr;
    return blockAddr(static_cast<const sead::TListNode<sead::TaskBase>*>(n)->data) + 0x34;
}
uint32_t listHeadAddr(const sead::ListImpl* l) { return l && l == sTestList ? sTestListAddr : 0; }

}  // namespace

void setTestFactory(void* (*f)(void*), uint32_t address3ds) {
    gTestFactory = f;
    gTestFactoryAddr = address3ds;
}

void setThreadLocal(uint32_t base, uint32_t step, uint32_t handleBase) {
    gTlsBase = base;
    gTlsStep = step;
    gTlsHandleBase = handleBase;
}

// The words of a create argument from +0x58 to +0x70: its heap index, the parent task, the factory's word, two more,
// where the task made is stored (`resultAddr`, the 3DS address of the word) and the slot told of it.
void writeArgEntry(const Writer& en, const sead::TaskCreateArgEntry& e) {
    en.u32(0, objectAddr(e.parentHeap));
    en.u32(4, e.size);
    en.u32(8, e.reserve);
    en.u32(0xC, e.adjustSize);
    en.u8(0x10, e.adjust);
    en.u8(0x11, e.fromTop);
    en.u8(0x12, e.none);
}

void writeArgWords(const Writer& a, const sead::TaskCreateArg& g, uint32_t resultAddr) {
    a.u32(0x58, uint32_t(g.heapIndex));
    a.u32(0x5C, blockAddr(g.parent));
    a.u32(0x60, wordOf(g.parameter));
    a.u32(0x64, blockAddr(g.fader));
    a.ptr(0x68, g.from);
    a.u32(0x6C, resultAddr);
    a.u32(0x70, g.linked ? g.linked->objectAddress3ds : 0);
}

// A task's first 0x6C bytes (sead::TaskBase, 0x00109868): its name's text at `nameAddr`.
static void writeTaskBase(BlockImage& img, const Writer& w, const sead::TaskBase& t, uint32_t vtable, uint32_t nameAddr) {
    const uint32_t me = w.address();
    writeDisposer(w, t, vtable);
    w.u32(0x10, treeAddrTask(t.treeNode.parent));
    w.u32(0x14, treeAddrTask(t.treeNode.child));
    w.u32(0x18, treeAddrTask(t.treeNode.next));
    w.u32(0x1C, treeAddrTask(t.treeNode.prev));
    w.u32(0x20, me);
    w.u32(0x24, 0x006F5988);
    w.u32(0x28, nameAddr);
    w.u32(0x2C, wordOf(t.m2C));
    w.u32(0x30, t.m30);
    if (sTestList) {   // the test's own list head, named where the test says it is
        img.name(sTestList, sTestListAddr);
        img.name(&sTestList->startEnd, sTestListAddr);
    }
    writeMember(img, w.sub(0x34), t.mgrNode);
    for (int i = 0; i < 4; ++i)
        w.u32(0x44 + 4 * i, objectAddr(t.made.heaps[i]));
    for (int i = 0; i < 4; ++i)
        w.u8(0x54 + i, t.made.heapAdjusted[i]);
    w.u32(0x58, uint32_t(t.made.heapIndex));
    w.u32(0x5C, blockAddr(t.taskMgr));
    w.u8(0x60, t.m60);
    w.u8(0x61, t.m61);
    if (t.kindKept)
        w.u32(0x64, t.m64);
    else
        w.u8(0x64, uint8_t(t.m64));
    w.u32(0x68, factoryAddr(t.factory));
}

namespace {

// A thread's node in the thread manager's list: the head (+0x14 of the manager) or another thread's (+0x58 of it).
uint32_t threadNodeAddr(const sead::ListNode* n) {
    if (!n)
        return 0;
    const sead::ThreadMgr* m = sead::ThreadMgr::sInstance;
    if (n == &m->threads.startEnd)
        return blockAddr(m) + 0x14;
    return static_cast<const sead::TListNode<sead::Thread>*>(n)->data->objectAddress3ds + 0x58;
}

}  // namespace

// Which of the three a game thread is, by the engine's slots: a destroyed one's dynamic type is its base's.
static int threadKind(const albw::GameThread& t) {
    const albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
    if (e && &t == e->backgroundLoad)
        return 0;
    if (e && &t == e->gameCoin)
        return 2;
    if (dynamic_cast<const albw::BackgroundLoadThread*>(&t))
        return 0;
    return dynamic_cast<const albw::GameCoinThread*>(&t) ? 2 : 1;
}

void writeThreadBase(BlockImage& img, const sead::Thread& t, uint32_t vtable, uint32_t vtable18) {
    const Writer w = img.block(&t);
    writeDisposer(w, t, vtable);
    w.u32(0x10, 0x006F5988);
    w.u32(0x14, literal(t.name.cstr()));
    w.u32(0x18, vtable18);
    writeMessageQueue(img, w.sub(0x1C), t.messageQueue);
    w.u32(0x54, t.stackSize);
    w.u32(0x58, threadNodeAddr(t.listNode.prev));
    w.u32(0x5C, threadNodeAddr(t.listNode.next));
    w.u32(0x60, w.address());
    w.u32(0x64, t.listNode.list ? blockAddr(sead::ThreadMgr::sInstance) + 0x14 : 0);
    w.u32(0x68, t.currentHeap ? blockAddr(t.currentHeap) : 0);
    w.u8(0x6C, t.m6C);
    w.u32(0x70, uint32_t(t.m70));
    w.u32(0x74, t.threadId);
    w.u32(0x78, t.m78);
    w.u32(0x7C, t.osThread);
    w.u32(0x80, t.stack3ds);
    w.u32(0x84, uint32_t(t.priority));
    w.u32(0x88, uint32_t(t.m88));
    if (t.osObject) {   // given back by the destructor
        const Writer o = img.block(t.osObject);
        o.u32(0, t.osObject->handle);
        o.u8(4, t.osObject->made);
    }
}

void writeGameThread(BlockImage& img, const albw::GameThread& t) {
    const int kind = threadKind(t);
    const uint32_t vtable = kind == 0 ? 0x006E8FB0 : kind == 2 ? 0x006E30F8 : 0x006D6928;
    writeThreadBase(img, t, vtable, vtable + 0x54);
    const Writer w = img.block(&t);
    w.u8(0x8C, t.started);
    w.u8(0x8D, t.quitAsked);
    w.u8(0x8E, t.waiting);
    w.u8(0x8F, t.waitAfterWork);
    // +0x90: its node in the list at 0x007125B0 (+0x10 there is the head) once it parked
    const albw::Singleton007125B0* parked = albw::Singleton007125B0::sInstance;
    auto parkedAddr = [&](const sead::ListNode* n) -> uint32_t {
        if (!n)
            return 0;
        if (parked && n == &parked->list10.startEnd)
            return blockAddr(parked) + 0x10;
        const albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        const albw::GameThread* threads[3] = {e->backgroundLoad, e->save, e->gameCoin};
        for (const albw::GameThread* other : threads)
            if (other && n == &other->node90)
                return other->objectAddress3ds + 0x90;
        std::fprintf(stderr, "tasks_image: a parked thread's node points at none of the game threads\n");
        std::exit(2);
    };
    w.u32(0x90, parkedAddr(t.node90.prev));
    w.u32(0x94, parkedAddr(t.node90.next));
    w.u32(0x98, 0);
    w.u32(0x9C, 0);
    w.u32(0xA0, uint32_t(t.eventA0.state));
    w.u32(0xA4, uint32_t(t.eventA0.lock));
    w.u32(0xA8, uint32_t(t.eventA8.state));
    w.u32(0xAC, uint32_t(t.eventA8.lock));
    if (kind == 0) {
        const auto* b = static_cast<const albw::BackgroundLoadThread*>(&t);
        writeDisposer(w.sub(0xB0), b->cs, 0x006F5B20);
        w.u32(0xC0, 1);   // the nn::os critical section as 0x0010DEB0 leaves it
        w.u32(0xC4, 0);
        w.u32(0xC8, 0);
        w.u32(0xCC, 0x006F5988);
        const albw::Object00709DF8* const world = albw::Object00709DF8::sInstance;
        const uint32_t worldAt = blockAddr(world);
        const albw::LoadRequest& asked = b->asked;
        const bool own = asked.path.cstr() == albw::BackgroundLoadThread::kEmptyPath;
        w.u32(0xD0, own ? 0x006C57E0 : world && asked.path.cstr() == world->nameE4.cstr() ? worldAt + 0xF0 : 1);
        w.u32(0xD4, blockAddr(asked.heap));
        w.u32(0xD8, blockAddr(asked.heap2));
        w.u32(0xDC, uint32_t(asked.alignment));
        w.u32(0xE0, uint32_t(asked.loadAlignment));
        w.u32(0xE4, asked.loadBuffer ? 1 : 0);
        w.u32(0xE8, asked.loadBufferSize);
        w.u32(0xEC, asked.factory ? 1 : 0);
        w.u32(0xF0, asked.device ? 1 : 0);
        w.u32(0xF4, asked.divSize);
        w.u32(0xF8, 0x006F5988);
        w.u32(0xFC, asked.archiveName.cstr() == albw::BackgroundLoadThread::kWorld ? 0x006A450C : 0x006947FC);
        w.u8(0x100, asked.b34);
        w.u8(0x101, asked.b35);
        w.u8(0x102, asked.b36);
        w.u8(0x103, asked.b37);
        w.u8(0x104, asked.b38);
        w.u32(0x108, !asked.loader ? 0 : world && asked.loader == &world->archiveMaker ? worldAt + 0x1F0 : 1);
        w.u8(0x10C, b->requestState);
    } else if (kind == 1) {
        w.u32(0xB0, static_cast<const albw::SaveThread*>(&t)->state);
    } else {
        const auto* c = static_cast<const albw::GameCoinThread*>(&t);
        w.u8(0xB0, c->countRead);
        w.u8(0xB1, c->spendAsked);
        w.u16(0xB2, c->count);
        w.u16(0xB4, c->amount);
    }
}

uint32_t destroyGameThread(albw::GameThread* t) {
    const uint32_t queueBuffer = blockAddr(t->messageQueue.queue.buffer);
    static_cast<sead::IDisposer&>(*t).~IDisposer();   // slot +0x00
    return queueBuffer;
}

void writeDestroyedGameThread(BlockImage& img, const albw::GameThread& thread, uint32_t queueBuffer) {
    const albw::GameThread* t = &thread;
    const bool load = threadKind(*t) == 0;
    // Read from the object as the destructors left it: its scalars, its lists' words and its queue's lock; the other
    // threads' and the lists' words are written with them.
    writeGameThread(img, *t);
    const Writer w = img.block(t);
    w.u32(0x20, queueBuffer);   // the blocking queue keeps the address of the buffer given back
    auto destroyed = [](const Writer& d) {
        d.u32(0, 0x006F7DF0);   // sead::IDisposer's vtable, its destructor's
        d.u32(4, 1);            // the heap word a destroyed disposer reads (0x007151D8's)
        d.u32(8, 0);
        d.u32(0xC, 0);
    };
    destroyed(w);
    w.u32(0x18, 0x006F751C + 0x4C);   // sead::Thread's second vtable
    if (load)
        destroyed(w.sub(0xB0));
}

void writeBusyThreads(BlockImage& img) {
    const albw::Singleton00712588* s = albw::Singleton00712588::sInstance;
    const Writer w = img.at(blockAddr(s) + 0x14);
    for (int i = 0; i < 4; ++i)
        w.u8(i, s->m14[i]);
    w.u32(4, uint32_t(s->array18.ptrNum));
    w.u32(8, uint32_t(s->array18.ptrNumMax));
    w.u32(0xC, blockAddr(s) + 0x24);
    const albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
    for (int i = 0; i < 4; ++i) {
        const void* p = s->buffer24[i];
        uint32_t word = 0;
        if (p) {
            const albw::GameThread* threads[3] = {e->backgroundLoad, e->save, e->gameCoin};
            for (const albw::GameThread* t : threads)
                if (p == t)
                    word = t->objectAddress3ds;
        }
        w.u32(0x10 + 4 * i, word);
    }
    w.u32(0x20, s->m34);
}

void writeThreadList(BlockImage& img, const sead::ListNode* oldLast) {
    const sead::ThreadMgr* m = sead::ThreadMgr::sInstance;
    const uint32_t head = blockAddr(m) + 0x14;
    const Writer l = img.at(head);
    l.u32(0, threadNodeAddr(m->threads.startEnd.prev));
    if (!oldLast || oldLast == &m->threads.startEnd)
        l.u32(4, threadNodeAddr(m->threads.startEnd.next));
    l.u32(8, uint32_t(m->threads.count));
    if (oldLast && oldLast != &m->threads.startEnd)
        img.at(threadNodeAddr(oldLast) + 4).u32(0, threadNodeAddr(oldLast->next));
}

void writeTask(BlockImage& img, const sead::NullFaderTask& t) { writeSeadTask(img, t, 0x006F5654, literal(t.name.cstr())); }

BlockImage::Writer writeSeadTask(BlockImage& img, const sead::Task& t, uint32_t vtable, uint32_t nameAddr) {
    const Writer w = img.block(&t);
    const uint32_t me = w.address();
    // The name's text and the nodes' are the one the constructor was given, at `nameAddr`.
    auto nameOf = [&](const sead::SafeString& s) {
        return std::strcmp(s.cstr(), t.name.cstr()) == 0 ? nameAddr : literal(s.cstr());
    };
    writeTaskBase(img, w, t, vtable, nameAddr);
    w.u8(0x6C, t.state);
    w.u32(0x70, blockAddr(t.m70));
    // The create argument: 0x0049FA78 sets all but the bytes a word or an entry leaves over.
    const Writer a = w.sub(0x74);
    a.u8(0, t.createArg.m00);
    a.u32(4, 0);
    for (int e = 0; e < 4; ++e) {
        const Writer en = a.sub(8 + 0x14 * e);
        writeArgEntry(en, t.createArg.entries[e]);
    }
    writeArgWords(a, t.createArg, 0);
    a.u32(0x74, uint32_t(t.createArg.m74));
    a.u8(0x78, t.createArg.m78);
    a.u32(0x7C, t.createArg.callback ? 1 : 0);
    w.u32(0xF4, blockAddr(t.mF4));
    // The delegate holder (+0xF8) and its delegate (+0x11C).
    const Writer h = w.sub(0xF8);
    writeDisposer(h, t.holder, 0x006F54FC);
    h.u32(0x10, 0);   // in no request's event
    h.u32(0x14, 0);
    h.u32(0x18, me + 0xF8);
    h.u32(0x1C, t.holder.node.list ? 1 : 0);
    h.u32(0x20, me + 0x11C);
    writeDelegate(h.sub(0x24), &t.holder.delegate, 0x006F7C08);
    h.u8(0x38, t.holder.connected);
    writeNode(w.sub(0x134), t.prepareNode, nameOf(t.prepareNode.name), 0, &t.prepareDelegate);
    writeNode(w.sub(0x184), t.calcNode, nameOf(t.calcNode.name), 0, &t.calcDelegate);
    w.u32(0x1D4, t.m1D4);
    w.u32(0x1D8, t.m1D8);
    w.u32(0x1DC, t.m1DC);
    w.u32(0x1E0, t.m1E0);
    w.f32(0x1E4, t.m1E4);
    w.u8(0x1E8, t.m1E8);
    w.u8(0x1E9, t.m1E9);
    return w;
}

// A method tree node a scene task makes in place, its method a delegate of the task's own virtual function (the
// delegate's 0x10 bytes at +0x2C: `vtable`, the task, and the pointer to member as the ARM ABI's pair).
void writeSceneNode(const Writer& w, const sead::MethodTreeNode& n, uint32_t nameAddr, uint32_t delegateVtable,
                    uint32_t task, uint32_t slot) {
    writeDisposer(w, n, 0x006F5930);
    w.u32(0x10, treeAddr(n.treeNode.parent));
    w.u32(0x14, treeAddr(n.treeNode.child));
    w.u32(0x18, treeAddr(n.treeNode.next));
    w.u32(0x1C, treeAddr(n.treeNode.prev));
    w.u32(0x20, n.objectAddress3ds);
    w.u32(0x24, 0x006F5988);
    w.u32(0x28, nameAddr);
    w.u32(0x2C, delegateVtable);
    w.u32(0x30, task);
    w.u32(0x34, slot);   // the virtual function's offset in the vtable
    w.u32(0x38, 1);      // the adjust word: virtual, no this-adjust
    w.u32(0x3C, n.cs ? n.cs->objectAddress3ds : 0);
    w.u32(0x44, n.pauseFlag);
    w.u32(0x48, 0);
    w.u32(0x4C, 0);
}
namespace {

// A 0x80-byte create argument copied from main's: every byte, the bytes the original copies from main's stack as they
// were (the ones this is told not to write) left out.
void writeCopiedArg(const Writer& a, const sead::TaskCreateArg& g, uint32_t resultAddr) {
    a.u8(0, g.m00);   // +1..+3: the stack's
    a.u32(4, g.factory == gTestFactory && g.factory ? gTestFactoryAddr : g.factory ? 0x00103C10 : 0);   // the root task's, or the test's
    for (int e = 0; e < 4; ++e) {
        const Writer en = a.sub(8 + 0x14 * e);
        writeArgEntry(en, g.entries[e]);   // +0x13: the stack's
    }
    writeArgWords(a, g, resultAddr);
    a.u32(0x74, uint32_t(g.m74));
    a.u8(0x78, g.m78);   // +0x79..+0x7B: the stack's
    a.u32(0x7C, g.callback ? 1 : 0);
}

}  // namespace

void setLiterals(const std::map<std::string, uint32_t>& literals) { sLiterals = literals; }

void setTestList(const sead::ListImpl* list, uint32_t address3ds) {
    sTestList = list;
    sTestListAddr = address3ds;
}

void writeRun(BlockImage& img, const sead::Framework105C64& fw) {
    const sead::MethodTreeMgr49546C* mtm = static_cast<const sead::MethodTreeMgr49546C*>(fw.methodTreeMgr);
    const sead::TaskMgr* tm = fw.taskMgr;
    writeMethodTreeMgr(img, *mtm);
    // The tasks the root task's prepare makes (the input task and the AudioTask), which the manager's lists may point
    // at: named only (their own tests compare their blocks).
    for (const sead::TaskBase* t : {static_cast<const sead::TaskBase*>(sead::ControllerMgr::sInstance),
                                    static_cast<const sead::TaskBase*>(sead::AudioTask::sInstance)})
        if (t)
            img.name(&t->mgrNode, sead::Heap::address3ds(t) + 0x34);
    for (const sead::ListImpl& list : tm->lists)   // and the render task and its faders
        for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next)
            img.name(n, sead::Heap::address3ds(static_cast<const sead::TListNode<sead::TaskBase>*>(n)->data) + 0x34);

    // The framework's three words.
    {
        const Writer w = img.at(blockAddr(&fw) + 0x1C);
        w.u32(0, blockAddr(tm));
        w.u32(4, blockAddr(mtm));
        w.u32(8, objectAddr(fw.methodTreeHeap));
    }

    // The task manager.
    {
        const Writer w = img.block(tm);
        const uint32_t me = w.address();
        w.u32(0, 0x006F7610);
        writeCriticalSection(w.sub(4), tm->cs);
        w.u32(0x20, blockAddr(tm->framework));
        w.u32(0x24, blockAddr(tm->prepareThread));
        w.u32(0x28, blockAddr(tm->nullFader));
        for (int i = 0; i < 6; ++i) {
            img.name(&tm->lists[i], me + 0x2C + 12 * i);
            w.ptr(0x2C + 12 * i, tm->lists[i].startEnd.prev);
            w.ptr(0x30 + 12 * i, tm->lists[i].startEnd.next);
            w.u32(0x34 + 12 * i, uint32_t(tm->lists[i].count));
        }
        for (int i = 0; i < sead::TaskMgr::kMaxRootHeaps; ++i)   // one for each root heap there was as it was made ('rroots')
            if (tm->heaps[i] || i < sead::HeapMgr::sRootHeaps.count)
                w.u32(0x74 + 4 * i, objectAddr(tm->heaps[i]));
        w.u32(0x84, tm->m84);
        w.u32(0x88, uint32_t(tm->heapIndex));
        w.u32(0x8C, blockAddr(tm->pool));
        w.u32(0x90, tm->poolSize);
        if (!tm->m94 || blockAddr(tm->m94))   // a task killed since keeps its address here, which ours cannot name
            w.u32(0x94, blockAddr(tm->m94));
        writeCopiedArg(w.sub(0x98), tm->createArg, tm->createArg.result ? w.address() + 0x94 : 0);
        // +0x118: the six words; the pointer at +0x124 is to main's stack, which the test leaves out.
        w.u32(0x118, tm->initArg.poolSize);
        w.u32(0x11C, tm->initArg.stackSize);
        w.u32(0x120, uint32_t(tm->initArg.priority));
        w.u32(0x128, objectAddr(tm->initArg.heap));
        w.u32(0x12C, blockAddr(tm->initArg.framework));
        writeNode(w.sub(0x130), tm->node130, literal("") /* 0x0049E724 */, 0);
    }

    // The Prepare Thread, its delegate, queue, stack and OS object.
    {
        const sead::DelegateThread* t = tm->prepareThread;
        const Writer w = img.block(t);
        writeDisposer(w, *t, 0x006F5798);
        w.u32(0x10, 0x006F5988);
        w.u32(0x14, literal(t->name.cstr()));
        w.u32(0x18, 0x006F5798 + 0x4C);
        writeMessageQueue(img, w.sub(0x1C), t->messageQueue);
        w.u32(0x54, t->stackSize);
        const uint32_t head = blockAddr(sead::ThreadMgr::sInstance) + 0x14;
        w.u32(0x58, threadNodeAddr(t->listNode.prev));   // the head, or the threads made after it (the game's three)
        w.u32(0x5C, threadNodeAddr(t->listNode.next));
        w.u32(0x60, w.address());
        w.u32(0x64, head);
        w.u32(0x68, 0);
        w.u8(0x6C, t->m6C);
        w.u32(0x70, uint32_t(t->m70));
        w.u32(0x74, t->threadId);
        w.u32(0x78, t->m78);
        w.u32(0x7C, t->osThread);
        w.u32(0x80, t->stack3ds);
        w.u32(0x84, uint32_t(t->priority));
        w.u32(0x88, uint32_t(t->m88));
        w.u32(0x8C, blockAddr(t->delegate));
        const Writer d = img.block(t->delegate);
        writeDelegate(d, static_cast<const sead::Delegate2<sead::TaskMgr, sead::Thread*, sead::MessageQueue::Element>*>(t->delegate), 0x006F7D28);
        img.block(t->stack);
        const Writer o = img.block(t->osObject);
        o.u32(0, t->osObject->handle);
        o.u8(4, t->osObject->made);
        // The thread manager's list of threads: its head's two links and count.
        const Writer l = img.at(head);
        l.u32(0, threadNodeAddr(sead::ThreadMgr::sInstance->threads.startEnd.prev));
        l.u32(4, threadNodeAddr(sead::ThreadMgr::sInstance->threads.startEnd.next));
        l.u32(8, uint32_t(sead::ThreadMgr::sInstance->threads.count));
    }

    writeTask(img, *tm->nullFader);

    // The pool: its header, and the requests, the first taken.
    {
        const sead::TaskCreateRequestPool* p = tm->pool;
        const Writer w = img.block(p);
        const uint32_t me = w.address();
        const sead::TaskCreateRequest* first = p->buffer;
        const uint32_t firstAddr = blockAddr(first);
        const uint32_t bufferAddr = blockAddr(p->buffer);
        auto requestAddr = [&](const sead::TaskCreateRequest* r) { return r ? bufferAddr + 0x9C * uint32_t(r - p->buffer) : 0; };
        // a node of the pool's list: its head, a request's node, or none (0x0010F1F8 zeroes a node it takes out)
        auto nodeAddr = [&](const sead::ListNode* n) -> uint32_t {
            if (!n)
                return 0;
            if (n == p->requests.end())
                return me;
            const auto* r = reinterpret_cast<const sead::TaskCreateRequest*>(
                reinterpret_cast<const char*>(n) - offsetof(sead::TaskCreateRequest, node));
            return requestAddr(r) + 0x94;
        };
        w.u32(0, nodeAddr(p->requests.back()));
        w.u32(4, nodeAddr(p->requests.front()));
        w.u32(8, uint32_t(p->requests.count));
        w.u32(0xC, requestAddr(p->freeHead));
        w.u32(0x10, bufferAddr);
        w.u32(0x14, uint32_t(p->capacity));
        const Writer b = img.block(p->buffer);
        for (int32_t i = 0; i < p->capacity; ++i) {
            const sead::TaskCreateRequest* r = &p->buffer[i];
            // +0x00 is one word: a listed request's task, a free one's link. Only that one of ours has been set.
            bool listed = false;
            for (const sead::ListNode* n = p->requests.front(); n && n != p->requests.end(); n = n->next)
                listed = listed || n == &r->node;
            if (!listed)
                b.sub(0x9C * i).u32(0, requestAddr(r->freeNext));
            else
                b.sub(0x9C * i).u32(0, r->task ? blockAddr(r->task) : 0);
        }
        const Writer e = b;
        writeCopiedArg(e.sub(4), first->arg, first->arg.result ? blockAddr(tm) + 0x94 : 0);
        e.u32(0x84, 0x006F550C);
        e.u32(0x88, firstAddr + 0x88);
        e.u32(0x8C, firstAddr + 0x88);
        e.u32(0x90, 0);
        e.u32(0x94, nodeAddr(first->node.prev));
        e.u32(0x98, nodeAddr(first->node.next));
    }
}


void writeTask(BlockImage& img, const sead::AudioTask& t) {
    const Writer w = img.block(&t);
    const uint32_t me = w.address();
    writeTaskBase(img, w, t, 0x006F7A30, 0x004A0910);
    writeSceneNode(w.sub(0x6C), t.node, 0x004A0910, 0x006F7800, me, 0x58);
    w.u8(0xBC, t.isInstance);
    w.u32(0xC0, blockAddr(t.name2));
    if (t.name2) {
        const Writer n = img.block(t.name2);
        n.u32(0, 0x006F5988);
        n.u32(4, 0x004A0924);
    }
}

BlockImage::Writer writeSceneTask(BlockImage& img, const sead::Task48D088& t, uint32_t vtable, uint32_t nameAddr) {
    const Writer w = img.block(&t);
    writeTaskBase(img, w, t, vtable, nameAddr);
    writeSceneNode(w.sub(0x6C), t.node, nameAddr, 0x006F7800, w.address(), 0x58);
    return w;
}

BlockImage::Writer writeTask(BlockImage& img, const sead::ControllerMgr& t) {
    const Writer w = writeSceneTask(img, t, 0x006F5360, 0x0048D46C);
    w.u8(0xBC, t.isInstance);
    return w;
}

// The root task (0x00103C10, 0x00105C7C): its name's text is the factory's, at 0x00103C58.
void writeTask(BlockImage& img, const sead::TaskRoot& t) {
    const Writer w = img.block(&t);
    const uint32_t me = w.address();
    writeTaskBase(img, w, t, 0x006ED7DC, 0x00103C58);
    for (const sead::MethodTreeNode* n : {&t.node0, &t.node1})
        if (n->name.cstr() != t.name.cstr()) {   // each node takes the task's name (0x00105D60, 0x00105DA0)
            std::fprintf(stderr, "tasks_image: a root task's node without the task's name\n");
            std::exit(2);
        }
    writeSceneNode(w.sub(0x6C), t.node0, 0x00103C58, 0x006F7840, me, 0x58);
    writeSceneNode(w.sub(0xBC), t.node1, 0x00103C58, 0x006F7840, me, 0x5C);
    w.u8(0x10C, t.m10C);
}

void writeTask(BlockImage& img, const sead::TaskRender& t) {
    const Writer w = img.block(&t);
    const uint32_t me = w.address();
    writeTaskBase(img, w, t, 0x006C7CA8, 0x0014CF5C);
    writeSceneNode(w.sub(0x6C), t.node0, 0x0014CF5C, 0x006F7820, me, 0x58);
    writeSceneNode(w.sub(0xBC), t.node1, 0x0014CF5C, 0x006F7820, me, 0x5C);
    writeSceneNode(w.sub(0x10C), t.node2, 0x0014CF5C, 0x006F7820, me, 0x60);
    writeSceneNode(w.sub(0x15C), t.node3, 0x0014CF5C, 0x006F7850, me, 0x68);
    w.u8(0x1AC, t.isInstance);
    w.ptr(0x1B0, t.m1B0);
    w.ptr(0x1B4, t.m1B4);
    w.ptr(0x1B8, t.m1B8);
    w.u32(0x1BC, t.faderSet ? t.faderSet->singletonDisposer.objectAddress3ds : 0);
    w.u32(0x1C0, t.captureFader ? t.captureFader->objectAddress3ds : 0);
    w.u32(0x1C4, me + 0x1D4);
    w.u32(0x1C8, uint32_t(t.m1C8));
    w.u32(0x1CC, uint32_t(t.m1CC));
    w.u32(0x1D0, uint32_t(t.m1D0));
    w.u8(0x210, t.m210);
    w.u8(0x211, t.m211);
    w.u32(0x214, t.m214);
    for (int i = 0; i < 3; ++i)
        w.u32(0x218 + 4 * i, t.m218[i]);
    w.u32(0x224, t.m224);
}

// The words a task's destruction changes, whole (the test compares them before and after): its tree links, its place
// in a list and its state, and each node's tree links.
void writeTaskLinks(BlockImage& img, const sead::TaskBase& t, const sead::MethodTreeNode* const* nodes, int nodeCount) {
    const Writer w = img.at(blockAddr(&t) + 0x10);
    w.u32(0, treeAddrTask(t.treeNode.parent));
    w.u32(4, treeAddrTask(t.treeNode.child));
    w.u32(8, treeAddrTask(t.treeNode.next));
    w.u32(0xC, treeAddrTask(t.treeNode.prev));
    const Writer l = img.at(blockAddr(&t) + 0x34);
    l.u32(0, mgrNodeAddr(t.mgrNode.prev));
    l.u32(4, mgrNodeAddr(t.mgrNode.next));
    l.u32(8, blockAddr(&t));
    l.u32(0xC, listHeadAddr(t.mgrNode.list));
    img.at(blockAddr(&t) + 0x60).u8(0, t.m60);
    if (sTestList) {
        const Writer h = img.at(sTestListAddr);
        h.u32(0, mgrNodeAddr(sTestList->startEnd.prev));
        h.u32(4, mgrNodeAddr(sTestList->startEnd.next));
        h.u32(8, uint32_t(sTestList->count));
    }
    for (int i = 0; i < nodeCount; ++i) {
        const Writer n = img.at(nodes[i]->objectAddress3ds + 0x10);
        n.u32(0, treeAddr(nodes[i]->treeNode.parent));
        n.u32(4, treeAddr(nodes[i]->treeNode.child));
        n.u32(8, treeAddr(nodes[i]->treeNode.next));
        n.u32(0xC, treeAddr(nodes[i]->treeNode.prev));
    }
}

}  // namespace objtest
