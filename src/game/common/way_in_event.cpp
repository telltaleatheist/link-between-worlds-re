// The event of a way in (way_in_event.h) and what its end does to the field left behind, decompiled by hand.
#include "game/common/way_in_event.h"

#include <cmath>

#include "crt/arm_arith.h"
#include "game/app/game_input.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sead/mathf.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something the event of a way in needs is not there: used through null");
    return *object;
}

StageObject* currentStage() { return Object0070C8E0::sInstance ? Object0070C8E0::sInstance->stage : nullptr; }

const float* linksPlace(uint32_t at) {
    const auto* const place = there(Object0070FB60::sInstance, at).m1C;
    return place ? &place->m00 : nullptr;
}

}  // namespace

const WayInPace kWayInPace[kWayInPaces] = {{1, 0x22, 1}, {1, 0x22, 1}, {0, 0x14, 1}, {0, 0x2D, 1}};
const WayInPace* WayInEvent::pace = nullptr;

WayInParts gWayInParts = {[](display::RenderSingleton* render) { there(render, 0x0012F658).dropEyeViews(); },
                          [](Actor*, int32_t) { notPorted(0x00437438); }};

WayInEvent::WayInEvent(uint32_t address3ds) : Object006F650C(address3ds, 7, 0) {
    m10 = 1;
    m12 = 1;
}

WayInEvent::~WayInEvent() { view.letGo(); }

void WayInEvent::start() {
    if (onStart)
        onStart->invoke();
    if (m7C != kNone && m7C != kCrack && Object0070B728::sInstance)
        Object0070B728::sInstance->dropStage();
    m12 = 1;
    ending = 0;
    letViewGo = 0;
    frames = 0;
    if (cameraIsIts()) {
        PlayCamera* const camera = PlayCamera::sInstance;
        if (!camera || !camera->view)
            return;
        const float limits[3] = {-1.0f, 0.0f, -1.0f};
        const WayInPace& p = there(pace, 0x002FDDE0);
        camera->view->lookTo(view.id, place, look, p.in, p.mode, limits);
    } else if (m7C == kCrack) {
        Object007142C8& ui = there(Object007142C8::sInstance, 0x002FDD74);
        ui.m33E |= 0x80;
        ui.leavePart80();
    }
}

bool WayInEvent::step() {
    ++frames;
    if (ending) {
        if (!cameraIsIts())
            return true;
        bool letGo = false;
        if (letViewGo) {
            letViewGo = 0;
            letGo = view.letGo();
        }
        const PlayCamera* const camera = PlayCamera::sInstance;
        return !camera || !camera->view || letGo;
    }
    if (m7C == kNextRoom) {
        if (const StageObject* const stage = currentStage()) {
            int32_t found = 0;
            stage->findRoom(found, linksPlace(0x002FDF54));
            if (roomBefore < 0)
                roomBefore = found;
            if (room == found)
                stage->namedBy(found, roomBefore);   // its answer is not used
        }
        aim();
        there(PlayCamera::sInstance->view, 0x001E8268).lookOn(view.id, place, look);
    }
    if (frames == 0xF)
        there(Object70BB18::sInstance, 0x0016B8E4).tellLink();
    return false;
}

void WayInEvent::aim() {
    const CameraRow* const row = there(PlayCamera::sInstance, 0x002FD2EC).row;
    StageObject* const stage = there(Object0070C8E0::sInstance, 0x002FD2FC).stage;
    CameraSubject link;
    Object0070FB60::tellCamera(link);
    float at[3] = {link.place[0], link.place[1], link.place[2]};
    float eye[3];
    placeAround(eye, at, look.pitch, look.yaw, look.distance);
    const bool steady = there(row, 0x002FD364).steady != 0;
    if (!stage)
        originalFaults(steady ? 0x002FD374 : 0x005230C0, "no stage: the room gone into read off null");
    if (static_cast<uint32_t>(room) >= static_cast<uint32_t>(StageObject::kRooms))
        originalFaults(steady ? 0x002FD374 : 0x005230C0, "a room past the stage's 64");
    StageRoom& to = stage->rooms[room];
    bool tilt = false;
    if (steady) {
        eye[1] = to.boxMin[1] + row->distance;
        if (static_cast<int32_t>(look.pitch) < 0x20000000 && Object0070FB60::sInstance->part10Byte598() == 0)
            tilt = there(Object00709DF8::sInstance, 0x002FD3A8).room.kind == 0x11;
    }
    float push[3] = {};
    if (to.holdCamera(push, eye, eye)) {
        vec3_add(at, at, push);
        vec3_add(eye, eye, push);
    }
    float way[3];
    vec3_sub(way, eye, at);
    look.distance = vec3_normalize(way);
    if (tilt)
        look.pitch = sead::angleIdx(std::sqrt(albw_vfp_mla(way[0] * way[0], way[2], way[2])), way[1]);
    for (int i = 0; i < 3; ++i)
        place[i] = at[i];
}

bool WayInEvent::arrived(bool now) {
    Object0070B728* const events = Object0070B728::sInstance;
    if (!events || ending)
        return false;
    if (events->m44 != this) {
        if (!now || !events->withdraw(this))
            return false;
    } else if (m7C >= kWayIn && m7C <= kFlatRoom) {
        const Object0070C8E0* const map = Object0070C8E0::sInstance;
        const auto changeRooms = [&](bool fade) {
            if (map)
                there(map->stage, 0x00276EF4).leaveOtherRooms(fade);
        };
        if (cameraIsIts()) {
            const bool nextRoom = m7C == kNextRoom;
            const CameraView* const camera = there(PlayCamera::sInstance, nextRoom ? 0x002FD224 : 0x002FD1B4).view;
            if (!now && there(camera, nextRoom ? 0x002FD22C : 0x002FD1BC).m10C >= 1)
                return false;
        }
        if (m7C == kWayIn)
            changeRooms(false);
        else if (m7C != kNextField)
            changeRooms(true);
        if (cameraIsIts())
            view.frames = now ? 0xF : there(pace, 0x002FD260).back;
    }
    ending = 1;
    letViewGo = 1;
    return true;
}

void WayInEvent::end() {
    if (m7C == kNextField)
        there(Object00709DF8::sInstance, 0x004EF00C).dropOldField();
    if (m7C == kNextRoom && eyeViewsMade) {
        // The room Link is in is looked for here too, for an argument 0x0012F62C does not read.
        if (const StageObject* const stage = currentStage()) {
            int32_t found = 0;
            stage->findRoom(found, linksPlace(0x002FDC2C));
        }
        gWayInParts.dropEyeViews(display::RenderSingleton::sInstance);
    }
    eyeViewsMade = 0;
    roomBefore = -1;
    room = -1;
    if (m7C != kNone)
        there(there(PlayCamera::sInstance, 0x002FDC7C).view, 0x001E8B20).clearStates108();
    m7C = kNone;
    ending = 0;
    letViewGo = 0;
    m80 = 0;
    if (Object0070FB60* const link = Object0070FB60::sInstance)
        link->setPlayerBit1();
    GameInput::followAgain(2);
    if (onEnd)
        onEnd->invoke();
}

void WayInEvent::withdrawn() {
    if (Object0070B728::sInstance && !ending && cameraIsIts())
        view.letGo();
    end();
}

void WayInEvent::forgotten() { end(); }

bool WayInEvent::hasPart(const Actor* actor) const {
    if (!actor)
        return false;
    return (actor->m2E0 & 8) || (m7C != kNone && (actor->m2E0 & 1));
}

// --- the field left behind ---

// 0x004EF004
void Object00709DF8::dropOldField() {
    const uint32_t old = 1u - m6A;
    there(Object00706E20::sInstance, 0x0052FD88).dropOldField(old);
    m67 = 1;
    there(memory[old < 2 ? old : 0], 0x004EF040).freeAll();
    there(there(sound::SoundSystem::sInstance, 0x00297534).pool38, 0x0029753C).allowStarts();
    m78[2] = 0;
}

// 0x0052FD7C
void Object00706E20::sendAway(int32_t how, uint32_t number) {
    for (Actor** slot = begin; slot != end; ++slot)
        if (*slot && (*slot)->m2D7 == 0)
            (*slot)->goAway(how, number);
}

// 0x004C4FF8, with 0x004C505C
void Object00706E20::dropOldField(uint32_t area) {
    sendAway(1, area);
    m3DBEC = 1 - m3DBEC;
}

}  // namespace albw
