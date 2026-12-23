#include "game/sead/list.h"

namespace sead {

// 0x0010F1DC sead::ListNode::insertFront_
void ListNode::insertFront_(ListNode* node) {
    ListNode* before = prev;
    prev = node;
    node->next = this;
    node->prev = before;
    if (before)
        before->next = node;
}

// 0x0049F6DC sead::ListNode::insertBack_
void ListNode::insertBack_(ListNode* node) {
    ListNode* after = next;
    next = node;
    node->next = after;
    node->prev = this;
    if (after)
        after->prev = node;
}

// 0x0010F1F8 sead::ListNode::erase_
void ListNode::erase_() {
    if (prev)
        prev->next = next;
    if (next)
        next->prev = prev;
    prev = nullptr;
    next = nullptr;
}

ListImpl::ListImpl() : count(0) {
    startEnd.prev = &startEnd;
    startEnd.next = &startEnd;
}

// 0x0049F5FC sead::ListImpl::clear
void ListImpl::clear() {
    ListNode* node = startEnd.next;
    while (node != &startEnd) {
        ListNode* following = node->next;
        node->next = nullptr;
        node->prev = nullptr;
        node = following;
    }
    startEnd.next = &startEnd;
    count = 0;
    startEnd.prev = &startEnd;
}

// 0x0049F434 sead::ListImpl::sort: from the second node on, each node moves back past every node that sorts after it.
void ListImpl::sort(int (*compare)(const ListNode* a, const ListNode* b)) {
    if (count <= 1)
        return;
    ListNode* node = startEnd.next->next;
    while (node != &startEnd) {
        ListNode* before = node->prev;
        ListNode* following = node->next;
        if (compare(before, node) > 0) {
            before = before->prev;
            while (before != &startEnd && compare(before, node) > 0)
                before = before->prev;
            node->erase_();
            before->insertBack_(node);
        }
        node = following;
    }
}

}  // namespace sead
