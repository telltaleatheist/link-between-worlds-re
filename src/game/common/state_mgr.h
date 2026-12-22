// The game's state machines: a state number, a frame count, and for each state an enter, a per-frame and an exit
// handler of the owner's (docs/sound.md, "The state machine itself"). The game has one copy of this code per owner
// class (upstream counts 303 of the change function alone, byte for byte the same); here it is one template. The
// name StateMgr is upstream's, not the binary's.
#ifndef ALBW_GAME_COMMON_STATE_MGR_H
#define ALBW_GAME_COMMON_STATE_MGR_H

#include <cstddef>
#include <cstdint>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace albw {

// A state's line in a log (12 bytes), as far as its two writers write it.
struct StateLogLine {
    uint32_t m00 = 0;
    int32_t frame = 0;   // +0x04: the frames in the state
    uint32_t m08 = 0;
};
struct StateLogA {
    void setFrame(int32_t frame, int32_t line) { lines[line].frame = frame; }   // 0x004A1CC8
    StateLogLine* lines = nullptr;   // +0x38
};
struct StateLogB {
    void setFrame(int32_t frame, int32_t line) { lines[line].frame = frame; }   // 0x004A66FC
    StateLogLine* lines = nullptr;   // +0x24
};

// What a machine logs its states to, as far as 0x00352210 reads it; its maker is not found.
struct StateTimeline {
    void logFrame(int32_t line, float frame);   // 0x00352210: told to each of the two it has, when that one is on

    StateLogA* m20 = nullptr;   // +0x20
    StateLogB* m24 = nullptr;   // +0x24
    uint8_t m3B = 0;       // +0x3B: whether +0x20 is told
    uint8_t m3C = 0;       // +0x3C: whether +0x24 is
};

// The part every owner's machine shares (0x0010A794 builds it).
class StateMgrBase {
public:
    using Name = sead::FixedSafeString<24>;
    static constexpr uint32_t kName3dsSize = 0x24;

    StateMgrBase() = default;   // 0x0010A794
    StateMgrBase(const StateMgrBase&) = delete;
    StateMgrBase& operator=(const StateMgrBase&) = delete;

    // 0x0010BEC4: the text copied into name `i` (name 0 when `i` is past the names), cut to 23 characters.
    void setStateName(int32_t i, const sead::SafeString& text, uint32_t faultAt);

    // The builders' inlined `new Name[count]` from the current heap (0x0010CEE0 with the array's cookie, 8 bytes:
    // the element's size and the count): the names are kept only when the heap had room.
    void allocNames(uint8_t count);

    uint32_t count = 0;        // +0x00: frames in the current state, 0 on a change
    int8_t current = -1;       // +0x04: -1 before the first change
    int8_t previous = -1;      // +0x05: the state before the last change (upstream: `next`)
    uint8_t stateCount = 0;    // +0x06
    int32_t nameNum = 0;       // +0x08
    Name* names = nullptr;     // +0x0C
    StateTimeline* timeline = nullptr;   // +0x10: a logger of state changes; nothing the port runs sets it
};

// The machine of one owner class. Its three tables are pointers to the owner's member functions, null where a state
// has no handler. The exit handler is called with the state being changed to (it is in r1 at the call; whether any
// handler reads it is not checked).
template <class Owner>
class StateMgr : public StateMgrBase {
public:
    using Func = void (Owner::*)();
    using ExitFunc = void (Owner::*)(int32_t next);

    // The builders' inlined allocation of the tables (0x0010BA78, operator new[] from the current heap): one block of
    // 2 * stateCount entries for `enter` and `execute` (execute is its second half), filled with `enterAll`, then one
    // of stateCount for `exit`, filled with `exitAll`. On the 3DS a null block is written through; ours stops there
    // (FIX (A)) at the instruction the builder names.
    void allocTables(uint8_t states, Func enterAll, ExitFunc exitAll, uint32_t faultEnter, uint32_t faultExit) {
        stateCount = states;
        void* both = sead::allocFromCurrentHeap(2u * 8u * states, 2u * states * sizeof(Func));
        if (!both)
            originalFaults(faultEnter, "no room for the state tables");
        enter = static_cast<Func*>(both);
        execute = enter + states;
        for (uint32_t i = 0; i < 2u * states; ++i)
            new (&enter[i]) Func(enterAll);
        void* ex = sead::allocFromCurrentHeap(8u * states, states * sizeof(ExitFunc));
        if (!ex && states > 0)
            originalFaults(faultExit, "no room for the exit table");
        exit = static_cast<ExitFunc*>(ex);
        for (uint32_t i = 0; i < states; ++i)
            new (&exit[i]) ExitFunc(exitAll);
    }

    // The change of state (0x0010BB50, 0x0010BC94, 0x0010CF7C, one per owner): the old state's exit handler, then
    // the new state with the count at 0, then the new state's enter handler.
    void changeState(int8_t next) {
        if (current != -1 && exit[current])
            (owner->*exit[current])(next);
        const int8_t old = current;
        current = next;
        count = 0;
        previous = old;
        if (timeline)
            notPorted(0x0010BEB4);   // the change logged by name; only a logger nothing sets reaches it
        if (enter[current])
            (owner->*enter[current])();
    }

    // The state's per-frame handler, then the frames counted (inline in 0x0026E08C and 0x004258DC). FIX (A): a state with
    // no handler is called through null, at `reader`.
    void executeState(uint32_t reader) {
        if (!execute[current])
            originalFaults(reader, "a state with no handler run");
        (owner->*execute[current])();
        ++count;
        if (timeline)
            timeline->logFrame(1, float(count));
    }

    Owner* owner = nullptr;      // +0x14
    Func* enter = nullptr;       // +0x18
    Func* execute = nullptr;     // +0x1C: the per-frame handler (executeState)
    ExitFunc* exit = nullptr;    // +0x20
};

}  // namespace albw

#endif
