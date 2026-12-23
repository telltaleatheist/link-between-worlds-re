// The events that others are made of (camera_event.h), decompiled by hand.
#include "game/common/camera_event.h"

#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"

namespace albw {

namespace {

CameraView* playView() { return PlayCamera::sInstance ? PlayCamera::sInstance->view : nullptr; }

}  // namespace

// --- some actors go on ---

ActorsEvent::ActorsEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves)
    : Object0070B728Part44(address3ds, rank, leaves), actor(actor_), free(storage), places(storage), capacity(kListed) {
    for (int i = 0; i + 1 < kListed; ++i)
        storage[i].nextFree = &storage[i + 1];
}

void ActorsEvent::emptyList() {
    sead::ListNode* next;
    for (sead::ListNode* node = list.front(); node != list.end(); node = next) {
        next = node->next;
        list.erase(node);
        Listed* const place = static_cast<sead::TListNode<Listed>*>(node)->data;
        place->nextFree = free;
        free = place;
    }
}

void ActorsEvent::end() {
    emptyList();
    if (onEnd)
        onEnd->invoke();
}

void ActorsEvent::withdrawn() { emptyList(); }

bool ActorsEvent::checkActor(const Actor& asked) {
    if (actor != 0 && actor == asked.m2CC)
        return true;
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        const uint32_t number = static_cast<const sead::TListNode<Listed>*>(node)->data->number;
        if (number != 0 && number == asked.m2CC)
            return true;
    }
    return onCheck && onCheck->invoke(asked);
}

// --- a camera of its own ---

CameraEvent::CameraEvent(uint32_t address3ds, uint32_t actor_, int8_t rank, uint8_t leaves)
    : ActorsEvent(address3ds, actor_, rank, leaves) {
    m10 = 1;
}

void CameraEvent::start() {
    if (onStart)
        onStart->invoke();
    ending = 0;
    letViewGo = 0;
    toLook = looksAtStart;
}

bool CameraEvent::step() {
    if (ending) {
        if (letViewGo) {
            letViewGo = 0;
            view.frames = frames;
            if (!view.letGo())
                return true;
            // FIX (A): the original reads the queues through null.
            if (!Object0070B728::sInstance)
                originalFaults(0x00584AA0, "no events to look through as a camera's view is let go");
            if (Object0070B728::sInstance->cameraEventWaits())   // the next one takes the camera from here
                return true;
        }
        const CameraView* const now = playView();
        return !now || now->m10C < 1;
    }
    if (toLook) {
        CameraView* const now = playView();
        if (!now)
            return false;
        const float at[3] = {place[0] + moveX, place[1], place[2] + moveZ};
        view.frames = frames;
        view.letGo();
        if (now->lookTo(view.id, at, look, frames, 0, limits))
            toLook = 0;
    } else if (letViewGo) {
        letViewGo = 0;
        view.letGo();
    }
    return false;
}

void CameraEvent::end() {
    view.letGo();
    ending = 0;
    letViewGo = 0;
    toLook = 0;
    ActorsEvent::end();
}

void CameraEvent::withdrawn() {
    view.letGo();
    emptyList();
}

void CameraEvent::give(const float place_[3], const PlacedLook& look_) {
    for (int i = 0; i < 3; ++i)
        place[i] = place_[i];
    look = look_;
    frames = look_.m28;
}

bool CameraEvent::askLook(const float place_[3], const PlacedLook& look_) {
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    give(place_, look_);
    looksAtStart = 1;
    return true;
}

bool CameraEvent::askPlain() {
    if (!Object0070B728::sInstance || !Object0070B728::sInstance->ask(this))
        return false;
    looksAtStart = 0;
    return true;
}

void CameraEvent::lookAt(const float place_[3], const PlacedLook& look_, const float limits_[3]) {
    give(place_, look_);
    toLook = 1;
    for (int i = 0; i < 3; ++i)
        limits[i] = limits_[i];
}

// --- some frames ---

void WaitEvent::start() {
    ActorsEvent::start();
    needsCamera = 0;
}

bool WaitEvent::step() {
    if (needsCamera && !playView())
        return true;
    if (frames == 0)
        return true;
    --frames;
    return false;
}

void WaitEvent::end() {
    needsCamera = 0;
    ActorsEvent::end();
}

}  // namespace albw
