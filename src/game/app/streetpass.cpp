// The game's StreetPass object, decompiled by hand (streetpass.h).
#include "game/app/streetpass.h"

#include <cstring>
#include <new>

#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/message/msg_mgr.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"

namespace albw {

StreetPassMgr* StreetPassMgr::sPlay;
StreetPassMgr* StreetPassMgr::sStaffRoll;
StreetPass* StreetPass::sInstance;
sead::SingletonDisposer<StreetPass>* StreetPass::sSingletonDisposer_;
uint8_t CecBox::sStarted00714928;
int8_t CecBox::sStarted0071589C;
uint8_t CecBox::sFlags00714933[2];

namespace {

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

// 0x00297A04; the name's text is at 0x00297A6C.
CrossThread::CrossThread(sead::Heap* heap, StreetPassReceiver* owner_, uint32_t address3ds)
    : Thread("Cross", heap, {0xB, 1, 0x7FFFFFFF, 0x1000, 0x20}, address3ds), owner(owner_) {}

void CrossThread::calc(sead::MessageQueue::Element) { notPorted(0x00297974); }

// 0x00152B6C; the heaps' names are at 0x00694938 and 0x00152CA8.
StreetPassReceiver::StreetPassReceiver(uint32_t m10_, uint8_t m14_, uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), m10(m10_), m14(m14_),
      cecHeap(sead::ExpHeap::create(0x28000, "CecHeap", nullptr, 1, false)), ring(received),
      crossHeap(sead::ExpHeap::create(0x5000, "CrossHeap", nullptr, 1, false)) {
    if (void* block = sead::allocFromHeap(CrossThread::k3dsSize, crossHeap, 4, sizeof(CrossThread)))
        thread = new (block) CrossThread(crossHeap, this, sead::Heap::address3ds(block));
}

StreetPassReceiver::~StreetPassReceiver() { notPorted(0x00152CB4); }

// 0x004F042C
StreetPassMgr* StreetPassMgr::current() {
    if (sPlay)
        return sPlay;
    return StreetPass::sInstance ? StreetPass::sInstance : sStaffRoll;
}

void StreetPassMgr::takeShadows(const uint8_t*) { notPorted(0x0019CDBC); }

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

void StreetPass::deleteSingleton_() { notPorted(0x0029FB90); }

}  // namespace albw
