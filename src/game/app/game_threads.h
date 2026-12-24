// The game's three worker threads, which the engine singleton's prepare makes and starts (0x0014A728): "BackgroundLoad",
// "Save" and "GameCoin", over a game thread class of their own on sead::Thread (docs/startup-world.md, "The game
// threads"). The binary has no type names; these names are ours, after the threads' own.
#ifndef ALBW_GAME_APP_GAME_THREADS_H
#define ALBW_GAME_APP_GAME_THREADS_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/delegate.h"
#include "game/sead/list.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/thread.h"
#include "game/sdk/os_sync.h"

namespace albw {

// The game thread (vtable 0x006D6988, a second at +0x18; 0xB0 bytes). Its loop takes messages without waiting (+0x6C
// is 1), so its calc runs whether or not a message came: the thread's work (slot +0x48), then, when asked (+0x8F), a
// wait on the event at +0xA8 until slot +0x44 signals it.
class GameThread : public sead::Thread {
public:
    // 0x0025D640: sead::Thread's with the quit message 0x7FFFFFFF and +0x6C the opposite of `waitForMessages`.
    GameThread(const char* name, sead::Heap* heap, int32_t priority, uint32_t stackSize, int32_t queueSize,
               bool waitForMessages, uint32_t address3ds);
    // 0x0025D6E4 (Save's slot, 0x0025D6E0, enters one instruction early; GameCoin's, 0x0034B33C, branches here): a
    // started thread taken out of the parked list (0x001E26CC) and told to quit and waited for (slot +0x24), or, once
    // it has ended, waited for (0x0049BE50); then sead::Thread's.
    ~GameThread() override;

    // Slot +0x14 (0x0049BD40): +0x8C set, then sead::Thread's (0x0049BD4C).
    bool start() override;
    // Slot +0x3C (0x0025D5C8): quit when asked (+0x8D), else the work, then the wait when asked.
    void calc(sead::MessageQueue::Element message) override;
    // Slot +0x44 (0x0025D624): the event at +0xA8 signaled and +0x8E cleared.
    virtual void resume();
    // Slot +0x48: the thread's work (pure here).
    virtual void work() = 0;

    // 0x0025D598: once started and not asked to quit, the thread parks in the list at 0x007125B0 (0x001E2664).
    void park();

    uint8_t started = 0;      // +0x8C: set by the start
    uint8_t quitAsked = 0;    // +0x8D
    uint8_t waiting = 0;      // +0x8E: waiting on +0xA8
    uint8_t waitAfterWork = 0;   // +0x8F
    sead::TListNode<GameThread> node90{this};   // +0x90: its place in 0x007125B0's list at +0x10
    sead::TListNode<GameThread> node98{this};   // +0x98: in its list at +0x20
    nn::os::LightEvent eventA0;   // +0xA0: what a parked thread waits on
    nn::os::LightEvent eventA8;   // +0xA8: what a thread waits on after its work
};

// What the background loading is asked for (0x40 bytes): the load, and who does it, told on that thread.
struct LoadRequest : sead::ResourceLoadArg {
    sead::IDelegate1<const sead::ResourceLoadArg*>* loader = nullptr;   // +0x3C
};

// "BackgroundLoad" (vtable 0x006E8FB0, 0x110 bytes, priority 0xF, on processor 1): one request at a time, run by its work
// (docs/world-frame.md, "Read ahead").
class BackgroundLoadThread : public GameThread {
public:
    static constexpr uint32_t k3dsSize = 0x110;
    static const char kEmptyPath[];   // 0x006C57E0
    static const char kWorld[];       // 0x006A450C: "World"

    BackgroundLoadThread(sead::Heap* heap, uint32_t address3ds);   // 0x003AE8B8
    // 0x003AEAD8: its lock (0x0049116C, a member), then the game thread's. The deleting form (0x003AEAAC, vtable slot
    // +0x04) is never called: a heap's destruction calls slot +0x00.
    ~BackgroundLoadThread() override = default;
    // 0x003AEAAC, the deleting form (vtable slot +0x04): the destructor, then the memory given back (0x0058FA5C).
    // Never called; preserved.
    static void destroyAndFree(BackgroundLoadThread* thread);
    // Slot +0x48 (0x003AE744): a request made (+0x10C 1) is run; then the thread parks (0x0025D598).
    void work() override;
    // 0x003AE7F4: `asked` taken and the thread told. It runs once the parked threads are woken next (wakeAll).
    void request(const LoadRequest& asked);
    // 0x003AE7C4: 4 ms slept again and again until there is no request (+0x10C). It wakes no parked thread itself.
    void waitIdle();

    sead::CriticalSection cs;          // +0xB0
    LoadRequest asked;                 // +0xCC: as the constructor leaves it, no path, in the archive kWorld
    uint8_t requestState = 0;          // +0x10C: 1 made, 2 running, 0 none
};

// "Save" (vtable 0x006D6928, 0xB4 bytes, priority 0x12).
class SaveThread : public GameThread {
public:
    static constexpr uint32_t k3dsSize = 0xB4;
    SaveThread(sead::Heap* heap, uint32_t address3ds);   // 0x0025D488
    // Slot +0x48 (0x0025C280): the state's work (src/game/app/save_thread.cpp, docs/saves.md).
    void work() override;

    // The requests (88 bytes each): when idle, the state set, and a waiting thread resumed (slot +0x44) and put in the
    // busy array (0x002DF504); 1, or 0 when it was busy.
    bool askFormat();        // 0x0025D3D8: state 1
    bool askMount();         // 0x0025D328: state 2
    bool askLoad();          // 0x0025D430: state 3
    bool askWriteSlot();     // 0x0025D380: state 5
    bool askWriteCommon();   // 0x0025C464: state 6

    uint32_t state = 0;   // +0xB0: 0 idle; 1 format, 2 mount, 3 load, 4 new save, 5 write a slot, 6 write the common file

private:
    bool ask(uint32_t newState);
    void formatState();       // state 1 (0x0025C2B4, in the work)
    void mountState();        // 0x0025C4BC
    void loadState();         // 0x0025C9CC
    void newSaveState();      // 0x0025CF08
    void writeSlotState();    // 0x0025C5FC
    void writeCommonState();  // 0x0025C32C
    void endSave(bool made);  // 0x0025C92C
    void makeSlotFile(const char* path, const uint8_t* data);   // 0x006522F4
};

// "GameCoin" (vtable 0x006E30F8, 0xB8 bytes, priority 0x13): the console's Play Coins.
class GameCoinThread : public GameThread {
public:
    static constexpr uint32_t k3dsSize = 0xB8;
    GameCoinThread(sead::Heap* heap, uint32_t address3ds);   // 0x0034B2BC
    // Slot +0x14 (0x0034B278): +0xB1 cleared, +0x8C set, then sead::Thread's.
    bool start() override;
    // Slot +0x44 (0x0034B28C): into the busy threads' array (0x002DF504), then the wait at +0xA8 signaled.
    void resume() override;
    // Slot +0x48 (0x0034B1DC): the coin library opened; a spend asked for (+0xB1) is made, else the count is read
    // (+0xB2, 0 on a failure; +0xB0 set); the library closed; then the thread waits at +0xA8 to be resumed, and leaves the
    // busy threads' array (0x002DF44C).
    void work() override;
    // 0x0034B258: the next work reads the count. Its one caller, 0x001CB9E0, is not ported.
    void askCount() {
        spendAsked = 0;
        countRead = 0;
    }
    // 0x0034B268: the next work spends `amount_` coins. Its one caller, 0x001CB460, asks for 1 (a hint).
    void askSpend(uint16_t amount_) {
        spendAsked = 1;
        amount = amount_;
    }

    uint8_t countRead = 0;    // +0xB0: set when a read has given the count
    uint8_t spendAsked = 0;   // +0xB1
    uint16_t count = 0;       // +0xB2: the coins, as the library last gave them
    uint16_t amount = 1;      // +0xB4: the coins a spend takes
};

}  // namespace albw

#endif
