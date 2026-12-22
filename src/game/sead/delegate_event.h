// sead's DelegateEvent for one argument (vtable 0x006F550C, 0x10 bytes) and the slot that listens to one (vtable
// 0x006F54FC, 0x3C bytes): a task's request tells its slots of the task it made. The binary has no type names:
// DelegateEvent and Slot are sead's names (not in this binary), matched by layout.
#ifndef ALBW_GAME_SEAD_DELEGATE_EVENT_H
#define ALBW_GAME_SEAD_DELEGATE_EVENT_H

#include <cstdint>

#include "game/sead/delegate.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"

namespace sead {

template <class A1>
class DelegateEvent {
public:
    class Slot : public IDisposer {
    public:
        static constexpr uint32_t k3dsSize = 0x3C;
        // It joins the heap holding it.
        Slot(uint32_t address3ds, IDelegate1<A1>* handler_) : IDisposer(address3ds), node(this), handler(handler_) {}
        // 0x00688A00
        ~Slot() override { release(); }

        // Out of the event it listens to, when it is connected (inlined).
        void release() {
            if (!connected)
                return;
            if (ListImpl* list = node.list) {
                node.list = nullptr;
                list->erase(&node);
            }
            connected = false;
        }

        TListMember<Slot> node;      // +0x10: its place in the event (data +0x18, list +0x1C)
        IDelegate1<A1>* handler;     // +0x20: what is called, or none; the slot's own delegate, at +0x24
        bool connected = false;      // +0x38
    };

    // The slot out of the event it is in, then the last of this one's (inlined in 0x0049DC40 and 0x0049D4A8).
    void connect(Slot* slot) {
        slot->release();
        slots.pushBackMember(&slot->node);
        slot->connected = true;
    }
    // Every slot's handler called, the next slot read before each call.
    void fire(A1 a1) {
        for (ListNode* n = slots.front(); n != slots.end();) {
            Slot* slot = static_cast<TListMember<Slot>*>(n)->data;
            n = n->next;
            if (slot->handler)
                slot->handler->invoke(a1);
        }
    }
    // Every slot let go.
    void disconnectAll() {
        for (ListNode* n = slots.front(); n != slots.end();) {
            Slot* slot = static_cast<TListMember<Slot>*>(n)->data;
            n = n->next;
            slot->release();
        }
    }

    ListImpl slots;   // +0x04
};

class TaskBase;
using TaskEvent = DelegateEvent<TaskBase*>;

// A slot with its delegate inside, for a member function of T.
template <class T>
class TaskSlot : public TaskEvent::Slot {
public:
    TaskSlot(uint32_t address3ds, T* object, typename Delegate1<T, TaskBase*>::Method method)
        : TaskEvent::Slot(address3ds, &delegate), delegate(object, method) {}
    Delegate1<T, TaskBase*> delegate;   // +0x24
};

}  // namespace sead

#endif
