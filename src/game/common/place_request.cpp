// Another place asked for, and Link walking into one (place_request.h, object_00709df8.h, way_in_event.h), decompiled by hand.
// docs/world-frame.md, "Asking for another place".
#include "game/common/place_request.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/app/engine_singleton.h"
#include "game/app/main_singletons.h"
#include "game/common/fader_set.h"
#include "game/common/fader_tasks.h"
#include "game/common/game_tables.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/way_in_event.h"
#include "game/common/world_kind.h"
#include "game/common/world_objects.h"
#include "game/common/world_start.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/task_mgr.h"
#include "game/sound/sound_system.h"
#include "game/player/state_machine.h"

namespace albw {

PlaceParts gPlaceParts = {
    sound::SoundSystem::roomAsked,
    sound::SoundSystem::placeAsked,
    StageObject::enterRoom,
    [](FollowView&, float*, int32_t&) { notPorted(0x0034F08C); },
    display::AssetSingleton::enterRoom,
};

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something a request for a place needs is not there: used through null");
    return *object;
}

constexpr int32_t kFadeAuto = 0, kFadeSamePlace = 5;

// Link's machine, and 0x0053FD30 on it with no flag (0x0053FD24, 0x0029253C): whether he may be sent on.
bool mayGo(player::StateMachine* machine) { return there(machine, 0x0053FD3C).check53FD30(0); }

// 0x00518B3C, and 0x0014B00C but for the factory: `task` gives way to a new task of `factory` under the same parent, stored in
// `result`, by the fade `fade`: the first 14 numbers are the faders' own, by the bytes at 0x00694802. The fader takes the request
// (0x0049F7B8, 0x0049F8F0). FIX (A): past those the original reads what lies there.
bool giveWay(sead::TaskBase& task, sead::TaskBase** result, int32_t fade, void* (*factory)(void*), uint32_t at) {
    constexpr uint32_t kFades = 14;
    if (static_cast<uint32_t>(fade) >= kFades)
        originalFaults(at, "a fade past the 14 there are");
    sead::Task* const fader = there(FaderSet::sInstance, 0x0014A368).start(fade);
    RunArg arg(2, factory);
    arg.fader = fader;
    arg.parent = task.treeNode.parent ? static_cast<sead::TTreeNode<sead::TaskBase*>*>(task.treeNode.parent)->data : nullptr;
    arg.result = result;
    arg.from = &task;
    return there(task.taskMgr, 0x0049D884).requestTaskFrom(arg);
}

// The entrance kept at the map object's +0x10, but for its name.
StageEntrance keptEntrance(const Object0070C8E0& map) {
    StageEntrance e;
    std::memcpy(e.position, &map.m10[0], sizeof e.position);
    std::memcpy(e.position2, &map.m10[3], sizeof e.position2);
    e.angle = map.m28;
    e.arg1 = static_cast<uint16_t>(map.m2C);
    e.room = map.m2E[0];
    e.unique = map.m2E[1];
    e.link = map.m2E[2];
    return e;
}

float dot(const float a[3], const float b[3]) { return albw_vfp_mla(albw_vfp_mla(a[0] * b[0], a[1], b[1]), a[2], b[2]); }

}  // namespace

// --- the tasks ---

// 0x0014AFE8
bool TaskCourse::changeStage(TaskCourse* course, int32_t fade) {
    TaskCourse& c = there(course, 0x0014AFE8);
    return c.stage && giveWay(*c.stage, &c.stage, fade, createTaskStage, 0x00518B50);
}

// 0x0014B00C
bool TaskCourse::change(sead::TaskBase* course, sead::TaskBase** result, int32_t fade) {
    return giveWay(there(course, 0x0014B058), result, fade, createTaskCourse, 0x0014B020);
}

// --- the loading icon ---

// 0x0043BC3C: Hyrule's picture for its field, houses, caves and dungeons, Lorule's for its own, both for what is neither.
void LoadingFaderSteps::showPlace(int8_t kind, int32_t) {
    int32_t picture = FaderLoadIconNode::kFrontBack;
    switch (kind) {
    case 0: case 2: case 4: case 9: case 0xA: case 0xB: case 0xC: case 0x12: case 0x16:
        picture = FaderLoadIconNode::kFront;
        break;
    case 1: case 3: case 5: case 0xD: case 0xE: case 0xF: case 0x10: case 0x11: case 0x13: case 0x14: case 0x15: case 0x17: case 0x18:
    case 0x19: case 0x1A:
        picture = FaderLoadIconNode::kBack;
        break;
    default:
        break;
    }
    there(layout, 0x0043BD18).show(picture);
}

// 0x0043BD0C
void FaderLoadIconNode::show(int32_t picture) {
    m1C->setVisible(front, picture == kFront);
    m1C->setVisible(back, picture == kBack);
    m1C->setVisible(frontBack, picture != kFront && picture != kBack);
}

// --- the request ---

// 0x004EF418
bool Object00709DF8::ask(const Room& to, int32_t fade, bool whole) {
    if (!there(EngineSingleton::sInstance, 0x004EF434).m28)
        return true;
    if (next.kind != -1 || !mayGo(there(Object0070FB60::sInstance, 0x0053FD24).m14))
        return false;
    if (fade == kFadeAuto) {
        if (to.kind == room.kind && (to.kind == 0 || to.kind == 1)) {
            fade = kFadeSamePlace;
        } else if (sead::Task* const loading = there(FaderSet::sInstance, 0x0014A368).start(0)) {
            // The original's cast asks for the type 0x007263D0, which every fader's slot +0x08 answers yes to.
            static_cast<LoadingFaderSteps*>(loading)->showPlace(to.kind, to.number);
        }
    }
    if (!whole && to.kind == room.kind && walkedBetween(&to) == walkedBetween(&room)) {
        if (!TaskCourse::changeStage(static_cast<TaskCourse*>(course), fade))
            return false;
        next = to;
        Object0070FB60::holdForPlace(Object0070FB60::sInstance);
        gPlaceParts.tellSoundStage(sound::SoundSystem::sInstance, to);
        there(Object0070C8E0::sInstance, 0x004EF594).m7ABE = 0;
        return true;
    }
    if ((to.kind == 8 || to.kind == 0x26) && fade == kFadeAuto)
        fade = kFadeSamePlace;
    if (!TaskCourse::change(course, &course, fade))
        return false;
    next = to;
    Object0070FB60::holdForPlace(Object0070FB60::sInstance);
    gPlaceParts.tellSoundPlace(sound::SoundSystem::sInstance, next);
    return true;
}

// 0x004EFA7C
bool Object00709DF8::askAnew3C(int32_t fade) {
    there(Object0070C8E0::sInstance, 0x004AB714).forgetStages();
    return ask(room3C, fade, false);
}

// 0x004EFAB0
bool Object00709DF8::askAnew24(int32_t fade) {
    there(Object0070C8E0::sInstance, 0x004AB714).forgetStages();
    return ask(room24, fade, false);
}

// 0x004EFAE4
bool Object00709DF8::ask30(int32_t fade) { return ask(room30, fade, false); }

// 0x004AB708
void Object0070C8E0::forgetStages() {
    for (uint32_t i = 0; i < stateCount; ++i)
        states[i] = StageState();
    for (int32_t n = 0; n < placeFlags.size(); ++n) {
        PlaceFlagList& list = *placeFlags.at(n);
        for (int32_t i = 0; i < static_cast<int32_t>(list.count); ++i)
            list.flags[i] = PlaceFlags();
    }
}

// 0x004EF2E4
void Object00709DF8::eventChanged(Object0070B728Part44*) {
    Object0070C8E0* const map = Object0070C8E0::sInstance;
    if (m63) {
        const StageEntrance entrance = keptEntrance(there(map, 0x004EF314));
        float dir[3];
        angle_table_pair(gameTables().sinCos, &dir[0], &dir[2], entrance.angle);
        dir[1] = 0.0f;
        vec3_normalize(dir);
        Object0070FB60* const link = Object0070FB60::sInstance;
        const float& place = there(there(link, 0x004EF354).m1C, 0x00115C74);
        float way[3];
        vec3_sub(way, entrance.position, &place);
        float along = dot(dir, way);
        if (albw_fcmp_le(along, 0.0f))
            along = -along;
        if (Object0070FB60::walkIn(link, entrance, dir, along))
            m63 = 0;
    } else if (m64) {
        if (ask(room54, kFadeSamePlace, false)) {
            m64 = 0;
            there(map, 0x004EF3EC).m7ABE = 0;
        }
    }
}

// --- Link ---

// 0x00292528
void Object0070FB60::holdForPlace(Object0070FB60* link) {
    player::StateMachine* const machine = there(link, 0x00292528).m14;
    if (mayGo(machine))
        there(Object0070B728::sInstance, 0x004CDDF4).ask(machine->wayIn());
}

// 0x002923B0
bool Object0070FB60::walkIn(Object0070FB60* link, const StageEntrance& entrance, const float dir[3], float along) {
    constexpr int16_t kStageIn = 0x5F;
    player::StateMachine& machine = there(there(link, 0x002923B0).m14, 0x002923B8);
    if (machine.current != kStageIn)
        return false;
    machine.m88 = entrance.angle;
    machine.m8C = along;
    return there(static_cast<WayInEvent*>(machine.wayIn()), 0x002FD7A4).askWalk(entrance, dir, false);
}

// --- the events ---

// 0x00584A38
bool Object0070B728::isFree(const Object0070B728Part44* event) const {
    if (m44 && m44 == event)
        return false;
    return !there(event, 0x00584A4C).waits();
}

// 0x002FD59C
bool WayInEvent::askCrack() {
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    m7C = kCrack;
    return true;
}

// 0x002FD784
bool WayInEvent::askWalk(const StageEntrance& entrance, const float dir[3], bool wayIn) {
    m12 = 0;
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    m80 = there(Object0070FB60::sInstance, 0x00556E64).part28Not1();
    m7C = wayIn ? kWayIn : kNextField;
    roomBefore = room;
    room = entrance.room;
    const PlayCamera* const camera = PlayCamera::sInstance;
    if (m80) {
        PlayCamera::tellLook(camera, look);
        int32_t turn = 0;
        camera->view->flatLook(place, turn);
        look.yaw += static_cast<uint32_t>(turn);
    } else {
        const CameraRow* const row = there(camera, 0x002FD88C).row;
        PlayCamera::tellLook(camera, look);
        StageObject* const stage = there(Object0070C8E0::sInstance, 0x002FD8A0).stage;
        const CameraView& view = *camera->view;
        const float* const followed = view.m10C < 0 ? view.poseTarget : view.pose.target;
        // The place on the way in that is nearest to what the camera follows.
        float at[3], eye[3];
        vec3_sub(at, entrance.position, followed);
        vec3_scale(at, dir, dot(at, dir));
        vec3_add(at, at, followed);
        placeAround(eye, at, look.pitch, look.yaw, look.distance);
        const float height = eye[1];
        const bool steady = there(row, 0x002FD96C).steady != 0;
        if (!stage)
            originalFaults(steady ? 0x002FD97C : 0x005230C0, "no stage: the room gone into read off null");
        if (static_cast<uint32_t>(room) >= static_cast<uint32_t>(StageObject::kRooms))
            originalFaults(steady ? 0x002FD97C : 0x005230C0, "a room past the stage's 64");
        StageRoom& to = stage->rooms[room];
        if (steady)
            eye[1] = to.boxMin[1] + row->distance;
        std::memcpy(place, at, sizeof place);
        float push[3] = {};
        if (to.holdCamera(push, eye, eye)) {
            vec3_add(place, place, push);
            vec3_add(eye, eye, push);
            if (m7C == kWayIn && albw_fcmp_lo(dir[2], 0.0f) && eye[1] != height) {
                // The eye was raised or lowered: what it looks at goes back or forth, so that it is still seen at the same pitch.
                float sine, cosine;
                angle_table_pair(gameTables().sinCos, &sine, &cosine, look.pitch);
                place[2] = albw_vfp_mls(place[2], eye[1] - height, cosine / sine);
            }
        }
        float way[3];
        vec3_sub(way, eye, place);
        look.distance = vec3_normalize(way);
    }
    const int8_t kind = there(Object00709DF8::sInstance, 0x002FD858).room.kind;
    pace = &kWayInPace[kind == 0 || kind == 1 || kind == 0x20 ? kPaceOutdoors : kPaceIndoors];
    if (Object0070C8E0::sInstance && m7C == kWayIn)
        gPlaceParts.readyRoom(Object0070C8E0::sInstance->stage, room, 0);
    return true;
}

// 0x002FD5E4
bool WayInEvent::askRoom(const StageEntrance& entrance, bool pictures) {
    m12 = 0;
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    m7C = kNextRoom;
    roomBefore = room;
    room = entrance.room;
    PlayCamera::tellLook(PlayCamera::sInstance, look);
    aim();   // without a stage, or past its rooms, it has stopped
    const Object0070C8E0& map = *Object0070C8E0::sInstance;
    // Whether a link of the room he goes to names the one he is in.
    const int16_t unique = map.stage->rooms[room].entry.unique;
    const StageRoomList& lead = there(map.currentRoom(), 0x002FD67C).namedBy;
    bool known = false;
    for (int32_t i = 0; i < lead.size() && !known; ++i)
        known = lead.at(i)->entry.unique == unique;
    pace = &kWayInPace[known ? kPaceNextRoom : kPaceOtherRoom];
    eyeViewsMade = 0;
    gPlaceParts.readyRoom(map.stage, room, 1);
    if (pictures && StageObject::takeOtherRooms(map.stage, room) &&
        there(display::RenderSingleton::sInstance, 0x0012F98C).makeEyeViews())
        eyeViewsMade = 1;
    return true;
}

// 0x002FDB40
bool WayInEvent::askFlatRoom(const StageEntrance& entrance) {
    m12 = 0;
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    m7C = kFlatRoom;
    roomBefore = room;
    room = entrance.room;
    if (const Object0070C8E0* const map = Object0070C8E0::sInstance)
        gPlaceParts.readyRoom(map->stage, room, 1);
    return true;
}

// --- the camera ---

// 0x00588FD4
void PlayCamera::tellLook(const PlayCamera* camera, PlacedLook& look) {
    constexpr float kDegrees = 57.2957764f;   // 0x42652EE0
    const CameraView& view = there(there(camera, 0x00588FD4).view, 0x00588FE0);
    look.fov = view.projection.fovy * kDegrees;
    look.pitch = view.pitch;
    look.yaw = view.yaw;
    look.distance = view.distance;
    look.stereo.depth = view.used.depth;
    look.stereo.strength = view.used.strength;
    look.stereo.m08 = 0;
}

// 0x001E8C44
void CameraView::flatLook(float place_[3], int32_t& turn) const {
    there(there(states, 0x001E8C4C).current, 0x001E8C50).flatLook(place_, turn);
}

void FollowView::flatLook(float place_[3], int32_t& turn) { gPlaceParts.flatLook(*this, place_, turn); }

}  // namespace albw
