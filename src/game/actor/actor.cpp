// What every actor is built on: the base (vtable 0x006ED844) and the class nearly every kind derives from (vtable
// 0x006C7D70), decompiled by hand. docs/stages.md, "What an actor is made of".
#include <new>

#include "crt/arm_arith.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070a500.h"
#include "game/common/play_camera.h"
#include "game/common/stage_lookups.h"
#include "game/collision/collision_mgr.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/model_instance.h"
#include "game/sound/actor_sounds.h"

namespace albw {

// 0x004ED00C
Actor::Actor(const Placement& record_)
    : record(record_), heap(sead::HeapMgr::getCurrentHeap()), profile(record_.profile),
      told2E4(sead::Heap::address3ds(this) + 0x2E4, this, &Actor::told) {
    const Object00706E20* const actors = Object00706E20::sInstance;
    if (!actors)   // FIX (A): docs/fixes.md
        originalFaults(0x004ED06C, "no object at 0x00706E20: the actor's number read through null");
    m2CC = actors->nextNumber;
    if (!Object00709DF8::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x004ED084, "no object at 0x00709DF8: its +0x6A read through null");
    m2D4 = uint8_t(Object00709DF8::sInstance->m6A);
    m2D5 = actors->nextAtOnce;
}

void Actor::endSetUp() { m2D6 = 1; }

bool Actor::mayCalc() {
    Object0070B728* const live = Object0070B728::sInstance;
    return !live || !live->m44 || live->checkActor(this);
}

void Actor::goAway(int32_t how, uint32_t number) {
    if (how == 1 && (m2D4 != number || (record.m2C0 & 1)))
        return;
    m2D7 = 1;
}

// 0x002978FC
ActorSounds::ActorSounds(uint32_t address3ds, EffectOwner* places_, Actor* actor_)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds + 4), places(places_), actor(actor_) {}

const float* ActorSounds::placeOf(const char* name) { return places->placeOf(name); }

// 0x00150E40
Actor006F64F4::Actor006F64F4(const Placement& record_)
    : Actor(record_), effects(sead::Heap::address3ds(this) + 0x324), m364(this),
      m3BC(this, &Actor006F64F4::metGround), m3EC(&m3BC) {
    const float zAxis[3] = {0.0f, 0.0f, 1.0f};   // 0x007A9248
    const float xAxis[3] = {1.0f, 0.0f, 0.0f};   // 0x007A9230
    for (int i = 0; i < 3; ++i) {
        m368[i] = m3D0[i] = record_.position[i];
        m374[i] = zAxis[i];
        m380[i] = xAxis[i];
    }
    m3B0 = -0.1f;
    m3B4 = 2.4f;
    m3B8 = 0xFF;
    m3E8 = record_.angles[1];
    if (!profile)   // FIX (A): docs/fixes.md
        originalFaults(0x00150FA0, "no profile: how far from the camera it moves read through null");
    m3AC = profile->m34;
    if (profile->reactions[0].m34 != 0)   // 0x0054DE18
        m3A0 = actorReaction(*profile, 0);
    m3A4 = m3A0;
    list3F8.offset = 0x20;

    // The sounds the files link to this kind's name.
    const Object70A500* const parts = Object70A500::sInstance;
    if (!parts)   // FIX (A): docs/fixes.md
        originalFaults(0x00151000, "no object at 0x0070A500");
    if (!parts->pool48)   // FIX (A): docs/fixes.md
        originalFaults(0x00151004, "nothing at 0x0070A500's +0x30");
    if (!parts->pool48->files)   // FIX (A): docs/fixes.md
        originalFaults(0x0058185C, "no list of the sounds' files");
    if (parts->pool48->files->findSounds(effectsName()))
        if (void* const block = sead::allocFromCurrentHeap(ActorSounds::k3dsSize, sizeof(ActorSounds)))
            m408 = new (block) ActorSounds(sead::Heap::address3ds(block), this, this);
}

// 0x001510A4
Actor006F64F4::~Actor006F64F4() {
    for (sead::ListNode* node = list3F8.front(); node != list3F8.end(); node = node->next)
        sound::Entry109994::objectOf(node)->stopSounds();
    list3F8.clear();
}

int32_t Actor006F64F4::metGround(const LineAnswer*) { notPorted(0x0014D9D8); }

void Actor006F64F4::endSetUp() {
    m2D6 = 1;
    if (m2D7 != 0)
        return;
    startEffects();
    slot40();
}

bool Actor006F64F4::mayCalc() {
    const bool seen = inView();
    const bool may = Actor::mayCalc();
    if (may ? seen || (m390[1] != 0 && slot38()) : m3CC != 0)
        for (int i = 0; i < 3; ++i)
            m368[i] = m3D0[i];
    return may && seen;
}

void Actor006F64F4::afterCalc(int32_t how) {
    using sound::Entry109994;
    m3CD = how == 0 ? 1 : 0;
    for (sead::ListNode *node = list3F8.front(), *next; node != list3F8.end(); node = next) {
        next = node->next;
        Entry109994* const sounds = Entry109994::objectOf(node);
        if (sound::hasSounds(*sounds)) {
            if (m3CD != 0)
                sound::pauseSounds(*sounds);
            else
                sound::unpauseSounds(*sounds);
        } else if (sounds->m4D == 0) {
            sounds->stopSounds();
            list3F8.erase(node);
        }
    }
    auto place = [this](Entry109994& sounds) {   // 0x0019A4C4
        if (!sounds.part)   // FIX (A): docs/fixes.md
            originalFaults(0x0019A4C8, "a sound object with no part: placed through null");
        sounds.part->setPosition(m3D0);
    };
    if (sound3F0) {
        place(*sound3F0);
        sound3F0 = nullptr;
    }
    if (sound3F4) {
        if (sound3F4->m4D != 0 || sound::hasSounds(*sound3F4))
            place(*sound3F4);
        else
            sound3F4 = nullptr;
    }
    if (how == 2)
        for (const int i : {5, 6})
            if (m390[i] != 0)
                --m390[i];
}

void Actor006F64F4::goAway(int32_t how, uint32_t number) {
    if (how == 1 && (m2D4 != number || (record.m2C0 & 1)))
        return;
    setEffects3A(0);
    m2D7 = 1;
}

bool Actor006F64F4::inView() {
    if (albw_fcmp_lo(m3AC, 0.0f))
        return true;
    const PlayCamera* const camera = PlayCamera::sInstance;
    if (!camera)   // FIX (A): docs/fixes.md
        originalFaults(0x0014F7BC, "no play camera");
    if (!camera->view)   // FIX (A): docs/fixes.md
        originalFaults(0x00115CA8, "the play camera with no view: its matrix read through null");
    float seen[3];
    mtx34_transform_point_copy(seen, camera->view->lookAt.view, m3D0);                         // 0x0051D588
    const float distance = albw_vfp_mla(seen[0] * seen[0], seen[1], seen[1]);
    if (albw_fcmp_gt(distance, m3AC))
        return false;
    return roomShown(Object0070C8E0::sInstance, record.room);
}

void Actor006F64F4::startEffects() {
    if (effects.m20)
        return;
    if (*effectsName() == '\0')
        return;
    notPorted(0x00544088);   // the effects of that name started, with the matrix its part at +0x320 gives (the virtual +0x28)
}

void Actor006F64F4::slot40() {
    if (profile && profile->m23 == 1 && effects.model)
        lookAtGround(effects.model);
}

void Actor006F64F4::slot44(int32_t a, int32_t b) {
    if (!profile || profile->m23 == 2 || !effects.model)
        return;
    if (a > 0)
        effects.model->askFirstColor(a);
    if (b > 0)
        effects.model->askSecondColor(b);
}

const float* Actor006F64F4::placeOf(const char* name) {
    display::ModelInstance* const model = effects.model;
    if (!model)
        return nullptr;
    if (!model->skinned)
        return model->matrix104;
    const uint32_t joint = gEffectLinkParts.joint(*model, sead::SafeString(name));
    if (joint == 0xFFFF)
        return nullptr;
    if (!model->skeleton)
        originalFaults(0x00544068, "a model with joints and no skeleton: read through null");
    return model->skeleton->inverses[joint];
}

const char* Actor006F64F4::effectsName() const { return profile ? actorName(*profile) : ""; }

bool Actor006F64F4::touches(Shape* shape, LineListener* listener, uint32_t mask, LineListener* first, const ActorReaction* reaction) {
    CollisionQuery query;
    query.listener = listener;
    query.first = first;
    query.number = m2CC;
    query.room = record.room;
    query.reaction = reaction ? reaction : m3A0;
    query.shape = shape;
    return CollisionMgr::query(CollisionMgr::sInstance, query, mask);
}

}  // namespace albw
