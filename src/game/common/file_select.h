// The scene after the first: the title screen and the file select in one (docs/title-scene.md). The names of the task and
// its states are the constructor's texts; the binary has no other names, and those here are ours.
#ifndef ALBW_GAME_COMMON_FILE_SELECT_H
#define ALBW_GAME_COMMON_FILE_SELECT_H

#include <cstdint>

#include "game/common/fader_set.h"
#include "game/common/object_00709df8.h"
#include "game/common/follow_view.h"
#include "game/common/scene_tasks.h"
#include "game/common/state_mgr.h"
#include "game/sdk/h3d_element.h"
#include "game/sead/delegate_event.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {
class LoadedResource;
}

namespace albw {

namespace display {
class BchResource;
}

class LayoutHolder;
class Object0070B728Part44;
class Object70A500;
class SimpleFader;
class TaskFileSelect;
struct FileSelectInfo;
struct FileSelectList;
struct SelectFrameNode;
struct TitleLogoNode;
struct UiNode232540;
struct UiNode4B9A10;
struct UiNode6F4070;
struct UiNode6F400C;

// A scene with the game's world in it (vtable 0x006D1DB4, 0xBC bytes; its other constructor, 0x001E31E8, is the main
// game's and is not ported).
class SceneTask1E3228 : public SceneTask25D9E8, public Object00709DF8Part14 {
public:
    SceneTask1E3228(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds);   // 0x001E3228
    // 0x001E316C: what the base's prepare does, but for the scene's own part, which the world's making calls (makeScene).
    void prepare() override;
    void enterScene() override;   // 0x001E3134: the engine's +0x20, the framework's +0x18B and the second display mode set
    void calcScene() override;    // 0x001E30D0: the world's frame
    void exitScene() override;    // 0x001E30E0: the world left, the render singleton's second pool and the effects let go
    void makeScene() override {}   // +0x6C (0x001E3168): the scene's own prepare
};

// The 3D logo (0x198 bytes, made by 0x0025FCB4): a model with three states of its own. Its code is not ported.
struct TitleLogo {
    static constexpr uint32_t k3dsSize = 0x198;
    enum State : int8_t { Sleep, Playing, Wait };

    virtual ~TitleLogo() = default;
    virtual void setUp(sead::LoadedResource* model) = 0;   // slot +0x5C
    virtual void step() = 0;                               // slot +0x60

    int8_t state = Sleep;   // +0x4C: its machine's
    uint8_t m194 = 0;       // +0x194: set, the camera and the render singleton's +0x2C1B are held at 0
    uint8_t m195 = 0;       // +0x195: set, the logo's flat part comes in
};

// A view of the play camera's (8 bytes, made by 0x002E1BB4).
struct ViewHandle {
    bool letGo();   // 0x002E1B70: the camera on its way back from it, in `frames`

    int32_t id = 0;        // +0x00: its number, 0 for none
    uint16_t frames = 0;   // +0x06; +0x04 is left as it was
};

// The camera that shows the logo and then tours the room behind (0x98 bytes, made in the scene's constructor): it plays one
// of the camera animations of a .bch file through a view of the play camera's (docs/file-select.md, "The camera's tours").
// Its code is in file_select_camera.cpp.
struct FileSelectCamera {
    static constexpr uint32_t k3dsSize = 0x98;

    void take(uint32_t index, const display::BchResource* file);   // 0x001224C8: the file's animation `index`, from its start
    void calc();          // 0x00122688: where the animation has it now
    void step();          // 0x00122C78: a frame
    void leave();         // 0x00122E08: the view and the animation let go of
    bool ended() const;   // 0x0051D5CC: at its animation's end, or past it; false with none
    void restart();       // 0x00122670: at its animation's start again, when it has one

    display::H3dAnimationRef animation;   // +0x00
    ViewHandle handle;         // +0x04
    PlacedLook look{0.0f, 0, 0, 0.0f, {4.0f, 0.5f, 0}, {}, 0, 0};   // +0x0C
    // What the still camera of the same number in the file has, for what the animation does not tell.
    float ownTurn[4] = {};     // +0x38: how it is turned, or what it looks at
    float ownPlace[3] = {};    // +0x48
    float target[3] = {};      // +0x54: what it looks at now
    float up[3] = {};          // +0x60
    float base[3] = {};        // +0x6C: where the field's map is
    float lens[4] = {};        // +0x78: its field of view last, in radians
    float m88 = 1.0f;          // +0x88: how steeply it looks down: 0 up to 55 degrees, 1 from 85 on
    float m8C = 0.0f;          // +0x8C: how far it is, in frames
    float m90 = 1.0f;          // +0x90: and how much further each step takes it: 1, or 15 to go by
    uint8_t m94 = 1;           // +0x94: 1 and it stays where it is
    uint8_t m95 = 0;           // +0x95: its view is there

private:
    void lookFrom(const float place[3], float time);
    void turnAt(const float place[3], float time);
};

// 0x004ACBFC: whether a part of the field's map (GameTables::fieldParts) is four squares wide.
bool isWidePart(uint8_t part);

// The room behind (0xFC bytes): which place it is and when it changes (docs/title-scene.md, "The room behind").
struct FileSelectRoom : Object00709DF8Part138 {
    static constexpr uint32_t k3dsSize = 0xFC;
    enum State : int8_t { Sleep, Wait, FadeOut, FadeOut2, Change, PreFileChange, FileChange, kStates };

    FileSelectRoom(TaskFileSelect* owner, uint32_t address3ds);   // 0x0029C760

    // The states' handlers (the table at 0x006A49D0; Sleep has no enter, none has an exit).
    void executeSleep();           // 0x0029BCE4: on once the title's own state is past Standby
    void enterWait();              // 0x0029BFC8
    // 0x0029C5C8: at the end of the camera's tour: the main game asked for while the title waits, another room once the
    // files are there, the tour again once a file is chosen.
    void executeWait();
    void enterFadeOut();           // 0x0029C0B8: another room picked, the picture held
    void executeFadeOut();         // 0x0029BF74: its flags given on the fourth frame
    void enterFadeOut2();          // 0x0029C3C4: the picture held, the room as it is
    void executeFadeOut2();        // 0x0029BFA8
    void enterChange();            // 0x0029C0A8: the room asked for
    void executeChange();          // 0x0029BD08: once it is there, the camera's tour of it and the picture let go
    void enterPreFileChange();     // 0x0029C594: the top screen covered in gray
    void executePreFileChange();   // 0x0029C3D8: all covered, the cover held and the room's flags given
    void enterFileChange();        // 0x0029C420: the room asked for
    void executeFileChange();      // 0x0029C008: once it is there, the camera's tour of it and the cover let go

    // The rooms shown so far, a ring of ten.
    struct Shown {
        static constexpr int32_t kRoom = 10;
        // `room` put at the end; nothing with the ring full.
        void add(const Room& room);
        bool has(int8_t kind, int32_t number) const;
        void clear() { first = count = 0; }
        Room& at(int32_t i) { return rooms[first + i >= size ? first + i - size : first + i]; }
        const Room& at(int32_t i) const { return const_cast<Shown*>(this)->at(i); }

        Room* rooms = storage;    // +0x00
        int32_t size = kRoom;     // +0x04
        int32_t first = 0;        // +0x08
        int32_t count = 0;        // +0x0C
        Room storage[kRoom];      // +0x10
    };

    TaskFileSelect* owner() const;
    void showCamera();   // inlined in both changes: the camera let go of the last room and started on this one

    StateMgr<FileSelectRoom> state;   // +0x04
    Shown shown;                      // +0x28
    ScreenCover cover;                // +0xB0
    uint8_t mE8 = 0;                  // +0xE8: set, the camera goes fifteen times as fast
    uint8_t mE9 = 0;                  // +0xE9: cleared as it waits; what sets it is not traced
};

// The seven screens (0x30 bytes, vtable 0x006DD908), a singleton at 0x007142B0. The screens' layouts are named in
// docs/title-scene.md; each is made and put in the interface's list of nodes.
class FileSelectScreens {
public:
    static constexpr uint32_t k3dsSize = 0x30;
    static FileSelectScreens* sInstance;                                     // 0x007142B0
    static sead::SingletonDisposer<FileSelectScreens>* sSingletonDisposer_;   // 0x007142B4
    static FileSelectScreens* createInstance(sead::Heap* heap);              // 0x002DFB9C
    static void deleteSingleton_();   // 0x002DFC88: run as the scene's heap goes

    FileSelectScreens(sead::Heap* heap, uint32_t address3ds) : singletonDisposer(heap, address3ds + 4) {}

    // 0x002DFDA8: the archive Lyt_Menu loaded, the seven made, the title's two told to come in.
    void makeScreens();
    void showLogo();        // 0x002DFB68: the logo's flat part told to come in
    bool logoShown() const; // 0x0054743C: it is in place and about to flash
    // 0x002DFEC0: the title in place, however far it was: its lines started, the logo's flat part shown at once.
    void showTitle();
    void leaveTitle();      // 0x002DFC2C: the title told to go
    void dropFileSelect();  // 0x002DFD00: the file select's four gone at once
    // 0x0012C738: the list and the top screen's file told to come in, what is left of the title sent away.
    void showFileSelect();
    void showFrame();       // 0x002DFB78: the frame told to come in, when it is hidden and not coming
    void leaveFrame();      // 0x002DFB38: sent out, when it is there or coming
    void showGuide();       // 0x002DFCD8: the keyboard's guide told to come in, when there is one (UiNode1B6E04::bringBack)
    void dismissGuide();    // 0x002DFCEC
    bool guideGone() const;    // 0x00547454: it is hidden and stays so; true with none
    bool guideShown() const;   // 0x00547480: it is in place and stays so
    bool frameGone() const;    // 0x00547404: the frame is hidden and stays so; true with none
    int32_t takenFile() const;    // 0x00576158 (falling into 0x00576160): the list's taken()
    int32_t chosenFile() const;   // 0x00547430: the file chosen in the list, -1 for none

    sead::SingletonDisposer<FileSelectScreens> singletonDisposer;   // +0x04 (vtable 0x006EF770)
    UiNode6F4070* title = nullptr;      // +0x14: Mn_TitleT
    TitleLogoNode* logo = nullptr;      // +0x18: Mn_TitleLogoT (left as the heap had it)
    FileSelectInfo* file = nullptr;     // +0x1C: Mn_FileSelectT
    UiNode4B9A10* guide = nullptr;      // +0x20: Mn_KeyBoardGuideT
    FileSelectList* files = nullptr;    // +0x24: Mn_FileSelectB
    SelectFrameNode* frame = nullptr;   // +0x28: Cm_SelectFrame
    UiNode6F400C* backdrop = nullptr;   // +0x2C: Mn_TitleB
};

// "TaskFileSelect" (vtable 0x006DAA14, 0x158 bytes). Its +0xE0, +0x138 and +0x13C are those of
// Object00709DF8Part14, as the world reads them through its current scene; that one's +0xF4 is another scene's and stays null here.
class TaskFileSelect : public SceneTask1E3228 {
public:
    static constexpr uint32_t k3dsSize = 0x158;
    enum State : int8_t { Standby, TriForce, Wait, LogoFadeOut, FileSelect, kStates };
    // What goes on from the title: A, B, X, Y and Start, or a touch.
    static constexpr uint32_t kButtons = 0x81B;

    TaskFileSelect(const sead::TaskFactoryArg& arg, uint32_t address3ds);   // 0x0029D43C
    ~TaskFileSelect() override = default;   // 0x0029D990: the listener let go of, then the task

    // 0x0029D1F4: the StreetPass object and the screens made, the save's last used file made the current one, the room
    // behind told its place (a file never played shows Link's house), the 3D logo and its camera's animation loaded.
    void makeScene() override;
    // 0x0029B930: the base's enter, Link put out of the way, the room behind's flags given, the events listened to, the
    // camera's tour started.
    void enterScene() override;
    // 0x0029B698: a button or a touch taken when no fade is on, the logo's step, the state's, the camera's and the room's
    // (from TriForce on), then the world's frame.
    void calcScene() override;
    void exitScene() override;    // 0x0029B8D0

    // The states' handlers (the table at 0x006A4978; none has an exit). Standby is entered and Wait runs with nothing to
    // do (0x0029D0DC, 0x0029D438).
    void enterStandby() {}
    void executeStandby();       // 0x0029B99C: on once the screen is not covered
    void enterTriForce();        // 0x0029D104: the logo's opening and the title's music
    // 0x0029CC38: the logo's flat part told to come in when the logo says so; on when it is in place.
    void executeTriForce();
    void enterWait();            // 0x0029CBF8: the title in place
    void executeWait() {}
    void enterLogoFadeOut();     // 0x0029D1C0: the logo and the title told to go
    void executeLogoFadeOut();   // 0x0029D0E0: on once the logo sleeps
    void enterFileSelect();      // 0x0029D1B4
    void executeFileSelect();
    // 0x0029CC88: the file select, by steps (+0xF0), up to the main game asked for (docs/file-select.md, "To the game").
    void fileSelect();

    // 0x0029D164, told as an event starts or ends: +0x144 cleared once the room's place is reached or the file is chosen.
    void eventChanged(Object0070B728Part44* event);

    // 0x0029B9CC: the tour for where on the field's map the room is, from its start.
    void startTour();

    FileSelectRoom* room() const { return static_cast<FileSelectRoom*>(m138); }

    // Its place in the object at 0x0070B728's list, with its delegate inside (vtables 0x006F54BC and 0x006F7B0C).
    struct Listener : sead::DelegateEvent<Object0070B728Part44*>::Slot {
        Listener(uint32_t address3ds, TaskFileSelect* task)
            : Slot(address3ds, &delegate), delegate(task, &TaskFileSelect::eventChanged) {}
        sead::Delegate1<TaskFileSelect, Object0070B728Part44*> delegate;   // +0x24
    };

    StateMgr<TaskFileSelect> state;                 // +0xBC
    TitleLogo* logo = nullptr;                      // +0xEC
    uint8_t step = 0;                               // +0xF0: the state FileSelect's
    FileSelectCamera* camera = nullptr;             // +0xF4
    sead::LoadedResource* cameraFile = nullptr;     // +0xF8: "Environment/TitleCamera.bch"
    Listener listener;                              // +0xFC
    uint8_t m140 = 1;                               // +0x140
    uint8_t m141 = 0;                               // +0x141: which tour
    uint16_t m142 = 0;                              // +0x142
    uint8_t m144 = 0, m145 = 0;                     // +0x144
    uint8_t m150 = 5;                               // +0x150: the fader the main game is asked for with
    // +0x154: that fader when it is the black one, to be given its own times back. FIX (A): the original leaves it as the
    // heap had it, and reads that when the black fader could not be had.
    SimpleFader* m154 = nullptr;

private:
    void enterGame(int32_t file);   // inlined: the file taken (0x0029CD88)
};

// The functions this scene calls that have no port, and some that have. Each is called through a pointer; one with no port
// stops the program at the function's address. The tests put their own answers in their place, so that the code after each call runs.
struct FileSelectParts {
    // The world's, for any scene with it in: the links to its effects and sounds read, and the world's frame.
    void (*readLinks)(Object70A500* object);                                                      // 0x004C8C3C
    void (*stepWorld)(Object00709DF8* world);                                                     // 0x004EFB10
    bool (*roomReached)(Object00709DF8* world, const Room& room, int32_t twelve, int32_t zero);   // 0x004EF418
    // The 3D logo's: made in its block, sent on (`now`: straight to its last picture), its machine's change of state.
    TitleLogo* (*makeLogo)(void* block);                           // 0x0025FCB4
    void (*finishLogo)(TitleLogo* logo, bool now);                 // 0x0025F9FC
    void (*changeLogo)(TitleLogo* logo, int8_t next);              // 0x006600C4
    // The room behind's camera's.
    void (*startTour)(TaskFileSelect* task);                          // 0x0029B9CC
    void (*stepCamera)(FileSelectCamera* camera);                     // 0x00122C78
    void (*leaveCamera)(FileSelectCamera* camera);                    // 0x00122E08
    // The file select itself, and the way on to the main game.
    void (*fileSelect)(TaskFileSelect* task);                         // 0x0029CC88
    // The constructor of the file select's other screen.
    UiNode4B9A10* (*makeGuide)(void* block);        // 0x00475CC4
};
extern FileSelectParts gFileSelectParts;

// Where Link is put while a room is shown without him.
constexpr float kLinkAway[3] = {1000.0f, 1000.0f, 1000.0f};

}  // namespace albw

#endif
