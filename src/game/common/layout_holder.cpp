// The game's layout holder and the HOME button's and loading icon's nodes (docs/startup-world.md, "Start-up G-b").
#include "game/common/layout_holder.h"

#include <new>

#include "crt/cxa.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b898.h"
#include "game/sead/heap.h"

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

// What 0x001673D0 passes the build when its caller gives nothing: an object of its stack (vtable 0x006EF5F8) that
// looks each text box's text up in the message files.
struct MessageSearcher : nw::lyt::TextSearcher {
    void searchText(nw::lyt::TextSearchResult*, const char*, nw::lyt::Layout*, nw::lyt::TextBox*,
                    nw::lyt::Layout*) override {
        notPorted(0x00167E48);
    }
};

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
    MessageSearcher stack;
    if (!layout)
        originalFaults(0x004045E0, "a layout built through null");
    layout->build(res, &ring, nullptr, searcher ? searcher : &stack);   // 0x004045A8
    for (nw::lyt::Pane* pane = layout->rootPane; pane; pane = nextPane(pane)) {
        if (nw::lyt::isDerivedFrom(pane->typeInfo3ds(), kGameTextBoxTypeInfo)) {
            notPorted(0x00167588);   // the text box's message set (0x0012F1DC, 0x005826A4, 0x0012F08C)
        }
        if (nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x00714C94))   // the picture's
            localizePicture(static_cast<nw::lyt::Picture*>(pane));
    }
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
    a->m18 = 0.0f;
    a->m14 = 0.0f;
    a->m1C = 1.0f;
    a->m24 = 0;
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
        m70 |= 2;
}

LayoutHolder* loadNodeLayout(UiNode4B9A10& node, const sead::SafeString& name, nw::lyt::TextSearcher* searcher) {
    void* const block = sead::allocFromCurrentHeap(LayoutHolder::k3dsSize, sizeof(LayoutHolder));
    LayoutHolder* const holder = block ? new (block) LayoutHolder() : nullptr;   // 0x00168434
    node.m1C = holder;
    if (!holder)
        originalFaults(0x001673E4, "a layout loaded into no holder");
    holder->load(name, searcher);
    return holder;
}

// 0x004388EC
HomeButtonNode::HomeButtonNode(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    loadNodeLayout(*this, kHomeButton, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(1);
    holder->bindAnim(0, sead::SafeString("InOut"), nullptr);
    m28 = holder;
    m22 = 0;
    m20 = 0;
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
    m7C = holder;
    m76 = 0;
    m74 = 0;
    m28 = holder;
    m22 = 1;
    m20 = 0;
    m34 = holder;
    m2E = 2;
    m2C = 0;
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
    m7C = holder;
    m76 = 0;
    m74 = 0;
    m28 = holder;
    m22 = 1;
    m20 = 0;
    m34 = holder;
    m2E = 2;
    m2C = 0;
    front = holder->findPane(sead::SafeString("N_Omote_00"));
    back = holder->findPane(sead::SafeString("N_Ura_00"));
    frontBack = holder->findPane(sead::SafeString("N_OmoteUra_00"));
    holder->setVisible(front, false);
    holder->setVisible(back, false);
    holder->setVisible(frontBack, true);
    m0F = 0;
}

// 0x00462CB0
WipeNode::WipeNode(uint32_t address3ds) : UiNode4B9A10(3, address3ds) {
    loadNodeLayout(*this, kWipe, nullptr);   // slot +0x38
    LayoutHolder* const holder = m1C;
    holder->allocAnims(2);
    holder->bindAnim(0, sead::SafeString("In"), nullptr);
    holder->bindAnim(1, sead::SafeString("Out"), nullptr);
    m28 = holder;
    m22 = 0;
    m20 = 0;
    m34 = holder;
    m2E = 1;
    m2C = 0;
    m0F = 1;
    nw::lyt::Pane* const pane = holder->findPane(sead::SafeString("P_Wipe_00"));
    if (pane && nw::lyt::isDerivedFrom(pane->typeInfo3ds(), 0x00714C94))   // the picture's
        wipe = static_cast<nw::lyt::Picture*>(pane);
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
