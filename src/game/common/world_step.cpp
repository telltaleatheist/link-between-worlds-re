// The world's step and the events' queue in it (object_00709df8.h, world_objects.h), decompiled by hand. docs/world-frame.md,
// "Where it stands in the frame" and "The events".
#include "game/common/world_step.h"

#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/resource_root.h"
#include "game/app/streetpass.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"
#include "game/sound/sound_system.h"
#include "game/player/player.h"

namespace albw {

namespace {

using Queued = Object0070B728Part44;

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something the world's step needs is not there: used through null");
    return *object;
}

Queued* eventOf(sead::ListNode* node) { return static_cast<sead::TListNode<Queued>*>(node)->data; }

// 0x002E3608: whether the effects of the group `i` go on.
void letEffectsGoOn(effect::EffectHolder* effects, uint32_t i, bool on) { there(effects, 0x002E3614).uses[i].flag = on; }

void stepCamera(PlayCamera* camera) {
    if (!camera) {   // the original looks at Link first
        CameraSubject subject;
        Object0070FB60::tellCamera(subject);
    }
    there(camera, 0x004ED780).step();
}

}  // namespace

WorldStepParts gWorldStepParts = {
    [](void*) { notPorted(0x0030C78C); },
    [](Demo*) { notPorted(0x004B77C4); },
    stepCamera,
    sound::SoundSystem::worldFrame,
    [](StreetPassMgr*) { notPorted(0x004C6DD0); },
    [](Object007142C8*) { notPorted(0x0051C3C8); },
    Object0070D858::step,
    [](Object00709DF8*) { notPorted(0x004EF7EC); },
};

// --- the world ---

// 0x004EFB10
void Object00709DF8::step(Object00709DF8* self) {
    Object00709DF8& world = there(self, 0x004EFB18);
    if (world.m60 || world.m66)
        return;
    for (uint32_t i = 0; i < 4; ++i)
        ++world.m78[i];
    const EngineSingleton* const& engine = EngineSingleton::sInstance;
    if (there(there(engine, 0x004EFB6C).backgroundLoad, 0x004EFB70).requestState != 0)
        there(display::RenderSingleton::sInstance, 0x004EFB8C).m2C18[3] = 0;
    if (world.m67) {
        ResourceRoot::dropLeftStage(ResourceRoot::sInstance);
        world.m67 = 0;
    }
    Object0070B728::step(Object0070B728::sInstance);
    MsgMgr::step(MsgMgr::sInstance);
    if (Demo::sInstance)
        gWorldStepParts.stepDemo(Demo::sInstance);
    if (world.m65 && engine->m28) {
        gWorldStepParts.stepCamera(PlayCamera::sInstance);
        Object0070C8E0::step(Object0070C8E0::sInstance);
        there(Object0070ADB0::sInstance, 0x004CD4AC).step();
        Object00706E20::frame(Object00706E20::sInstance);
        there(Object00706CC8::sInstance, 0x00260E3C).step();
    }
    if (StreetPassMgr::sPlay)
        gWorldStepParts.stepShadowLinks(StreetPassMgr::sPlay);
    gWorldStepParts.stepPlayUi(Object007142C8::sInstance);
    gWorldStepParts.stepRace(Object0070D858::sInstance);
    if (world.m68)
        gWorldStepParts.stepOver(&world);
}

// 0x001E0AF4
void ResourceRoot::dropLeftStage(ResourceRoot* self) {
    ResourceRoot& root = there(self, 0x001E0B08);
    ResourceSlot& left = root.slot(static_cast<int32_t>(5u - root.m1FA0));
    for (int32_t i = 0; i < left.resources.size(); ++i)
        there(static_cast<sead::NamedResource*>(left.resources.ptrs[i]), 0x001E0B44).letGo();
    left.resources.ptrNum = 0;
    there(left.subHeap, 0x001E0B84).freeAll();
}

// 0x002CB110, 0x002CB118
void MsgMgr::step(const MsgMgr* self) {
    const Shown& shown = there(there(self, 0x002CB110).m64, 0x002CB118);
    if (shown.open)
        gWorldStepParts.stepMessage(shown.open);
}

// --- the events ---

// 0x004CDBEC
void Object0070B728::step(Object0070B728* self) {
    Object0070B728& o = there(self, 0x004CDBF8);
    if (o.m44) {
        o.m10 = 1;
        const bool over = o.m44->step();
        o.m10 = 0;
        if (over) {
            there(o.m44, 0x004CDC28).end();
            o.m44 = nullptr;
        }
    }
    o.m10 = 1;
    o.changed.fire(o.m44);
    o.m10 = 0;
    o.startNext();

    // While one runs, the effects of the groups 0 and 2 stand still; those of 9 and 10 go on when Link has part in it.
    const bool none = o.m44 == nullptr;
    effect::EffectHolder* const effects = effect::EffectHolder::sInstance;
    letEffectsGoOn(effects, 0, none);
    letEffectsGoOn(effects, 2, none);
    const bool withLink =
        none || o.holds(Object00706E20::find(Object00706E20::sInstance, Object0070FB60::actorNumber(Object0070FB60::sInstance)), 0x004CDD48);
    letEffectsGoOn(effects, 9, withLink);
    letEffectsGoOn(effects, 10, withLink);
    if (o.m44)
        there(display::RenderSingleton::sInstance, 0x004CDDD4).m2C18[3] = 0;
}

// 0x005568E8
uint32_t Object0070FB60::actorNumber(const Object0070FB60* link) {
    return there(there(link, 0x005568E8).m10, 0x005568EC).m2CC;
}

// 0x004CD960
bool Object0070B728::startNext() {
    if (m44)
        return false;
    if (queues[1].size() > 0) {
        m44 = eventOf(queues[1].popBack());
        m44->resumed();
    } else if (queues[0].size() > 0) {
        m44 = eventOf(queues[0].popFront());
        m44->start();
    } else {
        return true;
    }
    if (m44) {
        m10 = 1;
        m44->step();   // its answer is not used: one that is over at once ends a frame later
        m10 = 0;
    }
    return true;
}

// 0x004CDDEC
bool Object0070B728::ask(Queued* event) {
    if (m10 == 0 || !event || event == m44 || event->waits())
        return false;
    if (m44 && event->m12 && event->m13 > m44->m13) {
        m44->interrupted();
        queues[1].pushBack(&there(m44, 0x0010F1E4).nodes[1]);
        m44 = event;
        event->start();
        return true;
    }
    sead::ListNode* before = queues[0].front();
    while (before != queues[0].end() && eventOf(before)->m13 >= event->m13)
        before = before->next;
    before->insertFront_(&event->nodes[0]);
    ++queues[0].count;
    return true;
}

// 0x00584AA0
bool Object0070B728::cameraEventWaits() const {
    for (const sead::OffsetList& queue : queues)
        for (sead::ListNode* node = queue.front(); node != queue.end(); node = node->next)
            if (eventOf(node)->m10)
                return true;
    return false;
}

// 0x004CDB2C
bool Object0070B728::withdraw(Queued* event) {
    if (!event || !event->waits())
        return false;
    event->withdrawn();
    for (uint32_t i = 0; i < 2; ++i)
        if (queues[i].indexOf(&event->nodes[i]) >= 0)
            queues[i].erase(&event->nodes[i]);
    return true;
}

// 0x004CD6A4. FIX (A): with no event, and none that runs, the original ends one through null.
bool Object0070B728::endOrWithdraw(Queued* event) {
    if (withdraw(event))
        return true;
    if (m44 != event)
        return false;
    if (!event)
        originalFaults(0x004CD6D0, "no event ended");
    event->end();   // slot +0x20
    m44 = nullptr;
    return true;
}

// 0x004CD668
void Object0070B728::forget(Queued* event) {
    withdraw(event);
    if (m44 && m44 == event) {
        m44->forgotten();
        m44 = nullptr;
    }
}

// 0x004CD4D4, and 0x004CE004, which only jumps to it
void Object0070B728::dropStage() {
    for (uint32_t i = 0; i < 2; ++i) {
        sead::ListNode* next;
        for (sead::ListNode* node = queues[i].front(); node != queues[i].end(); node = next) {
            next = node->next;
            Queued* const event = eventOf(node);
            if (!event->m11)
                continue;
            if (i == 1)   // those that only waited are not told
                event->end();
            queues[i].erase(node);
        }
    }
    if (m44) {
        if (!m44->m11)
            return;
        m44->end();
        m44 = nullptr;
    }
    startNext();
}

// --- the stage ---

// 0x004AD81C
void Object0070C8E0::step(Object0070C8E0* self) {
    Object0070C8E0& map = there(self, 0x004AD824);
    if (map.stage)
        map.stage->step();
    for (int32_t i = 0; i < static_cast<int32_t>(map.m7730); ++i)
        map.m7738[i].step();
    gWorldStepParts.stepMusic(sound::SoundSystem::sInstance);
}

// 0x004AD864 to 0x004AD8EC
void MapEntry1C::step() {
    const float was = m04;
    const float now = albw_f32_canon(was + m0C);
    m08 = was;
    m04 = now;
    if (!m18) {
        m04 = now > m10 ? m10 : now > 0.0f ? now : 0.0f;   // 0 for a NaN too
    } else if (now > m10) {
        m04 = now - m10;
        ++m14;
    } else if (now < 0.0f) {
        m04 = albw_f32_canon(now + m10);
        ++m14;
    }
}

// 0x002771F4
void StageObject::step() {
    for (int32_t i = 0; i < roomCount; ++i)
        rooms[i].step();
}

// 0x0016EC48
void StageRoom::step() { state.executeState(0x0016EC88); }

}  // namespace albw
