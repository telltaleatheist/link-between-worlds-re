// sead's method tree, decompiled by hand (method_tree.h).
#include "game/sead/method_tree.h"

#include "game/common/not_ported.h"

#include <new>

#include "game/sead/heap.h"

namespace sead {

namespace {

// 0x0057EA74: the lock set over a node, its children and, through them, every node below and beside them.
void setCriticalSectionRecursively(MethodTreeNode* node, CriticalSection* cs) {
    for (;;) {
        node->cs = cs;
        TreeNode* child = node->treeNode.child;
        if (child && static_cast<TTreeNode<MethodTreeNode*>*>(child)->data)
            setCriticalSectionRecursively(static_cast<TTreeNode<MethodTreeNode*>*>(child)->data, cs);
        TreeNode* next = node->treeNode.next;
        if (!next || !static_cast<TTreeNode<MethodTreeNode*>*>(next)->data)
            return;
        node = static_cast<TTreeNode<MethodTreeNode*>*>(next)->data;
    }
}

MethodTreeNode* dataOf(TreeNode* n) { return n ? static_cast<TTreeNode<MethodTreeNode*>*>(n)->data : nullptr; }

}  // namespace

// 0x0049FCA8: the links of every node below `node`, not its own.
static void clearLinksBelow(TreeNode* node) {
    for (TreeNode* c = node->child; c;) {
        TreeNode* next = c->next;
        clearLinksBelow(c);
        c->prev = c->next = c->child = c->parent = nullptr;
        c = next;
    }
}

// 0x0049FCE8
void TreeNode::clearChildren() {
    detachSubTree();
    for (TreeNode* c = child; c;) {
        TreeNode* next = c->next;
        clearLinksBelow(c);
        c->prev = c->next = c->child = c->parent = nullptr;
        c = next;
    }
    prev = next = child = parent = nullptr;
}

// 0x0049FB60
void TreeNode::detachSubTree() {
    if (prev) {
        prev->next = next;
        if (next) {
            next->prev = prev;
            next = nullptr;
        }
        prev = nullptr;
        parent = nullptr;
        return;
    }
    if (parent) {   // the first child: its parent's first child becomes the next
        parent->child = next;
        parent = nullptr;
    }
    if (next) {
        next->prev = prev;
        next = nullptr;
    }
}

// 0x0049FBC4. The original detaches `node` a second time before walking the children, which changes nothing.
void TreeNode::pushBackChild(TreeNode* node) {
    node->detachSubTree();
    if (!child) {
        child = node;
        node->parent = this;
        return;
    }
    TreeNode* last = child;
    while (last->next)
        last = last->next;
    last->next = node;
    node->prev = last;
    node->parent = last->parent;
}

// 0x0049FC24
void TreeNode::pushFrontChild(TreeNode* node) {
    node->detachSubTree();
    if (child) {
        node->next = child;
        child->prev = node;
    }
    child = node;
    node->parent = this;
}

// 0x0049FC64
void TreeNode::pushBackSibling(TreeNode* node) {
    node->detachSubTree();
    TreeNode* last = this;
    while (last->next)
        last = last->next;
    last->next = node;
    node->prev = last;
    node->parent = last->parent;
}

// 0x001096AC
MethodTreeNode::MethodTreeNode(CriticalSection* cs_, uint32_t address3ds) : IDisposer(address3ds), cs(cs_) {
    treeNode.data = this;
}

// 0x00490CA8: 0x00490C38, then the disposer's.
MethodTreeNode::~MethodTreeNode() { detachAll(); }

// 0x00490C38
void MethodTreeNode::detachAll() {
    CriticalSection* held = cs;
    cs = nullptr;
    if (MethodTreeNode* below = dataOf(treeNode.child))
        setCriticalSectionRecursively(below, nullptr);
    if (MethodTreeNode* beside = dataOf(treeNode.next))
        setCriticalSectionRecursively(beside, nullptr);
    cs = held;
    if (held)
        held->lock();
    treeNode.clearChildren();
    if (cs)
        cs->unlock();
    cs = nullptr;
}

void MethodTreeNode::lock() {
    if (cs)
        cs->lock();
}

void MethodTreeNode::unlock() {
    if (cs)
        cs->unlock();
}

namespace {

// What 0x00490A18 and 0x00490AB8 share: `node` out of its tree, with the lock `cs` over it and its subtree.
void takeNode(MethodTreeNode* node, CriticalSection* cs) {
    node->treeNode.detachSubTree();
    node->cs = cs;
    if (MethodTreeNode* first = dataOf(node->treeNode.child)) {
        first->cs = cs;
        if (MethodTreeNode* below = dataOf(first->treeNode.child))
            setCriticalSectionRecursively(below, cs);
        if (MethodTreeNode* beside = dataOf(first->treeNode.next))
            setCriticalSectionRecursively(beside, cs);
    }
}

}  // namespace

// 0x00490A18. The lock is read again for the unlock: the one this node holds by then.
void MethodTreeNode::attachChild(MethodTreeNode* node) {
    if (cs)
        cs->lock();
    takeNode(node, cs);
    treeNode.pushBackChild(&node->treeNode);
    if (cs)
        cs->unlock();
}

// 0x00490AB8
void MethodTreeNode::attachChildFirst(MethodTreeNode* node) {
    if (cs)
        cs->lock();
    takeNode(node, cs);
    treeNode.pushFrontChild(&node->treeNode);
    if (cs)
        cs->unlock();
}

// 0x00499EF4: a node put in the tree for its kind (a jump table of 11).
void MethodTreeMgr49A188::attachMethod(int32_t kind, MethodTreeNode* node) {
    switch (static_cast<uint32_t>(kind)) {
    case 0: sysCalc.attachChild(node); return;   // 0x00499F2C
    case 1: appCalc.attachChild(node); return;   // 0x00499F38
    // 2 to 4 at the front of the screen's SysDraw, AppDraw or AppDrawFinal that +0x390 or +0x391 names, 0 the top and 1
    // the bottom, any other none (0x00499F8C, 0x00499FB8, 0x00499FE4)
    case 2:
        if (m390 <= 1)
            (m390 == 0 ? topSysDraw : btmSysDraw).attachChildFirst(node);
        return;
    case 3:
        if (m391 <= 1)
            (m391 == 0 ? topAppDraw : btmAppDraw).attachChildFirst(node);
        return;
    case 4:
        if (m391 <= 1)
            (m391 == 0 ? topAppDrawFinal : btmAppDrawFinal).attachChildFirst(node);
        return;
    case 5: topSysDraw.attachChild(node); return;        // 0x00499F44
    case 6: topAppDraw.attachChild(node); return;        // 0x00499F50
    case 7: topAppDrawFinal.attachChild(node); return;   // 0x00499F5C
    case 8: btmSysDraw.attachChild(node); return;        // 0x00499F68
    case 9: btmAppDraw.attachChild(node); return;        // 0x00499F74
    case 10: btmAppDrawFinal.attachChild(node); return;  // 0x00499F80
    default: return;                                     // 0x00499EFC: none
    }
}

// 0x00499E80, which runs on into 0x00499EF4: kinds 0xB to 0x10 are the right screen's (0xB to 0xD as 5 to 7, 0xE to
// 0x10 its own three draw nodes), not ported; any other is the base's.
void MethodTreeMgr49546C::attachMethod(int32_t kind, MethodTreeNode* node) {
    switch (static_cast<uint32_t>(kind)) {
    case 0xB: kind = 5; break;   // 0x00499EA8
    case 0xC: kind = 6; break;
    case 0xD: kind = 7; break;
    case 0xE: rightSysDraw.attachChild(node); return;        // 0x00499EC0
    case 0xF: rightAppDraw.attachChild(node); return;        // 0x00499ECC
    case 0x10: rightAppDrawFinal.attachChild(node); return;  // 0x00499EDC
    default: break;
    }
    MethodTreeMgr49A188::attachMethod(kind, node);   // 0x00499EF4, run on into
}

void MethodTreeNode::setPauseFlag(uint32_t flag) {
    lock();
    if (pauseEventDelegate)
        pauseEventDelegate->invoke(this, flag);
    pauseFlag = flag;
    unlock();
}

// 0x00490B60
void MethodTreeNode::call() {
    lock();
    callRec();
    unlock();
}

// 0x00490BD8. With no method the 3DS's node holds the empty delegate (0x006F7830), whose call (0x0068AF80) does nothing
// without an object.
void MethodTreeNode::callRec() {
    if (!(pauseFlag & 1) && method)
        method->invoke();
    TreeNode* child = treeNode.child;
    if (!child || (pauseFlag & 2))
        return;
    do {
        MethodTreeNode* node = static_cast<TTreeNode<MethodTreeNode*>*>(child)->data;
        node->callRec();
        child = static_cast<TTreeNode<MethodTreeNode*>*>(child)->data->treeNode.next;
    } while (child);
}

// 0x0049A02C
void MethodTreeMgr49A188::pauseAll(bool pause) {
    for (MethodTreeNode* n : {&rootCalc, &topRootDraw, &btmRootDraw})
        n->setPauseFlag(pause ? 3 : 0);
}

// 0x004953F8
void MethodTreeMgr49546C::pauseAll(bool pause) {
    MethodTreeMgr49A188::pauseAll(pause);
    rightRootDraw.setPauseFlag(pause ? 3 : 0);
}

// 0x0048E8AC: the lock joins the heap holding the manager (0x0010B830).
MethodTreeMgr::MethodTreeMgr(uint32_t address3ds) : cs(address3ds + 0x04) {}

// 0x0049A188
MethodTreeMgr49A188::MethodTreeMgr49A188(uint32_t address3ds)
    : MethodTreeMgr(address3ds),
      rootCalc(&cs, address3ds + 0x020),
      sysCalc(&cs, address3ds + 0x070),
      appCalc(&cs, address3ds + 0x0C0),
      topRootDraw(&cs, address3ds + 0x110),
      topSysDraw(&cs, address3ds + 0x160),
      topAppDraw(&cs, address3ds + 0x1B0),
      topAppDrawFinal(&cs, address3ds + 0x200),
      btmRootDraw(&cs, address3ds + 0x250),
      btmSysDraw(&cs, address3ds + 0x2A0),
      btmAppDraw(&cs, address3ds + 0x2F0),
      btmAppDrawFinal(&cs, address3ds + 0x340) {
    rootCalc.name = "sead::RootCalc";
    sysCalc.name = "sead::SysCalc";
    appCalc.name = "sead::AppCalc";
    topRootDraw.name = "sead::TopRootDraw";
    topSysDraw.name = "sead::TopSysDraw";
    topAppDraw.name = "sead::TopAppDraw";
    topAppDrawFinal.name = "sead::TopAppDrawFinal";
    btmRootDraw.name = "sead::BtmRootDraw";
    btmSysDraw.name = "sead::BtmSysDraw";
    btmAppDraw.name = "sead::BtmAppDraw";
    btmAppDrawFinal.name = "sead::BtmAppDrawFinal";

    rootCalc.attachChild(&sysCalc);
    rootCalc.attachChild(&appCalc);
    topRootDraw.attachChild(&topAppDraw);
    topRootDraw.attachChild(&topAppDrawFinal);
    topRootDraw.attachChild(&topSysDraw);
    btmRootDraw.attachChild(&btmAppDraw);
    btmRootDraw.attachChild(&btmAppDrawFinal);
    btmRootDraw.attachChild(&btmSysDraw);

    for (MethodTreeNode* n : {&sysCalc, &appCalc, &topSysDraw, &topAppDraw, &topAppDrawFinal, &btmSysDraw, &btmAppDraw,
                              &btmAppDrawFinal})
        n->setPauseFlag(0);
    for (MethodTreeNode* n : {&rootCalc, &topRootDraw, &btmRootDraw})
        n->setPauseFlag(3);
}

// 0x0049546C
MethodTreeMgr49546C::MethodTreeMgr49546C(uint32_t address3ds)
    : MethodTreeMgr49A188(address3ds),
      rightRootDraw(&cs, address3ds + 0x394),
      rightSysDraw(&cs, address3ds + 0x3E4),
      rightAppDraw(&cs, address3ds + 0x434),
      rightAppDrawFinal(&cs, address3ds + 0x484) {
    rightRootDraw.name = "sead::RightRootDraw";
    rightSysDraw.name = "sead::RightSysDraw";
    rightAppDraw.name = "sead::RightAppDraw";
    rightAppDrawFinal.name = "sead::RightAppDrawFinal";

    rightRootDraw.attachChild(&rightAppDraw);
    rightRootDraw.attachChild(&rightAppDrawFinal);
    rightRootDraw.attachChild(&rightSysDraw);

    for (MethodTreeNode* n : {&rightSysDraw, &rightAppDraw, &rightAppDrawFinal})
        n->setPauseFlag(0);
    rightRootDraw.setPauseFlag(3);
}

// 0x0049AE90
MethodTreeMgr49546C* MethodTreeMgr49546C::create(Heap* heap) {
    void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(MethodTreeMgr49546C));
    if (!block)
        return nullptr;
    return new (block) MethodTreeMgr49546C(Heap::address3ds(block));
}

}  // namespace sead
