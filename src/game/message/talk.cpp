// A talk made, left and destroyed (talk.h), decompiled by hand.
#include "game/message/talk.h"

#include "game/common/not_ported.h"
#include "game/message/msg_mgr.h"

namespace albw {

Talk::Talk(uint32_t address3ds)
    : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds + 0x0C), cover(address3ds + 0x94),
      slot(address3ds + 0xF4, this, &Talk::eventChanged) {
    Object0070B728::listen(Object0070B728::sInstance, slot);
}

Talk::~Talk() { leave(); }   // then, as its members go: the slot, the cover, and the two views asked for again

void Talk::leave() {
    view.letGo();
    viewToo.letGo();
    if (MsgMgr::sInstance && MsgMgr::sInstance->m64) {
        MsgMgr::Shown& shown = *MsgMgr::sInstance->m64;
        if (shown.open == this)
            shown.open = nullptr;
        if (ownsFile && !shown.m18)
            notPorted(0x00494194);   // the file given back
    }
    for (void*& p : m1C)
        p = nullptr;
}

void Talk::eventChanged(Object0070B728Part44*) {
    if (untilEvent)
        notPorted(0x00556B94);   // whether Link's event is over, then whether the node's is
}

}  // namespace albw
