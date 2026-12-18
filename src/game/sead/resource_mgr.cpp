// sead's resource manager's start-up, decompiled by hand.
#include "game/sead/resource_mgr.h"

#include "game/common/not_ported.h"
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

// 0x0048B7E4
void ResourceMgr::processList1C() {
    if (list1C.front() != list1C.end())
        albw::notPorted(0x0049F6F4);
}

}  // namespace sead
