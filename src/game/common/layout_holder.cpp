// The game's layout holder and the HOME button's and loading icon's nodes (docs/startup-world.md, "Start-up G-b").
#include "game/common/layout_holder.h"

#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "crt/cxa.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b898.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/render_singleton.h"
#include "game/layout/app_text_searcher.h"
#include "game/layout/material.h"
#include "game/layout/text_box.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"
#include "game/sound/sound_system.h"

namespace albw {

namespace {

constexpr uint32_t kBlyt = 0x626C7974;   // the accessor's types "blyt" and "anim"
constexpr uint32_t kAnim = 0x616E696D;
// The type information of the game's text box (its slot +0x08), and what 0x001673D0 compares it with.
constexpr uint32_t kGameTextBoxTypeInfo = 0x0070B880;

// The layouts' names: sead::SafeStrings the static initializers 0x005E4354 (0x00713BA0), 0x005ECE88 (0x007135E0),
// 0x005EAE58 (0x00713D50) and 0x005EF9A4 (0x00714208) make.
const sead::SafeString kHomeButton("Cm_HomeBtnB");
const sead::SafeString kLoadIcon("Mn_LoadIconT");
const sead::SafeString kFaderLoadIcon("Cm_LoadIconT");
const sead::SafeString kWipe("Cm_Wipe");
// The title's three, whose constructors make the strings on their own stacks.
const sead::SafeString kTitle("Mn_TitleT");
const sead::SafeString kTitleLogo("Mn_TitleLogoT");
const sead::SafeString kTitleBack("Mn_TitleB");

Ring0070B898& layoutRing(uint32_t reader) {
    if (!Object70B898::sInstance)   // FIX (A)
        originalFaults(reader, "no layout singleton: its ring read through null");
    return Object70B898::sInstance->ring;
}

// 0x003FD6F4: the pane after `pane` in the tree, depth first: its first child, else the next of it or its parents.
nw::lyt::Pane* nextPane(nw::lyt::Pane* pane) {
    if (pane->childCount)
        return static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(pane->children.prev)->owner;
    for (;;) {
        nw::lyt::Pane* const parent = pane->parent;
        if (!parent)
            return nullptr;
        if (pane->link.prev != &parent->children)
            return static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(pane->link.prev)->owner;
        pane = parent;
    }
}

}  // namespace

uint32_t gLocalizeGuard = 0;

// 0x001673D0. FIX (A): with no room for the layout, the original builds it through null.
void LayoutHolder::load(const sead::SafeString& name_, nw::lyt::TextSearcher* searcher) {
    name.copy(name_);
    void* const block = sead::allocFromCurrentHeap(nw::lyt::Layout::k3dsSize, sizeof(nw::lyt::GameLayout));
    layout = block ? new (block) nw::lyt::GameLayout() : nullptr;   // cleared, 0x00404C78, then vtable 0x006EE450
    Ring0070B898& ring = layoutRing(0x001674FC);
    const sead::FormatFixedSafeString<128> path("%s.bflyt", name.cstr());   // 0x00689578
    const nw::lyt::ResPtr res = ring.getResourcePtr(kBlyt, path.cstr(), nullptr, 0x00404738);   // slot +0x0C
    AppTextSearcher stack;   // vtable 0x006EF5F8
    if (!layout)
        originalFaults(0x004045E0, "a layout built through null");
    layout->build(res, &ring, nullptr, searcher ? searcher : &stack);   // 0x004045A8
    for (nw::lyt::Pane* pane = layout->rootPane; pane; pane = nextPane(pane)) {
        if (nw::lyt::isDerivedFrom(pane->typeInfo3ds(), kGameTextBoxTypeInfo)) {
            auto* const box = static_cast<nw::lyt::GameTextBox*>(pane);
            box->readUserData();   // 0x0012F1DC
            if (box->tags.m34 && box->textId && box->userInfo[0] != '@') {
                const char* const id = box->textId.text(0, 0x001675EC);
                FoundMessage found;
                if (id[0] && id[0] != '@' && MsgMgr::sInstance &&
                    MsgMgr::sInstance->findMessage(&found, name_, sead::SafeString(id)))   // 0x005826A4
                    box->narrowToFit(found);   // 0x0012F08C
            }
        }
        if (nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x00714C94))   // the picture's
            localizePicture(static_cast<nw::lyt::Picture*>(pane));
    }
}

namespace {

// 0x0040449C: the part of `layout` named `name` (24 characters at most), null when none.
nw::lyt::Parts* findParts(const nw::lyt::Layout* layout, const char* name) {
    if (!layout)   // FIX (A)
        originalFaults(0x004044A0, "a part looked for in no layout");
    for (nw::lyt::ListLink* l = layout->partsPanes.prev; l != &layout->partsPanes; l = l->prev) {
        nw::lyt::Parts* const part = static_cast<nw::lyt::ItemLink<nw::lyt::Parts>*>(l)->owner;
        if (std::strncmp(name, part->name, 0x18) == 0)
            return part;
    }
    return nullptr;
}

}  // namespace

// 0x00168100. FIX (A): with no such part, the original reads its layout through null.
nw::lyt::Parts* LayoutHolder::attach(LayoutHolder* parent_, const sead::SafeString& part) {
    parent = parent_;
    if (!parent)
        originalFaults(0x0016812C, "a part's layout taken from no holder");
    nw::lyt::Parts* const pane = findParts(parent->layout, part.cstr());
    flags &= ~4;
    if (!pane)
        originalFaults(0x00168148, "a part a layout does not have");
    layout = static_cast<nw::lyt::GameLayout*>(pane->layout);   // slot +0x40 makes no other
    if (!layout)
        originalFaults(0x00168154, "a part that holds no layout");
    name.copy(sead::SafeString(layout->name.text(0, 0x0016817C)));
    return pane;
}

// 0x0016773C: the array from 0x0010CEE0 with no heap, at 4, made by 0x00100118 with 0x00168204. FIX (A): with no room,
// the original clears the transforms through null.
void LayoutHolder::allocAnims(int32_t n) {
    if (n > 0) {
        void* const block = sead::allocFromHeap(uint32_t(n) * 0x38, nullptr, 4, sizeof(LayoutAnim) * uint32_t(n));
        LayoutAnim* const made =
            block ? albw_crt::vecCtor<LayoutAnim>(static_cast<LayoutAnim*>(block),
                                                  [](LayoutAnim* a) { new (a) LayoutAnim(); }, uint32_t(n))
                  : nullptr;
        if (made) {
            anims = made;
            animCount = uint32_t(n);
        }
    }
    for (int32_t i = 0; i < n; ++i) {
        LayoutAnim* const a = uint32_t(i) < animCount ? &anims[i] : anims;
        if (!a)
            originalFaults(0x001677BC, "a layout's animations cleared through null");
        a->anim = nullptr;
    }
}

// 0x00166C20. FIX (A): with no animations, no layout or no room for the transform, the original goes through null.
void LayoutHolder::bindAnim(int32_t index, const sead::SafeString& anim, nw::lyt::Group* group) {
    Ring0070B898& ring = layoutRing(0x00166C94);
    const sead::FormatFixedSafeString<128> path("%s_%s.bflan", name.cstr(), anim.cstr());   // 0x00689578
    const nw::lyt::ResPtr res = ring.getResourcePtr(kAnim, path.cstr(), nullptr, 0x003E6604);   // slot +0x0C
    LayoutAnim* const a = uint32_t(index) < animCount ? &anims[index] : anims;
    if (!a)
        originalFaults(0x003FD894, "a layout's animation set through null");
    a->res.set(res);   // 0x003FD888
    if (a->res.shareCount() != 0)   // 0x005689D8
        notPorted(0x00166CF4);   // the shares bound (0x005807BC, 0x00407538, 0x001B6E54)
    a->m2C = 0;
    a->bound = true;
    if (!layout)
        originalFaults(0x00404594, "an animation made for no layout");
    a->anim = nw::lyt::createAnimTransform(layout);   // 0x00404550
    if (!a->anim)
        originalFaults(0x00166FFC, "an animation set up through null");
    a->anim->setResource(a->res.pai1, &ring);   // slot +0x20
    if (group) {
        nw::lyt::bindAnimation(group, a->anim, false);   // 0x003FDD84
    } else {
        for (int32_t i = 0; int32_t(a->res.groupCount()) > i; ++i) {
            const nw::lyt::ResPtr groupName = a->res.groupNames() + 0x1C * i;
            nw::lyt::Group* const g = nw::lyt::findGroupByName(layout->groups, groupName);   // 0x003FDF90
            nw::lyt::bindAnimation(g, a->anim, false);   // 0x003FDD84
        }
    }
    a->frames = float(a->res.pai1.u16(8, 0x00167034));
    a->loop = a->res.pai1.u8(0xA, 0x0016704C) == 1 ? 1 : 0;
    a->lastFrame = 0.0f;
    a->frame = 0.0f;
    a->speed = 1.0f;
    a->turns = 0;
}

LayoutAnim& LayoutHolder::at(int32_t index, uint32_t reader) {
    LayoutAnim* const a = uint32_t(index) < animCount ? &anims[index] : anims;
    if (!a)
        originalFaults(reader, "an animation of a layout that has none");
    return *a;
}

namespace {

// The animation's transform; FIX (A): one never bound has none, and the original goes through null at `reader`.
nw::lyt::AnimTransformBasic& transformOf(LayoutAnim& a, uint32_t reader) {
    if (!a.anim)
        originalFaults(reader, "an animation never bound");
    return *a.anim;
}

}  // namespace

// 0x001672F8. A backward one from 0 has its own frame at the end and its transform's at 0 until its first step.
void LayoutHolder::play(int32_t index, float from, float speed_) {
    LayoutAnim& a = at(index, 0x0016730C);
    if (a.playing && a.frame == from && a.speed == speed_)
        return;
    a.lastFrame = a.frame = !(0.0f <= speed_) && from == 0.0f ? a.frames : from;
    a.speed = speed_;
    a.turns = 0;
    transformOf(a, 0x00167388).frame = from;
    a.started = 1;
    a.playing = 1;
}

// 0x00168260
void LayoutHolder::stop(int32_t index) {
    if (index < 0)
        return;
    LayoutAnim& a = at(index, 0x00168288);
    transformOf(a, 0x0016828C).setEnable(false);   // slot +0x10
    a.playing = 0;
}

// 0x001683EC
void LayoutHolder::stopAll() {
    for (uint32_t i = 0; i < animCount; ++i) {
        transformOf(anims[i], 0x00168410).setEnable(false);   // slot +0x10
        anims[i].playing = 0;
    }
}

// 0x001670E0
bool LayoutHolder::update() {
    flags &= ~5;
    for (uint32_t i = 0; i < animCount; ++i) {
        LayoutAnim& a = anims[i];
        if (!a.playing)
            continue;
        nw::lyt::AnimTransformBasic& t = transformOf(a, 0x0016713C);
        const float now = t.frame;
        const bool moved = a.started || a.sentFrame != now;
        if (moved)
            flags |= 1;
        t.setEnable(moved);   // slot +0x10
        a.started = 0;
        a.sentFrame = now;
    }
    if (!m10) {
        if (flags & 1) {
            if (!layout)
                originalFaults(0x001671D0, "no layout to animate");
            layout->animate();   // slot +0x24
        }
        if (flags & 3)
            flags |= 4;
    }
    if ((flags & 4) && parent && (flags & 8)) {
        for (LayoutHolder* p = parent; p; p = p->parent)   // 0x001681E4 past the first
            p->flags |= 2;
    }
    return flags >> 2 & 1;
}

// 0x001682A8
void LayoutHolder::step() {
    for (uint32_t i = 0; i < animCount; ++i) {
        LayoutAnim& a = anims[i];
        if (!a.playing)
            continue;
        if (!a.loop && (a.speed >= 0.0f ? a.frame == a.frames : a.frame <= 0.0f)) {
            transformOf(a, 0x00168324).setEnable(false);   // slot +0x10
            a.playing = 0;
            continue;
        }
        a.lastFrame = a.frame;
        const float next = a.frame + a.speed;
        a.frame = next;
        if (a.loop) {
            if (next > a.frames) {
                a.frame = next - a.frames;
                ++a.turns;
            } else if (next < 0.0f) {
                a.frame = next + a.frames;
                ++a.turns;
            }
        } else if (next > a.frames) {
            a.frame = a.frames;
        } else {
            a.frame = next > 0.0f ? next : 0.0f;
        }
        transformOf(a, 0x001683D0).frame = a.frame;
    }
}

// 0x002317C0
void LayoutPlay::play(float speed) {
    if (!layout || index < 0)
        return;
    const auto held = [&](float frame) {   // the animation left at `frame`, its speed as it is
        LayoutAnim& a = layout->at(index, 0x00231844);
        a.frame = frame;
        transformOf(a, 0x0023184C).frame = frame;
    };
    switch (mode) {
    case Forward:
        layout->play(index, 0.0f, speed);
        break;
    case AtStart:
        layout->play(index, 0.0f, 0.0f);
        held(0.0f);
        break;
    case Backward:
        layout->play(index, layout->at(index, 0x00231874).frames, -speed);
        break;
    case AtEnd:
        layout->play(index, 0.0f, 0.0f);
        held(layout->at(index, 0x002318B4).frames);
        break;
    case FromFrame:
        if (speed >= 0.0f)
            layout->play(index, 0.0f, speed);
        else
            layout->play(index, layout->at(index, 0x00231908).frames, -speed);
        held(from);
        break;
    default:
        break;
    }
}

// 0x002313DC
void LayoutPlay::holdAtStart() {
    if (!layout || index < 0)
        return;
    layout->play(index, 0.0f, 0.0f);
    LayoutAnim& a = layout->at(index, 0x0023142C);
    a.frame = 0.0f;
    transformOf(a, 0x00231434).frame = 0.0f;
}

// 0x00231524
void LayoutPlay::holdAtEnd() {
    if (!layout || index < 0)
        return;
    layout->play(index, 0.0f, 0.0f);
    LayoutAnim& a = layout->at(index, 0x00231580);
    a.frame = a.frames;
    transformOf(a, 0x0023158C).frame = a.frames;
}

// 0x00231340
void LayoutPlay::finish() {
    if (!layout || index < 0)
        return;
    const bool back = mode == Backward;
    LayoutAnim& a = layout->at(index, back ? 0x002313B0 : 0x00231388);
    const float frame = back ? 0.0f : a.frames;
    a.frame = frame;
    transformOf(a, back ? 0x002313B8 : 0x00231394).frame = frame;
}

// 0x00231448
void LayoutPlay::stop() {
    if (layout && index >= 0)
        layout->stop(index);
}

// 0x00532BA0
bool LayoutPlay::ended() const {
    if (!layout || index < 0)
        return true;
    const LayoutAnim& a = layout->at(index, 0x00532BD0);
    return !a.loop && (a.speed >= 0.0f ? a.frame == a.frames : a.frame <= 0.0f);
}

// 0x00532C78
bool LayoutPlay::playing() const { return layout && index >= 0 && layout->at(index, 0x00532CA8).playing; }

// 0x002316CC
void LayoutPlay::holdAt(float frame) {
    if (!layout || index < 0)
        return;
    layout->play(index, 0.0f, 0.0f);
    LayoutAnim& a = layout->at(index, 0x00231734);
    if (frame < 0.0f)
        frame = 0.0f;
    else if (frame > a.frames)
        frame = a.frames;
    a.frame = frame;
    transformOf(a, 0x00231764).frame = frame;
}

// 0x00231488
void LayoutPlay::setSpeed(float speed) {
    if (layout && index >= 0)
        layout->at(index, 0x002314B8).speed = speed;
}

// 0x0023194C
void LayoutPlay::setFrame(int32_t frame) {
    if (!layout || index < 0)
        return;
    LayoutAnim& a = layout->at(index, 0x00231984);
    a.frame = float(frame);
    transformOf(a, 0x0023198C).frame = float(frame);
}

// 0x00532C2C
int32_t LayoutPlay::frame() const {
    return layout && index >= 0 ? albw_f32_to_s32(layout->at(index, 0x00532C5C).frame) : 0;
}

// 0x00532B54
float LayoutPlay::speed() const { return layout && index >= 0 ? layout->at(index, 0x00532B84).speed : 0.0f; }

// 0x0051E300
bool UiNode::visible() const { return (m18 & 1) || next == kIn || state == kIn || next == kOut || state == kOut; }

// 0x0012C85C. The slots may ask for another state (+0x0E) themselves, which is then entered at once.
void UiNode::step() {
    if (state == kHidden && next == kHidden)
        return;
    before = state;
    bool over = false;
    switch (state) {
    case kIn:
        if (inEnded() && next != kBack)   // slot +0x18
            next = kShown;
        break;
    case kBack:
        over = backEnded();   // slot +0x20
        break;
    case kShown:
        shown();   // slot +0x28
        break;
    case kOut:
        over = outEnded();   // slot +0x30
        break;
    default:
        break;
    }
    if (over) {
        hide();   // slot +0x34
        next = state = kHidden;
        return;
    }
    if (state == next)
        return;
    switch (next) {
    case kIn:
        startIn();   // slot +0x14
        break;
    case kBack:
        startBack();   // slot +0x1C
        break;
    case kShown:
        startShown();   // slot +0x24
        break;
    case kOut:
        startOut();   // slot +0x2C
        break;
    default:
        break;
    }
    state = next;
}

// 0x00232384. FIX (A): with no singleton, the original adds the layout to the list through null.
void UiNode232540::update() {
    if (!visible())
        return;
    bool changed = false;
    if (m1C && !(m18 & 8)) {
        changed = m1C->update();
        m1C->step();
    }
    const bool late = m10 && (m10->m68 & 0x18);   // the layouts stepped just before the drawing
    if (!changed)
        return;
    if (!Object70B800::sInstance)
        originalFaults(0x00232414, "a layout to be placed listed in no singleton");
    sead::PtrArrayImpl& a = Object70B800::sInstance->mF1C[late ? 1 : 0].array;
    if (a.ptrNum < a.ptrNumMax)
        a.ptrs[a.ptrNum++] = m1C;
}

// 0x0023248C
void UiNode232540::draw(UiTextDrawer& drawer, Object70B800Matrices& info) {
    if (!m1C || (m18 & 0x14) || m1C->m10 || !m1C->layout)
        return;
    gUiCommands = drawer.draw(gUiCommands, m1C->layout, info);   // slot +0x24
}

// 0x00232478
void UiNode232540::startIn() { m18 = (m18 & ~4u) | 0x20; }

// 0x0023251C
void UiNode232540::hide() {
    if (m1C)
        m1C->stopAll();
    m18 |= 4;
}

// 0x00232468
void UiNode232540::startShown() { m18 &= ~4u; }

// 0x001B6C04
void UiNode1B6E04::startIn() {
    UiNode232540::startIn();
    in.play(1.0f);
}

namespace {

// Whether the node's own layout is not playing animation `index` (true for one below 0): 0x001B6AFC, 0x001B6D50 and
// 0x001B6CE4 inline.
bool stopped(const UiNode232540& node, int16_t index, uint32_t reader) {
    if (index < 0)
        return true;
    if (!node.m1C)
        originalFaults(reader, "an animation asked of a node with no layout");
    return !node.m1C->at(index, reader + 0x14).playing;
}

}  // namespace

bool UiNode1B6E04::inEnded() { return stopped(*this, in.index, 0x001B6B0C); }      // 0x001B6AFC
bool UiNode1B6E04::backEnded() { return stopped(*this, in.index, 0x001B6D60); }    // 0x001B6D50
bool UiNode1B6E04::outEnded() { return stopped(*this, out.index, 0x001B6CF4); }    // 0x001B6CE4

// 0x00167244
void UiNode1B6E04::startBack() {
    if (!in.layout || in.index < 0)
        return;
    if (!m1C)
        originalFaults(in.playing() ? 0x0016727C : 0x001672BC, "a node with no layout sent back");
    LayoutAnim& a = m1C->at(in.index, in.playing() ? 0x0016729C : 0x001672D8);
    if (in.playing())
        a.speed = -a.speed;
    else
        m1C->play(in.index, a.frames, -a.speed);
}

// 0x001B6D40
void UiNode1B6E04::startOut() { out.play(1.0f); }

// 0x001B6B38
bool UiNode1B6E04::finish() {
    if (next == kOut) {
        if (state != kOut)
            startOut();   // slot +0x2C
        out.finish();
    } else if (next == kBack) {
        if (state != kBack)
            startBack();   // slot +0x1C
        in.finish();
    } else {
        return false;
    }
    hide();   // slot +0x34
    next = kHidden;
    state = kHidden;
    return true;
}

// 0x001B6A48
bool UiNode1B6E04::arrive() {
    if (next != kIn)
        return false;
    if (state != kIn)
        startIn();   // slot +0x14
    in.finish();
    next = kShown;
    startShown();   // slot +0x24
    state = next;
    return true;
}

// 0x001B6C2C
void UiNode1B6E04::bringBack() {
    if (finish() || (state == kHidden && next == kHidden))
        next = kIn;
}

// 0x001B6DE0: the animations stopped twice.
void UiNode1B6E04::hide() {
    UiNode232540::hide();
    if (m1C)
        m1C->stopAll();
}

namespace {

// The node of the list `l` holds (its link is 4 bytes in).
UiNode* childOf(sead::ListNode* l) { return static_cast<UiNodeLink*>(l)->owner; }

}  // namespace

// 0x004B9288: the nodes under it, then itself.
void UiNode4B9A10::update() {
    if (!visible())
        return;
    for (sead::ListNode* l = m48.front(); l != m48.end(); l = l->next)
        childOf(l)->update();   // slot +0x08
    UiNode232540::update();
}

// 0x004B98C8
void UiNode4B9A10::draw(UiTextDrawer& drawer, Object70B800Matrices& info) {
    UiNode232540::draw(drawer, info);
    for (sead::ListNode* l = m48.front(); l != m48.end(); l = l->next)
        if (childOf(l)->m18 & 2)
            childOf(l)->draw(drawer, info);   // slot +0x10
}

namespace {

int byLevel(const sead::ListNode* a, const sead::ListNode* b) {   // 0x002C0028
    const int8_t x = static_cast<const sead::TListNode<UiInput>*>(a)->data->level;
    const int8_t y = static_cast<const sead::TListNode<UiInput>*>(b)->data->level;
    return x > y ? 1 : x < y ? -1 : 0;
}

int byRank(const sead::ListNode* a, const sead::ListNode* b) {   // 0x0060B5D4
    return int(static_cast<const UiNodeLink*>(b)->owner->m0F) - int(static_cast<const UiNodeLink*>(a)->owner->m0F);
}

}  // namespace

// 0x004B9660
void UiNode4B9A10::addInput(UiInput* i) {
    m58.pushBack(&i->link);
    m58.sort(byLevel);
}

// 0x004B96A0
void UiNode4B9A10::removeInput(UiInput* i) {
    if (!i->link.next && !i->link.prev)
        return;
    m58.erase(&i->link);
    m58.sort(byLevel);
}

// 0x004B948C. FIX (A): with no node, the original writes its +0x10 through null.
void UiNode4B9A10::addChild(UiNode* node) {
    if (!node)
        originalFaults(0x004B9498, "a node that was never made put under another");
    node->m10 = this;
    m48.pushBack(&node->link);
    if (UiInput* const i = node->input) {
        if (i->level < 0)
            i->level = int8_t(m58.count);
        addInput(i);
    }
    m48.sort(byRank);
}

// 0x004B9528. FIX (A): with no node, the original writes its +0x10 through null.
void UiNode4B9A10::removeChild(UiNode* node) {
    if (!node)
        originalFaults(0x004B9534, "a node that was never made taken from under another");
    node->m10 = nullptr;
    m48.erase(&node->link);
    if (node->input)
        removeInput(node->input);
    m48.sort(byRank);
}

// 0x002C00D4. FIX (A): with a layout that has no root pane, the original reads it through null.
void UiInput::setUp(UiNode* node_, LayoutHolder* layout) {
    node = node_;
    if (!layout)
        return;
    if (!layout->layout || !layout->layout->rootPane)
        originalFaults(layout->layout ? 0x003FD6F4 : 0x002C00EC, "a node's input object over an empty layout");
    for (nw::lyt::Pane* p = nextPane(layout->layout->rootPane); p; p = nextPane(p)) {
        if (nw::lyt::isDerivedFrom(p->typeInfo3ds(), 0x00714C6C) && !pane) {   // the bounding box's
            pane = p;
            flags |= 0x40;
            return;
        }
    }
}

void UiNode4B9A10::slot48() { notPorted(0x004B9704); }

// 0x004B99AC (0x0012C7F8 is the same code): the visible nodes under it, then itself.
void UiNode4B9A10::step() {
    for (sead::ListNode* l = m48.front(); l != m48.end(); l = l->next)
        if (childOf(l)->visible())
            childOf(l)->step();   // slot +0x0C
    UiNode::step();
}

// 0x004388C4
void HomeButtonNode::startShown() {
    hide();   // slot +0x34
    next = kHidden;
    state = kHidden;
}

// 0x00445754
void LoadIconNode::startIn() {
    UiNode1B6E04::startIn();
    turning.play(1.0f);
}
// 0x00445774
void LoadIconNode::hide() {
    UiNode1B6E04::hide();
    turning.stop();
}

// 0x00487030
void UiNode6F4070::startIn() { held.holdAtEnd(); }

// 0x00489230
void TitleLogoNode::startIn() {
    UiNode1B6E04::startIn();
    stage = 0;
}
// 0x00489174
void TitleLogoNode::shown() {
    switch (stage) {
    case 0:
        if (in.ended())
            stage = 2;
        break;
    case 1:
        in.holdAtEnd();
        stage = 2;
        break;
    case 2:
        flash.play(1.0f);
        sound::SoundSystem::startChecked(sound::SoundSystem::sInstance, sead::SafeString("SE_S_TITLE_LOGO_FLASH"), nullptr);
        stage = 3;
        break;
    default:
        break;
    }
}
// 0x00489248
void TitleLogoNode::hide() {
    UiNode1B6E04::hide();
    m84 = 0;
    stage = 0;
}

// 0x001677CC: the static "Localize" made behind its guard, then the picture's user name compared with it (as
// sead::SafeString's == does: up to 0x40000 characters).
void LayoutHolder::localizePicture(nw::lyt::Picture* picture) {
    if (!(gLocalizeGuard & 1))
        albw_crt::guardAcquire(gLocalizeGuard);   // 0x00100174
    static const char kLocalize[] = "Localize";
    for (uint32_t i = 0; i <= uint32_t(sead::SafeString::kMaximumLength); ++i) {
        if (picture->userInfo[i] != kLocalize[i])
            return;
        if (kLocalize[i] == 0)
            break;
    }
    notPorted(0x001678B8);   // the texture "World/Layout/<language>/<name>00.bflim" loaded and set
}

// 0x005229AC. FIX (A): with no root pane, the original asks it through null.
nw::lyt::Pane* LayoutHolder::findPane(const sead::SafeString& name_) const {
    nw::lyt::Pane* const root = layout->rootPane;
    if (!root)
        originalFaults(0x005229CC, "a pane looked for in a layout with no root pane");
    return root->findPaneByName(name_.cstr(), nullptr, true);   // slot +0x2C
}

// 0x00167E04
void LayoutHolder::setVisible(nw::lyt::Pane* pane, bool visible) {
    if (!pane || ((pane->flags & 1) != 0) == visible)
        return;
    pane->flags = uint8_t((pane->flags & 0xFE) | (visible ? 1 : 0));
    if (visible)
        flags |= 2;
}

LayoutHolder* loadNodeLayout(UiNode232540& node, const sead::SafeString& name, nw::lyt::TextSearcher* searcher) {
    void* const block = sead::allocFromCurrentHeap(LayoutHolder::k3dsSize, sizeof(LayoutHolder));
    LayoutHolder* const holder = block ? new (block) LayoutHolder() : nullptr;   // 0x00168434
    node.m1C = holder;
    if (!holder)
        originalFaults(0x001673E4, "a layout loaded into no holder");
    holder->load(name, searcher);
    return holder;
}

namespace {

// Animation `index` bound to the one group of the holder's layout named `group` (0x003FDF90).
void bindToGroup(LayoutHolder& holder, int32_t index, const char* anim, const char* group) {
    holder.bindAnim(index, sead::SafeString(anim), nw::lyt::findGroupByName(holder.layout->groups, group));
}

void setPlay(LayoutPlay& play, LayoutHolder* holder, int16_t index, LayoutPlay::Mode mode) {
    play.layout = holder;
    play.index = index;
    play.mode = mode;
}

}  // namespace

// 0x00487038
UiNode6F4070::UiNode6F4070(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    loadNodeLayout(*this, kTitle, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(4);
    bindToGroup(*holder, 0, "In", "G_BGBlack_00");
    bindToGroup(*holder, 1, "Out", "G_BGBlack_00");
    bindToGroup(*holder, 2, "In", "G_Copyright_00");
    bindToGroup(*holder, 3, "Out", "G_Copyright_00");
    setPlay(in, holder, 0, LayoutPlay::AtEnd);
    setPlay(held, holder, 1, LayoutPlay::Forward);
    setPlay(m80, holder, 2, LayoutPlay::Forward);
    setPlay(out, holder, 3, LayoutPlay::Forward);
}

// 0x00489264
TitleLogoNode::TitleLogoNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    loadNodeLayout(*this, kTitleLogo, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("InTitle"), nullptr);
    holder->bindAnim(1, sead::SafeString("InTriForce"), nullptr);
    holder->bindAnim(2, sead::SafeString("Out"), nullptr);
    setPlay(in, holder, 0, LayoutPlay::Forward);
    setPlay(flash, holder, 1, LayoutPlay::Forward);
    setPlay(out, holder, 2, LayoutPlay::Forward);
    stage = 0;
    m84 = 0;
    nw::lyt::Pane* const japanese = holder->findPane(sead::SafeString("N_JP_00"));
    if (japanese && (japanese->flags & 1))
        japanese->flags &= 0xFE;
}

// 0x00486EE8
UiNode6F400C::UiNode6F400C(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    loadNodeLayout(*this, kTitleBack, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("In"), nullptr);
    holder->bindAnim(1, sead::SafeString("Out"), nullptr);
    holder->bindAnim(2, sead::SafeString("Wait"), nullptr);
    setPlay(in, holder, 0, LayoutPlay::AtStart);
    setPlay(m74, holder, 0, LayoutPlay::Forward);
    setPlay(m80, holder, 2, LayoutPlay::Forward);
}

// 0x004388EC
HomeButtonNode::HomeButtonNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    loadNodeLayout(*this, kHomeButton, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(1);
    holder->bindAnim(0, sead::SafeString("InOut"), nullptr);
    in.layout = holder;
    in.index = 0;
    in.mode = LayoutPlay::Forward;
    m0F = 0;
}

// 0x0044578C
LoadIconNode::LoadIconNode(uint32_t address3ds) : UiNode4B9A10(3, address3ds) {
    loadNodeLayout(*this, kLoadIcon, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("Loop"), nullptr);
    holder->bindAnim(1, sead::SafeString("In"), nullptr);
    holder->bindAnim(2, sead::SafeString("Out"), nullptr);
    turning.layout = holder;
    turning.index = 0;
    turning.mode = LayoutPlay::Forward;
    in.layout = holder;
    in.index = 1;
    in.mode = LayoutPlay::Forward;
    out.layout = holder;
    out.index = 2;
    out.mode = LayoutPlay::Forward;
    m0F = 0;
}

// 0x0043BDF4
FaderLoadIconNode::FaderLoadIconNode(uint32_t address3ds) : UiNode4B9A10(3, address3ds) {
    loadNodeLayout(*this, kFaderLoadIcon, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(3);
    holder->bindAnim(0, sead::SafeString("Loop"), nullptr);
    holder->bindAnim(1, sead::SafeString("In"), nullptr);
    holder->bindAnim(2, sead::SafeString("Out"), nullptr);
    turning.layout = holder;
    turning.index = 0;
    turning.mode = LayoutPlay::Forward;
    in.layout = holder;
    in.index = 1;
    in.mode = LayoutPlay::Forward;
    out.layout = holder;
    out.index = 2;
    out.mode = LayoutPlay::Forward;
    front = holder->findPane(sead::SafeString("N_Omote_00"));
    back = holder->findPane(sead::SafeString("N_Ura_00"));
    frontBack = holder->findPane(sead::SafeString("N_OmoteUra_00"));
    holder->setVisible(front, false);
    holder->setVisible(back, false);
    holder->setVisible(frontBack, true);
    m0F = 0;
}

// 0x0043BC1C
void FaderLoadIconNode::startIn() {
    UiNode1B6E04::startIn();
    turning.play(1.0f);
}
// 0x0043BDAC: its pictures as they were made.
void FaderLoadIconNode::hide() {
    UiNode1B6E04::hide();
    turning.stop();
    m1C->setVisible(front, false);
    m1C->setVisible(back, false);
    m1C->setVisible(frontBack, true);
}

// 0x00462CB0
WipeNode::WipeNode(uint32_t address3ds) : UiNode4B9A10(3, address3ds) {
    loadNodeLayout(*this, kWipe, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(2);
    holder->bindAnim(0, sead::SafeString("In"), nullptr);
    holder->bindAnim(1, sead::SafeString("Out"), nullptr);
    in.layout = holder;
    in.index = 0;
    in.mode = LayoutPlay::Forward;
    out.layout = holder;
    out.index = 1;
    out.mode = LayoutPlay::Forward;
    m0F = 1;
    nw::lyt::Pane* const pane = holder->findPane(sead::SafeString("P_Wipe_00"));
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x00714C94))   // the picture's
        wipe = static_cast<nw::lyt::Picture*>(pane);
}

namespace {

// The holder of a node about to move one of its animations; FIX (A): with none, the original reads through null.
LayoutHolder& holderOf(const UiNode232540& node, uint32_t reader) {
    if (!node.m1C)
        originalFaults(reader, "an animation of a node with no layout");
    return *node.m1C;
}

// Animation `index` given the speed that plays it in `frames` frames.
void playIn(LayoutHolder& holder, int16_t index, float frames, uint32_t reader) {
    LayoutAnim& a = holder.at(index, reader);
    a.speed = a.frames / frames;
}

}  // namespace

// 0x004626DC
void WipeNode::startIn() {
    UiNode1B6E04::startIn();
    if (inFrames > 0.0f)
        playIn(holderOf(*this, 0x00462704), in.index, inFrames, 0x00462724);
    out.stop();
    onLink = 1;
    frame = 0;
    centerOnLink();
}

// 0x00462590. The circle no longer follows Link in the animation's last 5 frames, and is in the middle from the last but one.
bool WipeNode::inEnded() {
    bool ended = UiNode1B6E04::inEnded();
    if (follow && onLink) {
        const LayoutAnim& a = holderOf(*this, 0x004625C0).at(in.index, 0x004625E8);
        if (a.frame < a.frames - 5.0f)
            centerOnLink();
    }
    const LayoutAnim& a = holderOf(*this, 0x00462610).at(in.index, 0x00462638);
    if (a.frame >= a.frames - 1.0f)
        center();
    if (inFrames >= 0.0f && frame >= albw_f32_to_u32(inFrames)) {
        in.holdAtEnd();
        center();
        ended = true;
    }
    ++frame;
    return ended;
}

// 0x004626B4
void WipeNode::startShown() {
    UiNode232540::startShown();
    in.holdAtEnd();
    center();
    frame = 0;
}

// 0x00462548
void WipeNode::shown() {
    if (shownFrames >= 0.0f && frame >= albw_f32_to_u32(shownFrames))
        leave();
    ++frame;
}

// 0x004628B0
void WipeNode::startOut() {
    UiNode1B6E04::startOut();
    if (outFrames > 0.0f)
        playIn(holderOf(*this, 0x004628D8), out.index, outFrames, 0x004628F8);
    in.stop();
    frame = 0;
}

// 0x00462800. Put on Link once if it was not, after the animation's first frame (its bits compared), and each frame when it
// follows him.
bool WipeNode::outEnded() {
    bool ended = UiNode1B6E04::outEnded();
    if (onLink ? follow != 0
                 : albw_f32_bits_s(holderOf(*this, 0x0046283C).at(out.index, 0x00462850).frame) >= 0x3F800000)
        centerOnLink();
    if (outFrames >= 0.0f && frame >= albw_f32_to_u32(outFrames)) {
        out.holdAtEnd();
        ended = true;
    }
    ++frame;
    return ended;
}

// 0x00462AA0
void WipeNode::bringIn() {
    if ((state == kShown && next == kShown) || next == kIn)
        return;
    state = kHidden;
    next = kIn;
    inFrames = shownFrames = outFrames = -1.0f;
}

// 0x00462A34
void WipeNode::sendOut() {
    if ((state == kHidden && next == kHidden) || next == kOut)
        return;
    state = next = kShown;
    leave();   // 0x0012C718
    inFrames = shownFrames = outFrames = -1.0f;
}

// 0x00462760, its material asked for twice: the first texture transform's move is 0, and its rows are made again.
void WipeNode::center() {
    if (wipe) {
        nw::lyt::Material* const m = wipe->getMaterial(0);   // slot +0x28
        if (!m)   // FIX (A)
            originalFaults(0x00462790, "the wipe's picture has no material");
        std::memset(m->mem + m->cap.texSRTAt(), 0, 8);
        m->m9E &= 0xFB;
    }
    centerX = centerY = depth = 0.0f;
    onLink = 0;
}

// 0x00462924. FIX (A): with no place for Link, no render task or no cameras, the original reads through null.
void WipeNode::centerOnLink() {
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        return;
    float place[3];
    if (byPlace) {
        if (!link->m1C)
            originalFaults(0x00462950, "a wipe put on a Link with no place");
        place[0] = link->m1C->m00;
        place[1] = link->m1C->m04;
        place[2] = link->m1C->m08;
    } else {
        link->jointPosition(place);
    }
    display::CameraSet& cameras = display::RenderSingleton::topCameras();
    if (!sead::TaskRender::sInstance)
        originalFaults(0x00462998, "a wipe put on Link with no render task");
    float seen[3], at[3];
    mtx34_transform_point_copy(seen, cameras.usedCamera().view, place);   // 0x005801EC
    display::projectPoint(at, cameras.usedProjection(), seen);           // 0x0057D2C4
    const auto held = [](float v) { return v < -1.0f ? -1.0f : v > 1.0f ? 1.0f : v; };
    centerX = held(at[0]);
    centerY = held(at[1]);
    depth = at[2];
    onLink = 1;
}

void WipeNode::draw(UiTextDrawer& drawer, Object70B800Matrices& info) {
    if (onLink && wipe) {
        nw::lyt::Material* const m = wipe->getMaterial(0);   // slot +0x28, asked for three times
        if (!m)   // FIX (A)
            originalFaults(0x00462B38, "the wipe's picture has no material");
        float srt[4];   // its first texture's move, turn and width
        std::memcpy(srt, m->mem + m->cap.texSRTAt(), sizeof srt);
        srt[0] = centerX * (srt[3] * -0.25f);
        srt[1] = centerY * (srt[3] * albw_f32_from_bits(0x3E19999A));   // 0.15
        std::memcpy(m->mem + m->cap.texSRTAt(), srt, 8);
        m->m9E &= 0xFB;
    }
    UiNode4B9A10::draw(drawer, info);
}

// 0x004B9958. FIX (A): with no singleton, or no node (there was no room), the original goes through null.
void registerNode(UiNode4B9A10* node, uint32_t order) {
    if (!Object70B800::sInstance)
        originalFaults(0x0012ED08, "a node put in no singleton's list");
    Object70B800::sInstance->addNode(node);   // 0x0012ED04
    if (!node)
        originalFaults(0x004B9974, "a node that was never made given its order");
    node->m68 = order;
}

}  // namespace albw
