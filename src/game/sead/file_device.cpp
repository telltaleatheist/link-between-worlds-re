// sead's file-device manager's start-up and the devices' reads, decompiled by hand (docs/file-devices.md).
#include "game/sead/file_device.h"

#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/rom_fs.h"
#include "game/sead/heap.h"

namespace sead {

namespace {
const char kMainDriveName[] = "main";   // 0x0010D8D4
const char kCtrDriveName[] = "ctr";     // 0x0010D8F4
const char kAnyDriveName[] = "any";     // 0x001095D0
}  // namespace

FileDeviceMgr* FileDeviceMgr::sInstance;
SingletonDisposer<FileDeviceMgr>* FileDeviceMgr::sSingletonDisposer_;

FileDevice::FileDevice(const SafeString& driveName_, uint32_t address3ds) : IDisposer(address3ds), listNode(this) {
    driveName.copy(driveName_);
}

CtrFileDevice::CtrFileDevice(const SafeString& driveName_, uint32_t address3ds) : FileDevice(driveName_, address3ds) {}

CtrFileDevice::~CtrFileDevice() {
    albw::notPorted(0x0048A130);
}

// 0x0010D78C sead::MainFileDevice::MainFileDevice
MainFileDevice::MainFileDevice(Heap* heap, uint32_t address3ds) : FileDevice(SafeString(kMainDriveName), address3ds) {
    void* block = allocFromHeap(CtrFileDevice::k3dsSize, heap, 4, sizeof(CtrFileDevice));
    fileDevice = block ? new (block) CtrFileDevice(SafeString(kCtrDriveName), Heap::address3ds(block)) : nullptr;
}

MainFileDevice::~MainFileDevice() {
    albw::notPorted(0x0049048C);
}

// 0x0010949C
AnyFileDevice::AnyFileDevice(int32_t maxDevices, Heap* heap, int32_t alignment, uint32_t address3ds)
    : FileDevice(SafeString(kAnyDriveName), address3ds) {
    devices.ptrNum = 0;
    devices.ptrNumMax = 0;
    devices.ptrs = nullptr;
    devices.allocBuffer(maxDevices, heap, alignment);
}

AnyFileDevice::~AnyFileDevice() {
    albw::notPorted(0x0048C678);
}

// 0x00109470
bool AnyFileDevice::addDevice(FileDevice* device) {
    if (devices.ptrNum >= devices.ptrNumMax)
        return false;
    devices.ptrs[devices.ptrNum] = device;
    devices.ptrNum += 1;
    return true;
}

FileDeviceMgr* FileDeviceMgr::instance() { return sInstance; }

// 0x0010C930 sead::FileDeviceMgr::createInstance. With no room the instance stays null.
FileDeviceMgr* FileDeviceMgr::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(FileDeviceMgr));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        FileDeviceMgr* mgr = new (block) FileDeviceMgr(heap, Heap::address3ds(block));
        sSingletonDisposer_ = &mgr->singletonDisposer;
        sInstance = mgr;
    }
    return sInstance;
}

// sead::FileDeviceMgr::FileDeviceMgr, inlined in 0x0010C930: with a heap manager, the RomFS mounted with work
// memory from the heap holding the manager, then the main device made there, mounted and made the default.
FileDeviceMgr::FileDeviceMgr(Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    if (!HeapMgr::sInstance)
        return;
    Heap* heap = HeapMgr::findContainHeap(address3ds);
    nn::fs::Initialize();
    romWorkSize = nn::fs::GetRomRequiredMemorySize(kRomMaxFile, kRomMaxDirectory, true);
    romWorkMemory = allocFromHeap(romWorkSize, heap, 4, romWorkSize);
    nn::fs::MountRom(kRomMaxFile, kRomMaxDirectory, romWorkMemory, romWorkSize, true);   // its result is not read
    void* block = allocFromHeap(MainFileDevice::k3dsSize, heap, 4, sizeof(MainFileDevice));
    mainDevice = block ? new (block) MainFileDevice(heap, Heap::address3ds(block)) : nullptr;
    if (!mainDevice)
        albw::originalFaults(0x0010D744, "no room for the main file device: its list node is read at 0x1C");
    mount(mainDevice, SafeString::cEmptyString);
    defaultDevice = mainDevice;
}

// 0x0010D638 sead::FileDeviceMgr::mount
void FileDeviceMgr::mount(FileDevice* device, const SafeString& name) {
    if (!name.isEqual(SafeString::cEmptyString))
        device->driveName.copy(name);
    devices.pushBackMember(&device->listNode);
}

// 0x0048E43C past its check: the manager's destructor deletes the main device and unmounts the RomFS; not ported.
void FileDeviceMgr::deleteSingleton_() {
    albw::notPorted(0x0048E43C);
}

// 0x00489CE0
uint32_t FileDevice::tryIsExistFile(int8_t* isExist, const SafeString& path) {
    if (!permission || !isExist)
        return 0;
    return doIsExistFile_(isExist, path);
}

// 0x00489F08
uint8_t* FileDevice::tryLoad(LoadArg& arg) {
    if (!permission)
        return nullptr;
    return doLoad_(arg);
}

// 0x0048A134
FileDevice::~FileDevice() {
    if (FileDeviceMgr::sInstance)
        FileDeviceMgr::sInstance->unmount(this);
}

// 0x00489F28
FileDevice* FileDevice::tryOpen(FileHandle* handle, const SafeString& path, int32_t mode, uint32_t divSize) {
    if (!permission || !handle)
        return nullptr;
    handle->divSize = divSize;
    FileDevice* device = doOpen_(handle, path, mode);
    handle->device = device;
    if (device)
        handle->originalDevice = this;
    return device;
}

// 0x0048A08C
bool FileDevice::tryClose(FileHandle* handle) {
    if (!permission || !handle || !isMatchDevice_(handle) || !doClose_(handle))
        return false;
    handle->device = nullptr;
    handle->originalDevice = nullptr;
    return true;
}

// 0x00489CB0
bool FileDevice::tryGetFileSize(uint32_t* size, FileHandle* handle) {
    if (!permission || !handle || !size)
        return false;
    return doGetFileSize_(size, handle);
}

// 0x0010CE7C, then 0x00489D04's own stores
FileHandle::FileHandle() : IDisposer(0u) {}

// 0x0048A1AC
uint32_t FileHandle::read(uint8_t* buffer, uint32_t size) {
    if (!device)
        return 0;
    uint32_t readSize = 0;
    device->tryRead(&readSize, this, buffer, size);
    return readSize;
}

// 0x0048A218 sead::FileHandle::~FileHandle
FileHandle::~FileHandle() {
    FileDevice* opener = originalDevice;
    if (opener && opener->permission && opener->isMatchDevice_(this) && opener->doClose_(this)) {
        device = nullptr;
        originalDevice = nullptr;
    }
}

// 0x0057D244 sead::FileDevice::isMatchDevice_
bool FileDevice::isMatchDevice_(const FileHandle* handle) const { return handle->device == this; }

// 0x0057D224 sead::FileDevice::isAvailable
bool FileDevice::isAvailable() {
    if (!permission)
        return false;
    return isAvailable_();
}

// 0x00489D04 sead::FileDevice::doLoad_
uint8_t* FileDevice::doLoad_(LoadArg& arg) {
    if (arg.buffer && arg.bufferSize == 0)
        return nullptr;
    FileHandle handle;
    if (!permission)
        return nullptr;
    handle.divSize = arg.divSize;
    handle.device = doOpen_(&handle, arg.path, 0);
    if (!handle.device)
        return nullptr;
    handle.originalDevice = this;
    uint32_t fileSize = 0;
    if (!permission || !doGetFileSize_(&fileSize, &handle) || fileSize == 0)
        return nullptr;
    uint32_t bufferSize = arg.bufferSize;
    if (bufferSize == 0)
        bufferSize = (fileSize + 0x1F) & ~0x1Fu;
    else if (fileSize > bufferSize)
        return nullptr;
    uint8_t* buffer = arg.buffer;
    bool allocated = false;
    if (!buffer) {
        // At least 32 bytes either way: the size compared signed, so -0x80000000 (its own magnitude) gives 32 too.
        const int32_t sign = arg.alignment >= 0 ? 1 : -1;
        int32_t magnitude = int32_t(uint32_t(arg.alignment ^ (arg.alignment >> 31)) - uint32_t(arg.alignment >> 31));
        if (magnitude <= 0x20)
            magnitude = 0x20;
        buffer = static_cast<uint8_t*>(allocFromHeap(bufferSize, arg.heap, int32_t(uint32_t(sign) * uint32_t(magnitude)),
                                                     bufferSize));
        allocated = true;
    }
    uint32_t readSize = 0;
    if (!tryRead(&readSize, &handle, buffer, bufferSize) || !permission || !isMatchDevice_(&handle) ||
        !doClose_(&handle)) {
        if (allocated)
            freeBlock(buffer);   // 0x0058FA08
        return nullptr;
    }
    handle.device = nullptr;
    handle.originalDevice = nullptr;
    arg.readSize = readSize;
    arg.roundupSize = bufferSize;
    arg.needUnload = allocated ? 1 : 0;
    return buffer;
}

// 0x00489F74 sead::FileDevice::tryRead
bool FileDevice::tryRead(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) {
    if (!permission || !handle || !isMatchDevice_(handle) || !buffer)
        return false;
    if (handle->divSize == 0)
        return doRead_(readSize, handle, buffer, size);
    uint32_t total = 0;
    int32_t left = int32_t(size);
    for (;;) {
        int32_t piece = int32_t(handle->divSize);
        if (piece > left)
            piece = left;
        uint32_t got = 0;
        if (!doRead_(&got, handle, buffer, uint32_t(piece))) {
            if (readSize)
                *readSize = total;
            return false;
        }
        total += got;
        if (uint32_t(piece) > got)
            break;
        left -= piece;
        buffer += got;
        if (left == 0)
            break;
    }
    if (readSize)
        *readSize = total;
    return true;
}

// 0x0057DE78
FileDevice* AnyFileDevice::findDevice(const SafeString& path) {
    for (int32_t i = 0; i < devices.ptrNum; ++i) {
        FileDevice* device = static_cast<FileDevice*>(devices.ptrs[i]);
        if (!device->isAvailable())
            continue;
        int8_t isExist = 0;
        device->tryIsExistFile(&isExist, path);
        if (isExist)
            return device;
    }
    return nullptr;
}

// 0x0048C590
uint32_t AnyFileDevice::doIsExistFile_(int8_t* isExist, const SafeString& path) {
    FileDevice* device = findDevice(path);
    found = device;
    *isExist = device ? 1 : 0;
    return 1;
}

// 0x0048C5C0
uint8_t* AnyFileDevice::doLoad_(LoadArg& arg) {
    FileDevice* device = findDevice(arg.path);
    if (!device)
        return nullptr;
    found = device;
    return device->tryLoad(arg);
}

// 0x0057DE24
bool AnyFileDevice::isMatchDevice_(const FileHandle* handle) const {
    for (int32_t i = 0; i < devices.ptrNum; ++i)
        if (static_cast<const FileDevice*>(devices.ptrs[i])->isMatchDevice_(handle))
            return true;
    return false;
}

// 0x0057DDE0
bool AnyFileDevice::isAvailable_() {
    for (int32_t i = 0; i < devices.ptrNum; ++i)
        if (static_cast<FileDevice*>(devices.ptrs[i])->isAvailable())
            return true;
    return false;
}

// 0x0048C5EC
FileDevice* AnyFileDevice::doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) {
    FileDevice* const device = findDevice(path);
    if (!device)
        return nullptr;
    found = device;
    return device->tryOpen(handle, path, mode, handle->divSize);
}

// The device whose file the handle is, kept at +0x5C. A handle of no device is given to that device's code as null, which
// reads its access byte: `at` is where.
FileDevice& AnyFileDevice::holderOf(const FileHandle* handle, uint32_t at) {
    found = handle->device;
    if (!found)
        albw::originalFaults(at, "a handle no device opened: its device's access byte read through null");
    return *found;
}

// 0x0048A07C, which runs on into 0x0048A08C
bool AnyFileDevice::doClose_(FileHandle* handle) { return holderOf(handle, 0x0048A094).tryClose(handle); }

// 0x0048C630
bool AnyFileDevice::doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) {
    return holderOf(handle, 0x00489F88).tryRead(readSize, handle, buffer, size);
}

// 0x00489CA0, which runs on into 0x00489CB0
bool AnyFileDevice::doGetFileSize_(uint32_t* size, FileHandle* handle) {
    return holderOf(handle, 0x00489CB0).tryGetFileSize(size, handle);
}

// The main device's slots ask its "ctr" device. The original reads that device's access byte or vtable through null
// when it has none: `inner` stops there with the address.
namespace {
CtrFileDevice& inner(const MainFileDevice* main, uint32_t faultAt) {
    if (!main->fileDevice)
        albw::originalFaults(faultAt, "no device inside the main device: it is read through null");
    return *main->fileDevice;
}
}  // namespace

// 0x0057E9E4
bool MainFileDevice::isMatchDevice_(const FileHandle* handle) const {
    return inner(this, 0x0057E9E8).isMatchDevice_(handle);
}
// 0x0057D21C, which runs on into 0x0057D224
bool MainFileDevice::isAvailable_() { return inner(this, 0x0057D224).isAvailable(); }
// 0x00490408
FileDevice* MainFileDevice::doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) {
    return inner(this, 0x00489F34).tryOpen(handle, path, mode, handle->divSize);
}
// 0x00490438
bool MainFileDevice::doClose_(FileHandle* handle) { return inner(this, 0x0048A094).tryClose(handle); }
// 0x00490420
bool MainFileDevice::doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) {
    return inner(this, 0x00489F88).tryRead(readSize, handle, buffer, size);
}
// 0x00490400
bool MainFileDevice::doGetFileSize_(uint32_t* size, FileHandle* handle) {
    return inner(this, 0x00489CB0).tryGetFileSize(size, handle);
}
// 0x00489CD8, which runs on into 0x00489CE0
uint32_t MainFileDevice::doIsExistFile_(int8_t* isExist, const SafeString& path) {
    return inner(this, 0x00489CE0).tryIsExistFile(isExist, path);
}

namespace {

using albw::FsFile;
using albw::fs_result::failed;

// 0x004994FC with the format L"%s:/%s" (0x00499B8C) over the drive and the path, as 0x00499AF0 and 0x00499B9C build
// it: a 256-unit string, each byte one unit (the paths are ASCII), cut at 255 units when longer.
void romPath(char16_t (&out)[256], const SafeString& path) {
    std::size_t n = 0;
    auto put = [&](const char* s) {
        for (; *s && n < 255; ++s)
            out[n++] = char16_t(static_cast<uint8_t>(*s));
    };
    put(CtrFileDevice::mountName());
    put(":/");
    put(path.cstr());
    out[n] = 0;
    out[255] = 0;   // 0x00691BE8: the wide string's last unit made 0
}

// 0x00499AF0: the folder at the path opened (0x003C8AF8).
uint32_t openDirectory(uint32_t* directory, const SafeString& path) {
    char16_t text[256];
    romPath(text, path);
    return albw::romFileSystem().openDirectory(directory, text);
}

// 0x00499B9C: the stream's file set to nothing, then the file at the path opened (0x003C8874) with nn::fs's mode.
uint32_t openStream(FsFile& file, const SafeString& path, uint32_t mode) {
    char16_t text[256];
    romPath(text, path);
    file.size = 0;
    file.position = 0;
    return albw::romFileSystem().openFile(&file.handle, text, mode);
}

// The description range a folder's open is "not found" in (0x00499974).
bool notFound(uint32_t result) {
    const uint32_t description = albw::fs_result::description(result);
    return albw::fs_result::module(result) == albw::fs_result::kModuleFs && description >= 100 && description <= 179;
}

}  // namespace

CtrFileDevice::Stream& CtrFileDevice::stream(FileHandle* handle) {
    static_assert(sizeof(Stream) <= sizeof(handle->handleBuffer), "the stream fits the handle's buffer");
    return *reinterpret_cast<Stream*>(handle->handleBuffer);
}

// 0x0057FA9C: the archive's root folder opened and closed again.
bool CtrFileDevice::isAvailable_() {
    uint32_t directory = 0;
    lastResult = openDirectory(&directory, SafeString(""));
    const bool ok = !failed(lastResult);
    albw::romFileSystem().closeDirectory(directory);   // 0x003C8AB4
    return ok;
}

// 0x00499974: a folder at the path is not a file; otherwise the path is a file when it opens as one.
uint32_t CtrFileDevice::doIsExistFile_(int8_t* isExist, const SafeString& path) {
    uint32_t directory = 0;
    lastResult = openDirectory(&directory, path);
    if (notFound(lastResult) || !failed(lastResult)) {
        *isExist = 0;
        albw::romFileSystem().closeDirectory(directory);
        return 1;
    }
    FsFile file;
    lastResult = openStream(file, path, 1);
    const bool opened = !failed(lastResult);
    *isExist = opened ? 1 : 0;
    albw::romStreamFinalize(file, 0x003C7ACC);   // 0x003C7AB0
    albw::romFileSystem().closeDirectory(directory);
    return opened ? 1 : 0;
}

// 0x00499C60
FileDevice* CtrFileDevice::doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) {
    uint32_t fsMode = 1;   // read
    if (mode == 1 || mode == 3)
        fsMode = 6;   // write and create
    else if (mode == 2)
        fsMode = 3;   // read and write
    int8_t isExist = 0;
    if (!doIsExistFile_(&isExist, path))
        return nullptr;
    if (mode == 3 && isExist)
        return nullptr;
    Stream& s = *new (handle->handleBuffer) Stream();
    lastResult = openStream(s.file, path, fsMode);
    if (failed(lastResult))
        return nullptr;
    s.mode = uint8_t(mode);
    return this;
}

// 0x00499DF8
bool CtrFileDevice::doClose_(FileHandle* handle) {
    Stream& s = stream(handle);
    bool ok = true;
    if (s.mode == 1 || s.mode == 2) {
        lastResult = albw::romFileSystem().flush(&s.file);   // 0x003C8BA4
        ok = !failed(lastResult);
    }
    albw::romStreamFinalize(s.file, 0x00499E40);   // its own teardown, then 0x003C7AB0's (nothing left)
    return ok;
}

// 0x00499D80
bool CtrFileDevice::doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) {
    Stream& s = stream(handle);
    if (s.mode == 1 || s.mode == 3)
        return false;
    int32_t done = 0;
    lastResult = albw::romFileSystem().read(&s.file, &done, buffer, size);   // 0x003C9C94
    if (done < 0)
        return false;
    if (readSize)
        *readSize = uint32_t(done);
    return !failed(lastResult);
}

// 0x0049991C
bool CtrFileDevice::doGetFileSize_(uint32_t* size, FileHandle* handle) {
    int64_t got = 0;
    lastResult = albw::romStreamSize(stream(handle).file, &got);
    if (got < 0)
        return false;
    *size = uint32_t(got);
    return !failed(lastResult);
}

// 0x0057E254. The drive names are made sure of their end first (each device's twice, as the original calls it).
FileDevice* FileDeviceMgr::findDevice(FixedSafeString<32>& drive) {
    for (const ListNode* node = devices.front(); node != devices.end(); node = node->next) {
        FileDevice* device = static_cast<const TListNode<FileDevice>*>(node)->data;
        device->driveName.assureTermination();
        device->driveName.assureTermination();
        drive.assureTermination();
        if (SafeString(device->driveName.cstr()).isEqual(SafeString(drive.cstr())))
            return device;
    }
    return nullptr;
}

// 0x0057E2F8
FileDevice* FileDeviceMgr::findDeviceFromPath(FileDeviceMgr* mgr, const SafeString& path,
                                              FixedSafeString<256>* noDrivePath) {
    FixedSafeString<32> drive;
    FileDevice* device;
    if (getDrive(drive, path)) {
        if (!mgr)
            albw::originalFaults(0x0057E260, "no file-device manager: its devices are read at +0x14");
        device = mgr->findDevice(drive);
    } else {
        if (!mgr)
            albw::originalFaults(0x0057E360, "no file-device manager: its default device is read at +0x1C");
        device = mgr->defaultDevice;
        if (!device)
            return nullptr;
    }
    if (noDrivePath)
        removeDrive(*noDrivePath, path);
    return device;
}

// 0x0048E4B4
uint8_t* FileDeviceMgr::tryLoad(FileDeviceMgr* mgr, FileDevice::LoadArg& arg) {
    FixedSafeString<256> noDrivePath;
    FileDevice* device = findDeviceFromPath(mgr, arg.path, &noDrivePath);
    if (!device)
        return nullptr;
    FileDevice::LoadArg load = arg;
    noDrivePath.assureTermination();
    load.path = SafeString(noDrivePath.cstr());
    uint8_t* bytes = device->tryLoad(load);
    arg.readSize = load.readSize;
    arg.roundupSize = load.roundupSize;
    arg.needUnload = load.needUnload;
    return bytes;
}

// 0x0048E59C
FileDevice* FileDeviceMgr::tryOpen(FileDeviceMgr* mgr, FileHandle* handle, const SafeString& path, int32_t mode,
                                   uint32_t divSize) {
    FixedSafeString<256> noDrivePath;
    FileDevice* device = findDeviceFromPath(mgr, path, &noDrivePath);
    if (!device)
        return nullptr;
    noDrivePath.assureTermination();
    return device->tryOpen(handle, SafeString(noDrivePath.cstr()), mode, divSize);
}

// 0x0048E620
void FileDeviceMgr::unmount(FileDevice* device) {
    if (!device)
        albw::originalFaults(0x0048E638, "no device: its list node's list is read through null");
    if (device->listNode.list) {
        device->listNode.list = nullptr;
        device->listNode.erase_();
        --devices.count;
    }
    if (defaultDevice == device)
        defaultDevice = nullptr;
}

}  // namespace sead
