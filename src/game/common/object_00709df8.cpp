// The object at the pointer 0x00709DF8 (object_00709df8.h).
#include "game/common/object_00709df8.h"

namespace albw {

Object00709DF8* Object00709DF8::sInstance = nullptr;

// 0x004B083C
bool object00709DF8Is8Or26() {
    const Object00709DF8* o = Object00709DF8::sInstance;
    if (!o)
        return false;
    return o->room.kind == 8 || o->room.kind == 0x26;
}

}  // namespace albw
