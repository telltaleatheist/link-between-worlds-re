// The save data singleton, decompiled by hand (game/app/save_data.h).
#include "game/app/save_data.h"

#include <cstring>
#include <new>

#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/common/crc_table.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/save_fs.h"
#include "game/sead/heap.h"
#include "game/sead/random.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

SaveData* SaveData::sInstance;
sead::SingletonDisposer<SaveData>* SaveData::sSingletonDisposer_;

// 0x004C3914
SaveData* SaveData::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(SaveData));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        SaveData* save = new (block) SaveData(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = save;
        sInstance = save;
    }
    return sInstance;
}

// 0x004C3DC0
void SaveData::deleteSingleton_() {
    sInstance = nullptr;
}

// 0x00320B3C
void SaveEntry40::init() {
    for (uint32_t& w : words)
        w = 0;
}

// 0x004E9534
void SaveSlot::init() {
    mem_clear(m40, sizeof(m40));
    for (uint32_t& w : m26C)
        w = 0;
    for (SaveEntry40& e : entries)
        e.init();
}

// 0x00293C24
void SaveFiles::init() {
    for (SaveSlot& s : slots)
        s.init();
    for (uint32_t& w : m440C)
        w = 0;
}

namespace {

void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = uint8_t(v >> (8 * i));
}

}  // namespace

// 0x001DF478
void SaveSlot::newGame(uint16_t id) {
    uint8_t* b = bytes();
    for (uint32_t at = 0xDE0; at < 0xDFC; at += 4)
        put32(b + at, 0);
    mem_clr(b + 0xC0, 0x1A0);   // the player block
    b[0xC0] = 12;                // life, in quarter hearts
    b[0xC1] = 12;                // the most life
    b[0xC0 + 0x27] = 2;          // item 31
    b[0xC0 + 0xC8] = 0xFF;       // the three equipped items: none
    b[0xC0 + 0xC9] = 0xFF;
    b[0xC0 + 0xCA] = 0xFF;
    mem_clr(b, 0x40);
    put32(b, 8);
    put32(b + 4, 0);
    put32(b + 8, 0);
    mem_clr(b + 0x260, 0x100);
    const uint16_t value = id != 0xDEAD ? id : uint16_t(sead::GlobalRandom::sInstance->getU32());
    b[0x260] = uint8_t(value);
    b[0x261] = uint8_t(value >> 8);
    mem_clr(b + 0x360, 0x200);
    for (uint32_t i = 0; i < 20; ++i)   // the item screen's order
        b[0x450 + i] = uint8_t(i);
    mem_clear(b + 0x40, 0x80);          // the flags
    for (uint32_t i = 0; i < 32; ++i)
        mem_clr(b + 0x560 + 0x40 * i, 0x40);
    mem_clr(b + 0xD60, 0x20);
    mem_clr(b + 0xD80, 0x60);
    put32(b + 0xDFC, crc32(b, 0xDFC));
}

// 0x00256810
void SaveSlot::clearSecondPart() {
    uint8_t* part = bytes() + 0xE00;
    mem_clr(part, 0x600);
    for (uint32_t i = 0; i < 20; ++i)
        part[0x38 * i + 0x34] = 0xFF;
    put32(part + 0x5FC, crc32(part, 0x5FC));
}

// 0x0029386C. The global generator is read through its instance (0x00715388), as the original does: it is made at
// start-up before the save data.
void SaveFiles::makeNew() {
    sead::Random& random = *sead::GlobalRandom::sInstance;
    ids[0] = uint16_t(random.getU32());
    uint32_t made = 1;
    while (made < 3) {
        const uint16_t id = uint16_t(random.getU32());
        if (id == 0xDEAD)
            continue;
        bool taken = false;
        for (uint32_t i = 0; i < made && !taken; ++i)
            taken = ids[i] == id;
        if (!taken)
            ids[made++] = id;
    }
    for (uint32_t i = 0; i < 3; ++i) {
        SaveSlot& slot = slots[i];
        slot.newGame(ids[i]);
        slot.clearSecondPart();
        uint8_t* third = slot.bytes() + 0x1400;
        mem_clr(third, 0x200);
        put32(third + 0x1FC, crc32(third, 0x1FC));
        slot.bytes()[0x1600] = 1;
        m440C[i] |= 8;
    }
    mem_clr(common, 0x200);
    put32(common, 4);
    put32(common + 0x1FC, crc32(common, 0x1FC));
}

// 0x004C4268
SaveData::SaveData(sead::Heap* disposerHeap, uint32_t address3ds)
    : sead::SingletonDisposer<SaveData>(disposerHeap, address3ds) {
    thread = nullptr;
    current = nullptr;
    for (SaveEntry40& e : entries)
        e.init();
    for (uint8_t& b : m9B8)
        b = 0;
    currentIndex = 0;
    m9C0 = 0;
    m9C4 = 0;
    m9C8 = 0;
    files.init();
    buildCrcTable();
    nn::os::GetSystemTick();   // into a stack value, overwritten by the next read
    const uint64_t tick = nn::os::GetSystemTick();
    sead::GlobalRandom* random = sead::GlobalRandom::instance();
    if (!random)
        originalFaults(0x0049BB9C, "no global random generator: its state is stored through null");
    random->init(static_cast<uint32_t>(tick), 0x67, static_cast<uint32_t>(tick >> 32), 0x11);
    current = &files.slots[currentIndex];
}

// 0x0029383C
void SaveFiles::markSlots() {
    for (SaveSlot& s : slots)
        s.bytes()[0x1600] = 1;
}

// 0x004C36DC
void SaveData::open(SaveThread* thread_) {
    if (thread) {
        m9B8[0] = 0;
        if (m9B8[2] != 0 && m9C0 <= 1)
            m9C0 = 4;
        files.markSlots();
        return;
    }
    thread = thread_;
    uint32_t fileCount = 0, directories = 0;
    bool duplicate = false;
    const uint32_t result = saveFileSystem().describe(&fileCount, &directories, &duplicate);
    const bool ours = !fs_result::failed(result) && fileCount == 4 && directories == 1 && duplicate;
    m9C0 = ours ? 3 : 2;
}

// 0x004C4110
void SaveData::step() {
    // The first instruction of the request each status makes, which reads the thread's state.
    const uint32_t reads[] = {0, 0, 0x0025D3E0, 0x0025D330, 0x0025D438, 0, 0, 0x0025D388, 0x0025C46C};
    if (m9C0 < 9 && reads[m9C0] && !thread)
        originalFaults(reads[m9C0], "no Save thread: its state is read through null");
    switch (m9C0) {
    case 2:
        if (thread->askFormat())
            m9C0 = 5;
        break;
    case 3:
        if (thread->askMount())
            m9C0 = 5;
        break;
    case 4:
        if (thread->askLoad())
            m9C0 = 5;
        break;
    case 6:
        m9B8[1] = 1;
        m9B8[2] = 0;
        m9C0 = 1;
        break;
    case 7:
        if (thread->askWriteSlot())
            m9C0 = 9;
        break;
    case 8:
        if (thread->askWriteCommon())
            m9C0 = 9;
        break;
    case 10:
        if (currentIndex >= 3)
            originalFaults(0x004C4200, "a current slot past the third: its dirty word is read outside the three");
        files.m440C[currentIndex] &= ~7u;
        m9C0 = 1;
        m9C4 = 0;
        break;
    default:   // 0, 1, 5, 9 (the thread at work) and anything past 10
        break;
    }
}

// 0x004C3F88. FIX (A): a current slot past the third would have the slots' ids written over.
bool SaveData::saveCurrent() {
    if (!current)
        originalFaults(0x004C3F98, "no current slot: its +0x1600 is read through null");
    uint8_t* const slot = current->bytes();
    if (slot[0x1600] != 0)
        return true;
    if (!Singleton00712588::sInstance)
        originalFaults(0x004C3FAC, "no object at 0x00712588: whether the program is busy is read through null");
    if (Singleton00712588::sInstance->m10 != 0 || !thread || !m9B8[1] || m9C0 > 1)
        return false;
    const uint32_t was = albw_ctr::le32(slot + 0xDFC);
    const uint32_t now = crc32(slot, 0xDFC);   // 0x004A143C
    put32(slot + 0xDFC, now);
    if (now != was) {
        if (currentIndex >= 3)
            originalFaults(0x004C4018, "a current slot past the third marked to be written");
        files.m440C[currentIndex] |= 1;
        m9C0 = 7;
    }
    return true;
}

int32_t SaveSlot::placeKind() const { return int32_t(albw_ctr::le32(head)); }
uint16_t SaveSlot::rupees() const { return albw_ctr::le16(bytes() + 0x18E); }

// 0x00320D78
void SaveSlot::setName(const char16_t* name, uint32_t length) {
    if (length > 10)
        length = 10;
    if (!name || length == 0)
        return;
    uint8_t* const at = bytes() + 0xD60;
    std::memcpy(at, name, 2 * length);
    std::memset(at + 2 * length, 0, 2);
}

// 0x00320D50
void SaveSlot::markHardMode() {
    if (!SaveData::sInstance)   // FIX (A)
        originalFaults(0x00320D60, "a hard mode file made with no save data");
    if (SaveData::sInstance->files.hardModeOpen())
        bytes()[0xD76] = 1;
}

// 0x002937AC. FIX (A): a slot past the third would have what follows the slots written over.
void SaveFiles::markHardMode(uint32_t index) {
    if (index >= 3)
        originalFaults(0x00320D6C, "a save slot past the third made a hard mode file");
    slots[index].markHardMode();
}

// 0x002939A4. The original first copies the name to its own stack, eleven characters at most, and does nothing with the copy.
// FIX (A): a slot past the third would have what follows the slots written over.
void SaveFiles::setName(uint32_t index, const char16_t* name) {
    constexpr int32_t kMaximumLength = 0x40000;   // a sead string's
    if (!name)
        originalFaults(0x002939F8, "a file given no name");
    int32_t length = 0;
    while (length <= kMaximumLength && name[length])
        ++length;
    if (length > kMaximumLength)
        length = 0;
    if (index >= 3)
        originalFaults(0x00320DA8, "a save slot past the third named");
    slots[index].setName(name, uint16_t(length));
}

// 0x004C4218
bool SaveData::askFormat() {
    if (!thread || m9C0 > 1)
        return false;
    if (m9B8[1])
        saveFileSystem().unmount("data:");   // 0x00102130 with the text at 0x006F8994
    m9C0 = 2;
    return true;
}

}  // namespace albw
