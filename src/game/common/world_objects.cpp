// The objects at the pointers 0x0070B728, 0x0070C8E0, 0x0070D858, 0x0070FB60, 0x00711010 and 0x007142C8 (world_objects.h).
#include "game/common/world_objects.h"
#include "game/common/play_ui.h"

#include <new>

#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/actors.h"
#include "game/common/dungeon_map.h"
#include "game/common/game_tables.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_object.h"
#include "game/graphics/model_instance.h"
#include "game/player/player_states.h"
#include "game/crt/runtime_leaves.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"

namespace albw {

Object0070B728* Object0070B728::sInstance = nullptr;
sead::SingletonDisposer<Object0070B728>* Object0070B728::sSingletonDisposer_ = nullptr;
Object0070C8E0* Object0070C8E0::sInstance = nullptr;
sead::SingletonDisposer<Object0070C8E0>* Object0070C8E0::sSingletonDisposer_ = nullptr;
Object0070D858* Object0070D858::sInstance = nullptr;
sead::SingletonDisposer<Object0070D858>* Object0070D858::sSingletonDisposer_ = nullptr;
const uint32_t Object0070D858::kBegins[9] = {0x001717B0, 0x00171D98, 0x00171D98, 0x00171B54, 0x00172778,
                                             0x00171E48, 0x00171874, 0x00171874, 0x00171874};
const uint32_t Object0070D858::kSteps[9] = {0x00171E4C, 0x00172218, 0x00172218, 0x001720C0, 0x00171C14,
                                            0x00172220, 0x00171E54, 0x00171E54, 0x00171E54};
const uint32_t Object0070D858::kOvers[9] = {0x00171670, 0x00171D88, 0x00171D88, 0x00171B2C, 0x00172704,
                                            0x00171D90, 0x0017173C, 0x0017173C, 0x0017173C};
const uint32_t Object0070D858::kEnds[9] = {0x00171C1C, 0x001720D0, 0x001720D0, 0x00171F08, 0x001718C8,
                                           0x001721F4, 0x00171D64, 0x00171D64, 0x00171D64};
Object00711010* Object00711010::sInstance = nullptr;
sead::SingletonDisposer<Object00711010>* Object00711010::sSingletonDisposer_ = nullptr;
Object007142C8* Object007142C8::sInstance = nullptr;
sead::SingletonDisposer<Object007142C8>* Object007142C8::sSingletonDisposer_ = nullptr;
Object0070FB60* Object0070FB60::sInstance = nullptr;
sead::SingletonDisposer<Object0070FB60>* Object0070FB60::sSingletonDisposer_ = nullptr;

namespace {
// Whether the scene is the main game's (the engine's +0x25 is 0), as two of the objects ask at `at` before they take a save.
bool inMainGame(uint32_t at) {
    if (!EngineSingleton::sInstance)
        originalFaults(at, "no engine singleton: its +0x25 is read through null");
    return EngineSingleton::sInstance->m25 == 0;
}
}  // namespace

// 0x001DBC94
void Object00711010::load(const Object00711010* object, const uint8_t*) {
    if (!object)
        originalFaults(0x001DBC94, "no object at 0x00711010: its +0x14 is read through null");
    if (inMainGame(0x001DBCB0))
        notPorted(0x001DBCBC);
}

// 0x0051C84C
void Object007142C8::load(const uint8_t* saved) {
    if (!inMainGame(0x0051C85C))
        return;
    mem_cpy(m136, saved, sizeof m136);
    uint8_t* const order = m136 + 0xF0;
    for (uint32_t n = 0; n < kOrder; ++n) {
        uint32_t at = 0;
        while (at < kOrder && order[at] != n)
            ++at;
        if (at < kOrder)
            continue;
        for (uint32_t i = 0; i < kOrder; ++i)   // 0x00320CF8
            order[i] = uint8_t(i);
        break;
    }
    if (m136[0x104] >= 5)
        m136[0x104] = 4;
}

// 0x001726E0
void Object0070D858::load(const uint8_t* saved) {
    mem_cpy(m10, saved, sizeof m10);
    m2B4 |= 1;
}

// 0x004AD758
void Object0070C8E0::loadKindFlags() {
    if (!Object00709DF8::sInstance)
        originalFaults(0x004AD768, "no object at 0x00709DF8: its room's kind is read through null");
    const int32_t kind = Object00709DF8::sInstance->room.kind;
    kinds[uint32_t(kind) < 0x40 ? kind : 0].loadFlags(kind);   // it uses no kind outside the list
}

// 0x00120B44. FIX (A): an id past the table stops (the original reads the halfword that lies there).
uint32_t flagBit(uint32_t id) {
    const GameTables& t = gameTables();
    if (id >= sizeof t.flagBits / sizeof t.flagBits[0])
        originalFaults(0x00120B4C, "a flag id past the game's table of flag bits");
    return t.flagBits[id];
}

void Object0070B728::deleteSingleton_() {
    sInstance->changed.disconnectAll();
    sInstance = nullptr;
}

void Object0070C8E0::deleteSingleton_() { sInstance = nullptr; }

// 0x004CDF40
void Object0070B728::setFlag(uint32_t id, bool value) {
    const uint32_t bit = flagBit(id);
    if (bit == 0)
        return;
    uint32_t& word = flags[bit >> 5];
    const uint32_t mask = 1u << (bit & 31);
    word = value ? word | mask : word & ~mask;
}

// 0x00584B94
bool Object0070B728::flag(uint32_t id) const {
    const uint32_t bit = flagBit(id);
    return (flags[bit >> 5] >> (bit & 31) & 1) != 0;
}

// 0x004CDA94
void Object0070B728::connect(Object0070B728* self, Event::Slot& slot) {
    if (!self) {
        slot.release();
        originalFaults(0x0010F1DC, "nothing at 0x0070B728 to listen to: its list read through null");
    }
    self->changed.connect(&slot);
}

// 0x001DBE44, with 0x001DBE4C
void Object0070FB60::putAt(const float place[3], uint32_t angle) {
    if (!sInstance)
        originalFaults(0x001DBE44, "Link put somewhere with no object at 0x0070FB60");
    player::Player* const player = sInstance->m10;
    if (!player)
        originalFaults(0x001DBE5C, "Link put somewhere with no Player");
    for (int i = 0; i < 3; ++i)
        player->m368[i] = place[i];
    for (int i = 0; i < 3; ++i)
        player->m3D0[i] = place[i];
    player->m3E8 = angle;
    const Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)
        originalFaults(0x001DBE88, "Link put somewhere with no lights at 0x0070BB18");
    for (int32_t i = 0; i < lights->m90; ++i) {
        const Object70BB18Entry& area = *lights->m98[i];
        if (area.m20)
            area.m20->putFrom(place);
        if (area.m24)
            area.m24->putFrom(place);
    }
}

// 0x0055693C, with 0x0053ECF8. FIX (A): with any part of the model missing, the original reads through null.
void Object0070FB60::jointPosition(float out[3]) const {
    if (!m10)
        originalFaults(0x00556948, "Link's place asked with nothing at +0x10");
    const LinkModel* const model = m10->model;
    if (!model)
        originalFaults(0x0053ECF8, "Link's place asked with no model");
    if (!model->instance)
        originalFaults(0x0053ED00, "Link's place asked of a model with no instance");
    if (!model->instance->skeleton)
        originalFaults(0x0053ED08, "Link's place asked of a model with no skeleton");
    if (!model->instance->skeleton->inverses)
        originalFaults(0x00556950, "Link's place asked of a skeleton with no matrices");
    const float* const m = model->instance->skeleton->inverses[model->joints.center];
    out[0] = m[3];
    out[1] = m[7];
    out[2] = m[11];
}

bool Object0070B728::checkActor(const Actor* actor) { return holds(actor, 0x00584B70); }

// 0x00584B1C, and inlined in 0x004CDBEC
bool Object0070B728::holds(const Actor* actor, uint32_t at) const {
    if (!m44 || !actor || actor->m2D7 != 0)
        return false;
    if (actor->m2E0 & 2)
        return true;
    const Object0070FB60* link = Object0070FB60::sInstance;
    if (link) {
        if (!link->m2C)
            originalFaults(at, "no part at Link's +0x2C");
        if (*link->m2C == actor->m2CC)
            return true;
    }
    return m44->checkActor(*actor);
}

// 0x005027C4
Object0070B728Part44::~Object0070B728Part44() {
    if (Object0070B728::sInstance)
        Object0070B728::sInstance->forget(this);
}

// 0x00582260
const MapRow* Object0070C8E0::row(int32_t kind, int32_t number) const {
    const MapKind& k = kinds[uint32_t(kind) < 0x40 ? kind : 2];
    if (number < 0 || number >= k.m00)
        number = 0;
    if (!k.rows)   // a kind with no rows: null, which every caller reads through (FIX (A) there)
        return nullptr;
    return uint32_t(number) < k.count ? k.rows + number : k.rows;
}

// 0x002E0024
int32_t MapKind::floorPlace(int32_t floor) const {
    const int32_t a = floors[0], b = floors[1];
    return int32_t(uint32_t(floor) + uint32_t(a < 0 ? -a : a) - 1u + (b < 0 ? 1u : 0u) + (a * b < 0 ? 1u : 0u));
}

int32_t& FloorRing::at(int32_t i) const {
    i += first;
    return buffer[most <= i ? i - most : i];
}

void FloorRing::pushBack(int32_t value) {
    if (count >= most)
        return;
    count += 1;
    at(count - 1) = value;
}

void FloorRing::popFront() {
    if (count <= 0)
        return;
    first = first + 1 >= most ? 0 : first + 1;
    count -= 1;
}

void FloorRing::renew(int32_t value) {
    int32_t two[2];
    for (int32_t& v : two) {
        v = count > 0 ? at(0) : buffer[0];
        popFront();
    }
    pushBack(two[0] == value ? two[1] : two[0]);
    pushBack(two[0] == value ? two[0] : two[1]);
}

// 0x004ACBA0
void Object0070C8E0::forgetFloorPlaces(int32_t place) {
    for (int32_t i = 0; i < placeFlags.size(); ++i) {
        PlaceFlagList* const list = placeFlags.at(i);
        if (!list)   // FIX (A): docs/fixes.md
            originalFaults(0x004ACBD0, "no list of place flags where one was put");
        PlaceFlags* flags = list->flags;
        if (!flags)   // FIX (A): docs/fixes.md
            originalFaults(0x004ACBE4, "a list of place flags with none: written through null");
        if (list->count > static_cast<uint32_t>(place))   // a place past the list's, the first one's
            flags += place;
        *flags = PlaceFlags{};
    }
}

// 0x004AD1F4
void Object0070C8E0::visitFloor(int32_t floor, uint32_t left) {
    if (left != 0) {
        if (floor != 0) {
            if (!m40)   // FIX (A): docs/fixes.md
                originalFaults(0x002E0030, "no kind of place: its floors read through null");
            forgetFloorPlaces(m40->floorPlace(floor));
        }
        return;
    }
    const int32_t value = floor < 0 ? 0 : floor > 10 ? 10 : floor;
    if (visited.count == 0) {
        visited.pushBack(value);
        return;
    }
    bool found = false;
    for (int32_t i = visited.count - 1; i != -1 && !found; --i)
        found = visited.at(i) == value;
    if (found && visited.count != 1) {
        visited.renew(value);
    } else if (!found && visited.count > 1) {
        forgetFloorPlaces(visited.at(0));   // the oldest
        visited.popFront();                 // 0x004AD498
    }
    if (visited.count >= visited.most)
        visited.popFront();
    visited.pushBack(value);
}

// 0x001BAC90
void MapKind::allocate(int32_t rows_) {
    if (rows_ > 0) {
        const uint32_t n = uint32_t(rows_);
        void* block = sead::allocFromHeap(8u + n * MapRow::k3dsSize, nullptr, 4, n * sizeof(MapRow));   // 0x0010CEE0
        if (block) {
            MapRow* made = static_cast<MapRow*>(block);
            for (uint32_t i = 0; i < n; ++i)   // the array constructor 0x00100118 with 0x001BAABC
                new (&made[i]) MapRow();
            rows = made;
            count = n;
        }
    }
    m00 = rows_;
}

// The rows are one block, 0x20 bytes each (0x001BAC90), and the current row one of them (0x001BBF24): word `id >> 5`
// past its +0x1C is that many words on in the block. Of a row's words, its group (+0x00) and +0x1C are plain numbers;
// +0x04 to +0x1B are its three strings' vtables and text addresses, which the original reads as flags. FIX (A): ours
// stops there, and past the block's last row (heap the original reads on into).
uint32_t& MapKind::flagWord(uint32_t id, uint32_t at) const {
    const uint64_t from = uint64_t(m10 - rows) * MapRow::k3dsSize + 0x1C + 4u * uint64_t(id >> 5);
    const uint64_t row = from / MapRow::k3dsSize;
    if (m10 < rows || row >= count)
        originalFaults(at, "a map flag id past its kind's rows: the original reads on past the block");
    MapRow& r = rows[row];
    switch (from % MapRow::k3dsSize) {
    case 0x00: return r.group;
    case 0x1C: return r.m1C;
    default:
        originalFaults(at, "a map flag id reaching a row's strings: the original reads a vtable or text address as flags");
    }
}

// 0x0052A07C
bool MapKind::flag(uint32_t id) const {
    if (!m10)
        originalFaults(0x0052A088, "no part at +0x40's +0x10");
    return (flagWord(id, 0x0052A088) >> (id & 31) & 1) != 0;
}

// 0x001BB754
void MapKind::setFlag(uint32_t id, bool on) {
    if (!m10)
        originalFaults(0x001BB76C, "no row at the kind's +0x10");
    uint32_t& w = flagWord(id, 0x001BB76C);
    w = on ? w | 1u << (id & 31) : w & ~(1u << (id & 31));
}

// 0x004AB7F0
void Object0070C8E0::readMapdata() {
    sead::ResourceLoadArg arg;   // built on the stack from 0x004AB7F8 to 0x004AB86C
    arg.path = sead::SafeString("Byaml/Mapdata.byaml");   // the text at 0x004ABA70
    arg.archiveName = sead::SafeString("World");          // 0x0069E0F8
    arg.b34 = 7;
    arg.b35 = 0;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A): the original calls the load on a null root
        originalFaults(0x004AB874, "no resource root at 0x00712538");
    const sead::NamedResource* file = ResourceRoot::sInstance->load(arg);
    if (!file)   // FIX (A): the original reads the file's bytes through null
        originalFaults(0x004AB878, "Mapdata.byaml not loaded");
    const ByamlIter top(file->data, file->dataSize);

    ByamlIter list;   // 0x003C7A70
    if (top.tryGetIterByKey(&list, "numeric")) {   // 0x004ABA88
        const int32_t kindCount = list.getSize();
        for (int32_t i = 0; i < kindCount; ++i) {
            int32_t rows_ = 0;
            if (!list.tryGetIntByIndex(&rows_, i))
                continue;
            if (i >= 0x40)   // FIX (A): the original writes past the kinds into the rest of the object
                originalFaults(0x004AB8EC, "a Mapdata kind past the object's 64");
            kinds[i].allocate(rows_);
        }
    }
    if (!top.tryGetIterByKey(&list, "scene"))   // 0x004ABA90
        return;
    const int32_t sceneCount = list.getSize();
    ByamlIter entry;   // 0x003C7A70
    for (int32_t i = 0; i < sceneCount; ++i) {
        if (!list.tryGetIterByIndex(&entry, i))
            return;
        sead::SafeString name, description, author;
        const char* text = nullptr;
        if (entry.tryGetStringByIndex(&text, 0))
            name = sead::SafeString(text);
        text = nullptr;
        if (entry.tryGetStringByIndex(&text, 1))
            description = sead::SafeString(text);
        text = nullptr;
        if (entry.tryGetStringByIndex(&text, 4))
            author = sead::SafeString(text);
        int32_t kind = 0, number = 0, group = 0;
        entry.tryGetIntByIndex(&kind, 2);
        entry.tryGetIntByIndex(&number, 3);
        entry.tryGetIntByIndex(&group, 5);
        if (uint32_t(kind) >= 0x40)   // FIX (A): the original reads a kind past the object's 64
            originalFaults(0x004ABA20, "a Mapdata row's kind past the object's 64");
        MapKind& k = kinds[kind];
        if (!k.rows)   // FIX (A): the original writes the row through null (or near it)
            originalFaults(0x004ABA3C, "a Mapdata row whose kind has no rows");
        MapRow& to = k.count > uint32_t(number) ? k.rows[number] : k.rows[0];
        to.group = uint32_t(group);
        to.name = name;
        to.description = description;
        to.author = author;
    }
}

// 0x00172018
void Object0070D858::end(int32_t how) {
    if (m70 == 9)
        return;
    m2D8 = m2C8;
    if (m2C0 == -1) {
        m2DC = -1;
    } else {
        const int32_t left = int32_t(uint32_t(uint64_t(m2C0)) - m2C8);
        m2DC = left < 0 ? 0 : left;
    }
    const int32_t kind = m70 < 9 ? m70 : 0;
    if (!ends[kind])
        notPorted(kEnds[kind]);
    ends[kind]->invoke(how);
    m70 = 9;
    m2C0 = -1;
    m2C8 = 0;
    m2B4 &= ~2u;
    m2D4 = uint8_t(how);
}

// 0x0058DCB8
bool Object007142C8::letsRaceBegin(const Object007142C8* self) {
    if (!self)
        originalFaults(0x0058DCB8, "no object at 0x007142C8: its +0x110 is read through null");
    return !self->m110 || (self->m110->state == UiNode::kHidden && self->m110->next == UiNode::kHidden);
}

// 0x001725D0
void Object0070D858::step(Object0070D858* self) {
    if (!self)
        originalFaults(0x001725D8, "no object at 0x0070D858: the race on is read through null");
    Object0070D858& race = *self;
    if (race.m70 == 9 || race.m2B4 & 2)
        return;
    if (!(race.m2B4 & 4)) {
        if (!Object007142C8::letsRaceBegin(Object007142C8::sInstance))
            return;
        race.m2B4 |= 4;
    }
    const auto ask = [&](const Ask* asks, const uint32_t* addresses) {
        const uint32_t i = race.m70 < 9 ? race.m70 : 0;
        if (!asks[i])
            notPorted(addresses[i]);
        return asks[i](race) != 0;
    };
    if (ask(race.steps, kSteps) && race.m2C8 != 0xFFFFFFFF)
        ++race.m2C8;
    if (!ask(race.overs, kOvers) || race.m70 == 9 || race.m2C0 == -1 || int64_t(race.m2C8) < race.m2C0)
        return;
    if (race.m70 >= 6 && race.m70 <= 8)
        race.m2C8 = uint32_t(uint64_t(race.m2C0));
    else
        race.end(1);
}

// 0x00523718
float Object0070D858::seconds() const {
    uint32_t frames = 0;
    if (m70 != 9 && m2C0 != -1) {
        const uint32_t d = uint32_t(uint64_t(m2C0)) - m2C8;
        if (int32_t(d) >= 0)
            frames = d;
    }
    return static_cast<float>(frames) * albw_f32_from_bits(0x3C888889u);
}

// 0x00523958
float Object0070D858::fraction() const {
    if (m70 == 9 || m2C0 == -1)
        return 0.0f;
    const uint64_t whole = uint64_t(m2C0);
    const float total = albw_f32_from_bits(s64_to_float_bits(uint32_t(whole), uint32_t(whole >> 32)));
    const float f = albw_f32_canon(static_cast<float>(m2C8) / total);
    if (0.0f > f)
        return 0.0f;
    if (f > 1.0f)
        return 1.0f;
    return f;
}

namespace {

// The room Link is in; null with none.
StageRoom* linksRoom(const Object0070C8E0& map, uint32_t reader) {
    if (!map.stage || map.stage->room < 0)
        return nullptr;
    if (map.stage->room >= StageObject::kRooms)   // FIX (A): docs/fixes.md
        originalFaults(reader, "a room past the stage's 64");
    return &map.stage->rooms[map.stage->room];
}

// The same when a camera may be held.
StageRoom* roomNow(const Object0070C8E0& map, uint32_t reader) { return map.m7ABC ? linksRoom(map, reader) : nullptr; }

// FIX (A): docs/fixes.md
const Object0070C8E0& known(const Object0070C8E0* map, uint32_t reader) {
    if (!map)
        originalFaults(reader, "no object at 0x0070C8E0: its stage read through null");
    return *map;
}

}  // namespace

StageRoom* Object0070C8E0::stageRoom() const {
    if (!stage || stage->room < 0 || stage->roomCount <= stage->room)
        return nullptr;
    if (stage->room >= StageObject::kRooms)   // FIX (A): docs/fixes.md
        originalFaults(0x002734F8, "a room past the stage's 64");
    return &stage->rooms[stage->room];
}

int32_t Object0070C8E0::roomNumber(const Object0070C8E0* map) {
    const StageRoom* const room = linksRoom(known(map, 0x00581D60), 0x00581D94);
    return room ? room->number : -1;
}

int8_t Object0070C8E0::roomTurned(const Object0070C8E0* map) {
    const StageRoom* const room = linksRoom(known(map, 0x00581DAC), 0x00581DE0);
    return room ? int8_t(room->m3FF) : int8_t(0);
}

float Object0070C8E0::roomFloor(const Object0070C8E0* map) {
    const StageRoom* const room = linksRoom(known(map, 0x00581F68), 0x00581F98);
    return room ? room->boxMin[1] : 0.0f;
}

bool Object0070C8E0::holdCamera(float push[3], const float place[3], const float followed[3]) {
    StageRoom* const room = roomNow(*this, 0x005230C0);
    return room && room->holdCamera(push, place, followed);
}

bool Object0070C8E0::holdCameraMove(float push[3], const float to[3], const float followed[3], const float from[3]) {
    StageRoom* const room = roomNow(*this, 0x005230E4);
    return room && room->holdCameraMove(push, to, followed, from);
}

// 0x00537B38, 0x00537B48
int32_t Object0070FB60::part10Kind() const {
    if (!m10)
        originalFaults(0x00537B48, "no part at +0x10");
    switch (m10->part40C.m28[0]) {
    case 2:
        return 0;
    case 3:
        return 1;
    case 4:
        return 2;
    case 5:
        return 3;
    default:
        return 4;
    }
}

// 0x005568B0
uint8_t Object0070FB60::part10Byte598() const {
    if (!m10)
        originalFaults(0x005568B4, "no part at +0x10");
    return m10->m598;
}

namespace {

const player::Player& playerOf(const Object0070FB60* link, uint32_t at) {
    if (!link)
        originalFaults(at, "no object of Link's");
    if (!link->m10)
        originalFaults(at + 4, "no Player");
    return *link->m10;
}

}  // namespace

uint8_t Object0070FB60::maxLife(const Object0070FB60* link) { return playerOf(link, 0x005568A4).m599; }
uint8_t Object0070FB60::firstKeys(const Object0070FB60* link) { return playerOf(link, 0x00556984).part40C.m25; }
uint8_t Object0070FB60::otherKeys(const Object0070FB60* link) { return playerOf(link, 0x005569F8).part40C.m24; }

// 0x00361658
void Object0070FB60::setPlayerBit1() {
    if (!m10)
        originalFaults(0x0036165C, "Link with no Player");
    m10->m2E0 |= 2;
}

// 0x0051AA0C, with 0x00476BA0
void Object007142C8::leavePart80() {
    if (!m80)
        return;
    if (!m80->m158)
        originalFaults(0x00476BB0, "the part at +0x80 with none at its +0x158");
    m80->m158->close();
}

// 0x0051B20C, with 0x0043D874
void Object007142C8::roomChanged() {
    if (m80 && m80->m150 && m80->m148 == m80->m150)
        m80->m150->roomChanged();
}

// 0x00476BA8
void Object007142C8::Part158::close() {
    const auto between1And5 = [](const State* s, uint32_t at) {
        if (!s)
            originalFaults(at, "one of the two parts whose states are asked is not there");
        return static_cast<uint32_t>(s->m3C - 1) < 5;
    };
    if (stateCC.current == 2) {
        stateF0.changeState(0xB);
    } else if (between1And5(m1F4, 0x00476BC8) || between1And5(m1F8, 0x00476BDC)) {
        stateF0.changeState(0xB);
        stateCC.changeState(2);
    }
}

// 0x00556E64
// 0x00556E7C
bool Object0070FB60::part14Is(int32_t value) const {
    if (!m14)
        originalFaults(0x00556E80, "no part at Link's +0x14");
    return m14->current == value;
}

// 0x0053FD24. FIX (A): with no object or no part at its +0x14 the original reads through null.
bool Object0070FB60::check53FD24(const Object0070FB60* link) {
    if (!link)
        originalFaults(0x0053FD24, "no object at 0x0070FB60");
    if (!link->m14)
        originalFaults(0x0053FD3C, "no part at Link's +0x14");
    return link->m14->check53FD30(0);
}

// 0x0053FF30. FIX (A): a state past the table (or below 0) stops; the original reads the words that lie there.
bool Object0070FB60::stateFlag4000() const {
    if (!m14)
        originalFaults(0x0053FF38, "no part at Link's +0x14");
    if (uint32_t(int32_t(m14->current)) >= uint32_t(player::kStateCount))
        originalFaults(0x0053FF44, "a state past the table of Link's states");
    return (player::kStates[m14->current].flags & 0x4000) != 0;
}

namespace {

// Bit `id` (word id >> 5, bit id & 31) of the words from `first` of `run`, read at `at`. The original reads any word
// past them; past the run (the object's own data, whose bits are not the port's) the port stops (FIX (A),
// docs/fixes.md).
template <size_t N>
bool flagBit(const uint32_t (&run)[N], uint32_t first, uint32_t id, uint32_t at) {
    if ((id >> 5) >= N - first)
        originalFaults(at, "a flag past the object's flag sets");
    return (run[first + (id >> 5)] >> (id & 31) & 1) != 0;
}

}  // namespace

// 0x005822A0, with 0x0052A07C (bank 1), 0x0052A1B4 (bank 2) and 0x0052A05C (bank 3).
bool Object0070C8E0::flagOf(uint32_t id, uint32_t bank) const {
    if (id == 0 || bank >= 5)
        return false;
    if (bank == 0)
        return flagBit(m76A4, 0, id, 0x005822D4);
    if (bank == 4) {
        const Object0070B728* save = Object0070B728::sInstance;
        return save && save->flag(id & 0xFFFF);
    }
    if (!m40)
        originalFaults(bank == 1 ? 0x0052A07C : bank == 2 ? 0x0052A1BC : 0x0052A064, "no part at +0x40");
    if (bank == 2)
        return flagBit(m40->bits11C, 8, id, 0x0052A1BC);
    if (bank == 3)
        return flagBit(m40->bits11C, 0, id, 0x0052A064);
    return m40->flag(id);
}

// 0x00581B24. FIX (A): a number past the stage's rooms names what follows them in the original (docs/fixes.md).
const StageRoom* Object0070C8E0::roomOf(int32_t number) const {
    if (!stage || number < 0)
        return nullptr;
    if (number >= StageObject::kRooms)
        originalFaults(0x00581B4C, "a room's number past the stage's rooms: read past them");
    return &stage->rooms[number];
}

// 0x00581C5C. FIX (A): as roomOf.
const StageRoom* Object0070C8E0::currentRoom() const { return linksRoom(*this, 0x00581C90); }

// 0x00581AD8. The rows are one block, so a serial past a row's bits is in the next ones.
bool Object0070C8E0::serialTaken(int32_t serial) const {
    const uint32_t row = stateCount > stageNumber ? stageNumber : 0;
    const uint64_t word = uint64_t(row) * StageState::kWords + (uint32_t(serial) >> 5);
    if (!states || word / StageState::kWords >= stateCount)   // FIX (A): docs/fixes.md
        originalFaults(0x00581B0C, "a serial past the kind's state rows: the original reads on past the block");
    return (states[word / StageState::kWords].bits[word % StageState::kWords] >> (uint32_t(serial) & 31) & 1) != 0;
}

// 0x004AB6A8
void Object0070C8E0::setSerialTaken(uint32_t serial, bool taken) {
    const uint32_t row = stateCount > stageNumber ? stageNumber : 0;
    const uint64_t word = uint64_t(row) * StageState::kWords + (serial >> 5);
    if (!states || word / StageState::kWords >= stateCount)   // FIX (A): docs/fixes.md
        originalFaults(0x004AB6EC, "a serial past the kind's state rows: the original writes on past the block");
    uint32_t& bits = states[word / StageState::kWords].bits[word % StageState::kWords];
    const uint32_t bit = 1u << (serial & 31);
    bits = taken ? bits | bit : bits & ~bit;
}

// 0x0053F400, 0x0053F408
uint32_t Object0070FB60::aimAngle() const {
    if (!m14)
        originalFaults(0x0053F408, "no +0x14 on the Link object");
    return !m14->slot || std::holds_alternative<std::monostate>(*m14->slot) ? 0 : m14->action().m58;
}

// 0x00556D48
bool Object0070FB60::part14Has44() const {
    if (!m14)
        originalFaults(0x00556D54, "no +0x14 on the Link object");
    if (!Object0070B728::sInstance)
        originalFaults(0x00556D58, "no object at 0x0070B728");
    const Object0070B728Part44* const other = Object0070B728::sInstance->m44;
    return other && other == static_cast<const Object0070B728Part44*>(m14->parts[4]);
}

// 0x00361580
void Object0070FB60::setPart14Byte7C(Object0070FB60* object, uint8_t value) {
    if (!object)
        originalFaults(0x00361580, "no object at 0x0070FB60");
    if (!object->m14)
        originalFaults(0x00361584, "no part at +0x14");
    object->m14->m7C = value;
}

// 0x005569BC
bool Object0070FB60::part14Is67() const {
    if (!m14)
        originalFaults(0x005569C0, "no part at Link's +0x14");
    return m14->current == 0x67;
}

// 0x00556A04
bool Object0070FB60::part14Is68To6A() const {
    if (!m14)
        originalFaults(0x00556A08, "no part at Link's +0x14");
    return m14->current >= 0x68 && m14->current <= 0x6A;
}

bool player::Player::hasItem(const Player* player, int32_t item) {
    if (!player)   // FIX (A)
        originalFaults(0x0052E5F8, "an item asked for with no Player: read through null");
    for (const ButtonSlot& p : player->m694)
        if (p.m05 == item)
            return true;
    return false;
}

bool Object0070FB60::hasItem(const Object0070FB60* link, uint32_t item) {
    if (item >= 0x18)
        return false;
    if (!link)   // FIX (A)
        originalFaults(0x00556A50, "an item asked for with no Link: read through null");
    return player::Player::hasItem(link->m10, int32_t(item));
}

bool Object0070FB60::part28Not1() const {
    if (!m28)
        originalFaults(0x00556E68, "no part at +0x28");
    return m28->flat();
}

void Object0070FB60::tellCamera(CameraSubject& out) {
    const Object0070FB60* const object = sInstance;   // FIX (A), here and below: docs/fixes.md
    if (!object)
        originalFaults(0x0052E94C, "no Link: the camera's look at him read through null");
    const player::Player* const p = object->m10;
    if (!p)
        originalFaults(0x0052E95C, "Link with no Player");
    if (!p->m5FC)
        originalFaults(0x0052E964, "the Player with no part at +0x5FC");
    out.m08 = p->m5FC->m24;
    if (!p->m614)
        originalFaults(0x0052E970, "the Player with no part at +0x614");
    const int16_t kind = p->m614->current;
    out.way = p->m3E8;
    if (kind != 0x35 && kind != 0x37 && kind != 0x33 && kind != 0x2C && p->m5FC->m24 > 0.0f)   // 0x0054C998
        out.way = p->m5FC->m2C + 59652324u;   // the word at 0x00710DBC, set at start-up: 5 degrees
    if (!p->m604)
        originalFaults(0x0052E9A8, "the Player with no part at +0x604");
    out.m1E = uint16_t(p->m604->ground.m04);
    out.m20 = &p->m5AC;
    out.m24 = p->m604->m5C;
    out.floor = Object0070C8E0::roomFloor(Object0070C8E0::sInstance);
    if (!object->m18)   // 0x00556A80
        originalFaults(0x0052E9E8, "Link with no part at +0x18");
    for (int i = 0; i < 3; ++i)
        out.m10[i] = object->m18->m4E4[i];
    out.m2C = kind == 0x67;
    out.m1C = p->m3DC[0] == 0.0f && p->m3DC[2] == 0.0f ? 1 : 0;
    if (p->m604->ground.flags & 8)
        out.m1C |= 2;
    if (!p->m618)   // 0x00546244
        originalFaults(0x00546244, "the Player with no part at +0x618");
    out.m00 = p->m618->m2C;
    out.place = p->m618->place;
}

}  // namespace albw
