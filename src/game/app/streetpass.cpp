// The game's StreetPass object, decompiled by hand (streetpass.h).
#include "game/app/streetpass.h"

#include <cstring>
#include <new>

#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/message/msg_mgr.h"
#include "game/sdk/cec.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

StreetPassMgr* StreetPassMgr::sPlay;
StreetPassMgr* StreetPassMgr::sStaffRoll;
StreetPass* StreetPass::sInstance;
sead::SingletonDisposer<StreetPass>* StreetPass::sSingletonDisposer_;
uint8_t CecBox::sStarted00714928;
int8_t CecBox::sStarted0071589C;
uint8_t CecBox::sFlags00714933[2];

namespace {

// The game's message box and its key, the same at each open (0x00152234, 0x00152238).
constexpr uint32_t kBoxId = 0x00000EC3, kBoxKey = 0x1B95A30C;

// The length both texts are cut to: up to 0x40000 characters are counted, and a longer text is empty.
int32_t textLength(const char16_t* text) {
    for (int32_t n = 0; n <= 0x40000; ++n)
        if (!text[n])
            return n <= DefaultShadowLink::kMaxText ? n : DefaultShadowLink::kMaxText;
    return 0;
}

void setText(char16_t* out, const char16_t* text) {
    const int32_t n = textLength(text);
    std::memcpy(out, text, size_t(n) * sizeof(char16_t));   // 0x0010E3C4
    out[n] = 0;
}

// A found message's text, null when it has none. FIX (A): one with no 0 before its file's end reads on in the original,
// from `reader`.
const char16_t* textOf(const FoundMessage& found, uint32_t reader) {
    if (!found.text)
        return nullptr;
    const uint16_t* p = found.text;
    for (int32_t n = 0; n <= 0x40000; ++n, ++p) {
        if (p >= found.textEnd)
            originalFaults(reader, "a default Shadow Link's text read past the end of its file");
        if (!*p)
            break;
    }
    return reinterpret_cast<const char16_t*>(found.text);
}

}  // namespace

// 0x00370A9C
DefaultShadowLink::DefaultShadowLink() {
    std::memset(static_cast<void*>(this), 0, sizeof *this);
    m00[6] = 0xFF;
    m00[0xC] = 1;
    m00[0xD] = 1;
}

// 0x003706B0
void DefaultShadowLink::setName(const char16_t* text) {
    name[10] = 0;
    setText(name, text);
}

// 0x00370608
void DefaultShadowLink::setComment(const char16_t* text) {
    m3E = 0;
    comment[10] = 0;
    setText(comment, text);
}

// 0x003C02E0
void DefaultShadowLink::load(int32_t i) {
    const char16_t *nameText = nullptr, *commentText = nullptr;
    if (const MsgMgr* const messages = MsgMgr::sInstance) {
        const sead::SafeString file("DefaultShadowLink");                               // 0x00709EA8
        const sead::FormatFixedSafeString<32> label("%s%02d", "dsl_player_", int(i));   // 0x00694E40, 0x00709EB0
        FoundMessage found;
        if (messages->findMessage(&found, file, sead::SafeString(label.cstr())))   // 0x005826A4
            nameText = textOf(found, 0x003706F0);
        if (messages->findMessage(&found, file, sead::SafeString("dsl_user_name")))   // 0x00709EB8
            commentText = textOf(found, 0x0037064C);
    }
    std::memcpy(static_cast<void*>(this), gameTables().defaultShadowLinks[i], sizeof *this);
    if (nameText)
        setName(nameText);
    if (commentText)
        setComment(commentText);
}

// 0x004F01F4
int32_t shadowItemBad(uint32_t item) { return item >= 1 && item < 12 ? 0 : 1; }

// 0x00560AB8
int32_t checkShadowFields(const uint8_t* record, bool filterName) {
    const uint32_t w = albw_ctr::le32(record);
    if ((w & 0x1F) - 3 >= 0x12)   // health: 3 to 20
        return 1;
    for (uint32_t at = 7; at <= 13; at += 2)
        if ((w >> at & 3) > 2)
            return 1;
    const uint32_t first = w >> 15 & 0x1F, second = w >> 20 & 0x1F;
    if (first >= 29 || second >= 29)
        return 1;
    if ((w >> 11 & 3) != 1 && first != 0 && shadowItemBad(first))
        return 1;
    if ((w >> 13 & 3) != 1 && second != 0 && shadowItemBad(second))
        return 1;
    if (w >> 26 > 50)   // challenges
        return 1;
    if (record[0x32] != 0)
        return 2;
    if (filterName)
        notPorted(0x00539210);
    return 0;
}

// 0x00540270
int32_t checkSavedShadow(const uint8_t* record) {
    return int8_t(record[0x34]) < -1 ? 1 : checkShadowFields(record, false);
}

namespace {

// 0x0037081C: a record's fields laid out in an entry, over what it had.
void unpackShadow(DefaultShadowLink& entry, const uint8_t* record) {
    std::memset(static_cast<void*>(&entry), 0, sizeof entry);
    uint8_t* const e = entry.m00;
    e[6] = 0xFF;
    e[0xC] = 1;
    e[0xD] = 1;
    const uint32_t w = albw_ctr::le32(record);
    e[2] = uint8_t(w >> 25 & 1);
    e[7] = uint8_t(w >> 26);
    e[8] = uint8_t((w & 0x1F) << 2);   // health, in quarter hearts
    e[9] = uint8_t(w >> 5 & 3);
    for (uint32_t i = 0; i < 4; ++i)
        e[0xA + i] = uint8_t(w >> (7 + 2 * i) & 3);
    e[0xE] = uint8_t(w >> 15 & 0x1F);
    e[0xF] = uint8_t(w >> 20 & 0x1F);
    entry.setName(reinterpret_cast<const char16_t*>(record + 4));
    entry.setComment(reinterpret_cast<const char16_t*>(record + 0x1C));
    entry.m3E = record[0x32];
}

// 0x00370754: the same, and the flags of the record's +0x36 and its kind.
void takeShadow(DefaultShadowLink& entry, const uint8_t* record) {
    unpackShadow(entry, record);
    const uint32_t flags = albw_ctr::le16(record + 0x36);
    entry.m00[1] = uint8_t(flags >> 15 & 1);
    entry.m00[3] = uint8_t(flags >> 13 & 1);
    entry.m00[4] = uint8_t(flags >> 12 & 1);
    entry.m00[5] = uint8_t(flags >> 14 & 1);
    entry.m00[6] = record[0x34];
}

}  // namespace

// 0x0019CDBC
void StreetPass::takeShadows(const uint8_t* secondPart) {
    for (int32_t i = 0; i < kDefaults; ++i) {
        DefaultShadowLink& entry = defaults[i];
        const uint8_t* const record = secondPart + 0x38 * i;
        entry.m00[6] = 0xFF;
        entry.m00[5] = 0;
        if (int8_t(record[0x34]) >= 0) {
            if (checkSavedShadow(record) == 0)
                takeShadow(entry, record);
            else
                entry.m00[6] = 0xFF;
        }
        if (int8_t(entry.m00[6]) < 0) {
            entry.m00[6] = 0xFF;
            entry.m00[5] = 0;
        }
    }
}

// 0x003CEACC
int32_t CecBox::serviceStarted() {
    if (sStarted00714928 != 0)
        return 1;
    return sStarted0071589C != 0;   // 0x003D0FD8
}

// 0x003D0ECC
CecBox::CecBox(bool deferred) {
    sFlags00714933[0] = 0;
    sFlags00714933[1] = 0;
    if (deferred)
        return;
    m1FC = 0x6262;
    m3AC = 0x6262;
    m55C = 0x6767;
    m004 = 0;
    serviceStarted();   // its answer is not used
    m009 = sStarted0071589C != 0;
    m008 = 1;
}

// 0x003D0E10. The SDK tells an open box by a flag of its own (0x00714930); ours by the box's id. Its flag at 0x00714931 has a
// call that is under way in the service stopped (0x003CEAF8): ours has none. The two buffers its flags at 0x00714933 give
// back (0x003D225C) are never made in ours.
CecBox::~CecBox() {
    if (m004 != 0)
        cecService().close();   // 0x003CFDB4
    m004 = 0;
    sFlags00714933[0] = 0;
    sFlags00714933[1] = 0;
    m008 = 0;
}

// 0x004C5D80: the session is started with the receiver's +0x18 (0x003CE8AC), which ours has no use for.
void CecBox::start() {
    if (m8BC)
        return;
    cecService().start();
    m8BC = 1;
}

// 0x004C63C4
int32_t CecBox::open(uint32_t id, uint32_t key, bool again) {
    if (again)
        cecService().restart();
    const uint32_t box = (id & ~0x00F00000u) << 8;   // 0x003CEBD8
    uint32_t sent = 0;
    const uint32_t result = cecService().open(box, key, &sent);
    const bool failed = (result & 0x80000000u) != 0;
    m004 = failed ? 0 : box;   // the SDK's writes into the box
    m3C0 = failed ? 0 : sent;
    if (!failed)
        return 0;
    if (result == cec_result::kNotFound)
        return 2;
    if (result == cec_result::kWrongBox)
        return 3;
    return result == cec_result::kNoMessage ? 1 : 4;
}

// 0x004C6584
bool CecBox::deleteAll() {
    const uint32_t result = cecService().deleteBox();
    m004 = 0;   // closed by the SDK after, whatever the delete gave
    m3C0 = 0;
    return (result & 0x80000000u) == 0;
}

// 0x004C62C4
void CecBox::deleteSent(uint16_t) {
    if (m3C0 != 0)
        notPorted(0x004C5DA8);
}

// 0x004C6454 (0x00564034: whether the box is open)
void CecBox::close() {
    if (m004 == 0)
        return;
    cecService().close();
    m004 = 0;
    m3C0 = 0;
}

// 0x004C6478
void CecBox::finish() {
    if (!m8BC)
        return;
    m8BC = 0;
    cecService().finalize();
}

// 0x00152220: the delete's answer is not looked at. The ring of what has arrived is left as it is.
void StreetPassReceiver::emptyBox() {
    box.start();
    const int32_t opened = box.open(kBoxId, kBoxKey, false);
    mDEC = uint8_t(opened);
    if (opened == 0) {
        box.deleteAll();
        record.m00 = 1;
        for (uint32_t& word : record.words)
            word = 0;
    }
    box.close();
    box.finish();
}

// 0x001520CC
void StreetPassReceiver::deleteSent(uint16_t saveId) {
    box.start();
    const int32_t opened = box.open(kBoxId, kBoxKey, false);
    mDEC = uint8_t(opened);
    if (opened == 0)
        box.deleteSent(saveId);
    box.close();
    box.finish();
}

// 0x00152218. FIX (A): with no receiver the original reads through null at 0x004C5D88.
void StreetPass::emptyBox() {
    if (!receiver)
        originalFaults(0x004C5D88, "a StreetPass object with no receiver: its box is read through null");
    receiver->emptyBox();
}

// 0x001520C4. FIX (A): the same.
void StreetPass::deleteSent(uint16_t saveId) {
    if (!receiver)
        originalFaults(0x004C5D88, "a StreetPass object with no receiver: its box is read through null");
    receiver->deleteSent(saveId);
}

// 0x00297A04; the name's text is at 0x00297A6C.
CrossThread::CrossThread(sead::Heap* heap, StreetPassReceiver* owner_, uint32_t address3ds)
    : Thread("Cross", heap, {0xB, 1, 0x7FFFFFFF, 0x1000, 0x20}, address3ds), owner(owner_) {}

// 0x00297A7C
CrossThread::~CrossThread() {
    if (m78 == 0)
        return;
    if (m78 == 3 || m78 == 4)
        Thread::waitDone();   // 0x0049BE50
    else
        Thread::quitAndWaitDone(true);   // slot +0x24
}

void CrossThread::calc(sead::MessageQueue::Element) { notPorted(0x00297974); }

// 0x00152B6C; the heaps' names are at 0x00694938 and 0x00152CA8.
StreetPassReceiver::StreetPassReceiver(uint32_t m10_, uint8_t m14_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), m10(m10_), m14(m14_),
      cecHeap(sead::ExpHeap::create(0x28000, "CecHeap", nullptr, 1, false)), ring(received),
      crossHeap(sead::ExpHeap::create(0x5000, "CrossHeap", nullptr, 1, false)) {
    if (void* block = sead::allocFromHeap(CrossThread::k3dsSize, crossHeap, 4, sizeof(CrossThread)))
        thread = new (block) CrossThread(crossHeap, this, sead::Heap::address3ds(block));
}

// 0x004F042C
StreetPassMgr* StreetPassMgr::current() {
    if (sPlay)
        return sPlay;
    return StreetPass::sInstance ? StreetPass::sInstance : sStaffRoll;
}

void (*StreetPassMgr::sTakeShadows)(const uint8_t*) = [](const uint8_t*) {
    if (sPlay)
        notPorted(0x004C6A08);   // the one in play's own
    notPorted(0x002615BC);       // the staff roll's manager: no class of ours
};
void StreetPassMgr::takeShadows(const uint8_t* secondPart) { sTakeShadows(secondPart); }

// 0x0019CE50: each entry's +0x05 and +0x06 are kept over its row.
StreetPass::StreetPass(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds + kDisposerOffset) {
    for (int32_t i = 0; i < kDefaults; ++i) {
        DefaultShadowLink& e = defaults[i];
        const uint8_t m05 = e.m00[5], m06 = e.m00[6];
        e.load(i);
        e.m00[6] = m06;
        e.m00[5] = m05;
    }
}

// 0x0029FAB4
StreetPass* StreetPass::createInstance(sead::Heap* heap) {
    if (sInstance)
        return sInstance;
    void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(StreetPass));
    if (!block)   // FIX (A): the disposer is made at +0x504 whether there is a block or not
        originalFaults(0x0010DA88, "no room for the StreetPass object: its disposer is written through null");
    StreetPass* s = new (block) StreetPass(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &s->singletonDisposer;
    // 0x0010BAB4: from the current heap, whatever `heap` is
    void* part = sead::allocFromCurrentHeap(StreetPassReceiver::k3dsSize, sizeof(StreetPassReceiver));
    s->receiver = part ? new (part) StreetPassReceiver(0, 1, sead::Heap::address3ds(part)) : nullptr;
    sInstance = s;
    return s;
}

// 0x0029FB90
void StreetPass::deleteSingleton_() { sInstance = nullptr; }

}  // namespace albw
