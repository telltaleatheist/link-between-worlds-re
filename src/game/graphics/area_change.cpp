// What a new area changes: its lights and who is lit by them, and what the environments in use say of the lights' places,
// the material colors, the post effect and the effects' color. Decompiled by hand (docs/render-task.md, "The area's
// environment").
#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/model_instance2.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/player/player.h"
#include "game/player/effect_slots.h"
#include "game/player/flat_link.h"
#include "game/player/player_model.h"

namespace albw {

using display::AssetSingleton;
using display::EnvColors;
using display::LightInstance;
using display::ModelInstance;
using display::PostEffectFilter;
using display::PostEffectHolder;
using display::RenderSingleton;
using display::SceneEnv;

// ---- the lights -----------------------------------------------------------------------------------------------------

// 0x0016B5B8. FIX (A): with no entry for the area the original writes the new one's fade through null.
void Object70BB18::useArea(Object70BB18* self, int32_t area, float frames) {
    if (!self)
        originalFaults(0x0016B5B8, "an area's lights asked for with no lights: read through null");
    Object70BB18Entry* const old = self->mF74;
    if (!old)
        return;
    self->mF74 = nullptr;
    for (int32_t i = 0; i < self->m90; ++i) {
        if (self->m98[i]->m06 == area) {
            self->mF74 = self->m98[i];
            break;
        }
    }
    if (!self->mF74)
        originalFaults(0x001B6F40, "an area with no lights of its own: written through null");
    self->mF74->fadeFrom(old, albw_f32_to_s32(frames));
    if (!RenderSingleton::sInstance)
        originalFaults(0x0013013C, "an area's lights with no render singleton: its list read through null");
    RenderSingleton::sInstance->tellLights();
    self->tellLink();
}

// 0x001B6F24
void Object70BB18Entry::fadeFrom(const Object70BB18Entry* old, int32_t frames_) {
    const auto lit = [](const LightColorSet* s) { return s && s->m14 && s->m00; };
    fading = 0;
    for (int i = 0; i < 6; ++i) {
        LightColorSet* const to = sets[i];
        const LightColorSet* const from = old->sets[i];
        if (!lit(to) || !lit(from))
            continue;
        for (int32_t k = 0; k < to->m00->items.ptrNum; ++k) {
            LightInstance* const light = to->m00->at(uint16_t(k));
            if (!light)   // FIX (A): the original reads through null
                originalFaults(0x002FEC0C, "a color set's light that is null: read through null");
            LightInstance::Source source;
            source.instance = from->m00->at(k);
            light->moveToward(source, false, 1.0f);   // 0x002FEC08
        }
        display::mixColors(to->colors[0], to->colors[0], from->colors[0], 1.0f);   // 0x0049C154
        fading = 1;
    }
    if (!fading)
        return;
    frames = uint32_t(frames_ < 1 ? 1 : frames_);
    share = 1.0f / float(frames);
    count = 0;
}

// 0x0016B8DC
void Object70BB18::tellLink() {
    if (!mF74)
        return;
    if (!sInstance)   // FIX (A) here and below: the original reads through null
        originalFaults(0x0016B8F8, "Link told of the lights with no light singleton: read through null");
    const Object70BB18Entry* const shown = sInstance->mF74;
    bool own = shown && shown->m20 && shown->m20->count != 0 && shown->m35 != 0;
    if (!own) {
        if (!Object00709DF8::sInstance)
            originalFaults(0x0016B928, "Link told of the lights with no object at 0x00709DF8: its room read through null");
        own = Object00709DF8::sInstance->room.kind == 0x11;
    }
    const uint32_t set3 = mF74->sets[3] ? mF74->sets[3]->m04 : 3;
    const uint32_t set0 = mF74->sets[0] ? mF74->sets[0]->m04 : 0;
    Object0070FB60::setLights(Object0070FB60::sInstance, uint16_t(set0), uint16_t(set3), own);   // 0x001DD0C0
    mF95 = mFA5;
    mF98 = mF74;
}

// 0x001DD0C0, falling into 0x001DD0C8
void Object0070FB60::setLights(const Object0070FB60* link, uint32_t set0, uint32_t set3, uint8_t own) {
    if (!link)   // FIX (A) throughout: the original reads through null
        originalFaults(0x001DD0C0, "Link told of the lights with no Link: read through null");
    const player::Player* const player = link->m10;
    if (!player)
        originalFaults(0x001DD0D4, "Link told of the lights with nothing at +0x10: read through null");
    const auto number = [](display::ModelInstance* instance, uint32_t set) {
        if (!instance)
            originalFaults(0x004CE804, "a model of Link's with no instance: read through null");
        instance->setStateNumber(set, 0, 0);   // 0x004CE804
    };
    if (!player->model)
        originalFaults(0x004CE7F8, "Link told of the lights with no model: read through null");
    number(player->model->instance, set0);   // 0x004CE7F4
    if (!player->m604)
        originalFaults(0x001DD0F4, "Link told of the lights with nothing at +0x604: read through null");
    const player::FlatLink* const flat = player->m604->m28;
    if (!flat)
        originalFaults(0x001DD0F8, "Link told of the lights with nothing at +0x604's +0x28: read through null");
    number(flat->painting, set3);
    flat->painting->setMeshes07(own);   // 0x004D012C
    for (const player::EffectSlot* const slot : player->m630)
        if (slot && slot->set)
            number(slot->set, set0);   // 0x002D4194
    Actor* const actor = Object00706E20::find(Object00706E20::sInstance, player->m620);
    if (dynamic_cast<Actor006F6314*>(actor))
        notPorted(0x001DD1C0);
}

// 0x00130134
void RenderSingleton::tellLights() {
    for (sead::ListNode* n = list50.front(); n != list50.end(); n = n->next)
        static_cast<sead::TListNode<ModelInstance>*>(n)->data->takeLights();
}

// 0x004CF51C
void ModelInstance::takeLights() {
    const Object00706E20* const actors = Object00706E20::sInstance;
    if (!world || !actors)
        return;
    Actor* const actor = Object00706E20::find(actors, world->m04);
    const uint32_t number = actor ? actor->lightsNumber(this) : Object70BB18::colorSetNumber(Object70BB18::sInstance);
    setStateNumber(uint16_t(number), 0, 0);   // 0x004CE804
}

// ---- the places an entry's lights shine from ------------------------------------------------------------------------

// 0x003879FC. FIX (A): with no lights, camera, view, Link or place of his the original reads through null.
void Object006E62DC::step() {
    if (count == 0 || !(flags & kOn))
        return;
    beforeStep();
    readFollow();
    if (!(flags & kPlaced))
        rate = wantedRate;
    Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)
        originalFaults(0x00387A64, "an area's light placed with no lights: read through null");
    const bool landed = lights->mFAA != 0, onStairs = lights->mFA9 != 0;
    if (landed) {
        moveFrames = 20;
        moveStep = 0.05f;
        moveCount = 0;
    }
    if (onStairs) {
        moveFrames = 0;
        moveStep = 0.0f;
        moveCount = 0;
    }
    float (&at)[3] = places[0];
    if (!onStairs && ((!(flags & kMoved) && !(lights->mFAA & 1)) || !(flags & kPlaced))) {
        const PlayCamera* const camera = PlayCamera::sInstance;
        if (!camera)
            originalFaults(0x00588F14, "an area's light placed with no play camera: read through null");
        const bool atCamera = (flags & kAtCamera) != 0;
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (!atCamera && !link)
            originalFaults(0x00387AF0, "an area's light placed with no Link: read through null");
        if (!camera->view)
            originalFaults(atCamera ? 0x00387AE0 : 0x00115C70, "an area's light placed with no view: read through null");
        const float* const eye = camera->view->poseEye;   // 0x00588F14
        float to[3] = {eye[0], eye[1], eye[2]};
        if (!atCamera) {
            if (!link->m1C)
                originalFaults(0x00115C74, "an area's light placed with no place of Link's: read through null");
            const float place[3] = {link->m1C[0], link->m1C[1], link->m1C[2]};
            const float d[3] = {eye[0] - place[0], eye[1] - place[1], eye[2] - place[2]};
            const float length = __builtin_sqrtf(albw_vfp_mla(albw_vfp_mla(d[0] * d[0], d[1], d[1]), d[2], d[2]));
            if (albw_fcmp_gt(length, 0.0f)) {
                const float inverse = 1.0f / length;
                for (int i = 0; i < 3; ++i)
                    way[i] = d[i] * inverse;
            }
            for (int i = 0; i < 3; ++i)
                to[i] = way[i] * distance + place[i];
        }
        float part = 1.0f;
        if (moveFrames > moveCount) {
            ++moveCount;
            if (moveFrames > moveCount)
                part = float(moveCount) * moveStep;
        } else if ((flags & kPlaced) && !(flags & kMoved)) {
            part = rate;
        }
        for (int i = 0; i < 3; ++i)
            at[i] = albw_vfp_mla(at[i], to[i] - at[i], part);
    }
    for (int k = 1; k < 3; ++k)
        if (!(flags & (k == 1 ? kFixed1 : kFixed2)))
            for (int i = 0; i < 3; ++i)
                places[k][i] = at[i];
    for (int32_t i = 0; i < count; ++i) {
        const Item& item = items[i];
        LightColorSet& set = lights->colors284[item.set < 51 ? item.set : 0];   // 0x0016B0E4
        const float* const from = places[uint32_t(int32_t(item.place)) < 3 ? item.place : 0];
        set.m08 = from[0];
        set.m0C = from[1];
        set.m10 = from[2];
    }
    flags = uint16_t(onStairs ? flags | kPlaced | kMoved : (flags | kPlaced) & ~kMoved);
}

// 0x003879AC
void Object006E62DC::putFrom(const float link[3]) {
    for (int i = 0; i < 3; ++i)
        places[0][i] = way[i] * distance + link[i];
}

// 0x00387CE4
void Object006E62DC::readFollow() {
    distance = follow == 1 ? 0.0f : 4.8f;
    wantedRate = 0.08f;
}

// ---- the environments in use ----------------------------------------------------------------------------------------

namespace display {

namespace {

// The environments one of the four functions below goes by, as each has it inlined: the area's own takes the place of the
// one of its kind (0 to 2) in use until giveBack, or is asked before the three of them when it is an "obj" one.
struct Using {
    explicit Using(AssetSingleton& a_) : a(a_) {
        if (a.m7CAC < 0)
            return;
        SceneEnv& area = a.environmentAt(a.m7CAC);
        if (area.kind >= 3) {
            first = &area;
        } else {
            a.inUse[place(area.kind)] = &area;
            swapped = true;
        }
    }
    void giveBack() {
        if (!swapped)
            return;
        const int i = place(a.environmentAt(a.m7CAC).kind);
        a.inUse[i] = a.environments[i];
    }
    static int place(int8_t kind) { return kind >= 0 && kind < 3 ? kind : 0; }

    // The three in use, the stage's before the course's before the common one: the first that `take` answers for, given
    // none that is null. FIX (A): the original reads one never set through null, at `pc`.
    template <class F>
    void ask(uint32_t pc, F take) {
        for (int i = 2; i >= 0; --i) {
            if (!a.inUse[i])
                originalFaults(pc, "an environment in use never set: read through null");
            if (take(*a.inUse[i]))
                return;
        }
    }

    AssetSingleton& a;
    SceneEnv* first = nullptr;
    bool swapped = false;
};

// The entry of the lights shown. FIX (A): the original reads through null.
Object70BB18Entry& shownLights() {
    if (!Object70BB18::sInstance)
        originalFaults(0x0027360C, "an area's environment with no lights: read through null");
    if (!Object70BB18::sInstance->mF74)
        originalFaults(0x00273610, "an area's environment with no entry of the lights shown: read through null");
    return *Object70BB18::sInstance->mF74;
}

// 0x0016A7E8: each color `from` has over the one `to` has, but those left at 0xFF in the top byte.
void takeColors(EnvColors& to, const EnvColors& from) {
    for (int i = 0; i < 4; ++i)
        for (int32_t k = 0; k < to.counts[i]; ++k) {
            const uint32_t color = from.list(i)[uint32_t(from.counts[i]) > uint32_t(k) ? k : 0];
            if (color >> 24 != 0xFF)
                to.list(i)[k] = color;
        }
}

// A color's part as a byte: 255 times it, rounded down.
uint8_t colorByte(float part) {
    const float v = part * 255.0f;
    int32_t i = albw_f32_to_s32(v);
    if (albw_fcmp_ne(float(i), v) && albw_fcmp_hi(0.0f, v))
        i = int32_t(uint32_t(i) - 1);
    return uint8_t(i);
}

}  // namespace

// 0x0027355C
void AssetSingleton::changeLightPlaces() {
    Using use(*this);
    Object70BB18Entry& shown = shownLights();
    Object006E62DC* const second = shown.m24;
    const auto follow = [&](int8_t how) {
        if (!second)
            return;
        second->follow = how;
        second->readFollow();
    };
    follow(0);
    if (use.first && int8_t(use.first->follow) > 0) {
        follow(int8_t(use.first->follow));
    } else {
        use.ask(0x00273688, [&](const SceneEnv& e) {
            if (int8_t(e.follow) <= 0)
                return false;
            follow(int8_t(e.follow));
            return true;
        });
    }
    for (int k = 0; k < 2; ++k) {
        const float* place = nullptr;
        const auto fixes = [&](const SceneEnv& e) {
            if (!(e.fixedFlags & (1 << k)))
                return false;
            place = e.fixed[k];
            return true;
        };
        if (!use.first || !fixes(*use.first))
            use.ask(0x00273724, fixes);
        const uint16_t bit = k == 0 ? Object006E62DC::kFixed1 : Object006E62DC::kFixed2;
        for (Object006E62DC* const o : {static_cast<Object006E62DC*>(shown.m20), second}) {
            if (!o)
                continue;
            o->flags = uint16_t(place ? o->flags | bit : o->flags & ~bit);
            if (place)
                for (int i = 0; i < 3; ++i)
                    o->places[k + 1][i] = place[i];
        }
    }
    use.giveBack();
}

// 0x00271AB8
void AssetSingleton::changeColors() {
    Using use(*this);
    colors.fill();   // 0x0016A65C, inlined
    for (const SceneEnv* const e : inUse) {
        if (!e)   // FIX (A): the original reads through null
            originalFaults(0x00271CDC, "an environment in use never set: its color set read through null");
        if (e->colorSet.cstr()[0])
            takeColors(colors, e->colors);
    }
    if (use.first && use.first->colorSet.cstr()[0])
        takeColors(colors, use.first->colors);
    use.giveBack();
}

// 0x00271D94
void AssetSingleton::changePostEffect() {
    if (!EngineSingleton::sInstance)   // FIX (A) here and below: the original reads through null
        originalFaults(0x00271DA8, "a post effect with no engine singleton: read through null");
    if (EngineSingleton::sInstance->m25 != 0)
        return;
    Using use(*this);
    const char* name = "";
    const float* color = nullptr;
    bool none = false;
    if (const SceneEnv* const e = use.first) {
        if (e->postEffectFlags & 1) {
            none = true;
        } else {
            if (e->postEffect.cstr()[0])
                name = e->postEffect.cstr();
            if (e->postEffectFlags & 2)
                color = e->postEffectColor;
        }
    }
    use.ask(0x00271EC8, [&](const SceneEnv& e) {
        if (e.postEffectFlags & 1) {
            if (!name[0])
                none = true;
            return false;
        }
        if (e.postEffect.cstr()[0] && !name[0] && !none)
            name = e.postEffect.cstr();
        if ((e.postEffectFlags & 2) && !color && !none)
            color = e.postEffectColor;
        return false;
    });
    use.giveBack();
    PostEffectHolder* const holder = PostEffectHolder::sInstance;
    if (none || !name[0]) {
        if (!holder)
            originalFaults(0x002707C8, "a post effect ended with no filters' holder: read through null");
        holder->hide(m7CB4);   // 0x00270784
        return;
    }
    uint8_t bytes[4] = {};
    if (color)
        for (int i = 0; i < 4; ++i)
            bytes[i] = colorByte(color[i]);
    const sead::FormatFixedSafeString<128> path("Environment/%s", name);   // 0x00689578
    if (!holder)
        originalFaults(0x00270364, "a post effect with no filters' holder: read through null");
    holder->show(sead::SafeString(path.cstr()), color ? bytes : nullptr, m7CB4);   // 0x0027033C
}

// 0x00272C20
void AssetSingleton::changeEffect() {
    Using use(*this);
    static constexpr float kPlain[3] = {2.0f, 0.9f, 1.0f};   // 0x0074F7AC
    const float* effect = kPlain;
    const auto has = [&](const SceneEnv& e) {
        if (e.effect[2] == 0.0f)
            return false;
        effect = e.effect;
        return true;
    };
    if (!use.first || !has(*use.first))
        use.ask(0x00272D14, has);
    Object70BB18* const lights = Object70BB18::sInstance;
    if (!lights)   // FIX (A): the original writes through null
        originalFaults(0x00272D54, "an area's effects with no lights: their color written through null");
    lights->mF7C = effect[0];
    lights->mF80 = effect[1];
    lights->mF84 = effect[2];
    use.giveBack();
}

// ---- the post effects' filters --------------------------------------------------------------------------------------

namespace {

// A filter's fade begun: from its color toward the one at +0x10 over `frames` frames.
void beginFade(PostEffectFilter& f, uint32_t frames) {
    f.m1C = frames;
    f.m20 = frames ? 1.0f / float(frames) : 0.0f;
    f.m18 = 0;
    f.m34 = 1;
}

// Whether a filter is shown: its fade done, or its color not on its way to clear.
bool isShown(const PostEffectFilter& f) { return f.m35 && (f.m18 >= f.m1C || uint32_t(f.m10) >> 24); }

}  // namespace

// 0x00270878
void PostEffectHolder::fadeIn(bool atOnce) {
    if (!atOnce && (m5C || filter->m35 || filter->m18 < filter->m1C))
        return;
    const uint32_t frames = atOnce ? 1 : 30;
    fadeOthers(frames);
    const uint8_t* const c = filter->color;
    filter->m10 = int32_t(c[0] | uint32_t(c[1]) << 8 | uint32_t(c[2]) << 16 | uint32_t(c[3]) << 24);
    beginFade(*filter, frames);
}

// 0x00270784
void PostEffectHolder::hide(int32_t frames) {
    fadeOthers(frames < 0 ? 30u : uint32_t(frames));
    m1C = nullptr;
}

// 0x002706E0
void PostEffectHolder::showWaiting(int32_t frames) {
    if (!m20)
        return;
    if (!isShown(*filter)) {
        const uint8_t* const c = m20->color;
        m20->m10 = int32_t(c[0] | uint32_t(c[1]) << 8 | uint32_t(c[2]) << 16 | uint32_t(c[3]) << 24);
        beginFade(*m20, frames < 0 ? 30u : uint32_t(frames));
    }
    m1C = m20;
    m20 = nullptr;
}

// 0x002707A4
void PostEffectHolder::fadeOthers(uint32_t frames) {
    for (PostEffectFilter* const f : {m14, m18}) {
        if (!f || !isShown(*f))
            continue;
        f->m10 &= 0x00FFFFFF;
        beginFade(*f, frames);
    }
}

// 0x0027033C
void PostEffectHolder::show(const sead::SafeString& path, const uint8_t color[4], int32_t frames) {
    PostEffectFilter** const both[2] = {&m14, &m18};
    PostEffectFilter* f = nullptr;
    int made = 0;
    for (PostEffectFilter** const slot : both) {
        if (!*slot)
            continue;
        ++made;
        const auto* const resource = dynamic_cast<const sead::NamedResource*>((*slot)->resource);
        path.assureTermination();
        if (!resource)   // FIX (A) here and below: the original reads or writes through null
            originalFaults(0x00270404, "a post effect's filter with no model file: its name read through null");
        if (sameText(path.cstr(), resource->name.cstr())) {
            f = *slot;
            break;
        }
    }
    if (!f) {
        if (made == 2) {
            // The second is given up when it is not shown, the first always: the new one takes the first's place.
            for (int i = 1; i >= 0; --i) {
                PostEffectFilter* const old = *both[i];
                if (old->m35 && i != 0)
                    continue;
                if (!old->heap)
                    originalFaults(0x002704A8, "a post effect's filter with no heap: destroyed through null");
                old->heap->destroy();   // its slot +0x10
                old->heap = nullptr;
                sead::freeBlock(old);   // 0x0058FA5C
                *both[i] = nullptr;
                made = i;
            }
        }
        sead::Heap* const current = heap ? sead::HeapMgr::setCurrentHeap_(heap) : nullptr;   // 0x0010983C
        void* const block = sead::allocFromCurrentHeap(PostEffectFilter::k3dsSize, sizeof(PostEffectFilter));   // 0x0010BAB4
        f = block ? new (block) PostEffectFilter(sead::Heap::address3ds(block)) : nullptr;   // 0x0016D9C0
        *both[made] = f;
        if (!f)
            originalFaults(0x0016CF54, "no room for a post effect's filter: set up through null");
        f->setUp(path, heap);   // 0x0016CF38
        if (heap)
            sead::HeapMgr::setCurrentHeap_(current);
    }
    const uint32_t over = frames > 0 ? uint32_t(frames) : m1C ? 30 : 1;
    m1C = f;
    if (m20)
        m20 = f;
    if (!filter)
        originalFaults(0x0027059C, "a post effect with no filter of the holder's own: read through null");
    const auto takeColor = [&] {
        if (color)
            for (int i = 0; i < 4; ++i)
                f->color[i] = color[i];
    };
    if (isShown(*filter) || m20) {
        takeColor();
        return;
    }
    fadeOthers(over);
    takeColor();
    f->m10 = int32_t(uint32_t(f->color[0]) | uint32_t(f->color[1]) << 8 | uint32_t(f->color[2]) << 16 | uint32_t(f->color[3]) << 24);
    beginFade(*f, over);
    if (!f->animator || f->animator->tableSize <= 0)
        return;
    AnimatorRequest request;
    request.count = 1;
    request.plays[0].number = 0;
    request.frames = 10;
    f->animator->play(request);   // 0x001696F8
}

}  // namespace display
}  // namespace albw
