// sead's file-device manager's start-up, decompiled by hand.
#include "game/sead/file_device.h"

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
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

uint32_t FileDevice::doIsExistFile_(int8_t*, const SafeString&) { albw::notPorted(0x00499974); }
uint32_t MainFileDevice::doIsExistFile_(int8_t*, const SafeString&) { albw::notPorted(0x00489CD8); }
uint32_t AnyFileDevice::doIsExistFile_(int8_t*, const SafeString&) { albw::notPorted(0x0048C590); }

}  // namespace sead
