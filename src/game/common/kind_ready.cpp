// A world, a set of caves or a dungeon made ready when the player comes to it (docs/stages.md, "Making a kind ready"): the
// object at 0x0070C8E0's current kind, the state of its stages, its course and its common model; the flags of the place
// behind the file select; and a flag set, the actors that wait on it told. Decompiled by hand.
#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/actors.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// `n` of T, all clear, in the current heap (0x0010CEE0, then the array constructor 0x00100118); null with no room.
template <class T>
T* makeFlags(int32_t n) {
    void* block = sead::allocFromHeap(T::k3dsSize * uint32_t(n), nullptr, 4, sizeof(T) * std::size_t(n));
    if (!block)
        return nullptr;
    T* made = static_cast<T*>(block);
    for (int32_t i = 0; i < n; ++i)
        new (&made[i]) T();
    return made;
}

bool isDungeon(int32_t kind) { return uint32_t(kind) - 9 <= 0xC; }

// How many places a dungeon with its floors counted has flags for (0x004AC214 to 0x004AC268): two more than its floors
// below and above ground (the course's "FLR" 0 and 1).
int32_t floorPlaces(const MapKind& kind) {
    const int32_t below = kind.floors[0], above = kind.floors[1];
    const int32_t depth = below < 0 ? -below : below;
    const int32_t product = below * above;
    if (product == 0)
        return 1 + 2;
    if (product < 0)
        return above + depth + 2;
    return (above > 0 ? above : depth) + 2;
}

// The model file most of the kind's places share (0x004AC1A0 to 0x004AC5B8), by the room's number too; empty for none.
// The texts are in 0x004AC000's own code.
const char* commonModel(int32_t kind, int32_t number) {
    static const char kFieldHyrule[] = "Course/fld_o_Common.bch";    // 0x004AC4CC
    static const char kFieldLorule[] = "Course/fld_u_Common.bch";    // 0x004AC500
    static const char kCastle[] = "Course/dgn_CastleCommon.bch";     // 0x004AC518
    static const char kCave[] = "Course/cave_Common.bch";            // 0x004AC534
    static const char kIndoor[] = "Course/idr_Common.bch";           // 0x004AC704
    static const char kWater[] = "Course/dgn_WaterCommon.bch";       // 0x004AC78C
    static const char kGanon[] = "Course/dgn_GanonCommon.bch";       // 0x004AC7C4
    static const char kNone[] = "";                                  // 0x006C57E0
    switch (kind) {
    case 0x00: return number == 0x2A ? "Course/Demo090_Common.bch" : kFieldHyrule;   // 0x004AC4E4
    case 0x01: return kFieldLorule;
    case 0x02: return number == 4 || number == 0xC ? kCave : number == 6 ? kCastle : kIndoor;
    case 0x03:
        switch (number) {
        case 1: case 5: case 6: case 7: case 0xB: return kCave;
        case 4: return kGanon;
        default: return kIndoor;
        }
    case 0x04: return kCave;
    case 0x05: return number == 0 ? kWater : kCave;
    case 0x07: return number == 1 ? kFieldHyrule : kNone;
    case 0x09: return "Course/dgn_EastCommon.bch";     // 0x004AC71C
    case 0x0A: return "Course/dgn_WindCommon.bch";     // 0x004AC738
    case 0x0B: return "Course/dgn_HeraCommon.bch";     // 0x004AC754
    case 0x0C: return kCastle;
    case 0x0D: return "Course/dgn_DarkCommon.bch";     // 0x004AC770
    case 0x0E: return kWater;
    case 0x0F: return "Course/dgn_DokuroCommon.bch";   // 0x004AC7A8
    case 0x10: return "Course/dgn_HagureCommon.bch";   // 0x004AC45C
    case 0x11: return "Course/dgn_IceCommon.bch";      // 0x004AC478
    case 0x12: return "Course/dgn_SandCommon.bch";     // 0x004AC494
    case 0x13: return "Course/dgn_KameCommon.bch";     // 0x004AC4B0
    case 0x14: case 0x15: return kGanon;
    case 0x20: case 0x2C: case 0x2F: case 0x38: return kFieldHyrule;
    case 0x24: return kCave;
    case 0x25: return number == 2 || number == 3 ? kFieldHyrule : kNone;
    case 0x28: return number == 0xE ? kCave : kNone;
    case 0x2D: return kFieldLorule;
    default: return kNone;
    }
}

}  // namespace

// 0x004AC000
void Object0070C8E0::makeKindReady() {
    m7730 = 0;
    Object00709DF8* const game = Object00709DF8::sInstance;
    if (!game)   // FIX (A): docs/fixes.md
        originalFaults(0x004AC030, "no object at 0x00709DF8: its room read through null");
    const Room& room = game->room;
    if (room.kind < 0 || room.kind >= 0x40)   // FIX (A): docs/fixes.md
        originalFaults(0x001001A6, "a room's kind outside the 64: its course's name (0x00120024) read past the names");
    m40 = &kinds[room.kind];
    if (!EngineSingleton::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004AC048, "no engine singleton: its +0x25 read through null");
    if (EngineSingleton::sInstance->m25 == 2) {   // the file select
        if (!game->m14)   // FIX (A): docs/fixes.md
            originalFaults(0x004AC05C, "no object at +0x14: its +0x138 read through null");
        if (!game->m14->m138)   // FIX (A): docs/fixes.md
            originalFaults(0x0029BD94, "no object at +0x138: its first word read through null");
        game->m14->m138->giveFlags(game->m14->roomE0);
    }
    const int32_t count = kinds[room.kind].m00;
    loadKindModel(room.kind);
    if (count > 0) {
        if (StageState* made = makeFlags<StageState>(count)) {   // 0x0063ADA0 clears each
            states = made;
            stateCount = uint32_t(count);
        }
    }
    m40->readCourse(room.kind, count);
    bch7728 = nullptr;

    int32_t places = count + 1;
    uint32_t at = 0x004AC18C;
    if (isDungeon(room.kind)) {
        const bool counted = room.kind == 0xB || room.kind == 0x11 || room.kind == 0x14;
        places = counted ? floorPlaces(*m40) : 0xB;
        at = counted ? 0x004AC2BC : 0x004AC310;
    }
    for (int32_t i = 0; i < placeFlags.size(); ++i) {
        if (places <= 0)
            continue;
        PlaceFlags* const made = makeFlags<PlaceFlags>(places);   // 0x0063ADE0 clears each
        if (!made)
            continue;
        PlaceFlagList* const list = placeFlags.at(i);
        if (!list)   // FIX (A): docs/fixes.md
            originalFaults(at, "no list where one was put: written through null");
        list->flags = made;
        list->count = uint32_t(places);
    }

    const char* const path = commonModel(room.kind, room.number);
    if (!*path)
        return;
    display::RenderMgr::LoadArg arg = display::RenderMgr::loadArg(sead::SafeString(path));   // inlined, 0x004AC64C
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E24BC, "no resource root: its 'any' device read through null");
    arg.device = ResourceRoot::sInstance->findDevice(sead::SafeString(path), -1);
    if (!arg.device)
        return;
    arg.arg.b36 = 7;
    bch7728 = static_cast<display::BchResource*>(display::RenderMgr::load(display::RenderMgr::sInstance, arg));
}

// 0x0027A4DC
void Object0070C8E0::loadKindModel(int32_t kind) {
    const char* path;
    switch (kind) {
    case 0x00: path = "MapActor/vr_Omote.bch"; break;                                 // 0x0027A5EC
    case 0x01: path = "MapActor/vr_Ura.bch"; break;                                   // 0x0027A5BC
    case 0x18: case 0x19: case 0x1A: path = "Actor/ColiseumAudience.bch"; break;      // 0x0027A5D0
    default: return;
    }
    display::RenderMgr::load(display::RenderMgr::sInstance, display::RenderMgr::loadArg(sead::SafeString(path)));
}

uint8_t* Object00709DF8Part138::slot(uint32_t at) const {
    if (!SaveData::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(at, "no save data: a slot of it taken through null");
    if (m00->slot13C >= 3)   // FIX (A): docs/fixes.md
        originalFaults(at, "a save slot past the three: the original takes what lies there for one");
    return SaveData::sInstance->files.slots[m00->slot13C].bytes();
}

bool Object00709DF8Part138::slotHas(uint32_t bit, uint32_t at) const {
    return (slot(at)[0x40 + (bit >> 3)] >> (bit & 7) & 1) != 0;
}

void Object00709DF8Part138::giveLiveFlags(const FileRoomRow& row, uint32_t storyAt, uint32_t ownAt) const {
    uint32_t flags[32] = {};
    // the latest part of the story the slot has reached, with every flag before it
    for (uint16_t id : row.story) {
        const uint32_t bit = flagBit(id);
        if (!slotHas(bit, storyAt))
            continue;
        for (uint32_t i = 0; i <= bit; ++i)
            flags[i >> 5] |= 1u << (i & 31);
        break;
    }
    for (uint16_t id : row.own) {
        const uint32_t bit = flagBit(id);
        if (slotHas(bit, ownAt))
            flags[bit >> 5] |= 1u << (bit & 31);
    }
    if (Object0070B728* const live = Object0070B728::sInstance)
        std::memcpy(live->flags, flags, sizeof flags);   // 0x0010E3C4
}

// 0x0029C430
void Object00709DF8Part138::giveEventFlags(const Room& room) const {
    if (!m00)   // FIX (A): docs/fixes.md
        originalFaults(0x0029C448, "no owner at the first word: its +0x13C read through null");
    for (const FileRoomRow& row : gameTables().fileRooms)
        if (row.number == room.number && row.kind == room.kind)
            giveLiveFlags(row, 0x0029C4C0, 0x0029C51C);
}

// 0x0029BD88
void Object00709DF8Part138::giveFlags(const Room& room) {
    if (!m00)   // FIX (A): docs/fixes.md
        originalFaults(0x0029BDA0, "no owner at the first word: its +0x13C read through null");
    for (const FileRoomRow& row : gameTables().fileRooms) {   // each room has one row at most
        if (row.number != room.number || row.kind != room.kind)
            continue;
        giveLiveFlags(row, 0x0029BE18, 0x0029BE74);
        Object0070C8E0* const map = Object0070C8E0::sInstance;
        if (map)
            map->clearFlags11C();
        for (int32_t id : row.kindFlags) {
            if (id < 0)
                continue;
            const uint8_t* const entry = slot(0x0029BEF0) + 0x560 + 0x40 * row.kind;
            if ((entry[id >> 3] >> (id & 7) & 1) != 0 && map)
                map->setFlag(uint32_t(id), 3, 1);
        }
    }
    if (StreetPassMgr* const streetPass = StreetPassMgr::current())
        streetPass->takeShadows(slot(0x0029BF40) + 0xE00);
}

// 0x004ACDF4
void Object0070C8E0::clearFlags11C() {
    if (!m40)   // FIX (A): docs/fixes.md
        originalFaults(0x004ACDFC, "no current kind: its flags written through null");
    std::memset(m40->bits11C, 0, 8 * sizeof(uint32_t));
}

namespace {

void setBit(uint32_t& word, uint32_t id, bool on) {
    const uint32_t bit = 1u << (id & 31);
    word = on ? word | bit : word & ~bit;
}

}  // namespace

// 0x001BB8F4
void MapKind::setFlag13C(uint32_t id, bool on) {
    if ((id >> 5) >= 12)   // FIX (A): docs/fixes.md
        originalFaults(0x001BB908, "a flag past the kind's flag sets");
    setBit(bits11C[8 + (id >> 5)], id, on);
}

// 0x001BB724
void MapKind::setFlag11C(uint32_t id, bool on) {
    if ((id >> 5) >= 20)   // FIX (A): docs/fixes.md
        originalFaults(0x001BB738, "a flag past the kind's flag sets");
    setBit(bits11C[id >> 5], id, on);
}

// 0x004AD9E8
void Object0070C8E0::setFlag(uint32_t id, uint32_t bank, uint32_t value) {
    if (id == 0 || bank >= 5)
        return;
    uint32_t changed;
    if (bank == 4) {
        Object0070B728* const live = Object0070B728::sInstance;
        if (!live)   // FIX (A): docs/fixes.md
            originalFaults(0x00584BB0, "no object at 0x0070B728: its flags read through null");
        changed = uint32_t(live->flag(id & 0xFFFF)) ^ value;
        live->setFlag(id & 0xFFFF, value != 0);
    } else {
        if (bank == 0 && id >= 64)   // FIX (A): docs/fixes.md
            originalFaults(0x004ADA38, "a flag past the object's 64: the original reads the list after them");
        changed = uint32_t(flagOf(id, bank)) ^ value;
        switch (bank) {
        case 0: setBit(m76A4[id >> 5], id, value != 0); break;
        case 1: m40->setFlag(id, value != 0); break;
        case 2: m40->setFlag13C(id, value != 0); break;
        default: m40->setFlag11C(id, value != 0); break;
        }
    }
    if (changed == 0)
        return;
    if (!Object00706E20::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004C4D80, "no object at 0x00706E20: its actors read through null");
    Object00706E20::sInstance->flagChanged(id, bank, value);
}

// 0x004C4D6C
void Object00706E20::flagChanged(uint32_t id, uint32_t bank, uint32_t value) {
    Actor** const last = end;
    for (Actor** slot = begin; slot != last; ++slot) {
        Actor* const actor = *slot;
        if (!actor || actor->m2D7 != 0)
            continue;
        if (auto* const group = dynamic_cast<Actor006F6314*>(actor)) {
            group->flagChanged(id, bank, value);
            continue;
        }
        for (uint32_t i = 0; i < 2; ++i) {
            if (!actor->waits().waitsOn(i, id, bank))
                continue;
            if (auto* const listener = dynamic_cast<Actor006F64F4*>(actor))
                listener->tell(i, value);
            break;
        }
    }
}

// 0x001E5374
void Actor006F6314::flagChanged(uint32_t id, uint32_t bank, uint32_t value) {
    if (listeners.size() == 0)
        return;
    for (int32_t j = 0; j < entries.size(); ++j) {
        const Entry* const entry = entries.at(j);
        for (uint32_t i = 0; i < 2; ++i) {
            if (!entry)   // FIX (A): docs/fixes.md
                originalFaults(0x001E53BC, "no entry where one was put: its flags read through null");
            if (!entry->waits.waitsOn(i, id, bank))
                continue;
            FlagListener* const listener = j < listeners.size() ? listeners.at(j) : nullptr;
            if (!listener)   // FIX (A): docs/fixes.md
                originalFaults(value ? (i ? 0x001E53FC : 0x001E5418) : (i ? 0x001E5464 : 0x001E5480),
                               "no listener for an entry of the group: read through null");
            listener->tell(i, value);
        }
    }
}

void FlagListener::tell(uint32_t i, uint32_t value) {
    if (value)
        i ? secondSet() : firstSet();
    else
        i ? secondCleared() : firstCleared();
}

void FlagListener::firstSet() { notPorted(0x004C4EFC); }
void FlagListener::secondSet() { notPorted(0x004C4EEC); }
void FlagListener::firstCleared() { notPorted(0x004C4F28); }
void FlagListener::secondCleared() { notPorted(0x004C4F18); }
void FlagListener::setEffects3A(uint8_t) { notPorted(0x0058F24C); }   // the call of a member's own

}  // namespace albw
