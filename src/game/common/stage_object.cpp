// The stage object, its rooms, entrances and blocks of scenery (stage_object.h), decompiled by hand. docs/stages.md, "The
// rooms, entrances and scenery blocks, ported".
#include "game/common/stage_object.h"

#include <cstring>
#include <new>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/actors.h"
#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/common/byaml_iter.h"
#include "game/common/camera_area.h"
#include "game/common/entry_actor.h"
#include "game/common/met_actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b800.h"
#include "game/common/place_request.h"
#include "game/common/way_in_event.h"
#include "game/common/world_objects.h"
#include "game/crt/float_to_s64.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"

namespace albw {

uint32_t Object00706E20::sHeldNumber = 0;

namespace {

constexpr uint16_t kEntranceId = 7;
constexpr uint16_t kRoomId = 0x1B;
constexpr uint32_t kLiftJumpStandL = 273;   // the word at 0x006934A4: MojLiftJumpStandL
constexpr float kFadeStep = 0.05f;          // the word at 0x0016E814, and at 0x0016E874

// A room's floor, "ARG" 1 of its entry, as a signed halfword. An actor in no room has the room -1: what is read for its
// floor is the upper half of the y of the entrance 33's second place. FIX (A): a room past the stage's 64, or below -1,
// stops at `at`.
int16_t floorOfRoom(const StageObject& stage, int32_t room, uint32_t at) {
    if (room == -1)
        return static_cast<int16_t>(albw_f32_bits(stage.entrances[33].position2[1]) >> 16);
    if (static_cast<uint32_t>(room) >= static_cast<uint32_t>(StageObject::kRooms))
        originalFaults(at, "a room past the stage's 64: its floor read past the rooms");
    return static_cast<int16_t>(stage.rooms[room].entry.arg1);
}

// An actor told to go, as 0x00437438 and 0x00437560 do it (0x004374C0 to 0x00437544, 0x004376AC and 0x004377AC): its
// effects first, when it is built on the class of 0x006F64F4.
void sendOff(Actor& actor) {
    if (auto* const moving = dynamic_cast<Actor006F64F4*>(&actor))
        moving->setEffects3A(0);   // a group tells each of its members
    actor.m2D7 = 1;
}

}  // namespace

// 0x0058F214
void Actor006F6314::setEffects3A(uint8_t value) {
    for (int32_t i = 0; i < listeners.size(); ++i) {
        if (!listeners.ptrs)   // FIX (A): docs/fixes.md
            originalFaults(0x0058F23C, "a group with no list of members: read through null");
        FlagListener* const member = listeners.at(i);
        if (!member)   // FIX (A): docs/fixes.md
            originalFaults(0x0058F240, "no member where one was put: its slots read through null");
        member->setEffects3A(value);
    }
}

void Actor006F6314::calc() { notPorted(0x0016FAB0); }
void Actor006F6314::startEffects() { notPorted(0x001E4C74); }
void Actor006F6314::slot40() { notPorted(0x001E548C); }
const char* Actor006F6314::effectsName() const { notPorted(0x0052FA40); }

uint32_t entryAngle(float degrees) { return uint32_t(float_bits_to_s64(albw_f32_bits(degrees * 11930465.0f))); }

// 0x006890C8
HeapSafeString* makeHeapText(void* block, sead::Heap* heap, const sead::SafeString& text) {
    const int32_t length = text.calcLength();
    const int32_t size = length + 1;
    char* const buffer = static_cast<char*>(sead::allocFromHeap(uint32_t(size), heap, 4, std::size_t(size)));
    if (!buffer)   // FIX (A): docs/fixes.md
        originalFaults(0x006891AC, "no room for a text: its last byte written through null");
    std::memset(buffer, 0, std::size_t(size));   // 0x001164A8
    HeapSafeString* const s = new (block) HeapSafeString;
    s->buffer = buffer;
    s->size = size;
    std::memcpy(buffer, text.cstr(), std::size_t(length));   // 0x0010E3C4
    buffer[length] = '\0';
    return s;
}

// 0x0016ECBC
StageRoom::StageRoom() {
    for (int16_t& e : entrances)
        e = -1;
    state.owner = this;
    state.allocTables(5, nullptr, nullptr, 0x0016EE34, 0x0016EE70);   // 0x0010BA78, filled from 0x0069E054 and 0x0069E00C
    state.allocNames(5);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    static const struct {
        const char* name;
        void (StageRoom::*enter)();
        void (StageRoom::*execute)();
    } kStates[5] = {{"cState_Sleep", &StageRoom::enterSleep, &StageRoom::executeSleep},         // 0x0016F08C
                    {"cState_FadeIn", &StageRoom::enterFadeIn, &StageRoom::executeFadeIn},      // 0x0016F0A0
                    {"cState_Active", &StageRoom::enterActive, &StageRoom::executeActive},      // 0x0016F0B0
                    {"cState_FadeOut", &StageRoom::enterFadeOut, &StageRoom::executeFadeOut},   // 0x0016F0C0
                    {"cState_Destroy", &StageRoom::enterDestroy, &StageRoom::executeDestroy}};  // 0x0016F0D0
    for (int32_t i = 0; i < 5; ++i) {
        state.setStateName(i, sead::SafeString(kStates[i].name), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kStates[i].enter;
        state.execute[i] = kStates[i].execute;
        state.exit[i] = nullptr;
    }
    state.changeState(Sleep);   // 0x0065888C
}

void StageRoom::enterSleep() { m3F8 = 0.0f; }

// 0x0016E930
void StageRoom::enterFadeIn() {
    if (m3FE == 0) {
        StageObject::makeRoomThings(static_cast<int16_t>(number));
        m3FE = 1;
    }
}

// 0x0016E7AC
void StageRoom::executeFadeIn() {
    const Object00706E20* const actors = Object00706E20::sInstance;
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x0016E7B4, "no object at 0x00706E20: its queue's count read through null");
    if (actors->queueCount != 0 || actors->fresh.count != 0)
        return;
    float faded = albw_f32_canon(m3F8 + kFadeStep);
    if (albw_fcmp_gt(faded, 1.0f))
        faded = 1.0f;
    m3F8 = faded;
    if (static_cast<int32_t>(albw_f32_bits(faded)) < 0x3F800000)   // its bits, signed: a NaN is past 1
        return;
    state.changeState(Active);
}

// 0x0016E8F8
void StageRoom::enterActive() {
    if (m3FE == 0) {
        StageObject::makeRoomThings(static_cast<int16_t>(number));
        m3FE = 1;
    }
    m3F8 = 1.0f;
}

// 0x0016E834
void StageRoom::executeFadeOut() {
    float faded = albw_f32_canon(m3F8 - kFadeStep);
    if (albw_fcmp_lo(faded, 0.0f))
        faded = 0.0f;
    m3F8 = faded;
    if (albw_fcmp_hi(faded, 0.0f))
        return;
    state.changeState(Destroy);
}

// 0x0016E95C
void StageRoom::enterDestroy() {
    m3F8 = 0.0f;
    if (m3FE == 0)
        return;
    Object00706E20::takeRoomThings(static_cast<int16_t>(number));
    m3FE = 0;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)   // FIX (A): docs/fixes.md
        originalFaults(0x0016E994, "no world: the kind of place read through null");
    const int32_t kind = world->room.kind;
    if (kind != 0xB && kind != 0x11 && kind != 0x14)   // the dungeons whose floors are all there at once
        return;
    const int32_t floor = static_cast<int16_t>(entry.arg1);
    if (floor != 0 && !Object0070C8E0::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x002E002C, "no object at 0x0070C8E0: the floor's place read through null");
    if (floor != 0)
        Object0070C8E0::sInstance->visitFloor(floor, 1);
}

// 0x0016E820
void StageRoom::executeDestroy() { state.changeState(Sleep); }

// 0x0027A3A8
void StageObject::makeRoomThings(int16_t room) {
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)   // FIX (A), here and below: docs/fixes.md
        originalFaults(0x0027A3BC, "no object at 0x0070C8E0: its stage read through null");
    const StageObject* const stage = map->stage;
    if (!stage)
        originalFaults(0x0027A3C0, "no stage object: its kept entries read through null");
    const int32_t count = stage->kept.size();   // as it was before the first is made
    for (int32_t i = 0; i < count; ++i) {
        const Placement& record = *stage->kept.at(i);
        if (record.serial < 0)
            continue;
        if (!record.profile)
            originalFaults(0x00547AD8, "an entry with no profile: read through null");
        if (record.profile->m21 == 0 || record.leftOut(*map) || record.taken(*map))
            continue;
        Object00706E20* const actors = Object00706E20::sInstance;
        if (record.waitsAs(2)) {
            if (Object00706E20::findUnique(actors, record.unique, 0))
                continue;
            const int16_t filled = floorOfRoom(*stage, room, 0x0027A46C);
            if (floorOfRoom(*stage, record.room, 0x0027A470) != filled)
                continue;
        } else {
            if (record.room != room)
                continue;
            if (!actorMadeAtOnce(record.profile->id)) {
                Object00706E20::queueRecord(actors, record);
                continue;
            }
        }
        Object00706E20::spawnActor(actors, record, 0);
    }
}

// 0x0052FBDC
Actor* Object00706E20::findUnique(const Object00706E20* actors, int32_t unique, int32_t skip) {
    if (unique <= 0)
        return nullptr;
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x0052FBE8, "no object at 0x00706E20: its actors read through null");
    for (Actor** slot = actors->begin; slot != actors->end; ++slot) {
        Actor* const actor = *slot;
        if (actor && actor->m2D7 == 0 && actor->record.unique == unique && --skip < 0)
            return actor;
    }
    return nullptr;
}

// 0x0027B0A8, with 0x0052FD7C
void Object00706E20::takeRoomThings(int16_t room) {
    uint32_t held = 0;
    if (const Object0070FB60* const link = Object0070FB60::sInstance) {
        if (!link->m2C)   // FIX (A): docs/fixes.md
            originalFaults(0x0027B0BC, "no part at Link's +0x2C: the number he holds read through null");
        held = *link->m2C;
    }
    sHeldNumber = held;
    if (!sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0052FD88, "no object at 0x00706E20: its actors read through null");
    for (Actor** slot = sInstance->begin; slot != sInstance->end; ++slot)
        if (*slot && (*slot)->m2D7 == 0)
            leaveRoom(**slot, room);
}

// 0x00437560
void Object00706E20::leaveRoom(Actor& actor, int16_t room) {
    const uint32_t number = actor.m2CC;
    if (number == Object0070FB60::actorNumber(Object0070FB60::sInstance))
        return;
    const Placement& record = actor.record;
    if (record.serial < 0) {   // no entry of the stage's with a serial: the room's, or in none
        if ((record.m2C0 & 1) != 0 || (record.room >= 0 && record.room != room))
            return;
    } else {
        if (!record.profile)   // FIX (A): docs/fixes.md
            originalFaults(0x004376B4, "an actor with no profile: read through null");
        if (record.profile->m21 != 1 || record.room != room)
            return;
    }
    if (number == sHeldNumber) {
        if (auto* const held = dynamic_cast<Actor007260D0*>(&actor))
            held->roomGone();
        return;
    }
    sendOff(actor);
}

// 0x00437438
void Object00706E20::leaveFloor(Actor& actor, int32_t floor) {
    const Placement& record = actor.record;
    if (!record.profile)   // FIX (A), here and below: docs/fixes.md
        originalFaults(0x0043744C, "an actor with no profile: read through null");
    if (record.profile->m21 != 2)
        return;
    const Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x005821B4, "no object at 0x0070C8E0: its stage read through null");
    if (!map->stage)
        originalFaults(0x0043746C, "no stage object: the floor of a room read through null");
    const int16_t theirs = floorOfRoom(*map->stage, record.room, 0x0043746C);
    // Unsigned: with `floor` -1 the floors from -2 up to 0 hold nothing, so every actor goes.
    const uint32_t at = static_cast<uint32_t>(static_cast<int32_t>(theirs));
    if (at >= static_cast<uint32_t>(floor) - 1u && static_cast<uint32_t>(floor) + 1u >= at)
        return;
    if (record.profile->id == kLiftJumpStandL && record.arg3 != 0 && theirs >= 7 && theirs <= 9)
        return;
    sendOff(actor);
}

// 0x0016EA5C
void StageRoom::setUp(const Placement& entry_) {
    entry = entry_;
    number = int16_t(entry_.arg0);
    number2 = number;
    railCount = 0;
    for (int32_t i = 0; i < Placement::kMostRails; ++i)
        rails[i] = entry_.rails[i];
    while (railCount < Placement::kMostRails && rails[railCount].rail >= 0)
        ++railCount;
    for (int32_t i = 0; i < 3; ++i)
        middle[i] = albw_f32_canon((boxMin[i] + boxMax[i]) * 0.5f);
}

void StageRoom::addEntrance(int16_t number_) {
    const int32_t at = entranceCount;
    entranceCount = at + 1;
    if (at < kMostEntrances)
        entrances[at] = number_;
    else   // the halfword past the list is the count's low one; a stage's numbers are below 0x40, so it comes no further
        entranceCount = int32_t((uint32_t(entranceCount) & 0xFFFF0000u) | uint16_t(number_));
}

// 0x0016E9D4
void StageRoom::setCameraArea(CameraArea* area) {
    cameraArea = area;
    if (!area)
        return;
    area->room = this;
    if (area->isClass(CameraArea::Class::Ring))
        m3FF = static_cast<const CameraRing*>(area)->turned;
}

bool StageRoom::holdCamera(float push[3], const float place[3], const float followed[3]) {
    if (!cameraArea)
        return false;
    cameraArea->hold(push, place, followed);
    return true;
}

bool StageRoom::holdCameraMove(float push[3], const float to[3], const float followed[3], const float from[3]) {
    if (!cameraArea)
        return false;
    cameraArea->holdMove(push, to, followed, from);
    return true;
}

void StageRoom::forgetCamera() {
    if (cameraArea)
        cameraArea->forget();
}

// 0x00277240
StageObject::StageObject(uint32_t address3ds)
    : sead::IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), watcher{this, &StageObject::slot08} {
    kept.setBuffer(kMostKept, keptBuffer);
    blocks.setBuffer(kMostBlocks, blockBuffer);
}

// 0x0027735C. The rooms go after this, the last first (0x00100950), then its place among its heap's disposers.
StageObject::~StageObject() {
    if (Object0070C8E0* const map = Object0070C8E0::sInstance)
        map->lastStage = nullptr;
}

// 0x0016F13C
StageRoom::~StageRoom() {
    CollisionMgr* const collision = CollisionMgr::sInstance;
    if (collision && (node504.next || node504.prev))
        collision->mBF3C.erase(&node504);
}

bool (*StageObject::sLine)(const LineQuery&, uint32_t) = [](const LineQuery& query, uint32_t layers) {
    return CollisionMgr::line(CollisionMgr::sInstance, query, layers);
};

// 0x002771B4
int32_t StageObject::slot08(const LineAnswer* met) {
    if (highest[1] < met->place[1])   // not of no number
        std::memcpy(highest, met->place, sizeof highest);
    return 1;
}

// 0x002760AC
float StageObject::floorUnder(const float at[3], uint32_t layers) {
    const float from[3] = {at[0], at[1] + 1.0f, at[2]};
    const float to[3] = {at[0], at[1] - 20.0f, at[2]};
    LineQuery down;
    down.listener = &watcher;
    down.mask = 0xFF;
    down.to = to;
    down.from = from;
    highest[1] = -FLT_MAX;
    return sLine(down, layers) ? highest[1] : -FLT_MAX;
}

// 0x00276950
void StageObject::setEntrance(int16_t number, const StageEntrance& entrance) {
    if (number < 0 || number >= kEntrances)   // FIX (A): docs/fixes.md
        originalFaults(0x00276964, "an entrance's number past the stage's 64: the original writes over what is beside them");
    StageEntrance& to = entrances[number];
    to = entrance;
    std::memcpy(to.position2, entrance.position, sizeof to.position2);
}

// 0x002767E8
void StageObject::setRoom(const Placement& entry) {
    const int16_t number = int16_t(entry.arg0);
    if (number < 0 || number >= kRooms)   // FIX (A): docs/fixes.md
        originalFaults(0x00276844, "a room's number past the stage's 64: the original writes over what is beside them");
    StageRoom& r = rooms[number];
    const float halfX = entry.scale[0] * 0.5f, halfY = entry.scale[1] * 0.5f, halfZ = entry.scale[2] * 0.5f;
    const float middleY = entry.position[1] + halfY;
    r.boxMin[0] = albw_f32_canon(entry.position[0] - halfX);
    r.boxMin[1] = albw_f32_canon(middleY - halfY);
    r.boxMin[2] = albw_f32_canon(entry.position[2] - halfZ);
    r.boxMax[0] = albw_f32_canon(entry.position[0] + halfX);
    r.boxMax[1] = albw_f32_canon(middleY + halfY);
    r.boxMax[2] = albw_f32_canon(entry.position[2] + halfZ);
    r.setUp(entry);
    if (roomCount <= number)
        roomCount = number + 1;
}

// 0x0053B3E8
bool StageObject::findRoom(int32_t& found, const float* place) const {
    int32_t best = -1;
    float least = FLT_MAX;
    if (roomCount > 0 && !place)   // FIX (A): docs/fixes.md
        originalFaults(0x0053B408, "no place to find the room of: read through null");
    for (int32_t i = 0; i < roomCount; ++i) {
        const StageRoom& r = rooms[i];
        if (albw_fcmp_hi(r.boxMin[0], place[0]) || albw_fcmp_hi(place[0], r.boxMax[0]) || albw_fcmp_lt(place[1], r.boxMin[1]) ||
            albw_fcmp_hi(place[1], r.boxMax[1]) || albw_fcmp_lt(place[2], r.boxMin[2]) || albw_fcmp_hi(place[2], r.boxMax[2]))
            continue;
        const float x = albw_vfp_nmls(place[0] - r.middle[0], r.boxMax[0] - r.boxMin[0], 0.5f);
        const float z = albw_vfp_nmls(place[2] - r.middle[2], r.boxMax[2] - r.boxMin[2], 0.5f);
        const float far = albw_vfp_mla(x * x, z, z);
        if (albw_fcmp_gt(least, far)) {
            least = far;
            best = i;
        }
    }
    found = best < 0 ? room : best;
    return found != room;
}

// 0x00276664
bool StageObject::namedBy(int32_t number, int32_t room_) const {
    if (static_cast<uint32_t>(room_) >= static_cast<uint32_t>(kRooms))   // FIX (A): docs/fixes.md
        originalFaults(0x00276680, "a room past the stage's 64");
    const StageRoomList& list = rooms[room_].namedBy;
    for (int32_t i = 0; i < list.size(); ++i)
        if (list.at(i)->number == number)
            return true;
    return false;
}

// 0x002766D0
void StageObject::joinRooms() {
    for (int32_t i = 0; i < roomCount; ++i) {
        StageRoom& r = rooms[i];
        for (const Placement::Link& link : r.entry.links) {
            const int16_t to = link.v[0];
            if (to <= 0)
                break;
            for (int32_t k = 0; k < roomCount; ++k) {
                if (k == i || rooms[k].entry.unique != to)
                    continue;
                r.neighbors.pushBack(&rooms[k]);
                rooms[k].namedBy.pushBack(&r);
                break;
            }
        }
    }
}

void StageRoom::wake(bool fade) {
    if (state.current != FadeIn && state.current != Active)
        state.changeState(fade ? FadeIn : Active);
}

// 0x0016E8A8. FIX (A): docs/fixes.md.
void StageRoom::markSeen() const {
    const Object00709DF8* const world = Object00709DF8::sInstance;
    if (!world)
        originalFaults(0x0016E8B0, "no world: the kind of place read through null");
    if (static_cast<uint32_t>(world->room.kind - 9) > 0xC)
        return;
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (!map)
        originalFaults(0x0016E8D8, "no object at 0x0070C8E0: its kind read through null");
    if (!map->m40)
        originalFaults(0x0016E8E0, "no current kind: the rooms seen read through null");
    const uint32_t bit = entry.arg10, word = 16 + (bit >> 5);
    if (word >= sizeof map->m40->bits11C / sizeof map->m40->bits11C[0])
        originalFaults(0x0016E8E0, "a room's number on the map past the kind's flags: the original writes in the next kind's");
    map->m40->bits11C[word] |= 1u << (bit & 31);
}

// 0x002769DC. FIX (A), here and below: docs/fixes.md.
void StageObject::enterRoom(StageObject* stage, int32_t number, int32_t fade) {
    if (!stage)
        originalFaults(0x002769FC, "no stage: the room Link is in read through null");
    stage->lastRoom = stage->room;
    stage->room = static_cast<int16_t>(number);
    CollisionMgr::addRooms(CollisionMgr::sInstance, *stage);
    if (static_cast<uint32_t>(number) >= static_cast<uint32_t>(kRooms))
        originalFaults(0x00276A40, "a room past the stage's 64: read past the rooms");
    StageRoom& to = stage->rooms[number];
    gPlaceParts.roomLight(display::AssetSingleton::sInstance, to.entry.unique, number);
    to.wake(fade != 0);
    for (int32_t i = 0; i < to.namedBy.size(); ++i)
        to.namedBy.at(i)->wake(fade != 0);
    // What the rooms' handlers do comes first: the original asks again which room he is in.
    const int32_t now = stage->room;
    if (now >= 0 && stage->roomCount > now) {
        if (now >= kRooms)
            originalFaults(0x0016E87C, "a room past the stage's 64: its camera area read past the rooms");
        stage->rooms[now].forgetCamera();
    }
    to.markSeen();
}

// 0x00276D80
bool StageObject::takeOtherRooms(StageObject* stage, int32_t number) {
    if (!Object70B800::captureHidden(Object70B800::sInstance))
        return false;
    if (!stage)
        originalFaults(0x00276DC4, "no stage: its count of rooms read through null");
    if (stage->roomCount > 0 && static_cast<uint32_t>(number) >= static_cast<uint32_t>(kRooms))
        originalFaults(0x00276DF8, "a room past the stage's 64: the rooms that name it read past the rooms");
    for (int32_t i = 0; i < stage->roomCount; ++i) {
        const StageRoom& other = stage->rooms[i];
        if (i == number || other.state.current < StageRoom::FadeIn || stage->namedBy(i, number))
            continue;
        display::RenderSingleton::takeRoom(display::RenderSingleton::sInstance, other.number);
    }
    return true;
}

// 0x00276ED4
void StageObject::leaveOtherRooms(bool fade) {
    // FIX (A), here and below: docs/fixes.md.
    const auto isRoom = [](int32_t number) { return static_cast<uint32_t>(number) < static_cast<uint32_t>(kRooms); };
    if (roomCount > 0 && room != -1 && !isRoom(room))
        originalFaults(0x00276F30, "Link in a room past the stage's 64: the rooms that name it read past the rooms");
    // Before the first room stand the entrances: the list of the room -1 is in the entrance 51's place, whose x is the count.
    if (roomCount > 0 && room == -1 && albw_f32_bits_s(entrances[51].position[0]) > 0)
        originalFaults(0x00276F4C, "Link in no room: a room read through an entrance's place as an address");
    const StageRoomList* const lead = roomCount > 0 && room != -1 ? &rooms[room].namedBy : nullptr;
    const auto stays = [&](int32_t i) {
        if (i == room)
            return true;
        for (int32_t k = 0; lead && k < lead->ptrNum; ++k)
            if (lead->at(k)->number == i)
                return true;
        return rooms[i].m3FE == 0;
    };
    for (int32_t i = 0; i < roomCount; ++i)
        if (!stays(i))
            rooms[i].state.changeState(fade ? StageRoom::FadeOut : StageRoom::Destroy);

    if (room >= 0) {
        const Object00709DF8* const world = Object00709DF8::sInstance;
        if (!world)
            originalFaults(0x0027710C, "no world: the kind of place read through null");
        const int32_t kind = world->room.kind;
        const bool allFloors = kind == 0xB || kind == 0x11 || kind == 0x14;
        const bool dungeon = static_cast<uint32_t>(kind - 9) <= 0xC && !allFloors;
        if (!isRoom(room))
            originalFaults(dungeon ? 0x00277144 : 0x00277158, "Link in a room past the stage's 64: its floor read past the rooms");
        const Placement& here = rooms[room].entry;
        if (dungeon) {
            if (!Object0070C8E0::sInstance)
                originalFaults(0x004AD250, "no object at 0x0070C8E0: the floors visited read through null");
            Object0070C8E0::sInstance->visitFloor(static_cast<int16_t>(here.arg2), 0);
        }
        // The room -1's floor is in the entrance 33's second place, the upper half of its y.
        if (lastRoom != -1 && !isRoom(lastRoom))
            originalFaults(0x00277154, "the room before past the stage's 64: its floor read past the rooms");
        const int16_t before = static_cast<int16_t>(lastRoom == -1 ? albw_f32_bits(entrances[33].position2[1]) >> 16 : rooms[lastRoom].entry.arg1);
        const int16_t floor = static_cast<int16_t>(here.arg1);
        if (before != floor && allFloors)
            Object00706E20::floorChanged(floor);
    }
    if (Object007142C8::sInstance)
        Object007142C8::sInstance->roomChanged();
}

// 0x0027B078, with 0x0052FD7C
void Object00706E20::floorChanged(int32_t floor) {
    if (floor == 0)
        return;
    if (!sInstance)
        originalFaults(0x0052FD88, "no object at 0x00706E20: its actors read through null");
    for (Actor** slot = sInstance->begin; slot != sInstance->end; ++slot)
        if (*slot && (*slot)->m2D7 == 0)
            leaveFloor(**slot, floor);
}

// 0x0027BAFC
void StageObject::readSystem(uint16_t id, const ByamlIter& entry, const float origin[3]) {
    int32_t unique = 0;
    if (!entry.tryGetIntByKey(&unique, "UNQ"))   // 0x0027BE64
        return;
    if (!Object0070C8E0::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x0027BB44, "no object at 0x0070C8E0");
    StageObject* const stage = Object0070C8E0::sInstance->stage;
    if (!stage)   // FIX (A): docs/fixes.md
        originalFaults(0x0027BB50, "no stage object: its greatest UNQ read through null");
    if (stage->greatestUnique <= unique)
        stage->greatestUnique = unique;
    float scale[3], rotation[3], position[3];
    if (!readPlace(scale, rotation, position, entry))
        return;
    vec3_add(position, position, origin);
    for (float& p : position)
        p = albw_f32_canon(p);

    Placement record;
    if (id == kEntranceId) {
        if (!record.readNumbers(entry))
            return;
        record.readLinks(entry);
        int32_t room = 0;
        if (!entry.tryGetIntByKey(&room, "CLP"))   // 0x0027BE70
            return;
        const int16_t number = int16_t(record.arg0);
        StageEntrance e;
        std::memcpy(e.position, position, sizeof position);
        e.angle = entryAngle(rotation[1]);
        e.arg1 = record.arg1;
        e.room = int16_t(room);
        e.unique = int16_t(unique);
        e.link = record.linkCount ? record.links[0].v[0] : int16_t(-1);
        const char* name = nullptr;
        if (entry.tryGetStringByKey(&name, "NME"))   // 0x0027BE78
            if (void* block = sead::allocFromCurrentHeap(HeapSafeString::k3dsSize, sizeof(HeapSafeString)))
                e.name = makeHeapText(block, nullptr, sead::SafeString(name));
        stage->setEntrance(number, e);
        if (e.room < 0)
            return;
        if (e.room >= kRooms)   // FIX (A): docs/fixes.md
            originalFaults(0x0027BE44, "an entrance of a room past the stage's 64: a count past the object's end read");
        stage->rooms[e.room].addEntrance(number);
        return;
    }
    if (id == kRoomId) {
        std::memcpy(record.position, position, sizeof position);
        std::memcpy(record.scale, scale, sizeof scale);
        record.unique = int16_t(unique);
        if (!record.readNumbers(entry) || !record.readRails(entry))
            return;
        record.readLinks(entry);
        stage->setRoom(record);
        return;
    }
    if (!record.readNumbers(entry))
        return;
    StageBlock* const block = game_new<StageBlock>();
    if (!block)   // FIX (A): docs/fixes.md
        originalFaults(0x0027BC68, "no room for a block of scenery: its numbers written through null");
    block->unique = unique;
    std::memcpy(block->position, position, sizeof position);
    std::memcpy(block->scale, scale, sizeof scale);
    for (int32_t i = 0; i < 3; ++i)
        block->angles[i] = entryAngle(rotation[i]);
    block->arg0 = record.arg0;
    block->arg1 = record.arg1;
    block->arg2 = record.arg2;
    block->arg3 = record.arg3;
    block->arg4 = record.arg4;
    block->arg5 = record.arg5;
    block->arg6 = record.arg6;
    block->arg7 = record.arg7;
    stage->addBlock(block);
}

}  // namespace albw
