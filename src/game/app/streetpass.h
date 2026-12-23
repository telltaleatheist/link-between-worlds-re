// The game's StreetPass object (0x0029FAB4, 0x518 bytes at 0x00709EC0), which the first scene's prepare makes: the 20
// Shadow Links the game brings itself, and the part that receives others' (docs/streetpass.md). The binary has no type
// names; these names are ours.
#ifndef ALBW_GAME_APP_STREETPASS_H
#define ALBW_GAME_APP_STREETPASS_H

#include <cstdint>

#include "game/sead/disposer.h"
#include "game/sead/singleton.h"
#include "game/sead/thread.h"

namespace sead {
class Heap;
}

namespace albw {

// A Shadow Link of the game's own (0x40 bytes; the array constructor's 0x00370A9C, then 0x003C02E0).
struct DefaultShadowLink {
    static constexpr int32_t kMaxText = 10;   // characters kept of either text

    DefaultShadowLink();   // 0x00370A9C
    // 0x003C02E0: row `i` of the game's table at 0x00694940, then its two texts, from the message set "DefaultShadowLink"
    // when there is a message manager: "dsl_player_<i, two digits>", put at +0x10, and "dsl_user_name", put at +0x28.
    void load(int32_t i);
    void setName(const char16_t* text);     // 0x003706B0
    void setComment(const char16_t* text);  // 0x00370608: and +0x3E cleared

    uint8_t m00[0x10];       // +0x00
    char16_t name[12];       // +0x10
    char16_t comment[11];    // +0x28
    uint8_t m3E;             // +0x3E
    uint8_t m3F;             // +0x3F
};
static_assert(sizeof(DefaultShadowLink) == 0x40, "a default Shadow Link is 0x40 bytes on the 3DS");

// The SDK's message box (0x8C0 bytes with the game's byte at +0x8BC; vtable 0x006EFC04).
struct CecBox {
    // 0x003D0ECC: closed; without `deferred`, the box's own sizes written and the service asked for as well (0x003CEACC,
    // then 0x003D0FD8): +0x09 says whether it is there. The game always defers.
    explicit CecBox(bool deferred);
    // 0x003D0FA4, with 0x003D0E10: closed when it is open.
    ~CecBox();
    CecBox(const CecBox&) = delete;
    CecBox& operator=(const CecBox&) = delete;
    // 0x003CEACC: whether the service is started, by either of two flags of the SDK's.
    static int32_t serviceStarted();
    // FIX (A): nothing starts the console's service on a PC, so both flags stay 0.
    static uint8_t sStarted00714928;   // 0x00714928
    static int8_t sStarted0071589C;    // 0x0071589C, what 0x003D0FD8 reads

    // The SDK's own, 0x00714933 and 0x00714934: cleared with each box.
    static uint8_t sFlags00714933[2];

    // 0x004C5D80: the service's session started, once until finish().
    void start();
    // 0x004C63C4: the box `id` opened with its key, the service started again first when `again` (no caller asks). 0
    // opened; 1 no message, 2 not found, 3 another's box, 4 any other failure.
    int32_t open(uint32_t id, uint32_t key, bool again);
    // 0x004C6584: the open box deleted whole; whether the service said it did.
    bool deleteAll();
    // 0x004C62C4: the first message waiting to be sent whose user data is `saveId` deleted. Reading one (0x004C5DA8) is
    // not ported: ours keeps none, so with any it stops.
    void deleteSent(uint16_t saveId);
    // 0x004C6454
    void close();
    // 0x004C6478: the session ended, when start() began one.
    void finish();

    uint32_t m004 = 0;        // +0x004: the open box's id, 0 when closed
    uint8_t m008 = 0;         // +0x008: the service was asked for
    uint8_t m009 = 0;         // +0x009: written only without `deferred`
    uint8_t m00A = 0;         // +0x00A
    uint8_t m00B = 0;         // +0x00B
    uint16_t m1FC = 0;        // +0x1FC: 0x6262, written only without `deferred`
    uint16_t m3AC = 0;        // +0x3AC: the same
    uint32_t m3C0 = 0;        // +0x3C0: how many messages of the open box wait to be sent
    uint16_t m55C = 0;        // +0x55C: 0x6767
    uint32_t m87C[16] = {};   // +0x87C
    uint8_t m8BC = 0;         // +0x8BC (0x004C65A0)
};

// 0x00560AB8: whether a Shadow Link's record is good (docs/streetpass.md): 0 good, 1 a field out of range, 2 its flag
// at +0x32 set. With `filterName` the original also puts its name to the game's text filter (0x00539210), not ported.
int32_t checkShadowFields(const uint8_t* record, bool filterName);
// 0x00540270: the same for a record a save keeps, whose kind at +0x34 is -1 or more; 1 for the others.
int32_t checkSavedShadow(const uint8_t* record);
// 0x004F01F4: 1 for an item a Shadow Link may not carry (0, and 12 or more), else 0.
int32_t shadowItemBad(uint32_t item);

// The record after the box (0x40 bytes, 0x00328938).
struct CecRecord {
    uint8_t m00 = 1;
    uint32_t words[15] = {};   // +0x04
};

// One Shadow Link received (0x3C bytes, 0x002E2EDC): the 60 bytes a message carries.
struct ReceivedShadowLink {
    uint32_t words[15] = {};
};

class StreetPassReceiver;

// "Cross" (0x94 bytes, vtable 0x006DA4E4, 0x00297A04): the thread that asks the box, made here and started later.
class CrossThread : public sead::Thread {
public:
    static constexpr uint32_t k3dsSize = 0x94;
    CrossThread(sead::Heap* heap, StreetPassReceiver* owner_, uint32_t address3ds);
    // 0x00297A7C: a thread that was started told to quit and waited for, or only waited for once it has ended; then
    // sead::Thread's.
    ~CrossThread() override;
    void calc(sead::MessageQueue::Element message) override;   // slot +0x3C: 0x00297974. Not ported.

    StreetPassReceiver* owner;   // +0x8C
    uint8_t m90 = 0;             // +0x90
};

// The part that receives (0xDF8 bytes, 0x00152B6C; vtable 0x006C7F9C, a second at +0x18, 0x006CE244).
class StreetPassReceiver : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0xDF8;
    static constexpr int32_t kRing = 20;

    // `m10_` and `m14_`: 0 and 1 from its one caller. The disposer joins the current heap; "CecHeap" (0x28000 bytes) and
    // "CrossHeap" (0x5000, with the thread in it) are made in it.
    StreetPassReceiver(uint32_t m10_, uint8_t m14_, uint32_t address3ds);
    // 0x00152CB4: the box's destructor, then the disposer's. The two heaps go with the heap they are in.
    ~StreetPassReceiver() override = default;

    // 0x00152220: the message box deleted whole and the player's own Shadow Link forgotten, when the box opens. A save
    // made anew does this.
    void emptyBox();
    // 0x001520CC: the Shadow Link waiting to be sent for the file `saveId` deleted from the box.
    void deleteSent(uint16_t saveId);

    uint32_t m10;                     // +0x10
    uint8_t m14;                      // +0x14
    sead::Heap* cecHeap;              // +0x1C
    CecBox box{true};                 // +0x20
    CecRecord record;                 // +0x8E0
    // +0x920: the ring of what arrived, over `received`: its buffer, its size, its first and its count
    ReceivedShadowLink* ring;         // +0x920
    int32_t ringSize = kRing;         // +0x924
    uint32_t ringFirst = 0;           // +0x928
    uint32_t ringCount = 0;           // +0x92C
    ReceivedShadowLink received[kRing];   // +0x930
    uint8_t mDE0 = 1;                 // +0xDE0
    uint32_t mDE4 = 0;                // +0xDE4
    uint32_t mDE8 = 0;                // +0xDE8
    uint8_t mDEC = 0;                 // +0xDEC
    sead::Heap* crossHeap;            // +0xDF0
    CrossThread* thread = nullptr;    // +0xDF4
};

// The game's StreetPass managers: the one in play ("StreetPass challenge", 0x004C78E4), the file select's (StreetPass, below)
// and the staff roll's (0x002615BC), each kept in a pointer of its own. All three are made by 0x0019CE50 with a name.
class StreetPassMgr {
public:
    virtual ~StreetPassMgr() = default;
    // The virtual at +0x00: the shadows of a save slot's second part (+0xE00) taken in. The file select's manager has it
    // (StreetPass, 0x0019CDBC). The one in play's own, 0x004C6A08, is not ported, and the staff roll's (made by
    // 0x002615BC) has no class of ours: for them it stops the program; the tests answer it.
    virtual void takeShadows(const uint8_t* secondPart);
    static void (*sTakeShadows)(const uint8_t* secondPart);

    static StreetPassMgr* sPlay;        // 0x00709F30
    static StreetPassMgr* sStaffRoll;   // 0x0070A1A8
    // 0x004F042C: the one in play, else the file select's (StreetPass::sInstance), else the staff roll's; null with none.
    static StreetPassMgr* current();
};

// Fifty marks, a bit each (what they are is not traced: the player's 50 medals are as many).
struct StreetPassMarks {
    uint32_t m24[2];   // +0x24
};

// What a message reads at +0x5B0 of the manager in play. Its class is not traced.
struct StreetPassPlay5B0 {
    uint8_t m00[0x10];
    uint32_t m10;        // +0x10
    uint8_t m14[0x20];
    uint32_t m34;        // +0x34: how many quarters of a heart Link lost in it
    StreetPassMarks* m7C;   // +0x7C

    void mark(uint32_t number);   // 0x002E2074
};

// The manager in play (0x004C78E4; StreetPassMgr::sPlay is only ever one of these), as far as a message's words read it
// (docs/first-scene.md, "The words"). Its maker and its step are not ported.
class StreetPassPlay : public StreetPassMgr {
public:
    const DefaultShadowLink* link = nullptr;   // +0x51C: the Shadow Link the words speak of; none
    uint32_t m56C[2] = {};                     // +0x56C: a bit each; their count is what a tag puts in, 50 at the most
    StreetPassPlay5B0* m5B0 = nullptr;         // +0x5B0
    // 0x004C69DC: hearts Link lost, in quarters, are counted and marked. FIX (A): with no object the original reads through null.
    static void heartsLost(StreetPassPlay* self, uint16_t quarters);
};

// The object itself, the file select's manager: the list (vtable 0x006CE25C, 0x0019CE50, then the class's own 0x006DAF94), the
// disposer at +0x504 and the receiver at +0x514.
class StreetPass : public StreetPassMgr {
public:
    static constexpr uint32_t k3dsSize = 0x518;
    static constexpr uint32_t kDisposerOffset = 0x504;
    static constexpr int32_t kDefaults = 20;

    static StreetPass* sInstance;                                    // 0x00709EC0
    static sead::SingletonDisposer<StreetPass>* sSingletonDisposer_;   // 0x00709EC4
    // 0x0029FAB4: made once in `heap` (the current heap when null). With no room for it the original writes through null; with
    // none for the receiver, the object has none.
    static StreetPass* createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // the disposer's destructor (0x0029FB90) past its check: the instance let go

    // 0x0019CDBC: the 20 records of 0x38 bytes a slot keeps, each that is there and good unpacked over its entry of
    // `defaults`; the others' entries marked empty.
    void takeShadows(const uint8_t* secondPart) override;
    // 0x00152218: the receiver's emptyBox (runs on into 0x00152220).
    void emptyBox();
    // 0x001520C4: the receiver's deleteSent (runs on into 0x001520CC). A file deleted in the file select does this
    // (0x00293AE4, not ported).
    void deleteSent(uint16_t saveId);

    StreetPass(sead::Heap* disposerHeap, uint32_t address3ds);   // the disposer, then 0x0019CE50
    StreetPass() = default;   // one in no heap, for the tests: no rows, no receiver

    DefaultShadowLink defaults[kDefaults];              // +0x004
    sead::SingletonDisposer<StreetPass> singletonDisposer;   // +0x504
    StreetPassReceiver* receiver = nullptr;              // +0x514
};

}  // namespace albw

#endif
