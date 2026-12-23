// A 0x4DEC-byte singleton at 0x00711DE8 that the root task's prepare makes last (0x004C3914, through 0x0014A6A4). Named
// for the save files its parts match in size: three slots of 0x1604 bytes and a common part of 0x200 (the sizes
// src/platform/fs/save_store.cpp checks); what reads and writes them is not ported (docs/startup-world.md, "The save
// data"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_APP_SAVE_DATA_H
#define ALBW_GAME_APP_SAVE_DATA_H

#include <cstdint>

#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

class SaveThread;

// 0x40 bytes, made by 0x00320B3C: its first twelve words cleared, the rest left as the heap had them.
struct SaveEntry40 {
    void init();   // 0x00320B3C
    uint32_t words[12];
    uint8_t rest[0x10];
};

// A slot (0x1604 bytes, made by 0x004E9534): the bytes it clears, and 32 entries at +0x560.
struct SaveSlot {
    void init();   // 0x004E9534
    // 0x001DF478: the first part as a new game has it (life 12 of 12, item 31 at 2, the item screen's order, the
    // flags and the rest cleared), `id` at +0x260 (a fresh random number when it is 0xDEAD), and its CRC at +0xDFC.
    void newGame(uint16_t id);
    // 0x00256810: the second part (+0xE00, 0x600 bytes) cleared, 0xFF at +0x34 of each of its 20 entries of 0x38
    // bytes, and its CRC at +0x13FC.
    void clearSecondPart();
    // 0x0054D224: the file was never played: its place is a new game's, kind 8 number 0.
    bool isNew() const;
    // 0x00320B74: a place that is not in the game's list of maps (or of the kind 6) made Link's house, with its name.
    void checkPlace();
    uint8_t* bytes() { return reinterpret_cast<uint8_t*>(this); }
    const uint8_t* bytes() const { return reinterpret_cast<const uint8_t*>(this); }

    // What the file select's top screen shows of it (0x0045DCB0; docs/file-select.md). A level of 2 or more has a picture.
    int32_t placeKind() const;                                       // +0x00
    const char* placeName() const { return reinterpret_cast<const char*>(bytes() + 0xC); }   // "<message file>/<label>"
    uint8_t sword() const { return bytes()[0xC8]; }
    uint8_t shield() const { return bytes()[0xC9]; }
    uint8_t clothes() const { return bytes()[0xE7]; }
    uint16_t rupees() const;                                         // +0x18E
    bool hasName() const { return bytes()[0xD60] || bytes()[0xD61]; }   // the player's, 16-bit characters
    bool hardMode() const { return bytes()[0xD76] != 0; }
    // 0x00320D78: the first `length` characters of `name`, ten at most, made the player's name, with a 0 after them. The name
    // is left as it was with no text or a length of 0.
    void setName(const char16_t* name, uint32_t length);
    void markHardMode();   // 0x00320D50: made a hard mode file, when the common part has hard mode open
    // Whether it has the event flag of `bit` (flagBit).
    bool eventFlag(uint32_t bit) const { return (m40[bit >> 3] >> (bit & 7) & 1) != 0; }

    // +0x00: left as the heap had them. The place it was saved in: its kind, +0x04 its number, +0x08, and +0x0C the
    // label of its name
    uint8_t head[0x40];
    uint8_t m40[0x80];       // +0x40: cleared (0x00110490)
    uint8_t mC0[0x1AC];      // +0xC0: left
    uint32_t m26C[6];        // +0x26C: 0
    uint8_t m284[0x2DC];     // +0x284: left
    SaveEntry40 entries[32]; // +0x560
    uint8_t tail[0x8A4];     // +0xD60: left
};
static_assert(sizeof(SaveSlot) == 0x1604, "a save slot is 0x1604 bytes on the 3DS");

// The part at +0x9CC (0x00293C24): the three slots, the common part, and three words.
struct SaveFiles {
    void init();   // 0x00293C24
    // 0x0029386C: a new save: three different ids (the first as drawn, the others drawn again until new and not
    // 0xDEAD) from the global generator, each slot a new game with its id, its other parts cleared, +0x1600 set and
    // bit 3 of its word at +0x440C set; the common part cleared, 4 in its first word, its CRC at +0x1FC.
    void makeNew();
    // 0x0029383C: each slot's byte at +0x1600 set.
    void markSlots();
    bool hardModeOpen() const { return common[8] != 0; }   // a new file asks for normal or hard mode (0x0045DAFC)
    // 0x002939A4: slot `index`'s player named `name`; an empty one, or one too long to be counted, leaves the old name.
    void setName(uint32_t index, const char16_t* name);
    void markHardMode(uint32_t index);   // 0x002937AC, which runs on into 0x00320D50: slot `index`'s
    // 0x00293AE4: slot `index` made a new game's, as a delete does: StreetPass told to drop what the file sent (unless another
    // slot has its id), a new id that no other slot has, the three parts made new, +0x1600 set and bit 3 of its word.
    void makeSlotNew(uint32_t index);
    // 0x002937C4: slot `from`'s three parts copied over slot `to`'s, and `to`'s marked for writing; nothing when they are one.
    // The byte at +0x1600 and what follows it are not copied.
    void copySlot(uint32_t to, uint32_t from);

    SaveSlot slots[3];       // +0x0000
    uint8_t common[0x200];   // +0x420C: left as the heap had it
    uint32_t m440C[3];       // +0x440C: 0 (0x0010BE38 each, then 0x0058FB00); per slot, bits 0 to 2 its parts to
                             // write, bit 3 set once loaded or made
    uint16_t ids[3];         // +0x4418: left as the heap had them; the slots' ids from 0x0029386C
    uint8_t m441E[2];        // +0x441E
};
static_assert(sizeof(SaveFiles) == 0x4420, "the save files' part ends the 0x4DEC-byte singleton");

class SaveData : public sead::SingletonDisposer<SaveData> {
public:
    static constexpr uint32_t k3dsSize = 0x4DEC;

    static SaveData* sInstance;                                    // 0x00711DE8
    static sead::SingletonDisposer<SaveData>* sSingletonDisposer_;   // 0x00711DEC

    // 0x004C3914: made once in `heap` (the current heap when null); with no room, null.
    static SaveData* createInstance(sead::Heap* heap);
    // 0x004C3DC0 past its check: the instance forgotten, nothing destroyed.
    static void deleteSingleton_();

    // 0x004C4268, after the disposer: the entries and slots made, the CRC table built (0x004A13D4), the global random
    // generator seeded from the system tick (read twice; the second, inline with svc 0x28, is used), and the current
    // slot set from its index.
    SaveData(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x004C36DC, from the first scene's enter. The first time: `thread_` kept, then the archive's description asked for,
    // and the status 3 (mount) when it is the game's own format, else 2 (format). Later: +0x9B8 cleared, the status 4
    // (load) when the saves were read before (+0x9BA) and nothing is going on (a status of 0 or 1), and every slot marked.
    void open(SaveThread* thread_);
    // 0x004C4110, each frame of the start's scenes: what the status asks for asked of the Save thread, or its answer taken
    // (docs/saves.md, "The status").
    void step();
    // 0x004C4218, from the first scene once the player has said yes twice: every file to be deleted. The archive let go of when the
    // saves were read, and the status 2 (format). False, and nothing done, before the first open or with something going on.
    bool askFormat();
    // 0x004C38B0: slot `index` made the current one; once the saves are read, and with a StreetPass manager there, its
    // second part given to the manager and the rest of it handed out.
    void setCurrent(uint32_t index);
    // 0x004C3DF4: the same with the slot that is current; whether it was handed out.
    bool giveCurrent();
    // 0x004C3F88: the current slot's first part written when its checksum has changed (the checksum put in it, the part
    // marked and the status 7). False while it cannot be asked for: the program busy, the saves not read or something
    // going on. True also with a slot not to be written (+0x1600).
    bool saveCurrent();
    // 0x004C3A70: the current slot copied to where the game keeps what is being played (docs/title-scene.md, "A file handed
    // out"); false, and nothing done, with no object at 0x00709DF8.
    bool handOut();
    // 0x00320DB0: a played file with no name given the one a new file starts with (startingName); `name` is the slot's
    // +0xD60. Called through a pointer, which the tests put their own answer in.
    static void (*sNameFile)(uint8_t* name);
    // 0x005278B4: the name a new file starts with: the message cmn_initial_playername of "Common", "Link" with none.
    static const char16_t* startingName();
    // 0x004C3824: slot `index` deleted: made new (SaveFiles::makeSlotNew), made the current one, all its parts marked to be
    // written and the write asked for (status 7), the common file to keep its slot. False, and nothing done, before the saves
    // are read, or with no Save thread, or with something going on.
    bool deleteFile(uint32_t index);
    // 0x004C3798: slot `from` copied to slot `to` (SaveFiles::copySlot), which is made the current one and written as a delete
    // is. False, and nothing done, in the same cases.
    bool copyFile(uint32_t to, uint32_t from);

    SaveThread* thread;        // +0x10: null until the first open
    SaveSlot* current;         // +0x14: &files.slots[currentIndex]
    SaveEntry40 entries[32];   // +0x18
    uint8_t m818[0x1A0];       // +0x818: left as the heap had them
    // +0x9B8: 0; +0x9B9 set once the saves are read, which clears +0x9BA; +0x9BB the slot handed out's +0xC1
    uint8_t m9B8[4];
    uint32_t currentIndex;     // +0x9BC: 0
    uint32_t m9C0;             // +0x9C0: 0; the status
    uint8_t m9C4;              // +0x9C4: 0
    uint32_t m9C8;             // +0x9C8: 0
    SaveFiles files;           // +0x9CC
};

}  // namespace albw

#endif
