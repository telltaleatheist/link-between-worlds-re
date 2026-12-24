// Link as a painting (flat_link.h), decompiled by hand. docs/link-models.md, "The painting".
#include "game/player/flat_link.h"

#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_mgr.h"
#include "game/player/player.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

using display::AnimatorPlay;
using display::AnimatorRequest;
using display::BchModel;
using display::BchResource;
using display::FollowingView;
using display::MeshDraw;
using display::ModelAnimator;
using display::ModelInstance;
using display::ModelInstance2;
using display::ModelInstanceArg;
using display::RenderMgr;
using sead::SafeString;

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something Link's painting needs is not there, or has no room: used through null");
    return *object;
}

constexpr uint32_t kSkeletal = 0, kMaterial = 1;   // the kinds of animation
constexpr uint32_t kPictureSize = 0x00800080;      // 128 by 128, as the GPU takes a texture's size

// `name` of the "World" archive, and its first model or none; `at` is where the file is read.
struct File {
    File(const char* name, uint32_t at) {
        RenderMgr::LoadArg arg = RenderMgr::loadArg(SafeString(name));   // 0x00504BC4
        arg.arg.b35 = 2;
        arg.arg.b36 = 0xA;
        arg.arg.b37 = 1;
        arg.m4C = 0;
        file = static_cast<const BchResource*>(RenderMgr::load(RenderMgr::sInstance, arg));   // 0x00504D48
        const sead::PtrArrayImpl& models = there(file, at).models;
        model = models.ptrNum != 0 ? static_cast<BchModel*>(models.ptrs[0]) : nullptr;
    }
    const BchResource* file;
    BchModel* model;
};

// An animator of `count` animations of `file`, started on `instance` at the first one's first frame with no fade.
ModelAnimator* animated(const BchResource* file, const char* const* names, uint32_t count, uint32_t kind, ModelInstance* instance) {
    void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));   // 0x0010BAB4
    ModelAnimator* made = nullptr;
    if (block) {
        made = new (block) ModelAnimator(int32_t(count), nullptr, 1);   // 0x0016A2FC
        made->address3ds = sead::Heap::address3ds(block);
    }
    for (uint32_t i = 0; i < count; ++i) {
        display::BchAnimation* const animation = display::findAnimation(file, SafeString(names[i]), kind);   // 0x00533304
        there(made, 0x0016A2A8).set(i, animation);                                                           // 0x0016A2A4
    }
    made->setUp(-1, -1, instance);                 // 0x0016A02C
    made->playAgain(AnimatorRequest(0, 10, 0));    // 0x0016898C
    return made;
}
ModelAnimator* animated(const BchResource* file, const char* name, uint32_t kind, ModelInstance* instance) {
    return animated(file, &name, 1, kind, instance);
}

// `animator`'s animation held at its first frame; `at` is where the original writes that.
void hold(const ModelAnimator& animator, uint32_t at) {
    AnimatorPlay& play = there(animator.plays0.ptr, at);
    play.m10 = 0.0f;
    if (albw_fcmp_ne(play.m08, 0.0f)) {
        play.m08 = 0.0f;
        play.m26 = 1;
    }
}

// The file of his bodies for `level`, read into `heap`, or the current heap when null.
const BchResource* bodyFile(int32_t level, sead::Heap* heap) {
    static const char* const kNames[] = {"PlayerItem/FlatLinkLv1.bch", "PlayerItem/FlatLinkLv2.bch", "PlayerItem/FlatLinkLv3.bch",
                                         "PlayerItem/FlatLinkLv4.bch"};   // 0x00796078
    if (level > 3)
        originalFaults(0x0043719C, "a level past the names of the painting's bodies: what lies after them is read as one");
    RenderMgr::LoadArg arg = RenderMgr::loadArg(SafeString(kNames[level]));   // 0x00504BC4
    arg.arg.b35 = 0xFF;
    arg.arg.b36 = 0xA;
    arg.m4C = 0;
    arg.heap = heap;
    return static_cast<const BchResource*>(RenderMgr::load(RenderMgr::sInstance, arg));   // 0x00504D48
}

const float kPictureClear[4] = {0.87f, 0.85f, 0.847f, 0.0f};   // 0x00796098: the wall's color, and nothing of it

}  // namespace

// 0x002D3110
void FlatLink::setListed(bool on) {
    ModelInstance2& instance = there(painting, 0x002D3124);
    if (on)
        instance.flags |= 1;
    instance.setMeshes07(on ? 1 : 0);
    instance.drawList2(on ? 1 : 0, -1);
    if (on)
        instance.flags |= 0x8000;
    else
        instance.flags &= ~0x8001u;
}

int32_t FlatLink::JointCall::placed(display::BchSkeleton&, int32_t) { notPorted(0x002D1BB8); }

// 0x002D34B4
FlatLink::FlatLink(Player* of) : player(of) {
    const File fresco("Actor/FrescoBase.bch", 0x002D35C0);
    ModelInstanceArg arg(fresco.model);
    arg.type = 2;
    arg.mode = 1;
    arg.flags = 1;
    painting = static_cast<ModelInstance2*>(display::createModelInstance(arg));   // 0x002C2D00: type 2 is that class, or it stops
    painting->setMeshes07(0);
    painting->setLayer(0xEF);   // slot +0x10
    MeshDraw& mesh = there(painting->meshes.ptrNum != 0 ? static_cast<MeshDraw*>(painting->meshes.ptrs[0]) : nullptr, 0x002D36C4);
    mesh.m88 = 1;
    mesh.keyHigh |= 0x08000000;
    painting->giveTextureSize(kPictureSize, 0x002D36E0);

    paintingLight = animated(fresco.file, "nrmMap", kMaterial, painting);
    hold(*paintingLight, 0x002D3790);

    const File bowFile("PlayerItem/FlatLightBow.bch", 0x002D37F4);
    ModelInstanceArg bowArg(bowFile.model);
    bowArg.modelName = SafeString("FlatLightBow");
    bowArg.type = 1;
    bowArg.mode = 1;
    bowArg.flags = 1;
    bow = display::createModelInstance(bowArg);
    bow->flags |= 1;
    bow->setShown(0);                                                          // 0x004CF478
    bow->setStateNumber(uint16_t(Object70BB18::sInstance->stateNumber()), 0, 0);   // 0x00522DDC, 0x004CE804
    arrowMesh = bow->meshNamed(SafeString("mdl_FlatLightArrow"));              // 0x00584C14
    bowShoots = animated(bowFile.file, "FlatLightBow_ArrowShoot", kSkeletal, bow);
    bowShivers = animated(bowFile.file, "FlatLightBow_linevibrate", kMaterial, bow);
}

// 0x002D1C78
void FlatLink::makeBodies(const BchResource* file, bool stage) {
    // What differs between the two: the names begin with the model's, and the rings are the other way round.
    struct Kind {
        const char* model;
        const char* moves[3];
        uint32_t moveCount;
        const char* shivers;
        const char* eyes[2];
        const char* rings[2];
        uint32_t instanceAt, eyesAt;
    };
    static const Kind kKinds[2] = {
        {"FlatLinkSide", {"FlatLinkSide_walk", "FlatLinkSide_ArrowShoot", "FlatLinkSide_ArrowWalk"}, 3, "FlatLinkSide_linevibrate",
         {"FlatLinkSide_eyeclose", "FlatLinkSide_eyesurprise"}, {"mdl_FlatLink_ringR", "mdl_FlatLink_ringL"}, 0x002D1D24, 0x002D1FB8},
        {"FlatLinkFront", {"FlatLinkFront_walk"}, 1, "FlatLinkFront_linevibrate",
         {"FlatLinkFront_eyeclose", "FlatLinkFront_eyesurprise"}, {"mdl_FlatLink_ringL", "mdl_FlatLink_ringR"}, 0x002D2240, 0x002D247C},
    };
    Body* made = &bodies[stage ? 2 : 0];
    for (const Kind& kind : kKinds) {
        ModelInstanceArg arg(display::findModel(there(file, 0x0053340C), SafeString(kind.model)));   // 0x00533400
        arg.modelName = SafeString(kind.model);
        arg.type = 1;
        arg.mode = 1;
        arg.flags = 1;
        made->instance = display::createModelInstance(arg);   // 0x002C2D00
        ModelInstance& instance = there(made->instance, kind.instanceAt);
        instance.flags |= 1;
        instance.setStateNumber(uint16_t(Object70BB18::sInstance->stateNumber()), 0, 0);   // 0x00522DDC, 0x004CE804
        made->animators[0] = animated(file, kind.moves, kind.moveCount, kSkeletal, &instance);
        made->animators[1] = animated(file, kind.shivers, kMaterial, &instance);
        made->animators[2] = animated(file, kind.eyes, 2, kMaterial, &instance);
        hold(*made->animators[2], kind.eyesAt);
        const char* const meshes[4] = {"mdl_FlatLink_hintglass", kind.rings[0], kind.rings[1], "mdl_FlatLink_kandelaar"};
        for (int i = 0; i < 4; ++i)
            made->meshes[i] = instance.meshNamed(SafeString(meshes[i]));   // 0x00584C14
        made->joints[0] = int32_t(instance.joint(SafeString("kandelaar")));   // 0x00564A78
        made->joints[1] = int32_t(instance.joint(SafeString("armR")));
        ++made;
    }
}

// 0x002D175C
void FlatLink::readBody(int32_t level, sead::Heap* heap) {
    mC8 = int8_t(level);
    if (level < 0)
        return;
    for (Body& was : bodies) {
        if (was.instance) {
            FollowingView::dropInstance(picture, was.instance);
            was.instance = nullptr;
        }
    }
    const sead::ScopedCurrentHeapSetter current(heap);
    makeBodies(bodyFile(level, heap), false);
    if (!picture)
        return;
    for (int i = 0; i < 4; ++i)
        picture->m88[i] = kPictureClear[i];
    if (bodies[body].instance)
        FollowingView::addInstance(picture, bodies[body].instance, true);
    if (bow)
        FollowingView::addInstance(picture, bow, false);
    there(painting, 0x002D1884).giveTextureAddress(nn::gx::virtualToPhysical(picture->setup.m00) >> 3, 0x002D188C);   // 0x001139F8
}

// 0x002D3040
void FlatLink::readStageBody() {
    mC9 = -1;
    for (Body* b : {&bodies[2], &bodies[3]}) {
        b->instance = nullptr;
        b->animators[0] = nullptr;
        b->animators[1] = nullptr;
    }
    const int8_t kind = there(Object00709DF8::sInstance, 0x002D3078).room.kind;
    if (kind != 0xE && kind != 0x14)
        return;
    if (mC8 == 0)
        mC9 = 1;
    else if (mC8 == 1)
        mC9 = 2;
    if (mC9 != -1)
        makeBodies(bodyFile(mC9, nullptr), true);
}

// 0x002D16D8
void FlatLink::setShown(int32_t shown) {
    there(painting, 0x004CF484).setShown(shown);
    for (const Body& made : bodies)
        if (made.instance)
            made.instance->setShown(shown);
}

// 0x002D2A74
void FlatLink::setBody(int32_t is) {
    const int8_t kind = there(Object00709DF8::sInstance, 0x002D2A80).room.kind;
    bool other = false;
    if (kind == 0xE || kind == 0x14) {
        const int32_t clothes = there(player, 0x002D2A94).part40C.m28[0x1F];
        other = (clothes == 3 && mC8 == 0) || (clothes == 4 && mC8 == 1);
    }
    body = uint8_t(is + (other ? 2 : 0));
    if (body != is)
        startBody();
}

// 0x002D3428
void FlatLink::startBody() {
    ModelAnimator& animator = there(bodies[body].animators[2], 0x001689B0);
    animator.playAgain(AnimatorRequest(0, 10, 0));   // 0x002C11E8, 0x0016898C
    AnimatorPlay& play = there(animator.plays0.ptr, 0x002D3470);
    play.m1C = 0;
    play.m10 = 0.0f;
    if (!albw_fcmp_eq(play.m08, 0.0f)) {
        play.m08 = 0.0f;
        play.m26 = 1;
    }
    animator.step();
    mF8 = 0;
}

}  // namespace player
}  // namespace albw
