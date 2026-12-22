// A save slot handed out to what the game plays from, decompiled by hand (game/app/save_data.h; docs/title-scene.md, "A file
// handed out").
#include "game/app/save_data.h"

#include "crt/arm_memcpy.h"
#include "game/app/engine_singleton.h"
#include "game/app/streetpass.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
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

void (*SaveData::sNameFile)(uint8_t*) = [](uint8_t*) { notPorted(0x00320DB0); };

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
