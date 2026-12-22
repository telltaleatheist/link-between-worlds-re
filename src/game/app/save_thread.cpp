// The Save thread's work (0x0025C280) and its requests: the game's save logic over the save archive (docs/saves.md).
// The file calls go to nn::fs, which the platform answers (game/sdk/save_fs.h).
#include <cstdio>
#include <cstring>

#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/common/crc_table.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/save_fs.h"

namespace albw {

namespace {

const char kArchive[] = "data:";              // 0x006F8994, through the pointer at 0x00711DF0
const char kCommonName[] = "SaveCommon.bin";  // 0x006F95A2, through the pointer at 0x00712560
constexpr uint32_t kSlotSize = 0x1604;
constexpr uint32_t kCommonSize = 0x200;
// From the common part to the singleton's end: what a read past the common part's 0x200 bytes lands in (the dirty words
// and the ids) before it leaves the singleton.
constexpr uint32_t kCommonToEnd = 0x4DEC - 0x4BD8;

// The paths, as 0x004994B0 formats them into the states' FixedSafeString<0x30> (cut at 0x2F characters).
struct Path {
    char text[0x30];
};
Path commonPath() {
    Path p;
    std::snprintf(p.text, sizeof p.text, "%s/%s", kArchive, kCommonName);
    return p;
}
Path slotPath(uint32_t slot) {
    Path p;
    std::snprintf(p.text, sizeof p.text, "%s/Save_%d.bin", kArchive, static_cast<int>(slot));
    return p;
}

// A file system result in the description range [low, high] of the file system's module.
bool fsIn(uint32_t result, uint32_t low, uint32_t high) {
    const uint32_t d = fs_result::description(result);
    return fs_result::module(result) == fs_result::kModuleFs && d >= low && d <= high;
}

uint32_t get32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24; }
void put32(uint8_t* p, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = uint8_t(v >> (8 * i));
}

// A stream's file closed the way each state's inlined teardown does: one with a write not flushed panics (0x0010C1B8,
// called at `at`), then 0x003C8BD8 on the handle without bit 0, and the handle cleared. FIX (A): ours stops with the
// address. No state closes a file so: each unflushed write is followed by the flush (docs/saves.md).
void closeFile(FsFile& file, uint32_t at) {
    if ((file.handle & ~1u) == 0)
        return;
    if (file.handle & 1)
        originalFaults(at, "a save file closed with a write not flushed: the original panics");
    saveFileSystem().close(file.handle & ~1u);
    file.handle = 0;
}

// The CRC of a part stored after it (at +size), as each state does.
void sealPart(uint8_t* part, uint32_t size) { put32(part + size, crc32(part, size)); }

Singleton00712588& busyThreads(uint32_t at) {
    Singleton00712588* busy = Singleton00712588::sInstance;
    if (!busy)
        originalFaults(at, "no singleton at 0x00712588: its array's count is read through null");
    return *busy;
}

SaveData& saveData(uint32_t at) {
    SaveData* save = SaveData::sInstance;
    if (!save)
        originalFaults(at, "no save data at 0x00711DE8: its fields are read through null");
    return *save;
}

}  // namespace

// 0x0025D3D8, 0x0025D328, 0x0025D430, 0x0025D380 and 0x0025C464, one per state
bool SaveThread::ask(uint32_t newState) {
    if (state != 0)
        return false;
    state = newState;
    if (waiting) {
        resume();   // slot +0x44
        busyThreads(0x002DF508).addBusy(this);
    }
    return true;
}
bool SaveThread::askFormat() { return ask(1); }
bool SaveThread::askMount() { return ask(2); }
bool SaveThread::askLoad() { return ask(3); }
bool SaveThread::askWriteSlot() { return ask(5); }
bool SaveThread::askWriteCommon() { return ask(6); }

// 0x0025C280: states 7 and up do nothing, as 0 does.
void SaveThread::work() {
    switch (state) {
    case 1: formatState(); break;
    case 2: mountState(); break;
    case 3: loadState(); break;
    case 4: newSaveState(); break;
    case 5: writeSlotState(); break;
    case 6: writeCommonState(); break;
    default: break;
    }
}

// State 1 (0x0025C2B4): the archive formatted with 4 files, 1 directory and duplicated data; then mounted. Either
// way, with a StreetPass object made, its message box is opened, emptied and closed (0x00152218 runs on into 0x00152220).
void SaveThread::formatState() {
    if (!fs_result::failed(saveFileSystem().format(4, 1, true)))
        state = 2;
    if (StreetPass::sInstance)
        StreetPass::sInstance->emptyBox();
}

// 0x0025C4BC: the archive mounted, or, when it is not formatted or its format is bad (descriptions 0x154 to 0x18F),
// formatted and mounted again; another failure is fatal, and a format that fails is fatal with its result. A second
// mount that fails leaves the state 2, so the next work tries again.
void SaveThread::mountState() {
    SaveFileSystem& fs = saveFileSystem();
    const uint32_t result = fs.mount(kArchive);
    if (!fs_result::failed(result)) {
        state = 3;
        return;
    }
    if (fsIn(result, 0x154, 0x167) || fsIn(result, 0x168, 0x185) || fsIn(result, 0x186, 0x18F)) {
        const uint32_t formatted = fs.format(4, 1, true);
        if (fs_result::failed(formatted))
            sdk::fatalError("the save data could not be formatted", formatted);
        if (!fs_result::failed(fs.mount(kArchive)))
            state = 3;
        return;
    }
    // Descriptions 0xE6 to 0x153 and every other failure reach the same fatal error (twice in the original's code: the
    // first never returns).
    sdk::fatalError("the save data could not be mounted", result);
}

// 0x0025C9CC: the common file and the three slots read into the save data. A file that cannot be opened or read, a
// common file whose CRC or version (4) is wrong, a slot not read whole or whose first part's CRC is wrong: state 4, a
// new save. A slot's second part with a wrong CRC is made empty (0x00256810), its third cleared; each part's CRC is
// stored back as computed, so a wrong one is replaced. Done: the common part's word +0x9C0 of the save data set to 6,
// the state 0, the thread out of the busy array and waiting after its work.
void SaveThread::loadState() {
    SaveFileSystem& fs = saveFileSystem();
    SaveData& save = saveData(0x0025CB34);
    FsFile file;
    {
        const Path path = commonPath();
        const std::u16string path16 = fsPath16(path.text);
        file.position = 0;   // the file's other words cleared before the open, as the state does
        file.size = 0;
        if (fs_result::failed(fs.openFile(&file.handle, path16.c_str(), 1))) {
            state = 4;
            closeFile(file, 0x0025CB18);
            return;
        }
        // The read asks for a slot's size into the common part's 0x200 bytes: a file longer than 0x200 would fill the
        // dirty words, the ids and then whatever follows the singleton on the heap. FIX (A): the bytes past the
        // singleton are dropped (docs/fixes.md).
        static uint8_t buffer[kSlotSize];
        int32_t got = 0;
        const uint32_t result = fs.read(&file, &got, buffer, kSlotSize);
        if (fs_result::failed(result)) {
            state = 4;
            closeFile(file, 0x0025CB18);
            return;
        }
        if (got > 0)
            std::memcpy(save.files.common, buffer, static_cast<uint32_t>(got) < kCommonToEnd ? got : kCommonToEnd);
        closeFile(file, 0x0025CB94);
    }
    uint8_t* common = save.files.common;
    const uint32_t stored = get32(common + 0x1FC);
    const uint32_t crc = crc32(common, 0x1FC);
    put32(common + 0x1FC, crc);
    if (crc != stored || get32(common) != 4) {
        state = 4;
        closeFile(file, 0x0025CB18);
        return;
    }
    for (uint32_t i = 0; i < 3; ++i) {
        const Path path = slotPath(i);
        const std::u16string path16 = fsPath16(path.text);
        file.position = 0;
        file.size = 0;
        if (fs_result::failed(fs.openFile(&file.handle, path16.c_str(), 1))) {
            state = 4;
            closeFile(file, 0x0025CB18);
            return;
        }
        uint8_t* slot = save.files.slots[i].bytes();
        int32_t got = 0;
        fs.read(&file, &got, slot, kSlotSize);   // its result is not looked at: the count is
        closeFile(file, 0x0025CD38);
        if (got != static_cast<int32_t>(kSlotSize)) {
            state = 4;
            closeFile(file, 0x0025CB18);
            return;
        }
        const uint32_t first = get32(slot + 0xDFC);
        const uint32_t firstCrc = crc32(slot, 0xDFC);
        put32(slot + 0xDFC, firstCrc);
        const bool good = first == firstCrc;
        if (good) {
            uint8_t* second = slot + 0xE00;
            const uint32_t was = get32(second + 0x5FC);
            const uint32_t now = crc32(second, 0x5FC);
            put32(second + 0x5FC, now);
            if (was != now)
                save.files.slots[i].clearSecondPart();
            uint8_t* third = slot + 0x1400;
            const uint32_t wasThird = get32(third + 0x1FC);
            const uint32_t nowThird = crc32(third, 0x1FC);
            put32(third + 0x1FC, nowThird);
            if (wasThird != nowThird) {
                mem_clr(third, 0x200);
                sealPart(third, 0x1FC);
            }
        }
        if (!good) {
            state = 4;
            closeFile(file, 0x0025CB18);
            return;
        }
        save.files.m440C[i] |= 8;
    }
    save.m9C0 = 6;
    state = 0;
    busyThreads(0x0025CE98).removeBusy(this);
    waitAfterWork = 1;
    closeFile(file, 0x0025CB18);
}

// 0x006522F4: a slot's file made (0x1604 bytes) and written whole from `data`. A file that is there is deleted and made
// again; a create failing with descriptions 0x186 to 0x18F sends the thread to state 1 (format) with +0x9C0 of the save
// data 5, and nothing is written. Any other failure goes on to the write.
void SaveThread::makeSlotFile(const char* path, const uint8_t* data) {
    SaveFileSystem& fs = saveFileSystem();
    SaveData& save = saveData(0x00652304);
    const std::u16string path16 = fsPath16(path);
    fs.checkReady();
    const uint32_t made = fs.createFile(path16.c_str(), kSlotSize);
    if (fs_result::failed(made) && !fsIn(made, 0x64, 0xB3)) {
        if (fsIn(made, 0x186, 0x18F)) {
            state = 1;
            save.m9C0 = 5;
            return;
        }
        if (fsIn(made, 0xB4, 0xC7)) {
            fs.checkReady();
            if (!fs_result::failed(fs.deleteFile(path16.c_str()))) {
                fs.checkReady();
                fs.createFile(path16.c_str(), kSlotSize);
            }
        }
    }
    FsFile file;
    if (!fs_result::failed(fs.openStream(&file, path, true))) {
        int32_t done = 0;
        fs.write(&file, &done, data, kSlotSize, true);
    }
    closeFile(file, 0x006525CC);
}

// 0x0025CF08: a new save (0x0029386C) made in memory and +0x9BA of the save data set; the common file made (0x200 bytes)
// and written, with the same handling of a create's failures as 0x006522F4; each slot's file made and written by
// 0x006522F4; then the end of a save, and +0x9B8 of the save data set.
void SaveThread::newSaveState() {
    SaveFileSystem& fs = saveFileSystem();
    SaveData& save = saveData(0x0025CF14);
    save.files.makeNew();
    save.m9B8[2] = 1;   // +0x9BA
    const Path path = commonPath();
    const std::u16string path16 = fsPath16(path.text);
    fs.checkReady();
    const uint32_t made = fs.createFile(path16.c_str(), kCommonSize);
    bool writeCommon = true;
    if (fs_result::failed(made) && !fsIn(made, 0x64, 0xB3)) {
        if (fsIn(made, 0x186, 0x18F)) {
            state = 1;
            save.m9C0 = 5;
            writeCommon = false;
        } else if (fsIn(made, 0xB4, 0xC7)) {
            fs.checkReady();
            if (!fs_result::failed(fs.deleteFile(path16.c_str()))) {
                fs.checkReady();
                fs.createFile(path16.c_str(), kCommonSize);
            }
        }
    }
    if (writeCommon) {
        FsFile file;
        if (!fs_result::failed(fs.openStream(&file, path.text, true))) {
            int32_t done = 0;
            fs.write(&file, &done, save.files.common, kCommonSize, true);
        }
        closeFile(file, 0x0025D258);
        closeFile(file, 0x0025D280);
    }
    for (uint32_t i = 0; i < 3; ++i) {
        const Path slot = slotPath(i);
        makeSlotFile(slot.text, save.files.slots[i].bytes());
    }
    endSave(true);
    save.m9B8[0] = 1;   // +0x9B8
}

// 0x0025C5FC: the current slot's parts marked in its dirty word (bits 0 to 2; the word at +0x4DD8 of the save data, by
// the index at +0x9BC) written from the slot +0x14 points to: all three in one write, the first two in one, or each
// sought and written and then flushed; then the common file rewritten whole with the slot's index (unless +0x9C4) and its CRC; then the
// end of a save. With no part marked, only the end. The slot's file is made by 0x006522F4 when it does not open, and
// opened again; the writes' results and the second open's are not looked at.
void SaveThread::writeSlotState() {
    SaveFileSystem& fs = saveFileSystem();
    SaveData& save = saveData(0x0025C614);
    const uint32_t index = save.currentIndex;
    if (index >= 3)   // the game sets it from 0 to 2; a larger one would read past the dirty words (FIX (A))
        originalFaults(0x0025C62C, "a slot index past the three slots: its dirty word is read past them");
    const uint8_t* data = save.current->bytes();
    const uint32_t dirty = save.files.m440C[index];
    const Path path = slotPath(index);
    if (dirty & 7) {
        FsFile file;
        if (fs_result::failed(fs.openStream(&file, path.text, false))) {
            makeSlotFile(path.text, save.files.slots[index].bytes());
            fs.openStream(&file, path.text, false);
        }
        int32_t done = 0;
        // A whole write is flushed by itself and skips the flush below (0x0025C8A8 and 0x0025C8D0 go back to 0x0025C7CC).
        if ((dirty & 7) == 7) {
            fs.write(&file, &done, data, kSlotSize, true);
        } else if ((dirty & 3) == 3) {
            fs.write(&file, &done, data, 0x1400, true);
        } else {
            if (dirty & 1) {
                fs.seek(&file, 0, 0);
                fs.write(&file, &done, data, 0xE00, false);
            }
            if (dirty & 2) {
                fs.seek(&file, 0xE00, 0);
                fs.write(&file, &done, data + 0xE00, 0x600, false);
            }
            if (dirty & 4) {
                fs.seek(&file, 0x1400, 0);
                fs.write(&file, &done, data + 0x1400, 0x200, false);
            }
            fs.flush(&file);
        }
        closeFile(file, 0x0025C7E0);
        const Path common = commonPath();
        fs.openStream(&file, common.text, false);
        uint8_t* part = save.files.common;
        if (!save.m9C4)
            put32(part + 4, index);
        sealPart(part, 0x1FC);
        fs.write(&file, &done, part, kCommonSize, true);
        closeFile(file, 0x0025C880);
    }
    endSave(false);
}

// 0x0025C32C: the common file written whole with its CRC (when it opens), then the end of a save, then the file closed.
void SaveThread::writeCommonState() {
    SaveFileSystem& fs = saveFileSystem();
    SaveData& save = saveData(0x0025C344);
    const Path path = commonPath();
    FsFile file;
    if (!fs_result::failed(fs.openStream(&file, path.text, false))) {
        uint8_t* part = save.files.common;
        sealPart(part, 0x1FC);
        int32_t done = 0;
        fs.write(&file, &done, part, kCommonSize, true);
    }
    endSave(false);
    closeFile(file, 0x0025C42C);
}

// 0x0025C92C: the archive committed. Done: state 0. A failure with descriptions 0x64 to 0xB3 leaves the state, so the
// work runs again when the thread is resumed; any other is fatal. Then +0x9C0 of the save data is 6 after a new save
// (`made`) and 0xA otherwise, the thread leaves the busy array and waits after its work.
void SaveThread::endSave(bool made) {
    SaveData& save = saveData(0x0025C93C);
    const uint32_t result = saveFileSystem().commit(kArchive);
    if (!fs_result::failed(result))
        state = 0;
    else if (!fsIn(result, 0x64, 0xB3))
        sdk::fatalError("the save could not be committed", result);
    save.m9C0 = made ? 6 : 0xA;
    busyThreads(0x0025C9AC).removeBusy(this);
    waitAfterWork = 1;
}

}  // namespace albw
