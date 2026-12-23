// sead's file-device manager as the start-up makes it: the RomFS mounted, and the main device made and mounted under
// the empty name (docs/native-objects.md, "The start-up"); and the devices' reads (docs/file-devices.md). Class names
// follow sead's where the binary's strings and layouts match it; the two inside the main device are named for what
// they hold (the binary has no type names).
#ifndef ALBW_GAME_SEAD_FILE_DEVICE_H
#define ALBW_GAME_SEAD_FILE_DEVICE_H

#include <cstdint>

#include "game/sdk/save_fs.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {

class Heap;
class FileDevice;

// sead::FileHandle (vtable 0x006F4EA8): an open file, on the stack of the read that opens it (0x00489D04). The 3DS
// address its disposer is given is 0: the main thread's stack is in no heap. (A sead thread's stack is a block of a
// heap, which would hold the handle's disposer while the read runs and let it go at its end; nothing looks meanwhile.)
class FileHandle : public IDisposer {
public:
    FileHandle();             // 0x0010CE7C, then the vtable, the two devices and the read's piece size cleared
    ~FileHandle() override;   // 0x0048A218: a file still open is closed by the device that opened it

    // 0x0048A1AC: up to `size` bytes read from the file into `buffer` (FileDevice::tryRead on the handle's device);
    // how many, 0 when the handle has no device.
    uint32_t read(uint8_t* buffer, uint32_t size);

    FileDevice* device = nullptr;           // +0x10: the device whose file it is
    FileDevice* originalDevice = nullptr;   // +0x14: the device asked to open it
    alignas(8) uint8_t handleBuffer[0x20] = {};   // +0x18: the device's own (CtrFileDevice: its stream)
    uint32_t divSize = 0;                   // +0x38: a read's piece size (0: one piece)
};

// sead::FileDevice (vtable 0x006F4E30): a named source of files.
class FileDevice : public IDisposer {
public:
    // What a read is given and gives back (0x28 bytes on the original's stack: 0x0049A778 and 0x0048E4B4 build
    // one). The names follow sead's LoadArg where the uses agree.
    struct LoadArg {
        SafeString path;              // +0x00
        uint8_t* buffer = nullptr;    // +0x08: where to read to (null: a buffer from `heap`)
        uint32_t bufferSize = 0;      // +0x0C: its size (0 with a buffer: nothing is read)
        Heap* heap = nullptr;         // +0x10: the heap a buffer is taken from (the current heap when null)
        int32_t alignment = 0;        // +0x14: that buffer's alignment (at least 32 either way; negative: from the end)
        uint32_t divSize = 0;         // +0x18: the read's piece size (0: one piece)
        uint32_t readSize = 0;        // +0x1C: given back, how many bytes were read
        uint32_t roundupSize = 0;     // +0x20: given back, the buffer's size
        int8_t needUnload = 0;        // +0x24: given back, whether the bytes go back to their heap with their owner
    };

    // The constructor inlined in 0x0010D78C and 0x0010CAE0: the device joins no list, takes `driveName` (at most 31
    // characters) and allows access.
    FileDevice(const SafeString& driveName_, uint32_t address3ds);

    // 0x00489CE0: whether the file is there, through the device's own check (slot +0x4C), when the device allows
    // access and there is a place for the answer; 0 otherwise.
    uint32_t tryIsExistFile(int8_t* isExist, const SafeString& path);
    // 0x0048A134: the device leaves the manager's list when there is a manager.
    ~FileDevice() override;

    // Slot +0x4C: whether the device has the file (into `isExist`); 0 when it could not tell.
    virtual uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) = 0;
    // 0x00489F28: the file opened into `handle` (slot +0x2C) with `mode`, reads in pieces of `divSize`, when the
    // device allows access; the device whose file it is (the handle's +0x10, and this device its +0x14) or null.
    FileDevice* tryOpen(FileHandle* handle, const SafeString& path, int32_t mode, uint32_t divSize);
    // 0x0048A08C: the handle's file closed (slot +0x30) when the device allows access and the file is its own, the
    // handle's devices then cleared; false otherwise.
    bool tryClose(FileHandle* handle);
    // 0x00489CB0: the open file's size (slot +0x48) when the device allows access and both are given; false
    // otherwise.
    bool tryGetFileSize(uint32_t* size, FileHandle* handle);
    // 0x00489F08: the file's bytes, read by the device's own read (slot +0x28) when the device allows access; null
    // otherwise.
    uint8_t* tryLoad(LoadArg& arg);
    // Slot +0x28, 0x00489D04 (the base's, the "ctr" device's and the main device's): the file opened, its size asked,
    // read whole into the argument's buffer or a buffer of its size rounded up to 32 bytes, and closed (see the doc).
    virtual uint8_t* doLoad_(LoadArg& arg);
    // 0x00489F74: `size` bytes read from the open file into `buffer` (in pieces of the handle's size when it has one,
    // until one comes back short), the count into `readSize` when given; false when the device allows no access, the
    // handle is not its own or there is no buffer (nothing written), or a piece's read fails (the count so far
    // written).
    bool tryRead(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size);
    // 0x0057D224: the device allows access and is ready (slot +0x24).
    bool isAvailable();

    // Slot +0x20, 0x0057D244: whether the handle's file is this device's.
    virtual bool isMatchDevice_(const FileHandle* handle) const;
    // Slot +0x24: whether the device can be read now.
    virtual bool isAvailable_() = 0;
    // Slot +0x2C: the file at `path` opened into `handle` with sead's mode (0 read, 1 write, 2 read and write, 3
    // create); the device whose file it is, or null.
    virtual FileDevice* doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) = 0;
    // Slot +0x30: the handle's file closed; false when that failed.
    virtual bool doClose_(FileHandle* handle) = 0;
    // Slot +0x34: up to `size` bytes read at the file's position, the count into `readSize` when given.
    virtual bool doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) = 0;
    // Slot +0x48: the open file's size.
    virtual bool doGetFileSize_(uint32_t* size, FileHandle* handle) = 0;

    TListMember<FileDevice> listNode;   // +0x10: its place in the manager's list of mounted devices
    FixedSafeString<32> driveName;      // +0x20
    uint8_t permission = 1;             // +0x4C
};

// The device the main device works through (vtable 0x006F7140 for its base, 0x006F53F0 for itself, 0x58 bytes),
// made with the name "ctr" (0x0010D8F4): the RomFS through nn::fs (game/sdk/rom_fs.h), every path given as
// "rom:/<path>".
class CtrFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x58;
    CtrFileDevice(const SafeString& driveName_, uint32_t address3ds);   // 0x0010CAE0, then the final vtable
    ~CtrFileDevice() override;   // 0x0048A130 (vtable slot 0): not ported, stops the program

    // What it keeps in a handle's buffer: nn::fs's file stream past its two vtables (+0x08) and sead's mode (+0x1C).
    struct Stream {
        albw::FsFile file;   // handle +0x20
        uint8_t mode = 0;    // handle +0x34
    };
    static Stream& stream(FileHandle* handle);
    // Slot +0x70, 0x0057E1C0: the archive's name.
    static const char* mountName() { return "rom"; }

    bool isAvailable_() override;                                                         // 0x0057FA9C
    FileDevice* doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) override;   // 0x00499C60
    bool doClose_(FileHandle* handle) override;                                               // 0x00499DF8
    bool doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) override;   // 0x00499D80
    bool doGetFileSize_(uint32_t* size, FileHandle* handle) override;                         // 0x0049991C
    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;               // 0x00499974

    uint32_t lastResult = 0;   // +0x50: the last nn::fs call's result
    uint8_t m54 = 0;           // +0x54
};

// sead::MainFileDevice (vtable 0x006F58A8, 0x54 bytes), named "main" (0x0010D8D4).
class MainFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x54;
    MainFileDevice(Heap* heap, uint32_t address3ds);   // 0x0010D78C
    ~MainFileDevice() override;   // 0x0049048C (vtable slot 0): not ported, stops the program

    // Its slots ask the "ctr" device inside it: whether the file is there (0x00489CE0), whether the handle is its
    // own, whether it is available (0x0057D224), and the open (0x00489F28, with the handle's piece size), read
    // (0x00489F74), close (0x0048A08C) and size (0x00489CB0).
    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;   // 0x00489CD8
    bool isMatchDevice_(const FileHandle* handle) const override;                 // 0x0057E9E4
    bool isAvailable_() override;                                                 // 0x0057D21C
    FileDevice* doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) override;   // 0x00490408
    bool doClose_(FileHandle* handle) override;                                               // 0x00490438
    bool doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) override;   // 0x00490420
    bool doGetFileSize_(uint32_t* size, FileHandle* handle) override;                         // 0x00490400

    CtrFileDevice* fileDevice = nullptr;   // +0x50: made in `heap` (the current heap when null)
};

// A device named "any" holding other devices (vtable 0x006F5160, 0x60 bytes), made by the resource root (0x00103E9C)
// over its "ctr" device. The name is ours, after its drive name.
class AnyFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x60;
    // 0x0010949C: room for `maxDevices`, the array's buffer from `heap` (the current heap when null).
    AnyFileDevice(int32_t maxDevices, Heap* heap, int32_t alignment, uint32_t address3ds);
    ~AnyFileDevice() override;   // 0x0048C678 (vtable slot 0): not ported, stops the program
    // 0x00109470: false when the array is full.
    bool addDevice(FileDevice* device);
    // 0x0057DE78: the first of its devices that is available (0x0057D224) and has the file, or null.
    FileDevice* findDevice(const SafeString& path);
    // 0x0048C590: whether one of its devices has the file (that device kept at +0x5C, or null); always 1.
    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;
    // 0x0048C5C0: the read of the first of its devices that has the file (kept at +0x5C), or null when none has it.
    uint8_t* doLoad_(LoadArg& arg) override;
    // Its other slots ask its devices: whether any of them has the handle's file, whether any can be read now, and the open
    // through the first that has the file (kept at +0x5C); the read, close and size go to the device that opened it.
    bool isMatchDevice_(const FileHandle* handle) const override;                 // 0x0057DE24
    bool isAvailable_() override;                                                 // 0x0057DDE0
    FileDevice* doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) override;   // 0x0048C5EC
    bool doClose_(FileHandle* handle) override;                                               // 0x0048A07C
    bool doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) override;   // 0x0048C630
    bool doGetFileSize_(uint32_t* size, FileHandle* handle) override;                         // 0x00489CA0

    PtrArray<FileDevice> devices;   // +0x50
    FileDevice* found = nullptr;    // +0x5C: the device the last check or read found

private:
    FileDevice& holderOf(const FileHandle* handle, uint32_t at);
};

// sead::FileDeviceMgr (0x28 bytes; its instance at 0x00714F90, its singleton disposer at +0x00 and 0x00714F94).
class FileDeviceMgr {
public:
    static constexpr uint32_t k3dsSize = 0x28;
    // What the RomFS mount is asked for (0x0010C9B8): 16 files and 16 folders open at once, with its cache.
    static constexpr int32_t kRomMaxFile = 16;
    static constexpr int32_t kRomMaxDirectory = 16;

    static FileDeviceMgr* instance();
    static FileDeviceMgr* createInstance(Heap* heap);   // 0x0010C930

    FileDeviceMgr(Heap* disposerHeap, uint32_t address3ds);   // inlined in 0x0010C930
    // 0x0010D638: the device takes `name` unless it is the empty string by its characters, and goes at the end of
    // the list of mounted devices.
    void mount(FileDevice* device, const SafeString& name);
    // 0x0048E4B4: the file's bytes, read through the device the path names (its drive, or the default device when it
    // has none) with the path given without its drive; null when there is no such device. The three words read
    // back come back into `arg`.
    static uint8_t* tryLoad(FileDeviceMgr* mgr, FileDevice::LoadArg& arg);
    // 0x0048E59C: the file opened through the device the path names (as tryLoad finds it) with the path given
    // without its drive; null when there is no such device or the open fails.
    static FileDevice* tryOpen(FileDeviceMgr* mgr, FileHandle* handle, const SafeString& path, int32_t mode,
                               uint32_t divSize);
    // 0x0048E620: the device taken out of the list of mounted devices (when it is in one), and no longer the
    // default device.
    void unmount(FileDevice* device);
    // 0x0057E2F8: the device for the path's drive (the text before its first ':'), or the default device when it has
    // none; with `noDrivePath`, the path without its drive put there (even when no device has that drive).
    static FileDevice* findDeviceFromPath(FileDeviceMgr* mgr, const SafeString& path,
                                          FixedSafeString<256>* noDrivePath);
    // 0x0057E254: the first mounted device whose drive name is `drive`, or null.
    FileDevice* findDevice(FixedSafeString<32>& drive);

    static FileDeviceMgr* sInstance;                                // 0x00714F90
    static SingletonDisposer<FileDeviceMgr>* sSingletonDisposer_;   // 0x00714F94
    static void deleteSingleton_();   // what 0x0048E43C does past its check: not ported, stops the program

    SingletonDisposer<FileDeviceMgr> singletonDisposer;   // +0x00
    ListImpl devices;                                     // +0x10
    FileDevice* defaultDevice = nullptr;                  // +0x1C
    MainFileDevice* mainDevice = nullptr;                 // +0x20
    void* romWorkMemory = nullptr;                        // +0x24: the RomFS mount's work memory
    uint32_t romWorkSize = 0;                             // what was asked for it (on the 3DS only nn::fs keeps it)
};

}  // namespace sead

#endif
