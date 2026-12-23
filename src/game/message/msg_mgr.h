// The message manager the render task's prepare makes (0x004AE0E0, 0x68 bytes at 0x0070D7D0): in a frame heap of its
// own ("MsgMgr::Boot") it reads the message project World/Message/CTRJack.msbp, the start-up's message files (the
// set "Boot" of World/Byaml/Message.byaml, each <language folder>/<name>.msbt) and the flow chart's lists
// (World/Byaml/FlowChart.byaml), and loads the flow files the start-up needs (World/Flow/<name>.msbf). docs/messages.md,
// "The message manager at start-up". The binary has no type names; MsgMgr is from the heap's name, the rest ours.
#ifndef ALBW_GAME_MESSAGE_MSG_MGR_H
#define ALBW_GAME_MESSAGE_MSG_MGR_H

#include <cstdint>

#include "game/message/lms.h"
#include "game/sead/disposer.h"
#include "game/sead/safe_string.h"
#include "game/sead/str_tree_map.h"
#include "game/sead/singleton.h"

namespace sead {
class ExpHeap;
class Heap;
class NamedResource;
}  // namespace sead

namespace albw {

class Talk;

// sead::HeapSafeString (0x0C bytes, vtable 0x006F6AD8): a text in a buffer of its own from the heap.
struct HeapSafeString {
    static constexpr uint32_t k3dsSize = 0xC;
    char* buffer = nullptr;   // +0x04
    int32_t size = 0;         // +0x08: the buffer's bytes, the text's length plus one
};

// An entry of the flow chart's file list (8 bytes; 0x004AF178 makes it): the file's name and 2, made 0 once the
// start-up has loaded it.
struct FlowFile {
    HeapSafeString* name = nullptr;   // +0x00
    uint8_t state = 2;                // +0x04
};

// A style of the message project (16 bytes): its four words, each -1 when the library gives a negative one for
// +0x08 and +0x0C.
struct MsgStyle {
    int32_t words[4];
};

// An attribute of the message project (8 bytes).
struct MsgAttribute {
    uint8_t type;     // +0x00
    int32_t offset;   // +0x04
};

// The message project's object (0x24 bytes, vtable 0x006F5920).
struct MsgProject {
    static constexpr uint32_t k3dsSize = 0x24;
    // 0x00490724: the project read from `data` (`size` bytes: ours), its arrays from `heap` (the current heap when null).
    bool load(const uint8_t* data, uint32_t size, sead::Heap* heap);

    lms::Project* project = nullptr;     // +0x04
    int32_t colorCount = 0;              // +0x08
    uint32_t* colors = nullptr;          // +0x0C: after a cookie of 8 bytes (4, the count), each 0xRRGGBBAA
    int32_t styleCount = 0;              // +0x10
    MsgStyle* styles = nullptr;          // +0x14
    int32_t attributeCount = 0;          // +0x18
    MsgAttribute* attributes = nullptr;  // +0x1C
    int32_t sourceCount = 0;             // +0x20: 0 when the project has no CTI1
};

// A message file's object (0x10 bytes; 0x004AF390 makes it): the file, then the library's message and its text count
// behind a vtable of their own (0x006F4F10).
struct MsgText {
    static constexpr uint32_t k3dsSize = 0x10;
    // 0x004AF2A0: <language folder>/<path> loaded from boot record `record` down, the file read in `heap`; always
    // answers true.
    bool load(const sead::SafeString& path, uint8_t record, sead::Heap* heap);
    // 0x00490988: the message read from `data` (`size` bytes: ours) with `heap` the library's (the current heap when null); false (the
    // message closed again) when it has no TXT2.
    bool read(const uint8_t* data, uint32_t size, sead::Heap* heap);
    // 0x0011EB7C: the number of the text labelled `label`, below 0 for none (lms::labelIndex).
    int32_t labelIndex(const sead::SafeString& label) const;
    const uint8_t* text(int32_t i) const;    // 0x00582858: text `i`, null for a number outside the count or with no file
    int32_t textLength(int32_t i) const;     // 0x00582888: its bytes before its 0, 0 for a number outside the count
    int32_t lengthOf(uint32_t i) const;      // 0x0057E9F4 (on the object's +0x04): the same, with a check of its own

    const uint8_t* data = nullptr;       // +0x00
    lms::Message* message = nullptr;     // +0x08
    int32_t textCount = 0;               // +0x0C
};

// A message found (0x10 bytes on the caller's stack), as the lookup fills it.
struct FoundMessage {
    // 0x00583794: its text without its tags into `out`, which has room for `room` characters: how many were put there, the 0
    // at the end counted. One too long is cut to `room` - 1 and a 0. Nothing, and 0, with no text, no `out` or no room.
    int32_t copyPlain(uint16_t* out, int32_t room) const;

    const uint16_t* text = nullptr;      // +0x00
    const MsgText* file = nullptr;       // +0x04
    int32_t length = 0;                  // +0x08: the text's bytes before its 0
    int32_t index = -1;                  // +0x0C: its number in the file
    const uint16_t* textEnd = nullptr;   // ours: past the last whole character the text's memory has room for
};

// The manager's three sead FixedStrTreeMaps (str_tree_map.h), keys of at most 0x30 characters (nodes of 0x54 bytes):
// the flow chart's entries by name (their nodes' vtable 0x006F4F5C) and two of message files by name (0x006F4F48).
using FlowEntries = sead::StrTreeMap<int32_t, 0x31>;
using MessageTexts = sead::StrTreeMap<MsgText*, 0x31>;

class MsgMgr {
public:
    static constexpr uint32_t k3dsSize = 0x68;

    static MsgMgr* sInstance;                                // 0x0070D7D0
    static sead::SingletonDisposer<MsgMgr>* sSingletonDisposer_;   // 0x0070D7D4
    static const char16_t* sNoLabelText;                     // 0x0070D7D8: what a label not found gives
    static const char16_t* sNoFileText;                      // 0x0070D7DC: what a file not found gives
    // 0x004AE0E0: made once in `heap` (the current heap when null); with no room, null.
    static MsgMgr* createInstance(sead::Heap* heap);
    // 0x004AE7E8, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x004AF18C
    MsgMgr(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x002CB110, which runs on into 0x002CB118, from the world's step: the open message's own (WorldStepParts::stepMessage).
    // FIX (A): with no manager or nothing at +0x64 the original reads through null.
    static void step(const MsgMgr* self);

    void readProject(sead::Heap* heap);   // 0x004ADEDC
    void readTexts();                     // 0x004AE144
    void readFlowChart();                 // 0x004AE81C
    // 0x004AE4E0: the message files of the set `name` of Message.byaml ("FieldLight" ...) read into courseTexts, from
    // the current heap; nothing when the map has nodes already or the file has no such set.
    void readSet(const sead::SafeString& name);
    // 0x004ADFE4, for a new kind of place, `name` its name: in a frame heap of its own ("MsgMgr::Course") its flow files loaded and
    // its messages read; then what shows them made in the current heap. FIX (A): with something missing the original goes
    // through null.
    static void prepareKind(MsgMgr* self, const sead::SafeString& name);
    // 0x004ADDA8, when a kind of place is dropped: the course's message files forgotten. Their objects go with their heap.
    static void dropKind(MsgMgr* self);
    // 0x004AF000: the flow files (World/Flow/<name>.msbf) of the list `name` of the flow chart's "Load" loaded, and kept by the
    // resource root.
    void loadFlows(const sead::SafeString& name);
    // 0x00582328: the message file named `name`: the course's, else the start-up's; null for none.
    const MsgText* findTexts(const sead::SafeString& name) const;
    // 0x005826A4: the message labelled `label` of the file named `file`. False with `out` null, either name empty (`out`
    // left as it is), no such file or no such label (then `out`'s text and length are the developers' own text for
    // that, sNoFileText or sNoLabelText).
    bool findMessage(FoundMessage* out, const sead::SafeString& file, const sead::SafeString& label) const;
    // The same on what may be no manager. FIX (A): with none, the original looks its files up through null.
    static bool findIn(const MsgMgr* mgr, FoundMessage* out, const sead::SafeString& file, const sead::SafeString& label);
    // 0x005823E0: the same for "<file>/<label>", the file's name cut to 63 characters. A path with no "/" is both; one that
    // begins with it finds nothing.
    static bool findByPath(const MsgMgr* mgr, FoundMessage* out, const sead::SafeString& path);

    sead::SingletonDisposer<MsgMgr> singletonDisposer;   // +0x00 (vtable 0x006F8020)
    sead::NamedResource* messageByaml = nullptr;         // +0x10: World/Byaml/Message.byaml
    sead::NamedResource* flowChart = nullptr;            // +0x14: World/Byaml/FlowChart.byaml
    MsgProject* project = nullptr;                       // +0x18
    int32_t fileCount = 0;                               // +0x1C: the flow chart's files
    FlowFile* files = nullptr;                           // +0x20
    FlowEntries flowEntries;                             // +0x24: the flow chart's entries (a name, a number)
    MessageTexts texts;                                  // +0x38: the start-up's message files by name
    MessageTexts courseTexts;                            // +0x4C: the course's message files by name
    // Made with the course's (0x0050D454, 0x14 bytes, vtable 0x006EEAA0): what it is for is not traced.
    struct CourseEnd final : sead::IDisposer {
        static constexpr uint32_t k3dsSize = 0x14;
        explicit CourseEnd(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}
        uint32_t m10 = 0;   // +0x10
    };
    CourseEnd* m60 = nullptr;                            // +0x60: gone with the course's heap, the pointer left
    // What shows the messages (0x002CB12C, 0x1C bytes, vtable 0x006DC704). Its class is not traced.
    struct Shown final : sead::IDisposer {
        static constexpr uint32_t k3dsSize = 0x1C;
        explicit Shown(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}
        ~Shown() override;   // 0x002CB15C, as its heap goes: the open message told, then the heap destroyed
        // 0x002CB0C0: "MsgFlowHeap" made in `parent`, the current heap when null. FIX (A): with no object the original writes it
        // through null.
        static void makeHeap(Shown* self, sead::Heap* parent);

        sead::ExpHeap* heap = nullptr;   // +0x10
        Talk* open = nullptr;            // +0x14: the message open, none otherwise
        uint8_t m18 = 0;                 // +0x18: 1 once it goes: a talk's file is then not given back as it is left (Talk::leave)
    };
    Shown* m64 = nullptr;                                // +0x64: gone with the heap that was current, the pointer left
};

}  // namespace albw

#endif
