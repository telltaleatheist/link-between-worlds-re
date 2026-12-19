// sead's file-device manager as the start-up makes it: the RomFS mounted, and the main device made and mounted under
// the empty name (docs/native-objects.md, "The start-up"). Class names follow sead's where the binary's strings and
// layouts match it; the two inside the main device are named for what they hold (the binary has no type names).
#ifndef ALBW_GAME_SEAD_FILE_DEVICE_H
#define ALBW_GAME_SEAD_FILE_DEVICE_H

#include <cstdint>

#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {

class Heap;

// sead::FileDevice (vtable 0x006F4E30): a named source of files.
class FileDevice : public IDisposer {
public:
    // What a read is given and gives back (0x28 bytes on the original's stack: 0x0049A778 and 0x0048E4B4 build
    // one). The names follow sead's LoadArg where the uses agree; the device's own read is not ported, so how it uses
    // the words from +0x08 to +0x18 is not checked.
    struct LoadArg {
        SafeString path;              // +0x00
        uint8_t* buffer = nullptr;    // +0x08: where to read to (null: a buffer from `heap`)
        uint32_t bufferSize = 0;      // +0x0C
        Heap* heap = nullptr;         // +0x10
        int32_t alignment = 0;        // +0x14
        uint32_t m18 = 0;             // +0x18
        uint32_t readSize = 0;        // +0x1C: given back, how many bytes were read
        uint32_t roundupSize = 0;     // +0x20: given back
        int8_t needUnload = 0;        // +0x24: given back, whether the bytes go back to their heap with their owner
    };

    // The constructor inlined in 0x0010D78C and 0x0010CAE0: the device joins no list, takes `driveName` (at most 31
    // characters) and allows access.
    FileDevice(const SafeString& driveName_, uint32_t address3ds);

    // 0x00489CE0: whether the file is there, through the device's own check (slot +0x4C), when the device allows
    // access and there is a place for the answer; 0 otherwise.
    uint32_t tryIsExistFile(int8_t* isExist, const SafeString& path);
    // Slot +0x4C: whether the device has the file (0x00499974 for the base and the "ctr" device). Not ported: stops
    // the program.
    virtual uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path);
    // 0x00489F08: the file's bytes, read by the device's own read (slot +0x28) when the device allows access; null
    // otherwise.
    uint8_t* tryLoad(LoadArg& arg);
    // Slot +0x28: the device's read (0x00489D04 for the base, the "ctr" device and the main device). Not ported: stops
    // the program.
    virtual uint8_t* doLoad_(LoadArg& arg);

    TListMember<FileDevice> listNode;   // +0x10: its place in the manager's list of mounted devices
    FixedSafeString<32> driveName;      // +0x20
    uint8_t permission = 1;             // +0x4C
};

// The device the main device works through (vtable 0x006F7140 for its base, 0x006F53F0 for itself, 0x58 bytes),
// made with the name "ctr" (0x0010D8F4).
class CtrFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x58;
    CtrFileDevice(const SafeString& driveName_, uint32_t address3ds);   // 0x0010CAE0, then the final vtable
    ~CtrFileDevice() override;   // 0x0048A130 (vtable slot 0): not ported, stops the program

    uint32_t m50 = 0;   // +0x50
    uint8_t m54 = 0;    // +0x54
};

// sead::MainFileDevice (vtable 0x006F58A8, 0x54 bytes), named "main" (0x0010D8D4).
class MainFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x54;
    MainFileDevice(Heap* heap, uint32_t address3ds);   // 0x0010D78C
    ~MainFileDevice() override;   // 0x0049048C (vtable slot 0): not ported, stops the program

    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;   // 0x00489CD8: not ported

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
    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;   // 0x0048C590: not ported
    uint8_t* doLoad_(LoadArg& arg) override;                                      // 0x0048C5C0: not ported

    PtrArray<FileDevice> devices;   // +0x50
    uint32_t m5C = 0;               // +0x5C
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
