// sead's method tree as the framework's run makes it (0x004A12E0, slot +0x30): one node per calc and draw pass of each
// screen, linked into trees whose nodes share the manager's lock (docs/native-objects.md, "The framework's run"). The
// binary has no type names: TreeNode, MethodTreeNode and MethodTreeMgr are sead's names (name from sead's public
// decomp; not in this binary), matched by layout; the two managers above sead's carry their constructors' addresses.
#ifndef ALBW_GAME_SEAD_METHOD_TREE_H
#define ALBW_GAME_SEAD_METHOD_TREE_H

#include <cstdint>

#include "game/sead/critical_section.h"
#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"

namespace sead {

class Heap;

// A node of a tree: 0x10 bytes of links on the 3DS.
class TreeNode {
public:
    TreeNode() = default;   // 0x0010BA60: every link null
    TreeNode(const TreeNode&) = delete;
    TreeNode& operator=(const TreeNode&) = delete;

    // 0x0049FB60: out of its parent's children and its siblings, keeping its own children (detachSubTree in sead).
    void detachSubTree();
    // 0x0049FBC4: `node` detached, then the last of this node's children.
    void pushBackChild(TreeNode* node);
    // 0x0049FC24: `node` detached, then the first of this node's children.
    void pushFrontChild(TreeNode* node);
    // 0x0049FC64: `node` detached, then put after the last of the siblings from this node on.
    void pushBackSibling(TreeNode* node);
    // 0x0049FCE8: detached, then every node below it has its links cleared (0x0049FCA8, recursively), and its own.
    void clearChildren();

    TreeNode* parent = nullptr;   // +0x00
    TreeNode* child = nullptr;    // +0x04: the first child
    TreeNode* next = nullptr;     // +0x08: the next sibling
    TreeNode* prev = nullptr;     // +0x0C: the previous sibling
};

template <class T>
class TTreeNode : public TreeNode {
public:
    T data{};   // +0x10
};

class MethodTreeNode;

// What a node calls when its pause flag changes (slot 0 of the object at +0x48). Nothing in the start-up sets one.
class PauseEventDelegate {
public:
    virtual void invoke(MethodTreeNode* node, uint32_t flag) = 0;

protected:
    ~PauseEventDelegate() = default;
};

// sead::MethodTreeNode (vtable 0x006F5930, 0x50 bytes): one pass, with the method it calls and the lock it shares with
// the rest of its tree.
class MethodTreeNode : public IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x50;

    // 0x001096AC: no name, no method, no pause flag; it joins the heap holding it.
    MethodTreeNode(CriticalSection* cs_, uint32_t address3ds);
    // 0x00490CA8 (0x00490C38, then the disposer's): the lock of the child and of the next node is cleared, the children
    // are cut loose under the node's own lock, and the node holds none.
    ~MethodTreeNode() override;
    // 0x00490C38: out of its tree, every node below it cut loose with its links cleared, under the lock it held; it
    // holds none after.
    void detachAll();

    // 0x00490A18: `node` leaves its tree and becomes this node's last child, with this node's lock over its subtree.
    void attachChild(MethodTreeNode* node);
    // 0x00490AB8: the same, as this node's first child.
    void attachChildFirst(MethodTreeNode* node);
    // Inlined in the managers' constructors: under the lock, the delegate told, then the flag set.
    void setPauseFlag(uint32_t flag);
    void lock();     // 0x0010961C: the shared lock, when there is one
    void unlock();   // 0x00109698
    // 0x00490B60: under the shared lock, callRec.
    void call();
    // 0x00490BD8: the node's method unless its pause flag has bit 0, then, unless it has bit 1, each child's callRec in
    // order (the next one read from the child after its call).
    void callRec();

    TTreeNode<MethodTreeNode*> treeNode;   // +0x10: its data (+0x20) is the node itself
    SafeString name;                       // +0x24
    // +0x2C..+0x3B: the method, a delegate the owner holds (empty from 0x001096AC: null here, 0x006F7830 on the 3DS).
    IDelegate* method = nullptr;
    CriticalSection* cs;                   // +0x3C
    // +0x40: sead's priority. 0x001096AC leaves it as the heap's memory was; nothing in the start-up reads it.
    uint32_t priority = 0;
    uint32_t pauseFlag = 0;                         // +0x44
    PauseEventDelegate* pauseEventDelegate = nullptr;   // +0x48
    void* userId = nullptr;                         // +0x4C
};

// sead::MethodTreeMgr (vtable 0x006F562C): the lock every node of its trees shares, its 0x1C bytes from +0x04.
class MethodTreeMgr {
public:
    explicit MethodTreeMgr(uint32_t address3ds);   // 0x0048E8AC
    virtual ~MethodTreeMgr() = default;
    // Slot +0x10: `node` put in the tree that `kind` names (sead's attachMethod).
    virtual void attachMethod(int32_t kind, MethodTreeNode* node) = 0;
    // Slot +0x18: the roots paused or not (0x006F562C's slot is the pure-virtual call at 0x00100ABA).
    virtual void pauseAll(bool pause) = 0;
    MethodTreeMgr(const MethodTreeMgr&) = delete;
    MethodTreeMgr& operator=(const MethodTreeMgr&) = delete;

    CriticalSection cs;   // +0x04
};

// The manager of both screens' passes (vtable 0x006F71BC): a calc tree and a draw tree per screen, each root paused.
class MethodTreeMgr49A188 : public MethodTreeMgr {
public:
    explicit MethodTreeMgr49A188(uint32_t address3ds);   // 0x0049A188

    // Slot +0x18 (0x0049A02C): the pause flag of RootCalc, TopRootDraw and BtmRootDraw set to 3 when `pause`, else 0.
    void pauseAll(bool pause) override;
    // Slot +0x10 (0x00499EF4): kinds 0 and 1 under SysCalc and AppCalc; 5 to 10 under the top screen's and the bottom's
    // SysDraw, AppDraw and AppDrawFinal; 2 to 4 first under the SysDraw, AppDraw or AppDrawFinal of the screen that
    // +0x390 (2) or +0x391 (3, 4) names (0 the top, 1 the bottom, else none); any other kind nowhere.
    void attachMethod(int32_t kind, MethodTreeNode* node) override;

    MethodTreeNode rootCalc;          // +0x020 "sead::RootCalc"
    MethodTreeNode sysCalc;           // +0x070 "sead::SysCalc", under RootCalc
    MethodTreeNode appCalc;           // +0x0C0 "sead::AppCalc", under RootCalc
    MethodTreeNode topRootDraw;       // +0x110 "sead::TopRootDraw"
    MethodTreeNode topSysDraw;        // +0x160 "sead::TopSysDraw", under TopRootDraw (third)
    MethodTreeNode topAppDraw;        // +0x1B0 "sead::TopAppDraw", under TopRootDraw (first)
    MethodTreeNode topAppDrawFinal;   // +0x200 "sead::TopAppDrawFinal", under TopRootDraw (second)
    MethodTreeNode btmRootDraw;       // +0x250 "sead::BtmRootDraw"
    MethodTreeNode btmSysDraw;        // +0x2A0 "sead::BtmSysDraw", under BtmRootDraw (third)
    MethodTreeNode btmAppDraw;        // +0x2F0 "sead::BtmAppDraw", under BtmRootDraw (first)
    MethodTreeNode btmAppDrawFinal;   // +0x340 "sead::BtmAppDrawFinal", under BtmRootDraw (second)
    uint8_t m390 = 1;                 // +0x390
    uint8_t m391 = 0;                 // +0x391
};

// The game's manager (vtable 0x006F6A34, 0x4D4 bytes): a third draw tree, for the top screen's right eye.
class MethodTreeMgr49546C : public MethodTreeMgr49A188 {
public:
    static constexpr uint32_t k3dsSize = 0x4D4;

    // 0x0049AE90, the framework's slot +0x30: made in `heap` aligned to 4; null when there is no room.
    static MethodTreeMgr49546C* create(Heap* heap);

    explicit MethodTreeMgr49546C(uint32_t address3ds);   // 0x0049546C

    // Slot +0x18 (0x004953F8): the base's, then RightRootDraw's flag the same way.
    void pauseAll(bool pause) override;
    // Slot +0x10 (0x00499E80): kinds 0xB to 0xD as the base's 5 to 7, 0xE to 0x10 under the right eye's SysDraw,
    // AppDraw and AppDrawFinal; the others as the base's.
    void attachMethod(int32_t kind, MethodTreeNode* node) override;

    MethodTreeNode rightRootDraw;       // +0x394 "sead::RightRootDraw"
    MethodTreeNode rightSysDraw;        // +0x3E4 "sead::RightSysDraw", under RightRootDraw (third)
    MethodTreeNode rightAppDraw;        // +0x434 "sead::RightAppDraw", under RightRootDraw (first)
    MethodTreeNode rightAppDrawFinal;   // +0x484 "sead::RightAppDrawFinal", under RightRootDraw (second)
};

}  // namespace sead

#endif
