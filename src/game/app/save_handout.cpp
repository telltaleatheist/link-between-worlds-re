// A save slot handed out to what the game plays from, decompiled by hand (game/app/save_data.h; docs/title-scene.md, "A file
// handed out").
#include "game/app/save_data.h"

#include "crt/arm_memcpy.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/streetpass.h"
#include "game/common/crc_table.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/message/msg_mgr.h"
#include "game/sead/safe_string.h"
#include "game/sead/random.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

using albw_ctr::le32;
using albw_ctr::putLe32;

// 0x0054D224
bool SaveSlot::isNew() const { return le32(head) == 8 && le32(head + 4) == 0; }

// 0x00320B74, the text in its own code (0x00320CD4), shorter than the 0x33 characters it leaves room for.
void SaveSlot::checkPlace() {
    static const char kLinksHouse[] = "LocationName/loc_name_linkhouse";
    const uint32_t kind = le32(head);
    if (kind < 0x1B && kind != 6) {
        if (!Object0070C8E0::sInstance)
            originalFaults(0x00320C10, "no object at 0x0070C8E0: how many maps a kind has is read through null");
        const int32_t number = int32_t(le32(head + 4));
        if (number < Object0070C8E0::sInstance->kinds[kind].m00 && number >= 0)
            return;
    }
    putLe32(head, 2);
    putLe32(head + 4, 0);
    putLe32(head + 8, 0);
    mem_cpy(head + 0xC, kLinksHouse, sizeof kLinksHouse);
}

// 0x005278B4
const char16_t* SaveData::startingName() {
    FoundMessage found;
    if (MsgMgr::sInstance && MsgMgr::findIn(MsgMgr::sInstance, &found, sead::SafeString("Common"),
                                            sead::SafeString("cmn_initial_playername")))   // 0x005826A4
        return reinterpret_cast<const char16_t*>(found.text);
    return GameInput::sDefaultName;   // 0x007124F8
}

namespace {

// 0x00320DB0. The length is counted as a sead string's is (none past 0x40000) and cut to 16 bits before ten is its most.
void nameFile(uint8_t* name) {
    constexpr int32_t kMaximumLength = 0x40000;
    if (name[0] || name[1])
        return;
    const char16_t* const text = SaveData::startingName();
    if (!text)   // FIX (A)
        originalFaults(0x00320E18, "no starting name: it is read through null");
    int32_t counted = 0;
    while (counted <= kMaximumLength && text[counted])
        ++counted;
    uint16_t length = counted > kMaximumLength ? uint16_t(0) : uint16_t(counted);
    if (length > 10)
        length = 10;
    if (length == 0)
        return;
    mem_cpy(name, text, 2 * length);
    name[2 * length] = 0;
    name[2 * length + 1] = 0;
}

}  // namespace

void (*SaveData::sNameFile)(uint8_t*) = nameFile;

// 0x00293AE4. FIX (A): a slot past the third would have what follows the slots made new.
void SaveFiles::makeSlotNew(uint32_t index) {
    if (index >= 3)
        originalFaults(0x00293BC0, "a save slot past the third made new");
    const auto idOf = [this](uint32_t i) { return albw_ctr::le16(slots[i].bytes() + 0x260); };
    const auto taken = [&](uint16_t id) {
        for (uint32_t i = 0; i < 3; ++i)
            if (i != index && idOf(i) == id)
                return true;
        return false;
    };
    const uint16_t old = idOf(index);
    if (!taken(old) && StreetPass::sInstance)
        StreetPass::sInstance->deleteSent(old);   // 0x001520C4
    if (!sead::GlobalRandom::sInstance)   // FIX (A)
        originalFaults(0x00111A64, "no global random generator: its state is read through null");
    uint16_t id;
    do
        id = uint16_t(sead::GlobalRandom::sInstance->getU32());
    while (id == 0xDEAD || taken(id));
    SaveSlot& slot = slots[index];
    slot.newGame(id);
    slot.clearSecondPart();
    uint8_t* third = slot.bytes() + 0x1400;
    mem_clr(third, 0x200);
    putLe32(third + 0x1FC, crc32(third, 0x1FC));
    slot.bytes()[0x1600] = 1;
    m440C[index] |= 8;
}

// 0x004C3824
bool SaveData::deleteFile(uint32_t index) {
    if (!thread || m9B8[1] == 0 || m9C0 > 1)
        return false;
    files.makeSlotNew(index);
    currentIndex = index;
    current = &files.slots[index];
    files.m440C[index] |= 7;
    m9C0 = 7;
    m9C4 = 1;
    return true;
}

// 0x002937C4. FIX (A): a slot past the third is what follows the slots, read or written over.
void SaveFiles::copySlot(uint32_t to, uint32_t from) {
    if (to == from)
        return;
    if (to >= 3 || from >= 3)
        originalFaults(0x002937FC, "a save slot past the third copied");
    mem_cpy(slots[to].bytes(), slots[from].bytes(), 0xE00);
    mem_cpy(slots[to].bytes() + 0xE00, slots[from].bytes() + 0xE00, 0x600);
    mem_cpy(slots[to].bytes() + 0x1400, slots[from].bytes() + 0x1400, 0x200);
    m440C[to] |= 7;
}

// 0x004C3798. FIX (A): a slot past the third made the current one.
bool SaveData::copyFile(uint32_t to, uint32_t from) {
    if (!thread || m9B8[1] == 0 || m9C0 > 1)
        return false;
    files.copySlot(to, from);
    if (to >= 3)
        originalFaults(0x004C3808, "a save slot past the third copied to");
    currentIndex = to;
    current = &files.slots[to];
    files.m440C[to] |= 7;
    m9C0 = 7;
    m9C4 = 1;
    return true;
}

// 0x004C38B0. FIX (A): an index past the three slots: the original takes what lies after them for a slot.
void SaveData::setCurrent(uint32_t index) {
    if (index >= 3)
        originalFaults(0x004C38CC, "a save slot past the third made the current one");
    currentIndex = index;
    current = &files.slots[index];
    giveCurrent();
}

// 0x004C3DF4
bool SaveData::giveCurrent() {
    if (!m9B8[1])
        return false;
    StreetPassMgr* const pass = StreetPassMgr::current();   // 0x004F042C
    if (!pass)
        return false;
    pass->takeShadows(current->bytes() + 0xE00);   // slot +0x00
    return handOut();
}

// 0x004C3A70. FIX (A): with one of the objects it always has not made, the original reads or writes through null.
bool SaveData::handOut() {
    const Object00709DF8* const game = Object00709DF8::sInstance;
    if (!game)
        return false;
    m9C8 = 0;
    current->checkPlace();
    if (!current->isNew())
        sNameFile(current->bytes() + 0xD60);
    if (!Object0070B728::sInstance)
        originalFaults(crt::memcpyFirstAccess(0x48, 0, sizeof current->m40),
                       "no object at 0x0070B728: the live flags are written through null");
    mem_cpy(Object0070B728::sInstance->flags, current->m40, sizeof Object0070B728::sInstance->flags);
    Object00711010::load(Object00711010::sInstance, current->mC0);
    if (StreetPassMgr::sPlay)
        notPorted(0x004C6A78);
    if (Object007142C8::sInstance)
        Object007142C8::sInstance->load(current->bytes() + 0x360);
    if (Object0070D858::sInstance)
        Object0070D858::sInstance->load(current->bytes() + 0xD80);
    if (!EngineSingleton::sInstance)
        originalFaults(0x004C3B40, "no engine singleton: its +0x25 is read through null");
    if (EngineSingleton::sInstance->m25 == 3)
        mem_clear(entries, sizeof entries);
    else
        mem_cpy(entries, current->entries, sizeof entries);
    if (Object0070C8E0::sInstance) {
        Object0070C8E0::sInstance->loadKindFlags();   // 0x004AD758
    } else {
        const int32_t kind = game->room.kind;
        if (current->bytes()[0x1600] == 0 && kind < 0x20 && kind != -1)   // else 0x001BBF3C copies nothing
            originalFaults(crt::memcpyFirstAccess(uint32_t(0x44 + kind * 0x16C + 0x11C), 0, 0x20),
                           "no object at 0x0070C8E0: a kind's flags are written through null");
    }
    m9B8[3] = current->mC0[1];
    return true;
}

}  // namespace albw
