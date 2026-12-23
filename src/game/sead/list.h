// sead's intrusive doubly linked list: each element holds its node, and a list runs in a circle through its own
// startEnd node. The original's OffsetList finds an element from its node by an offset kept in the list; here the
// element's class derives from ListNode, so the node is the element (docs/native-objects.md, "Pointers").
#ifndef ALBW_GAME_SEAD_LIST_H
#define ALBW_GAME_SEAD_LIST_H

#include <cstdint>

namespace sead {

class ListNode {
public:
    ListNode* prev = nullptr;   // +0x00
    ListNode* next = nullptr;   // +0x04

    void insertFront_(ListNode* node);   // 0x0010F1DC: `node` goes just before this one
    void insertBack_(ListNode* node);    // 0x0049F6DC: `node` goes just after this one
    void erase_();                       // 0x0010F1F8
};

// A node that knows the element holding it. The original's OffsetList finds the element from its node by an offset
// the list keeps (+0x0C): 8 for a heap's disposers, 0x38 for its children.
template <class T>
class TListNode : public ListNode {
public:
    explicit TListNode(T* data_) : data(data_) {}
    T* data;
};

class ListImpl;

// sead::TListNode as sead's TList keeps it, with the list holding it (+0x0C): a node put in a list first leaves the
// list it was in (inlined at each push, as in 0x0010D3F0 and 0x0010D638).
template <class T>
class TListMember : public TListNode<T> {
public:
    explicit TListMember(T* data_) : TListNode<T>(data_) {}
    ListImpl* list = nullptr;
};

class ListImpl {
public:
    ListImpl();
    ListImpl(const ListImpl&) = delete;
    ListImpl& operator=(const ListImpl&) = delete;

    ListNode* front() const { return startEnd.next; }
    ListNode* back() const { return startEnd.prev; }
    const ListNode* end() const { return &startEnd; }
    int32_t size() const { return count; }

    void pushBack(ListNode* node) {   // inlined everywhere
        startEnd.insertFront_(node);
        ++count;
    }
    void pushFront(ListNode* node) {
        startEnd.insertBack_(node);
        ++count;
    }
    void erase(ListNode* node) {      // inlined everywhere
        node->erase_();
        --count;
    }
    // 0x0058080C: the node's place counted from the front, or -1 when it is not in the list.
    int32_t indexOf(const ListNode* node) const {
        int32_t i = 0;
        for (const ListNode* n = startEnd.next; n != &startEnd; n = n->next, ++i)
            if (n == node)
                return i;
        return -1;
    }
    // 0x0049F688: the first node taken off, or null when the list is empty.
    ListNode* popFront() {
        if (count <= 0)
            return nullptr;
        ListNode* node = startEnd.next;
        node->erase_();
        --count;
        return node;
    }
    // 0x0049F634: the last node taken off, or null when the list is empty.
    ListNode* popBack() {
        if (count <= 0)
            return nullptr;
        ListNode* node = startEnd.prev;
        node->erase_();
        --count;
        return node;
    }
    // TList::pushBack: the node leaves the list it was in (if any) and goes at the end of this one.
    template <class T>
    void pushBackMember(TListMember<T>* node) {
        if (ListImpl* old = node->list) {
            node->list = nullptr;
            old->erase(node);
        }
        node->list = this;
        pushBack(node);
    }
    // TList::pushFront: the same, at the start of this one.
    template <class T>
    void pushFrontMember(TListMember<T>* node) {
        if (ListImpl* old = node->list) {
            node->list = nullptr;
            old->erase(node);
        }
        node->list = this;
        pushFront(node);
    }
    void clear();                     // 0x0049F5FC: unlinks every node
    // 0x0049F434: an insertion sort; `compare(a, b) > 0` puts b before a.
    void sort(int (*compare)(const ListNode* a, const ListNode* b));

    ListNode startEnd;   // +0x00
    int32_t count;       // +0x08
};

}  // namespace sead

#endif
