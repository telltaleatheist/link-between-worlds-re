// The object at the pointer 0x00709DF8 (object_00709df8.h).
#include "game/common/object_00709df8.h"

#include "game/common/not_ported.h"

namespace albw {

Object00709DF8* Object00709DF8::sInstance = nullptr;
sead::SingletonDisposer<Object00709DF8>* Object00709DF8::sSingletonDisposer_ = nullptr;

Object00709DF8::Object00709DF8() : listener(0, this), archiveMaker(this, &Object00709DF8::makeArchive) {}

void Object00709DF8::deleteSingleton_() {
    sInstance->listener.~Listener();
    sInstance = nullptr;
}

void Object00709DF8::eventChanged(Object0070B728Part44*) { notPorted(0x004EF2E4); }
void Object00709DF8::makeArchive(const sead::ResourceLoadArg*) { notPorted(0x004EF628); }

// 0x004B083C
bool object00709DF8Is8Or26() {
    const Object00709DF8* o = Object00709DF8::sInstance;
    if (!o)
        return false;
    return o->room.kind == 8 || o->room.kind == 0x26;
}

// 0x0031D8C4
bool Object00709DF8Part14::leaveState3() {
    if (!mF4)
        originalFaults(0x0031D8D4, "no object at +0xF4");
    return mF4->leaveState3();
}

// 0x0031D8CC (the state machine's change, inlined)
bool Object00709DF8PartF4::leaveState3() {
    if (state.current != 3 || m169 == 0)
        return false;
    state.changeState(4);
    return true;
}

}  // namespace albw
