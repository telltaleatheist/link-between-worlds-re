// Our side of startup_neighbor.py's operations (a field's neighbor read ahead and walked into). Part of resload_ops.cpp,
// whose last resource, file, handle and instance they work on.
#ifndef ALBW_TESTS_OBJECTS_NEIGHBOR_OPS_H
#define ALBW_TESTS_OBJECTS_NEIGHBOR_OPS_H

namespace objtest {

namespace {

albw::ArchiveRecord* gNeighbor = nullptr;   // the record last read

// An archive's record as startup_neighbor.py's _words gives it.
std::string recordWords(const albw::ArchiveRecord* r) {
    if (!r)
        return "0";
    return hex(sead::Heap::address3ds(r)) + "," + hex(r->data ? sead::Heap::address3ds(r->data) : 0) + "," + hex(r->dataSize) +
           "," + hex(r->roundupSize) + "," + hex(r->flags) + "," + hex8(r->data ? crc32Of(r->data, r->dataSize) : 0) + "," +
           r->name.cstr() + "," + hex(r->slotIndex) + "," + hex(uint8_t(r->index)) + "," + hex(r->enable) + "," +
           hex(uint32_t(r->entryCount));
}

sead::Heap* neighborHeap(const std::string& w) {
    if (w == "0")
        return nullptr;
    return ResourceRoot::sInstance->slots[w == "r" ? 0 : std::stoi(w)].heap;
}

// What an instance held before its textures were given again (0x004D0804).
struct InstanceTakes {
    const albw::display::ModelInstance* inst;
    HolderRelease release;
    InstanceBefore before;

    explicit InstanceTakes(const albw::display::ModelInstance& i)
        : inst(&i), release(holderRelease(i)), before(InstanceBefore::take(i.model)) {
        if (i.flags & 0x2000000)   // its own slot is free again when it claims one
            for (int h = 0; h < 2; ++h) {
                const uint32_t k = before.holderCount1[h] > uint32_t(i.shadowSlot) ? uint32_t(i.shadowSlot) : 0;
                before.slots[h][k].givenBack = before.slots[h][k].taken || before.slots[h][k].givenBack;
                before.slots[h][k].taken = 0;
            }
    }

    void write(BlockImage& image) const;
};

// Each of a set's states given its textures again: its flags, and for each texture its two words and the format's bit.
void writeStatesTaken(BlockImage& image, const albw::display::BchStateSet& set) {
    using namespace albw::display;
    for (uint32_t i = 0; i < set.count; ++i) {
        const BchMaterialState& st = set.states[i];
        const BlockImage::Writer x = image.block(set.block).sub(BchMaterialState::k3dsSize * i);
        x.u16(0, st.flags);
        for (uint32_t k = 0; k < 3; ++k) {
            if (!st.textureWords[2 * k].file)
                continue;
            x.u8(2, st.formatC);
            x.u32(0x13C + 8 * k, bchWordFrom(st.textureWords[2 * k]));
            x.u32(0x140 + 8 * k, bchWordFrom(st.textureWords[2 * k + 1]));
        }
    }
}

void InstanceTakes::write(BlockImage& image) const {
    writeStatesTaken(image, *inst->states);
    const BlockImage::Writer w = image.block(dynamic_cast<const void*>(inst));
    if (inst->flags & 0x2000000) {
        w.u32(0x13C, uint32_t(inst->shadowSlot));
        release.write(image);
        writeCullingSlots(image, *inst, before);
    }
    w.u32(0x164, inst->flags);
}

// What the models of a file held before (0x0016E354 on each).
struct ModelTakes {
    const albw::display::BchModel* model;
    std::vector<InstanceTakes> instances;

    explicit ModelTakes(const albw::display::BchModel& m) : model(&m) {
        if (m.instances.count && m.instances.front() != m.instances.end())
            for (const sead::ListNode* n = m.instances.front(); n != m.instances.end(); n = n->next)
                instances.emplace_back(*static_cast<const sead::TListMember<albw::display::ModelInstance>*>(n)->data);
    }

    void write(BlockImage& image) const {
        using namespace albw::display;
        for (uint32_t u = 0; u < 2; ++u) {
            image.block(model).u32(0xC + 12 * u + 8, uint32_t(model->units[u].m08));
            writeStatesTaken(image, model->units[u]);
        }
        if (model->commandListCount)
            image.at(sead::Heap::address3dsOf(model->resource->data));
        for (uint32_t i = 0; i < model->commandListCount; ++i) {
            const BchTarget t = bchTarget(*model->h3d, h3dMaterialAt(*model->h3d, model->model, i, 0), 0);
            BlockImage::Writer(&image, t.file->sections[t.place].address3ds + t.ref.offset)
                .u32(0xD0, bchWordFrom(model->commandLists[i]));
        }
        for (const InstanceTakes& i : instances)
            i.write(image);
    }
};

// What a .bch resource held before it left VRAM (0x0023387C).
struct LeaveTakes {
    const albw::display::BchResource* bch;
    bool moved;
    std::vector<ModelTakes> models;

    explicit LeaveTakes(const albw::display::BchResource& b) : bch(&b), moved(b.moved != 0) {
        for (int32_t i = 0; i < b.models.ptrNum; ++i)
            models.emplace_back(*static_cast<const albw::display::BchModel*>(b.models.ptrs[i]));
    }

    void write(BlockImage& image) const {
        using namespace albw::display;
        if (!moved)
            return;
        const BlockImage::Writer lock = image.block(Holder2330F8::sInstance).sub(0xB8CC);
        lock.u32(0x10, 1);
        lock.u32(0x14, 0);
        lock.u32(0x18, 0);
        listBchBlocks(image, *bch, bch->data);
        const BlockImage::Writer w = image.block(dynamic_cast<const void*>(bch));
        for (uint32_t i = 0; i < 8; ++i)
            w.u32(0xE4 + 4 * i, bch->sections[i].address3ds);
        w.u32(0x108, bch->sections[kBchBlockBHeap].address3ds);
        w.u32(0x110, bch->dataRead.address3ds);
        w.u32(0x114, bch->dataExtRead.address3ds);
        w.u32(0x118, bch->commandsRead.address3ds);
        w.u8(0x11C, bch->moved);
        const BchResource* const last = bch->fallback;
        for (const BchBinding& b : bch->h3d->bindings)
            if (last && b.file == last->h3d)
                w.u32(0xE0, sead::Heap::address3dsOf(dynamic_cast<const void*>(last)));
        const uint32_t file = sead::Heap::address3dsOf(bch->data);
        if (bch->h3d->header) {
            writeBchPrepared(image, *bch, bch->data);
            writeBchSetUp(image, *bch, bch->data);
            writeBchModels(image, *bch);
        } else {   // let go of, and no more
            image.block(bch->h3d).u32(0x2C, 0);
            BlockImage::Writer(&image, file).u8(0x40, bch->data[0x40]);
        }
        for (const ModelTakes& m : models)
            m.write(image);
        // what letting go of the file cleared that setting it up again left
        for (const BchReleased& r : bch->h3d->released) {
            const uint32_t place = r.place == kBchCommandsRead ? uint32_t(kBchCommands) : uint32_t(r.place);
            const BchPlace& p = bch->sections[place];
            for (uint32_t i = 0; p.host && i < 4; ++i)
                image.under(file, bch->dataSize, p.address3ds + r.offset + i, p.host[r.offset + i]);
        }
    }
};

}  // namespace

bool neighborOp(const std::string& text, sead::Heap* root, std::string& answer, std::string& blocks,
                std::vector<const sead::Heap*>& heaps) {
    using namespace albw::display;
    std::stringstream in(text);
    std::string op;
    in >> op;
    static const char* const kOps[] = {"nheaps", "nside", "ncur", "nstop", "nbytes", "nadd", "nnone", "nzero", "nstale", "nread",
                                       "nput", "nstream", "nzip", "nopen", "nget", "nsize", "nclose", "nmatch", "navail", "nset", "nleave",
                                       "nmodel", "ntake", "nchange"};
    if (std::none_of(std::begin(kOps), std::end(kOps), [&](const char* k) { return op == k; }))
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    ResourceRoot* const r = ResourceRoot::sInstance;
    auto* const bch = dynamic_cast<BchResource*>(gLast);
    answer = "-";
    heaps.push_back(root);
    static std::string path;
    sead::ResourceLoadArg request;
    request.archiveName = sead::SafeString("World");
    BlockImage image;
    bool wrote = false;
    if (op == "nheaps") {
        static const int kSlots[] = {4, 5, 6, 0};
        sead::Heap* const parent = r->slots[0].heap;
        for (size_t i = 0; i < words.size(); ++i)
            r->slots[kSlots[i]].heap = x(i) ? sead::ExpHeap::create(x(i), "Res:Temp", parent, 1, false) : nullptr;
    } else if (op == "nside") {
        r->m1FA0 = x(0);
    } else if (op == "ncur") {
        r->currentHeap = r->slots[std::stoi(words[0])].subHeap;
    } else if (op == "nstop") {
        r->stopReading = uint8_t(x(0));
    } else if (op == "nbytes") {
        gLast->data = gBchFile;
        gLast->dataSize = gBchSize;
    } else if (op == "nadd") {
        sead::PtrArrayImpl& kept = r->slots[std::stoi(words[0])].resources;
        kept.ptrs[kept.ptrNum++] = dynamic_cast<sead::NamedResource*>(gLast);
    } else if (op == "nnone") {
        switch (words[0][0]) {
        case 'i': gInstance->model = nullptr; break;
        case 's': gInstance->states = nullptr; break;
        case 'h': Holder2330F8::sInstance = nullptr; break;
        case 'v': r->vramSlots = nullptr; break;
        case 'm': RenderMgr::sInstance = nullptr; break;
        }
    } else if (op == "nzero") {
        BchModel* const model = bch && bch->models.ptrNum ? static_cast<BchModel*>(bch->models.ptrs[0]) : nullptr;
        switch (words[0][0]) {
        case 'c': gInstance->states->count = 0; break;
        case 'u': model->units[0].count = model->units[1].count = 0; break;
        case 'l': model->commandListCount = 0; break;
        case 'e': model->instances.count = 1; break;
        case 'p': {
            H3dResource& h = *bch->h3d;
            const BchRef at = h3dMaterialAt(h, model->model, 0, 0);
            std::memset(h.sections[at.section].host + at.offset, 0, 4);
            h.relocations.erase(std::remove_if(h.relocations.begin(), h.relocations.end(), [&](const BchRelocation& r) {
                return r.at.section == at.section && r.at.offset == at.offset;
            }), h.relocations.end());
            break;
        }
        }
    } else if (op == "nstale") {
        const auto stale = [](BchStateSet& set) {
            for (uint32_t i = 0; i < set.count; ++i) {
                set.states[i].flags = 0;
                set.states[i].formatC = 0xFF;
                for (BchWordFrom& w : set.states[i].textureWords)
                    w = {};
            }
        };
        for (int32_t k = 0; k < bch->models.ptrNum; ++k)
            for (auto& unit : static_cast<BchModel*>(bch->models.ptrs[k])->units) {
                unit.m08 = 5;
                stale(unit);
            }
        if (gInstance) {
            stale(*gInstance->states);
            gInstance->flags &= ~0x4000u;
        }
    } else if (op == "nread") {
        path = words[0];
        request.path = sead::SafeString(path.c_str());
        const auto with = [&](const char* w) { return std::find(words.begin() + 1, words.end(), w) != words.end(); };
        if (with("c"))
            sead::HeapMgr::setCurrentHeap_(r->slots[0].heap);
        gNeighbor = r->readNextStage(request, with("s"));
        if (with("c"))
            sead::HeapMgr::setCurrentHeap_(nullptr);
        answer = recordWords(gNeighbor);
    } else if (op == "nput") {
        gNeighbor = r->replaceRecord(int32_t(x(0)), words.size() > 1 ? nullptr : gNeighbor);
        answer = recordWords(gNeighbor);
    } else if (op == "nstream") {
        path = words[0];
        request.path = sead::SafeString(path.c_str());
        request.heap = neighborHeap(words[1]);
        request.heap2 = neighborHeap(words[2]);
        gStopAtRead = int32_t(x(3));
        gNeighbor = r->readStreamed(request);
        gStopAtRead = 0;
        answer = recordWords(gNeighbor) + ";" + hex(r->stopReading);
    } else if (op == "nzip") {
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i + 1 < words[0].size(); i += 2)
            bytes.push_back(uint8_t(std::stoul(words[0].substr(i, 2), nullptr, 16)));
        sead::SZSDecompressor::StreamContext context;
        answer = hex(uint32_t(sead::SZSDecompressor::streamDecomp(context, bytes.data(), uint32_t(bytes.size()))));
    } else if (op == "nopen") {
        path = words[0] == "-" ? "" : words[0];
        gHandle = new (gHandleStore) sead::FileHandle();
        const sead::FileDevice* const got = r->anyDevice->tryOpen(gHandle, sead::SafeString(path.c_str()), int32_t(x(1)), 0);
        answer = deviceLabel(got) + "|" + deviceLabel(gHandle->device) + "|" + deviceLabel(gHandle->originalDevice);
    } else if (op == "nget") {
        const uint32_t n = x(0);
        std::memset(gReadBuffer, 0xEE, kReadBufferSize);
        uint32_t count = 0xAAAAAAAA;
        const bool got = r->anyDevice->doRead_(words[1] == "1" ? &count : nullptr, gHandle, gReadBuffer, n);
        answer = hex(got ? 1 : 0) + "|" + hex(count) + "|" +
                 hex8(n > 0 && n <= kReadBufferSize ? crc32Of(gReadBuffer, n) : 0);
    } else if (op == "nsize") {
        uint32_t size = 0xAAAAAAAA;
        const bool got = r->anyDevice->doGetFileSize_(&size, gHandle);
        answer = hex(got ? 1 : 0) + "|" + hex(size);
    } else if (op == "nclose") {
        answer = hex(r->anyDevice->doClose_(gHandle) ? 1 : 0);
    } else if (op == "nmatch") {
        answer = hex(r->anyDevice->isMatchDevice_(gHandle) ? 1 : 0);
    } else if (op == "navail") {
        answer = hex(r->anyDevice->isAvailable_() ? 1 : 0);
    } else if (op == "nset") {
        gLast->setBytes(gBuffer, x(0), x(1), x(2) != 0, neighborHeap(words[3]));
        answer = madeWords(gLast);
    } else if (op == "nleave") {
        const std::unique_ptr<LeaveTakes> takes(bch ? new LeaveTakes(*bch) : nullptr);
        dynamic_cast<sead::NamedResource*>(gLast)->leaveVram(neighborHeap(words[0]));
        if (takes)
            takes->write(image);
        wrote = true;
        answer = hex(gLoadFlag) + "," +
                 hex(gModelFallback ? sead::Heap::address3dsOf(dynamic_cast<const void*>(gModelFallback)) : 0) +
                 "," + hex(gLoadingName != nullptr);
    } else if (op == "nmodel") {
        auto* const model = static_cast<BchModel*>(bch->models.ptrs[x(0)]);
        const ModelTakes takes(*model);
        model->takeTextures(neighborHeap(words[1]));
        takes.write(image);
        wrote = true;
    } else if (op == "ntake") {
        const bool whole = gInstance->model && gInstance->states;
        const std::unique_ptr<InstanceTakes> takes(whole ? new InstanceTakes(*gInstance) : nullptr);
        gInstance->takeTextures(neighborHeap(words[0]));
        takes->write(image);
        wrote = true;
    } else if (op == "nchange") {
        std::vector<LeaveTakes> takes;
        const sead::PtrArrayImpl& leaving = r->slot(int32_t(r->m1FA0 + 4)).resources;
        for (int32_t i = 0; i < leaving.ptrNum; ++i)
            if (const auto* b = dynamic_cast<const BchResource*>(static_cast<const sead::NamedResource*>(leaving.ptrs[i])))
                takes.emplace_back(*b);
        r->changeStages();
        for (const LeaveTakes& t : takes)
            t.write(image);
        wrote = true;
    }
    if (wrote) {
        const sead::Heap* const current = sead::HeapMgr::getCurrentHeap();
        answer += "," + hex(current ? sead::Heap::address3ds(current) : 0);
        std::ostringstream out;
        image.print(out);
        blocks = out.str();
    }
    return true;
}

}  // namespace objtest

#endif
