// The 3DS kernel's scheduling of the game's threads (kernel.h; docs/native-objects.md, "Threads").
#include "game/sdk/kernel.h"

#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"

namespace albw {
namespace sdk {
namespace kernel {

namespace {

struct GameThread {
    enum class State { Runnable, Waiting, Ended };

    uint32_t handle = 0;
    int32_t priority = 0;
    State state = State::Runnable;
    uint64_t order = 0;   // place among the runnable threads of its priority: the lowest goes first
    // What a waiting thread waits for: a signal on an address, a thread's end, or only its timeout.
    const int32_t* waitAddress = nullptr;
    uint32_t waitHandle = 0;
    bool timed = false;
    uint64_t wakeAt = 0;
    uint64_t waitOrder = 0;   // order of waiting on the same address
    std::condition_variable turn;   // signalled when the thread is given the core
    void (*entry)(void*) = nullptr;
    void* argument = nullptr;
    bool closed = false;   // its handle closed (svc 0x23): no longer found by its handle
};

struct Core {
    std::mutex lock;
    std::vector<GameThread*> threads;   // threads[0] is the main thread once adopted
    GameThread* running = nullptr;
    uint64_t now = 0;
    uint64_t nextOrder = 1;
    void (*setup)() = nullptr;
};

// Made once and never destroyed: host threads still waiting for the core when the program ends keep using it.
Core& core() {
    static Core* c = new Core;
    return *c;
}

thread_local GameThread* tSelf = nullptr;

[[noreturn]] void stop(const char* line) { stopProgram(kExitAllThreadsWait, line); }

// The calling host thread's game thread. The first host thread to ask becomes the main thread, at the priority the
// exheader gives it (ctr_host.h's kMainThreadPriority), holding the core.
GameThread* self(Core& c) {
    if (tSelf)
        return tSelf;
    if (!c.threads.empty())
        stop("the kernel: a host thread that is not one of the game's threads asked for a game thread's service");
    GameThread* t = new GameThread;
    t->priority = kMainThreadPriority;
    t->order = c.nextOrder++;
    c.threads.push_back(t);
    c.running = t;
    tSelf = t;
    return t;
}

void makeRunnable(Core& c, GameThread* t) {
    t->state = GameThread::State::Runnable;
    t->waitAddress = nullptr;
    t->waitHandle = 0;
    t->timed = false;
    t->order = c.nextOrder++;
}

GameThread* bestRunnable(Core& c) {
    GameThread* best = nullptr;
    for (GameThread* t : c.threads)
        if (t->state == GameThread::State::Runnable &&
            (!best || t->priority < best->priority || (t->priority == best->priority && t->order < best->order)))
            best = t;
    return best;
}

// Hands the core to the thread that should hold it now, and returns when the caller holds it again (at once when the
// caller is still the one). With no thread runnable, virtual time moves to the earliest timeout and the threads due
// then become runnable, in the order of their timeouts.
void reschedule(Core& c, std::unique_lock<std::mutex>& held, GameThread* me) {
    GameThread* best = bestRunnable(c);
    if (!best) {
        GameThread* first = nullptr;
        for (GameThread* t : c.threads)
            if (t->state == GameThread::State::Waiting && t->timed && (!first || t->wakeAt < first->wakeAt))
                first = t;
        if (!first)
            stop("every game thread is waiting with no timeout: the 3DS would hang here");
        c.now = first->wakeAt;
        for (;;) {
            GameThread* due = nullptr;
            for (GameThread* t : c.threads)
                if (t->state == GameThread::State::Waiting && t->timed && t->wakeAt <= c.now &&
                    (!due || t->wakeAt < due->wakeAt))
                    due = t;
            if (!due)
                break;
            makeRunnable(c, due);
        }
        best = bestRunnable(c);
    }
    if (best != c.running) {
        c.running = best;
        best->turn.notify_one();
    }
    if (me->state != GameThread::State::Ended)
        me->turn.wait(held, [&] { return c.running == me; });
}

GameThread* threadOfHandle(Core& c, uint32_t handle) {
    for (GameThread* t : c.threads)
        if (t->handle == handle && t != c.threads[0] && !t->closed)
            return t;
    return nullptr;
}

void threadMain(GameThread* t) {
    Core& c = core();
    tSelf = t;
    {
        std::unique_lock<std::mutex> held(c.lock);
        t->turn.wait(held, [&] { return c.running == t; });
    }
    if (c.setup)
        c.setup();
    t->entry(t->argument);
    std::unique_lock<std::mutex> held(c.lock);
    t->state = GameThread::State::Ended;
    for (GameThread* w : c.threads)
        if (w->state == GameThread::State::Waiting && w->waitHandle == t->handle && w->waitAddress == nullptr &&
            !w->timed)
            makeRunnable(c, w);
    reschedule(c, held, t);
}

}  // namespace

bool createThread(void (*entry)(void*), void* argument, int32_t priority, uint32_t handle) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    GameThread* me = self(c);
    if (priority < 0 || priority > kLowestPriority)
        return false;
    GameThread* t = new GameThread;
    t->handle = handle;
    t->priority = priority;
    t->entry = entry;
    t->argument = argument;
    t->order = c.nextOrder++;
    c.threads.push_back(t);
    std::thread(threadMain, t).detach();
    reschedule(c, held, me);
    return true;
}

void arbitrateAddress(int32_t* address, Arbitration type, int32_t value) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    GameThread* me = self(c);
    if (type == Arbitration::WaitIfLessThan) {
        if (*address >= value)
            return;
        me->state = GameThread::State::Waiting;
        me->waitAddress = address;
        me->waitOrder = c.nextOrder++;
        reschedule(c, held, me);
        return;
    }
    // Signal: the waiters of the highest priority first, the earliest to wait first among equals.
    for (int32_t woken = 0; value < 0 || woken < value; ++woken) {
        GameThread* next = nullptr;
        for (GameThread* t : c.threads)
            if (t->state == GameThread::State::Waiting && t->waitAddress == address &&
                (!next || t->priority < next->priority ||
                 (t->priority == next->priority && t->waitOrder < next->waitOrder)))
                next = t;
        if (!next)
            break;
        makeRunnable(c, next);
    }
    reschedule(c, held, me);
}

void sleepThread(int64_t ns) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    GameThread* me = self(c);
    if (ns < 0)
        stop("the kernel: a sleep of a negative time, which the 3DS's kernel's handling of was not read");
    if (ns == 0) {
        me->order = c.nextOrder++;   // behind the others of its priority
    } else {
        me->state = GameThread::State::Waiting;
        me->timed = true;
        me->wakeAt = c.now + static_cast<uint64_t>(ns);
    }
    reschedule(c, held, me);
}

void waitThread(uint32_t handle) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    GameThread* me = self(c);
    GameThread* t = threadOfHandle(c, handle);
    if (!t)
        stop("the kernel: a wait on a handle that is no thread the game started");
    if (t->state == GameThread::State::Ended)
        return;
    me->state = GameThread::State::Waiting;
    me->waitHandle = handle;
    reschedule(c, held, me);
}

void closeThread(uint32_t handle) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    self(c);
    GameThread* t = threadOfHandle(c, handle);
    if (!t)
        stop("the kernel: a handle closed that is no thread the game started");
    if (t->state != GameThread::State::Ended)
        stop("the kernel: a running thread's handle closed, which is not modelled");
    t->closed = true;   // the record stays: its host thread may still be finishing
}

uint32_t currentThreadHandle() {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    return self(c)->handle;
}

const void* currentThreadToken() {
    if (tSelf)
        return tSelf;
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    return self(c);
}

uint32_t handleOfToken(const void* token) { return static_cast<const GameThread*>(token)->handle; }

uint64_t virtualTimeNs() {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    return c.now;
}

void setThreadSetup(void (*setup)()) {
    Core& c = core();
    std::unique_lock<std::mutex> held(c.lock);
    c.setup = setup;
}

}  // namespace kernel
}  // namespace sdk
}  // namespace albw
