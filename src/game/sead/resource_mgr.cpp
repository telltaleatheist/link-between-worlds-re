// sead's resource manager's start-up, decompiled by hand.
#include "game/sead/resource_mgr.h"

#include "game/common/not_ported.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"

namespace sead {

namespace {
const char kNoExtension[1] = {'\0'};   // 0x0010D5C4
}  // namespace

ResourceMgr* ResourceMgr::sInstance;
SingletonDisposer<ResourceMgr>* ResourceMgr::sSingletonDisposer_;

DirectResourceFactory::~DirectResourceFactory() {
    albw::notPorted(0x00689574);
}

// 0x0048FBB4
LoadedResource::~LoadedResource() {
    if (flags & 1)
        freeBlock(data);   // 0x0058FA08
}

// 0x0048FB80 (and 0x0058FA4C, 0x00234A44, 0x002347C8 past their own parts, which the destructors hold)
void LoadedResource::destroy() {
    void* block = dynamic_cast<void*>(this);
    this->~LoadedResource();
    freeBlock(block);
}

// 0x0048FB48
void LoadedResource::create_(uint8_t*, uint32_t, Heap*) {}

// 0x0048FAF8
void LoadedResource::setBytes(uint8_t* bytes, uint32_t size, uint32_t roundup, bool needUnload, Heap* heap) {
    if (data)
        return;
    data = bytes;
    dataSize = size;
    roundupSize = roundup;
    flags = needUnload ? flags | 1u : flags & ~1u;
    create_(bytes, size, heap);
}

// 0x00689240
LoadedResource* NamedResourceFactory::newResource_(Heap* heap, int32_t alignment) {
    return albw::game_new_in<NamedResource>(heap, alignment);
}

// 0x00689544
LoadedResource* DirectResourceFactory::newResource_(Heap* heap, int32_t alignment) {
    return albw::game_new_in<LoadedResource>(heap, alignment);
}

// 0x00493250: the decompressor's own part, then its name "szs" (the SafeString literal at 0x00493370).
SZSDecompressor::SZSDecompressor(uint32_t address3ds, uint32_t workSize_, void* workBuffer_)
    : Decompressor(address3ds) {
    ext.copy(SafeString("szs"));
    if (workBuffer_) {
        workSize = workSize_;
        workBuffer = workBuffer_;
    } else {
        workSize = (workSize_ + 0x1F) & ~0x1Fu;
        workBuffer = nullptr;
    }
}

// 0x0048BFBC
Decompressor::~Decompressor() {
    if (ResourceMgr::sInstance)
        ResourceMgr::sInstance->unregisterDecompressor(this);
}

// 0x004929B8
ResourceFactory::~ResourceFactory() {
    if (ResourceMgr::sInstance)
        ResourceMgr::sInstance->unregisterFactory(this);
}

// 0x0049A778. A resource that has its bytes already is given back as it is (none does: every slot +0x1C makes one
// without).
LoadedResource* ResourceFactory::create_(const ResourceLoadArg& arg) {
    LoadedResource* resource = newResource_(arg.heap, arg.alignment);
    if (!resource)
        return nullptr;
    FileDevice::LoadArg load;
    load.path = arg.path;
    load.buffer = arg.loadBuffer;
    load.bufferSize = arg.loadBufferSize;
    load.heap = arg.heap2;
    load.alignment = arg.loadAlignment != 0 ? arg.loadAlignment
                                            : (arg.alignment >= 0 ? 1 : -1) * resource->loadAlignment();
    load.divSize = arg.divSize;
    uint8_t* bytes = arg.device ? arg.device->tryLoad(load) : FileDeviceMgr::tryLoad(FileDeviceMgr::sInstance, load);
    if (!bytes) {
        resource->destroy();
        return nullptr;
    }
    if (!resource->data) {
        resource->data = bytes;
        resource->dataSize = load.readSize;
        resource->roundupSize = load.roundupSize;
        resource->flags = load.needUnload ? (resource->flags | 1u) : (resource->flags & ~1u);
        resource->create_(bytes, load.readSize, arg.heap);
    }
    return resource;
}

// 0x0049A690. As 0x0049A778, but the bytes come unpacked from the decompressor; a resource that has its bytes already
// is given back as it is, and the unpacked buffer is left where it is.
LoadedResource* ResourceFactory::createInto_(const ResourceLoadArg& arg, Decompressor* decompressor) {
    LoadedResource* resource = newResource_(arg.heap, arg.alignment);
    if (!resource)
        return nullptr;
    uint32_t size = 0;
    uint32_t allocSize = 0;
    bool needDelete = false;
    uint8_t* bytes = decompressor->tryDecompFromDevice(arg, resource, &size, &allocSize, &needDelete);
    if (!bytes) {
        resource->destroy();
        return nullptr;
    }
    if (!resource->data) {
        resource->data = bytes;
        resource->dataSize = size;
        resource->roundupSize = allocSize;
        resource->flags = needDelete ? (resource->flags | 1u) : (resource->flags & ~1u);
        resource->create_(bytes, size, arg.heap);
    }
    return resource;
}

ResourceMgr* ResourceMgr::instance() { return sInstance; }

// 0x0010C894 sead::ResourceMgr::createInstance. With no room the instance stays null.
ResourceMgr* ResourceMgr::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(ResourceMgr));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        ResourceMgr* mgr = new (block) ResourceMgr(heap, Heap::address3ds(block));
        sSingletonDisposer_ = &mgr->singletonDisposer;
        sInstance = mgr;
    }
    return sInstance;
}

// 0x0010D3F0 sead::ResourceMgr::ResourceMgr: with a heap manager, the default factory made in the heap holding the
// manager and registered for files with no extension.
ResourceMgr::ResourceMgr(Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds), address3ds_(address3ds) {
    if (!HeapMgr::sInstance)
        return;
    Heap* heap = HeapMgr::findContainHeap(address3ds_);
    void* block = allocFromHeap(DirectResourceFactory::k3dsSize, heap, 4, sizeof(DirectResourceFactory));
    if (!block)
        albw::originalFaults(0x0010D4E0, "no room for the default resource factory: its extension is read at 0x24");
    defaultFactory = new (block) DirectResourceFactory(Heap::address3ds(block));
    registerFactory(defaultFactory, SafeString(kNoExtension));
}

void ResourceMgr::registerFactory(ResourceFactory* factory, const SafeString& ext) {
    factory->ext.copy(ext);
    factories.pushBackMember(&factory->listNode);
}

// 0x0048B9D0 past its check: the manager's destructor deletes its default factory; not ported.
void ResourceMgr::deleteSingleton_() {
    albw::notPorted(0x0048B9D0);
}

namespace {
// The compare loop in 0x0048B814 and 0x0048BB48: the same pointer, or the same characters up to the end of both (signed
// bytes, as the original reads them); texts that agree for more than the limit count as different.
bool sameName(const char* a, const char* b) {
    if (a == b)
        return true;
    for (int32_t i = 0; i <= SafeString::kMaximumLength; ++i) {
        const signed char x = static_cast<signed char>(a[i]);
        const signed char y = static_cast<signed char>(b[i]);
        if (x != y)
            return false;
        if (x == 0)
            return true;
    }
    return false;
}
}  // namespace

// 0x0048B814
ResourceFactory* ResourceMgr::findFactory(const SafeString& key) {
    for (const ListNode* node = factories.front(); node != factories.end(); node = node->next) {
        ResourceFactory* factory = static_cast<const TListNode<ResourceFactory>*>(node)->data;
        factory->ext.assureTermination();
        factory->ext.assureTermination();
        key.assureTermination();
        if (sameName(factory->ext.cstr(), key.cstr()))
            return factory;
    }
    return defaultFactory;
}

// 0x0048B994
void ResourceMgr::unregisterFactory(ResourceFactory* factory) {
    if (!factory)
        albw::originalFaults(0x0048B9A8, "a null factory: its list is read at +0x1C");
    if (factory->listNode.list) {
        factory->listNode.list = nullptr;
        factory->listNode.erase_();
        --factories.count;
    }
}

// 0x0048BAB8
void ResourceMgr::unregisterDecompressor(Decompressor* decompressor) {
    if (!decompressor)
        albw::originalFaults(0x0048BACC, "a null decompressor: its list is read at +0x1C");
    if (decompressor->listNode.list) {
        decompressor->listNode.list = nullptr;
        decompressor->listNode.erase_();
        --decompressors.count;
    }
}

// 0x0048BB48
LoadedResource* ResourceMgr::load(ResourceMgr* mgr, const ResourceLoadArg& arg, const SafeString& ext,
                                  Decompressor* decompressor) {
    FixedSafeString<32> extension;
    const char* key;
    if (decompressor) {
        key = ext.cstr();
    } else {
        if (!splitExtension(extension, arg.path))
            return nullptr;
        if (!mgr)
            albw::originalFaults(0x0048BBB0, "no resource manager: its list at +0x28 is read");
        Decompressor* found = nullptr;
        for (const ListNode* node = mgr->decompressors.front(); node != mgr->decompressors.end(); node = node->next) {
            Decompressor* candidate = static_cast<const TListNode<Decompressor>*>(node)->data;
            candidate->ext.assureTermination();
            candidate->ext.assureTermination();
            extension.assureTermination();
            if (sameName(candidate->ext.cstr(), extension.cstr())) {
                found = candidate;
                break;
            }
        }
        if (found) {
            decompressor = found;
            key = ext.cstr();
        } else {
            key = extension.cstr();
        }
    }
    ResourceFactory* factory = arg.factory;
    if (!factory) {
        if (!mgr)
            albw::originalFaults(0x0048B820, "no resource manager: its factories are read at +0x14");
        factory = mgr->findFactory(SafeString(key));
    }
    if (!factory)
        albw::originalFaults(0x0048BC78, "no factory: its vtable is read");
    return decompressor ? factory->createInto_(arg, decompressor) : factory->create_(arg);
}

// 0x0048BA30
LoadedResource* ResourceMgr::loadNoBuffer(ResourceMgr* mgr, const ResourceLoadArg& arg) {
    ResourceFactory* factory = arg.factory;
    if (!factory) {
        FixedSafeString<32> extension;
        const bool has = splitExtension(extension, arg.path);
        if (!mgr)
            albw::originalFaults(has ? 0x0048B820 : 0x0048BA88, "no resource manager: its factories are read");
        factory = has ? mgr->findFactory(SafeString(extension.cstr())) : mgr->defaultFactory;
    }
    if (!factory)
        albw::originalFaults(0x0048BA9C, "no factory: its vtable is read");
    return factory->create_(arg);
}

// 0x0048B7E4
void ResourceMgr::processList1C() {
    if (list1C.front() != list1C.end())
        albw::notPorted(0x0049F6F4);
}

}  // namespace sead
