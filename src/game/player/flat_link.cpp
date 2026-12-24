// Link as a painting (flat_link.h), decompiled by hand. docs/link-models.md, "The painting".
#include "game/player/flat_link.h"

#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_mgr.h"
#include "game/player/player.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

using display::AnimatorPlay;
using display::AnimatorRequest;
using display::BchModel;
using display::BchResource;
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

// An animator of one animation, `file`'s `name`, started on `instance` at its first frame with no fade.
ModelAnimator* animated(const BchResource* file, const char* name, uint32_t kind, ModelInstance* instance) {
    void* const block = sead::allocFromCurrentHeap(ModelAnimator::k3dsSize, sizeof(ModelAnimator));   // 0x0010BAB4
    ModelAnimator* made = nullptr;
    if (block) {
        made = new (block) ModelAnimator(1, nullptr, 1);   // 0x0016A2FC
        made->address3ds = sead::Heap::address3ds(block);
    }
    display::BchAnimation* const animation = display::findAnimation(file, SafeString(name), kind);   // 0x00533304
    there(made, 0x0016A2A8).set(0, animation);                                                       // 0x0016A2A4
    made->setUp(-1, -1, instance);                                                                   // 0x0016A02C
    made->playAgain(AnimatorRequest(0, 10, 0));                                                      // 0x0016898C
    return made;
}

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
    AnimatorPlay& play = there(paintingLight->plays0.ptr, 0x002D3790);
    play.m10 = 0.0f;
    if (albw_fcmp_ne(play.m08, 0.0f)) {
        play.m08 = 0.0f;
        play.m26 = 1;
    }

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
