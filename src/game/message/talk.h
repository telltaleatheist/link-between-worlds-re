// A talk as an event of the game holds it (docs/messages.md, "A talk"): it goes through one of the flow files ("event" scripts),
// message by message, asks for what the script asks for, and moves the camera where it says. Made, left and destroyed here; how
// it runs is not ported. The binary has no name for it; ours.
#ifndef ALBW_GAME_MESSAGE_TALK_H
#define ALBW_GAME_MESSAGE_TALK_H

#include <cstdint>

#include "game/common/fader_set.h"
#include "game/common/file_select.h"
#include "game/common/follow_view.h"
#include "game/common/world_objects.h"

namespace albw {

// A listener to the events' changes with its delegate inside, for a member function of T.
template <class T>
class EventSlot : public Object0070B728::Event::Slot {
public:
    EventSlot(uint32_t address3ds, T* object, typename sead::Delegate1<T, Object0070B728Part44*>::Method method)
        : Object0070B728::Event::Slot(address3ds, &delegate), delegate(object, method) {}
    sead::Delegate1<T, Object0070B728Part44*> delegate;   // +0x24
};

// 0x148 bytes on the 3DS, its disposer at +0x0C (vtable 0x006DF750; the class events hold, 0x006E861C).
class Talk : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x148;
    // What a script's question is answered with, by its kind and its number; and what a script asks its event to do.
    using Branch = sead::IDelegateR2<int32_t, uint32_t, uint32_t>;
    using Call = sead::IDelegateR1<int32_t, uint32_t>;

    // 0x003A55A0, over 0x0030CE3C: in the current heap, told of every event that starts or ends from now on.
    explicit Talk(uint32_t address3ds);
    ~Talk() override;   // 0x0030D010

    // Slot +0x14, 0x0030C88C: over, wherever it is: its views let go of, no longer the message open, its file given back.
    void leave();
    // Slot +0x3C, 0x0030C474: an event started or ended. Told while it waits for that (+0xD7), it stops: not ported.
    void eventChanged(Object0070B728Part44* event);

    // The cover its script lays over the screens (vtable 0x006EC888).
    struct Cover final : ScreenCover {
        explicit Cover(uint32_t address3ds) : ScreenCover(HeapNullOption::CurrentHeap, address3ds) {}
        void ended() override { gone = 1; }   // 0x004D9D50
        uint8_t gone = 0;     // +0x38
        void* m3C = nullptr;  // +0x3C: what 0x004ED18C gives the script's 0x13
    };
    // A view let go of when the talk goes.
    struct HeldView : ViewHandle {
        ~HeldView() { letGo(); }
    };

    void* file = nullptr;           // +0x04: the flow file as 0x0011EDA4 opened it
    uint32_t fileEntries = 0;       // +0x08
    void* m1C[3] = {};              // +0x1C: whoever talks, and what goes with him
    HeldView view;                  // +0x28
    HeldView viewToo;               // +0x30: the one the script itself asks for
    float place[3] = {};            // +0x38: FIX (A): the original leaves it unset
    PlacedLook look;                // +0x44
    uint16_t m70 = 0;               // +0x70
    float moveX = 0.0f;             // +0x74: laid on what the script's camera looks at
    float moveZ = 0.0f;             // +0x78
    uint16_t wait = 0;              // +0x7C
    uint16_t m7E = 0;               // +0x7E
    void* m80 = nullptr;            // +0x80: whom the script's camera looks at
    float m84 = -1.0f;              // +0x84
    void* m88 = nullptr;            // +0x88
    uint32_t m8C = 0;               // +0x8C: FIX (A): the original leaves it unset
    uint8_t m90 = 0;                // +0x90
    Cover cover;                    // +0x94
    uint8_t mD4 = 0, mD5 = 0, mD6 = 0;   // +0xD4
    uint8_t untilEvent = 0;         // +0xD7: it waits for an event to start or end
    uint8_t eventSeen = 0;          // +0xD8: and one has
    uint8_t ownsFile = 0;           // +0xD9: `file` is to be given back
    uint8_t mDA = 0, mDB = 0, mDC = 0, mDD = 0;   // +0xDA
    uint32_t mE0 = 0, mE4 = 0;      // +0xE0
    void* mE8 = nullptr;            // +0xE8: the script the file has under the talk's name
    uint16_t first = 0;             // +0xEC: its first node
    uint16_t now = 0;               // +0xEE: the one it is at, 0xFFFF past the last
    void* node = nullptr;           // +0xF0: that node
    EventSlot<Talk> slot;           // +0xF4
    Branch* onBranch = nullptr;     // +0x130
    Call* onCall = nullptr;         // +0x134
    uint8_t m138 = 0;               // +0x138
    uint32_t m13C = 0;              // +0x13C
    uint16_t m140 = 0;              // +0x140
    uint8_t m142 = 0;               // +0x142
    uint8_t m144 = 0;               // +0x144
    int8_t answer = -1;             // +0x145: which of a question's answers was taken
    uint8_t m146 = 1;               // +0x146
};

}  // namespace albw

#endif
