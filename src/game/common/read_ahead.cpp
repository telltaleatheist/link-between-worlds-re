// The field beyond an edge read ahead (object_00709df8.h), decompiled by hand. docs/world-frame.md, "Read ahead".
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"

namespace albw {

// 0x004EF628
void Object00709DF8::makeArchive(const sead::ResourceLoadArg* arg) {
    ResourceRoot* const root = ResourceRoot::sInstance;
    if (!root)
        originalFaults(0x001E1A9C, "no resource root: the stage being played is read through null");
    mD4 = root->readNextStage(*arg, false);
}

// 0x004EF64C
bool Object00709DF8::readAhead(const Room& to) {
    if (m78[2] < 3)
        return false;
    if (!EngineSingleton::sInstance)
        originalFaults(0x004EF670, "no engine: its background loading is read through null");
    BackgroundLoadThread* const thread = EngineSingleton::sInstance->backgroundLoad;
    if (!thread)
        originalFaults(0x004EF674, "no background loading: whether it is busy is read through null");
    const bool same = roomD8.kind == to.kind && roomD8.number == to.number;
    if (thread->requestState != 0) {
        if (same)
            return false;
        if (!ResourceRoot::sInstance)
            originalFaults(0x004EF6B4, "no resource root: its +0x1FF0 is written through null");
        ResourceRoot::sInstance->stopReading = 1;   // the reading that heeds it is never the one asked for
        return false;
    }
    if (mD4) {
        if (same)
            return true;
        mD4 = nullptr;
    }
    roomD8 = to;
    LoadRequest asked;
    asked.archiveName = sead::SafeString("World");   // 0x006947FC
    if (!Object0070C8E0::sInstance)
        originalFaults(0x00582278, "no map: its kind of place is read through null");
    const MapRow* const row = Object0070C8E0::sInstance->row(to.kind, to.number);
    if (!row)
        originalFaults(0x004EF77C, "a kind of place with no rows: its name is read through null");
    row->name.assureTermination();
    sead::BufferedSafeString(nameE4).format("Archive/%s.szs", row->name.cstr());
    asked.loader = &archiveMaker;
    asked.path = sead::SafeString(nameE4.cstr());
    thread->request(asked);
    return true;
}

}  // namespace albw
