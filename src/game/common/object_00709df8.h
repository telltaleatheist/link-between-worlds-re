// The world: the object the pointer at 0x00709DF8 points to, which 293 places in the code read. It says which place the game is
// in and which it goes to, and its scene makes it first and everything else of the world after it (docs/world-frame.md).
#ifndef ALBW_GAME_COMMON_OBJECT_00709DF8_H
#define ALBW_GAME_COMMON_OBJECT_00709DF8_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/sead/delegate.h"
#include "game/sead/delegate_event.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class FrameHeap;
class Heap;
class TaskBase;
class TaskMgr;
struct ResourceLoadArg;
}  // namespace sead

namespace albw {

class Object0070B728Part44;

// A room as the room music's choice (0x005382AC) reads it: its kind, its number among those of its kind, and +0x08,
// which the dark field's rule (0x0058843C) reads (docs/sound.md, "Room music").
struct Room {
    int8_t kind = 0;      // +0x00
    int32_t number = 0;   // +0x04
    int16_t m08 = 0;      // +0x08
    uint8_t m0A = 0;      // +0x0A: 1 in the room 0x001BAD4C gives a dungeon (what reads it is not checked)
};

// The object at +0x14's +0xF4 (0x0031D8CC asks for it while the staff credits play; what it is has not been traced).
// Its state machine's handlers are its class's, which is not ported: whoever makes one gives its machine the tables.
class Object00709DF8PartF4 {
public:
    // 0x0031D8CC: in state 3 with +0x169 set, changed to state 4 and true; otherwise false.
    bool leaveState3();

    StateMgr<Object00709DF8PartF4> state;   // +0x10
    uint8_t m169 = 0;                       // +0x169
};

struct FileRoomRow;
class ArchiveRecord;
struct Object00709DF8Part14;

// The object at +0x14's +0x138: the room behind the file select (FileSelectRoom, file_select.h). Its first word leads back to
// the scene that keeps it.
struct Object00709DF8Part138 {
    // 0x0029BD88: the story's flags as the room `room` is shown behind the file select for the save slot at +0x13C of its
    // owner: made up from the slot's own and the game's table (GameTables::fileRooms) into the live ones, with a few of
    // the kind's own flags (+0x11C's); then the slot's StreetPass part given to the StreetPass manager there is.
    // docs/stages.md, "The place behind the file select".
    void giveFlags(const Room& room);
    // 0x0029C430: the live event flags alone, made up the same way.
    void giveEventFlags(const Room& room) const;

    Object00709DF8Part14* m00 = nullptr;   // +0x00

protected:
    // The save slot at +0x13C of the owner, and whether it has the event flag of `bit` (flagBit), for the read at `at`.
    uint8_t* slot(uint32_t at) const;
    bool slotHas(uint32_t bit, uint32_t at) const;

private:
    // Inlined in both: the live event flags as `row`'s place is shown with them. The slot is read at `storyAt` and `ownAt`.
    void giveLiveFlags(const FileRoomRow& row, uint32_t storyAt, uint32_t ownAt) const;
};

// The scene the world is made for, as the world reads it.
struct Object00709DF8Part14 {
    // The scene's slot +0x6C: its own prepare, which the world's making calls once the other objects are there. The plain
    // scene's (0x001E3168) does nothing.
    virtual void makeScene() {}

    // 0x0031D8C4 (falling into 0x0031D8CC): +0xF4's leaveState3.
    bool leaveState3();

    Room roomBC;                             // +0xBC: the room the scene starts in while the engine's +0x25 is 3
    Room roomE0;                             // +0xE0: the room shown behind the file select
    Object00709DF8PartF4* mF4 = nullptr;     // +0xF4
    Object00709DF8Part138* m138 = nullptr;   // +0x138
    uint32_t slot13C = 0;                    // +0x13C: the save slot chosen
};

struct Object00709DF8 {
    static constexpr uint32_t k3dsSize = 0x200;

    static Object00709DF8* sInstance;                                    // 0x00709DF8
    static sead::SingletonDisposer<Object00709DF8>* sSingletonDisposer_;   // 0x00709DFC
    // 0x004EEFA0: made once in `heap` (the current heap when null); with no room, null.
    static void createInstance(sead::Heap* heap);
    // 0x004EF258, the disposer's destructor (vtable 0x006F80F8) past its check: its place in the events' list left, the
    // instance let go.
    static void deleteSingleton_();

    Object00709DF8();   // the tests' own, in no heap, all zero
    Object00709DF8(sead::Heap* disposerHeap, uint32_t address3ds);   // 0x004EFE54, after the disposer

    // 0x004EE6C8: the world's other objects made, each in the current heap and in this order, with `scene`'s own prepare
    // near the end; then the task of the kind of place (TaskCourse), under the scene. `task` is the scene as a task. What
    // each maker needs of those before it: docs/world-frame.md, "Made and made ready".
    void make(sead::TaskMgr& mgr, sead::TaskBase& task, Object00709DF8Part14& scene);
    // 0x004EFCA0, as the scene ends: Link's part and the lights told, the archive of the play's layouts let go, what the
    // race keeps of the save cleared.
    static void leave();
    // 0x004EFB10, a frame of the world, called by its scene (docs/world-frame.md, "Where it stands in the frame"). Nothing while
    // +0x60 or +0x66 is set. FIX (A): with no world the original reads through null.
    static void step(Object00709DF8* self);

    // 0x004EECD4, for a new kind of place: the place asked for becomes the current one, and what its kind brings is made: the
    // archive, the effects, the lights, the course, the messages, the menus and the sound (docs/world-frame.md, "A kind made
    // ready").
    void prepareKind();
    // 0x004EE5AC: all of it dropped again, but for what goes with a heap ("A kind dropped").
    void dropKind();
    // 0x004EE8DC (world_stage.cpp), for a new stage: the place asked for becomes the current one, the memory for one stage or two
    // is cut from the current heap, and in it the stage is made with all its objects need, Link put at his door and the camera
    // placed (docs/world-frame.md, "A stage made ready").
    void prepareStage();
    // 0x004EFCE8: the actors, the lights, the sound and all that knows the stage let go of it ("A stage dropped"). Its memory goes with
    // the task's heap.
    void dropStage();
    // 0x004EE86C: whether `to` is a place that is walked between without a load: a room of Hyrule's or Lorule's field, but for a
    // few. FIX (A): with no room the original reads through null.
    static bool walkedBetween(const Room* to);

    // 0x004EF004 (way_in_event.cpp), as Link has come over into the next field: the old one let go. Its actors are told to go,
    // its files are to be (+0x67), and its half of the stage's memory is emptied, with the stage object and all else in it;
    // docs/world-frame.md says what may still point there.
    void dropOldField();
    // Another place asked for (place_request.cpp; docs/world-frame.md, "Asking for another place").
    // 0x004EF418: the game goes to `to`, by the fader `fade` (0: chosen by where it goes). Within the same kind of place only the
    // stage's task gives way to a new one, unless `whole`. False when it is on its way already, Link may not leave, or a fade is on.
    bool ask(const Room& to, int32_t fade, bool whole);
    bool askAnew3C(int32_t fade);   // 0x004EFA7C: to +0x3C, all that is remembered of the stages of this kind cleared first
    bool askAnew24(int32_t fade);   // 0x004EFAB0: the same to +0x24
    bool ask30(int32_t fade);       // 0x004EFAE4: to +0x30, nothing cleared

    // 0x004EF2E4, told as an event starts or ends, or none runs: what waited for that is done: Link walks in (+0x63), or the
    // place at +0x54 is asked for (+0x64).
    void eventChanged(Object0070B728Part44* event);
    // 0x004EF64C, asked every frame Link stands at a field's edge: the files of `to`, the field beyond it, read ahead by the
    // background loading (docs/world-frame.md, "Read ahead"). True when they are there or have just been asked for.
    // FIX (A): with no engine, thread, root or map, or a kind with no rows, the original reads or writes through null.
    bool readAhead(const Room& to);
    // 0x004EF628, on the background loading's thread: the archive read (ResourceRoot::readNextStage) and kept at +0xD4.
    void makeArchive(const sead::ResourceLoadArg* arg);

    // Its place among those told of the events (vtable 0x006F54BC), with its delegate inside (0x006F7B90).
    struct Listener : sead::DelegateEvent<Object0070B728Part44*>::Slot {
        Listener(uint32_t address3ds, Object00709DF8* world)
            : Slot(address3ds, &delegate), delegate(world, &Object00709DF8::eventChanged) {}
        sead::Delegate1<Object00709DF8, Object0070B728Part44*> delegate;   // +0x24
    };

    sead::SingletonDisposer<Object00709DF8> singletonDisposer;   // +0x00
    sead::TaskBase* course = nullptr;       // +0x10: the task of the kind of place
    Object00709DF8Part14* m14 = nullptr;    // +0x14: the scene
    Room room;                              // +0x18: the room the game is in
    Room room24;                            // +0x24
    Room room30;                            // +0x30: the room a dungeon's course sets (0x001BAD4C)
    Room room3C;                            // +0x3C
    Room next;                              // +0x48: the room the game goes to (docs/stages.md)
    Room room54;                            // +0x54
    uint8_t m60 = 0;                        // +0x60: either set, no scene is asked for (0x0014AA1C)
    uint8_t m61 = 0;                        // +0x61
    uint8_t m62 = 0;                        // +0x62
    uint8_t m63 = 0;                        // +0x63: Link is to walk in by the entrance kept at 0x0070C8E0's +0x10
    uint8_t m64 = 0;                        // +0x64: +0x54 is to be asked for
    uint8_t m65 = 0;                        // +0x65: the camera, the stage and the actors run (docs/world-frame.md)
    uint8_t m66 = 0;                        // +0x66: the world's step does nothing: set by a loading fader that covers the screen (0x003AA330)
    uint8_t m67 = 0;                        // +0x67: the files of the stage that was left are to go
    uint16_t m68 = 0;                       // +0x68: the step over into the next stage is due
    uint16_t m6A = 0;                       // +0x6A: which half of the stage's memory the stage is in; each actor keeps its low byte
    sead::Heap* memory[2] = {};                 // +0x6C: the stage's memory, in one block or two halves
    sead::FrameHeap* captureHeap = nullptr;  // +0x74: "CaptureDungeon", made for a dungeon and a battle; nothing else is known to read it
    uint32_t m78[5] = {};                   // +0x78: the first four count steps
    Listener listener;                      // +0x98
    ArchiveRecord* mD4 = nullptr;           // +0xD4: what was read ahead; null while it is being read and when there is no file
    Room roomD8;                            // +0xD8: the field it is of
    sead::FixedSafeString<0x100> nameE4;    // +0xE4: its file
    sead::Delegate1<Object00709DF8, const sead::ResourceLoadArg*> archiveMaker;   // +0x1F0 (vtable 0x006F7B9C)
};

// 0x004B083C: whether there is one and its +0x18 is 8 or 0x26.
bool object00709DF8Is8Or26();

}  // namespace albw

#endif
