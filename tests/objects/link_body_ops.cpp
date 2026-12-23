// Our side of link_body_read.py's operation, run from startup_cli.cpp.
#include "link_body_ops.h"

#include <cstdlib>
#include <new>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "anim_ops.h"
#include "area_ops.h"
#include "eye_views_ops.h"
#include "game/actor/actor_profile.h"
#include "game/common/game_tables.h"
#include "game/common/world_objects.h"
#include "game/effect/effect_links.h"
#include "game/graphics/model_animator.h"
#include "game/graphics/model_instance.h"
#include "game/player/link_models.h"
#include "game/player/player_model.h"
#include "game/player/state_machine.h"
#include "sound_image.h"

namespace objtest {

namespace {

using albw::LinkModel;
using albw::Object00711010;
using namespace albw::display;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

LinkModel* gLink;

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

void write(BlockImage& image, const LinkModel& m) {
    const BlockImage::Writer w = image.block(&m);
    sound_image::disposer(w, 0x006DA424, m);
    w.u32(0x10, instance3(m.instance));
    w.u32(0x14, instance3(m.second));
    for (uint32_t i = 0; i < LinkModel::kParts; ++i)
        w.u32(0x18 + 4 * i, a3(m.parts[i]));
    w.u32(0x30, a3(m.view));
    w.u32(0x34, 0x006E5940);
    w.u32(0x38, m.jointCall.owner == &m ? w.address() : 0);
    for (const LinkModel::Motion* c : {&m.upper, &m.lower}) {
        const BlockImage::Writer x = w.sub(c == &m.upper ? 0x3C : 0x5C);
        x.u32(0x00, !c->owner ? 0 : c->owner->objectAddress3ds ? c->owner->objectAddress3ds : kLinkMachine);
        x.u8(0x04, c->upper);
        x.u8(0x05, c->m05);
        x.u8(0x06, c->m06);
        x.u32(0x08, uint32_t(c->m08));
        x.u32(0x0C, instance3(c->instance));
        x.u32(0x10, a3(c->animator));
        x.u16(0x14, uint16_t(c->m14));
        x.u16(0x16, uint16_t(c->number));
        x.u32(0x18, c->m18);
        x.u32(0x1C, !c->effects ? 0 : c->effects->objectAddress3ds ? c->effects->objectAddress3ds : kLinkEffects);
    }
    const LinkModel::Joints& j = m.joints;
    const uint32_t numbers[] = {j.root, j.center, j.chest, j.head, j.neck, j.leftHand, j.rightHand, j.leftShoulder, j.leftLeg, j.rightLeg};
    for (uint32_t i = 0; i < 10; ++i)
        w.u32(0x7C + 4 * i, numbers[i]);
    w.u32(0xA4, uint32_t(m.sheathMesh));
    w.u32(0xA8, uint32_t(m.braceletMesh));
    w.u32(0xAC, m.mAC);
    const uint8_t bytes[] = {m.mC8, m.mC9, m.mCA, m.mCB, m.mCC, m.mCD};
    w.bytes(0xC8, bytes, 6);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(0xB0 + 4 * i, m.mB0[i]);
        w.f32(0xBC + 4 * i, m.mBC[i]);
        w.f32(0xD0 + 4 * i, m.mD0[i]);
        w.f32(0xDC + 4 * i, m.headUp[i]);
        w.f32(0xE8 + 4 * i, m.mE8[i]);
        w.u32(0x108 + 4 * i, m.bodyColors[i]);
        w.f32(0x12C + 4 * i, m.shoulderUp[i]);
        w.f32(0x138 + 4 * i, m.handOut[i]);
    }
    w.u32(0xF4, m.mF4);
    w.u32(0xF8, uint32_t(m.mF8));
    w.f32(0xFC, m.mFC);
    w.f32(0x100, m.m100);
    w.f32(0x104, m.m104);
    w.u32(0x114, m.m114);
    w.u32(0x118, m.m118);
    w.f32(0x11C, m.m11C[0]);
    w.f32(0x120, m.m11C[1]);
    w.u32(0x124, m.m124);
    w.u32(0x128, uint32_t(m.m128));
}

}  // namespace

uint32_t instance3(const ModelInstance* i) { return i ? a3(dynamic_cast<const void*>(i)) : 0; }

std::string instanceText(const LinkModel& link, const ModelInstance* i, const void* call, uint32_t callAt) {
    if (!i)
        return "-";
    std::string out = instance3(i) ? hx(a3(i->model)) + "," + hx(a3(i->skeleton)) + "," : "";
    out += hx(i->m134) + "," + hx(i->m138) + "," + hx(uint32_t(i->shadowSlot)) + "," + hx(i->argFlags) + "," + hx(i->flags) + "," + hx(i->layer) + "," + hx(i->skinned) + "," +
           hx(!i->m16C ? 0 : i->m16C == &link.jointCall ? a3(&link) + 0x34 : i->m16C == call ? callAt : 1) + "," + hx(uint32_t(i->meshes.ptrNum));
    for (int32_t k = 0; k < i->meshes.ptrNum; ++k) {
        const MeshDraw* const d = static_cast<const MeshDraw*>(i->meshes.ptrs[k]);
        out += "," + hx(d->layer) + ":" + hx(d->keyHigh);
    }
    return out + "/" + anim_ops::model(*i);
}

std::string animatorText(const ModelAnimator* a) { return a ? anim_ops::whole(*a) + "&" + area_ops::animator(*a) : "-"; }

LinkModel* linkBody() { return gLink; }

void linkBodyState(std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    const LinkModel& m = *gLink;
    BlockImage image;
    write(image, m);
    if (m.view)
        eye_views_ops::image(image, *m.view);
    std::ostringstream out;
    image.print(out);
    blocks = out.str();
    answer = instanceText(m, m.instance) + ";" + instanceText(m, m.second);
    for (const ModelAnimator* a : m.parts)
        answer += ";" + animatorText(a);
    answer += ";" + animatorText(m.upper.animator) + ";" + animatorText(m.lower.animator);
    heaps = {renderHeap()};
}

namespace {

void gone(const std::string& what) {
    albw::LinkModels* const models = Object00711010::sInstance->models;
    if (what == "links")
        Object00711010::sInstance = nullptr;
    else if (what == "models")
        Object00711010::sInstance->models = nullptr;
    else if (what == "model")
        models->models[0] = nullptr;
    else if (what == "second")
        models->seconds[0] = nullptr;
    else if (what == "file")
        albw::actorProfile(0x20)->models[1] = nullptr;
    else if (what.compare(0, 6, "motion") == 0)
        models->motions[std::stoul(what.substr(6), nullptr, 16)] = nullptr;
    else
        std::abort();
}

}  // namespace

void linkModelImage(BlockImage& image, const LinkModel& m) {
    const std::vector<uint8_t> zeros(LinkModel::k3dsSize);
    image.block(&m).bytes(0, zeros.data(), LinkModel::k3dsSize);
    write(image, m);
}

bool linkBodyOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "lb")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (verb == "make") {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        void* const block = sead::allocFromCurrentHeap(LinkModel::k3dsSize, sizeof(LinkModel));
        gLink = new (block) LinkModel(sead::Heap::address3ds(block));
        linkBodyState(answer, blocks, heaps);
    } else if (verb == "gone") {
        gone(w.at(0));
    } else if (verb == "row") {
        albw::LinkMotionRow& row = const_cast<albw::GameTables&>(albw::gameTables()).linkMotions[0];
        row = {uint8_t(x(0)), toFloat(x(1)), toFloat(x(2)), toFloat(x(3))};
    } else if (verb == "version") {
        ModelAnimator& a = *gLink->parts[x(0)];
        AnimatorPlay& play = a.plays0.ptr[0];
        play.m08 = toFloat(x(1));
        play.m26 = 1;
        a.step();
        a.apply(*gLink->instance, 0);
        answer = animatorText(&a) + ";" + anim_ops::model(*gLink->instance);
    } else if (verb == "call") {
        LinkModel& m = *gLink;
        const LinkModel::Joints& j = m.joints;
        const uint32_t numbers[] = {j.chest, j.head, j.leftHand, j.leftShoulder, j.neck};
        const uint32_t joint = numbers[x(0)];
        m.upper.number = int16_t(x(1));
        m.m128 = int32_t(x(2));
        m.mCB = uint8_t(x(3));
        m.mCA = 1;
        for (uint32_t i = 0; i < 12; ++i)
            m.instance->skeleton->inverses[joint][i] = toFloat(0x7F800001 + 0x10 * i);
        for (float* v : {m.headUp, m.shoulderUp, m.handOut})
            for (uint32_t i = 0; i < 3; ++i)
                v[i] = 0.0f;
        answer = hx(uint32_t(m.jointCall.placed(*m.instance->skeleton, int32_t(joint)))) + "," + words(m.headUp, 3) + "," + words(m.shoulderUp, 3) + "," +
                 words(m.handOut, 3) + "," + hx(m.mCA);
    } else if (verb == "drop") {
        gLink->~LinkModel();
        heaps = {renderHeap()};
    } else {
        std::abort();
    }
    return true;
}

}  // namespace objtest
