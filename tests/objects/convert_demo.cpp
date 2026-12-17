#include "convert_demo.h"

namespace objtest {

uint32_t TestCommand::vtable3ds;
uint32_t TestCommand::runs;
std::vector<albw::DemoCommand*> commands_loaded;

void store_exp_heap(Image& img, uint32_t object, const sead::ExpHeap* heap) {
    img.put_u8(object + 0x74, heap->allocMode);
    auto store_list = [&](const sead::ListImpl& list, uint32_t at) {
        auto addr = [&](const sead::ListNode* n) {
            return n == list.end() ? at : static_cast<const sead::ExpHeapMemBlock*>(n)->address;
        };
        img.put_u32(at, addr(list.back()));
        img.put_u32(at + 4, addr(list.front()));
        img.put_u32(at + 8, uint32_t(list.count));
        img.put_u32(at + 0xC, 0);
        for (const sead::ListNode* n = list.front(); n != list.end(); n = n->next) {
            const auto* b = static_cast<const sead::ExpHeapMemBlock*>(n);
            img.put_u32(b->address, addr(n->prev));
            img.put_u32(b->address + 4, addr(n->next));
            img.put_u32(b->address + 8, b->size);
            img.put_u32(b->address + 0xC, b->offset);
            if (b->offset)
                img.put_u32(b->dataAddress() - 4, b->address + 1);
        }
    };
    store_list(heap->freeList, object + 0x78);
    store_list(heap->useList, object + 0x88);
}

// sead::Thread: currentHeap +0x68.
sead::Thread* load_thread(Image& img, PtrMap& map, uint32_t addr) {
    sead::Thread* t = new sead::Thread();
    map.add(addr, t);
    t->currentHeap = static_cast<sead::Heap*>(map.host(img.u32(addr + 0x68)));
    return t;
}

void store_thread(Image& img, const PtrMap& map, const sead::Thread* t) {
    img.put_u32(map.addr(t) + 0x68, map.addr(t->currentHeap));
}

// sead::PtrArrayImpl: ptrNum +0x00, ptrNumMax +0x04, ptrs +0x08 (an array of ptrNumMax words). Only the elements below
// ptrNum are live; the words past them are left as the image has them.
static void load_ptr_array(Image& img, PtrMap& map, uint32_t addr, sead::PtrArrayImpl* a,
                           void* (*element)(Image&, PtrMap&, uint32_t)) {
    a->ptrNum = int32_t(img.u32(addr));
    a->ptrNumMax = int32_t(img.u32(addr + 4));
    const uint32_t ptrs = img.u32(addr + 8);
    if (a->ptrNum < 0 || a->ptrNum > a->ptrNumMax || a->ptrNumMax > 4096)
        fail("a pointer array the tests do not draw", addr);
    a->ptrs = new void*[a->ptrNumMax > 0 ? a->ptrNumMax : 1]();
    map.add(ptrs, a->ptrs);
    for (int32_t i = 0; i < a->ptrNum; ++i)
        a->ptrs[i] = element(img, map, img.u32(ptrs + 4 * uint32_t(i)));
}

static void store_ptr_array(Image& img, const PtrMap& map, uint32_t addr, const sead::PtrArrayImpl* a) {
    img.put_u32(addr, uint32_t(a->ptrNum));
    img.put_u32(addr + 4, uint32_t(a->ptrNumMax));
    const uint32_t ptrs = map.addr(a->ptrs);
    img.put_u32(addr + 8, ptrs);
    for (int32_t i = 0; i < a->ptrNum; ++i)
        img.put_u32(ptrs + 4 * uint32_t(i), map.addr(a->ptrs[i]));
}

void* opaque(PtrMap& map, uint32_t word) {
    if (word == 0)
        return nullptr;
    if (!map.has(word))
        map.add(word, new Opaque{word});
    return map.host(word);
}

static void* opaque_element(Image&, PtrMap& map, uint32_t word) { return opaque(map, word); }

void load_ptr_array_opaque(Image& img, PtrMap& map, uint32_t addr, sead::PtrArrayImpl* a) {
    load_ptr_array(img, map, addr, a, opaque_element);
}

void store_ptr_array_opaque(Image& img, const PtrMap& map, uint32_t addr, const sead::PtrArrayImpl* a) {
    store_ptr_array(img, map, addr, a);
}

// The demo commands: vtable +0x00 (which class), time +0x04, type +0x08; the test class adds order +0x0C, demo +0x10.
albw::DemoCommand* load_command(Image& img, PtrMap& map, uint32_t addr) {
    if (addr == 0)
        return nullptr;
    if (map.has(addr))
        return static_cast<albw::DemoCommand*>(map.host(addr));
    const uint32_t vt = img.u32(addr);
    const float time = img.f32(addr + 4);
    albw::DemoCommand* c;
    if (vt == 0x006E8AFC) {
        c = new albw::DemoCommandType34(time);
    } else if (vt == 0x006E11B8) {
        c = new albw::DemoCommandType35(time);
    } else if (vt == TestCommand::vtable3ds) {
        TestCommand* t = new TestCommand();
        t->time = time;
        t->order = img.u32(addr + 0xC);
        map.add(addr, t);
        t->demo = static_cast<albw::Demo*>(map.host(img.u32(addr + 0x10)));
        c = t;
    } else {
        fail("a command whose class the tests do not know", addr);
    }
    c->type = int32_t(img.u32(addr + 8));
    map.add(addr, c);
    commands_loaded.push_back(c);
    return c;
}

void store_command(Image& img, const PtrMap& map, const albw::DemoCommand* c) {
    const uint32_t addr = map.addr(c);
    uint32_t vt;
    if (dynamic_cast<const albw::DemoCommandType34*>(c))
        vt = 0x006E8AFC;
    else if (dynamic_cast<const albw::DemoCommandType35*>(c))
        vt = 0x006E11B8;
    else
        vt = TestCommand::vtable3ds;
    img.put_u32(addr, vt);
    img.put_f32(addr + 4, c->time);
    img.put_u32(addr + 8, uint32_t(c->type));
    if (const TestCommand* t = dynamic_cast<const TestCommand*>(c)) {
        img.put_u32(addr + 0xC, t->order);
        img.put_u32(addr + 0x10, map.addr(t->demo));
    }
}

static void* command_element(Image& img, PtrMap& map, uint32_t word) { return load_command(img, map, word); }

// Demo: commandHeap +0x20, commands +0x18B4, m23F8, m2402, m2403. A demo a command points at is loaded before the
// commands, so the pointer finds it.
albw::Demo* load_demo(Image& img, PtrMap& map, uint32_t addr) {
    if (map.has(addr))
        return static_cast<albw::Demo*>(map.host(addr));
    albw::Demo* d = new albw::Demo();
    map.add(addr, d);
    d->commandHeap = static_cast<sead::Heap*>(map.host(img.u32(addr + 0x20)));
    d->m23F8 = img.u32(addr + 0x23F8);
    d->m2402 = img.u8(addr + 0x2402);
    d->m2403 = img.u8(addr + 0x2403);
    load_ptr_array(img, map, addr + 0x18B4, &d->commands, command_element);
    return d;
}

void store_demo(Image& img, const PtrMap& map, const albw::Demo* d) {
    const uint32_t addr = map.addr(d);
    img.put_u32(addr + 0x20, map.addr(d->commandHeap));
    img.put_u32(addr + 0x23F8, d->m23F8);
    img.put_u8(addr + 0x2402, d->m2402);
    img.put_u8(addr + 0x2403, d->m2403);
    store_ptr_array(img, map, addr + 0x18B4, &d->commands);
    for (int32_t i = 0; i < d->commands.ptrNum; ++i)
        if (const albw::DemoCommand* c = d->commands.at(i))
            store_command(img, map, c);
}

// DemoTimeSource: m19C34 +0x19C34 (only that word is in the image).
albw::DemoTimeSource* load_time_source(Image& img, PtrMap& map, uint32_t addr) {
    albw::DemoTimeSource* s = new albw::DemoTimeSource();
    map.add(addr, s);
    s->m19C34 = img.f32(addr + 0x19C34);
    return s;
}

}  // namespace objtest
