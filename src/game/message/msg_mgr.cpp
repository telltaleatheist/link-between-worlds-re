// The message manager (msg_mgr.h), decompiled by hand.
#include "game/message/msg_mgr.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <new>

#include "crt/arm_memcpy.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/message/talk.h"
#include "game/sead/exp_heap.h"
#include "game/sead/frame_heap.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

namespace {

const char kWorld[] = "World";                       // 0x0069E92C
const char kWorldFlow[] = "World/Flow";              // 0x0069E934
const char kMsbfFormat[] = "%s.msbf";                // 0x0069E940
const char kProjectPath[] = "CTRJack.msbp";          // 0x0069E948
const char kWorldMessage[] = "World/Message";        // 0x0069E958
const char kHeapName[] = "MsgMgr::Boot";             // 0x0069E968
const char kMessageByaml[] = "Byaml/Message.byaml";  // 0x004AE4B4
const char kBoot[] = "Boot";                         // 0x004AE4CC, 0x004AEFF0
const char kMsbtFormat[] = "%s.msbt";                // 0x004AE4D8
const char kFlowChartByaml[] = "Byaml/FlowChart.byaml";   // 0x004AEC2C
const char kTable[] = "Table";                       // 0x004AEC48
const char kFile[] = "File";                         // 0x004AEC50
const char kEntry[] = "Entry";                       // 0x004AEC64
const char kLoad[] = "Load";                         // 0x004AEFE8

sead::Heap* sProjectHeap;   // 0x00715318: the project library's heap while it reads
sead::Heap* sTextHeap;      // 0x00715330: the message library's

// The library's allocators while the project (0x00490974, 0x00490970) and a message (0x00490A04, 0x00490A00) are read:
// new[] from the heap of the moment (0x0010CEE0, alignment 4) and sead's delete (0x0058FA08).
void* projectAlloc(uint32_t size, std::size_t host) { return sead::allocFromHeap(size, sProjectHeap, 4, host); }
void* textAlloc(uint32_t size, std::size_t host) { return sead::allocFromHeap(size, sTextHeap, 4, host); }
void freeBlock(void* p) { sead::freeBlock(p); }

// The load argument the manager's loads share: alignment 0x20, the archive, +0x34 7, +0x36 0xE, +0x37 0.
sead::ResourceLoadArg loadArg(const char* path, const char* archive, uint8_t record, uint8_t keep) {
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path);
    arg.alignment = 0x20;
    arg.archiveName = sead::SafeString(archive);
    arg.b34 = 7;
    arg.b35 = record;
    arg.b36 = 0xE;
    arg.b37 = 0;
    arg.b38 = keep;
    return arg;
}

sead::NamedResource* loadFile(const sead::ResourceLoadArg& arg) {
    if (!ResourceRoot::sInstance)
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    return ResourceRoot::sInstance->load(arg);   // 0x001E1EDC
}

// The text length the inlined copies count (sead's calcLength, up to 0x40000; longer counts as empty).
int32_t textLength(const char* s) { return sead::SafeString(s).calcLength(); }

}  // namespace

// 0x00490724
bool MsgProject::load(const uint8_t* data, uint32_t size, sead::Heap* heap) {
    sProjectHeap = heap;
    lms::setAllocator(projectAlloc, freeBlock);
    project = lms::initProject(data, size);   // 0x0011EED0
    lms::setAllocator(nullptr, nullptr);
    sProjectHeap = nullptr;

    // An array longer than its file can fill stops at the file's end (lms.cpp), so no more of it than that is made here.
    const auto held = [size](int32_t n, uint32_t each) { return std::min(std::size_t(n), std::size_t(size / each + 1)); };

    const int32_t colors_ = int32_t(lms::colorCount(*project));   // 0x0011E824
    if (colors_ > 0) {
        // new[] with a cookie: (4, the count), then each color made 0x000000FF (0x0049EE00)
        void* block = sead::allocFromHeap(8 + 4 * uint32_t(colors_), heap, 4, 8 + 4 * held(colors_, 4));
        if (block) {
            uint32_t* words = static_cast<uint32_t*>(block);
            words[0] = 4;
            words[1] = uint32_t(colors_);
            for (std::size_t i = 0; i < held(colors_, 4); ++i)
                words[2 + i] = 0x000000FF;
            colors = words + 2;
            colorCount = colors_;
        }
        for (int32_t i = 0; i < colorCount; ++i) {
            uint8_t c[4];
            lms::color(*project, i, c);   // 0x0011E7CC: i is below the count, so it always answers
            colors[i] = uint32_t(c[0]) << 24 | uint32_t(c[1]) << 16 | uint32_t(c[2]) << 8 | c[3];
        }
    }

    const int32_t styles_ = int32_t(lms::styleCount(*project));   // 0x0011EB24
    if (styles_ > 0) {
        void* block = sead::allocFromHeap(16 * uint32_t(styles_), heap, 4, sizeof(MsgStyle) * held(styles_, 16));
        if (block) {
            styles = static_cast<MsgStyle*>(block);
            styleCount = styles_;
        }
        for (int32_t i = 0; i < styleCount; ++i) {
            MsgStyle& s = styles[i];
            s.words[0] = lms::styleWord00(*project, uint32_t(i));
            s.words[1] = lms::styleWord04(*project, uint32_t(i));
            const int32_t w8 = lms::styleWord08(*project, uint32_t(i));
            s.words[2] = w8 < 0 ? -1 : w8;
            const int32_t wc = lms::styleWord0C(*project, uint32_t(i));
            s.words[3] = wc < 0 ? -1 : wc;
        }
    }

    const int32_t attributes_ = int32_t(lms::attributeCount(*project));   // 0x0011E694
    if (attributes_ > 0) {
        void* block = sead::allocFromHeap(8 * uint32_t(attributes_), heap, 4,
                                          sizeof(MsgAttribute) * held(attributes_, 8));
        if (block) {
            attributes = static_cast<MsgAttribute*>(block);
            attributeCount = attributes_;
        }
        for (int32_t i = 0; i < attributeCount; ++i) {
            attributes[i].type = lms::attributeType(*project, i);
            attributes[i].offset = lms::attributeOffset(*project, i);
        }
    }

    const int32_t sources = lms::sourceCount(*project);   // 0x0011E87C
    sourceCount = sources < 0 ? 0 : sources;
    return true;
}

// 0x004AF2A0
bool MsgText::load(const sead::SafeString& path, uint8_t record, sead::Heap* heap) {
    EngineSingleton* const engine = EngineSingleton::sInstance;   // 0x00712468
    if (!engine)   // FIX (A): docs/fixes.md
        originalFaults(0x004AF328, "no engine singleton: the language folder is read through null");
    sead::ResourceLoadArg arg = loadArg(path.cstr(), engine->locale.language.cstr(), record, 0);
    arg.heap2 = heap;
    sead::NamedResource* const file = loadFile(arg);
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x004AF358, "a start-up message file not found: its bytes are read through null");
    data = file->data;
    read(data, file->dataSize, heap);
    return true;
}

// 0x00490988
bool MsgText::read(const uint8_t* data_, uint32_t size, sead::Heap* heap) {
    sTextHeap = heap;
    lms::setAllocator(textAlloc, freeBlock);
    message = lms::initMessage(data_, size);   // 0x0011EE2C
    const int32_t n = lms::textCount(*message);   // 0x0011EC80
    if (n >= 0) {
        textCount = n;
    } else {
        lms::close(message);   // 0x0011E674
        message = nullptr;
        textCount = 0;
    }
    lms::setAllocator(nullptr, nullptr);
    sTextHeap = nullptr;
    return n >= 0;
}

// 0x0011EB7C, going on into 0x0011EBA8. A file read with no TXT2 has no library message (0x00490988).
int32_t MsgText::labelIndex(const sead::SafeString& label) const {
    label.assureTermination();
    if (!message)   // FIX (A): docs/fixes.md
        originalFaults(0x0011EBB4, "a label looked for in a message file with no texts: read through null");
    return lms::labelIndex(*message, label.cstr());
}

// 0x00582858
const uint8_t* MsgText::text(int32_t i) const {
    return data && i >= 0 && i < textCount ? lms::text(*message, i) : nullptr;
}

// 0x0057E9F4
int32_t MsgText::lengthOf(uint32_t i) const { return uint32_t(textCount) <= i ? 0 : lms::textLength(*message, int32_t(i)); }

// 0x00582888
int32_t MsgText::textLength(int32_t i) const { return i >= 0 && i < textCount ? lengthOf(uint32_t(i)) : 0; }

MsgMgr* MsgMgr::sInstance;
sead::SingletonDisposer<MsgMgr>* MsgMgr::sSingletonDisposer_;
const char16_t* MsgMgr::sNoLabelText = u"指定されたラベルは見つかりませんでした.";    // 0x006FC366
const char16_t* MsgMgr::sNoFileText = u"指定されたファイルは見つかりませんでした.";   // 0x006FC33A

// 0x004AE0E0
MsgMgr* MsgMgr::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(MsgMgr));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        MsgMgr* m = new (block) MsgMgr(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &m->singletonDisposer;
        sInstance = m;
    }
    return sInstance;
}

// 0x004AE7E8
void MsgMgr::deleteSingleton_() { sInstance = nullptr; }

// 0x004AF18C. Everything it makes is made in its frame heap, which is then cut to what it holds (slot +0x14).
MsgMgr::MsgMgr(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    sead::FrameHeap* const heap =
        sead::FrameHeap::create(0, kHeapName, sead::HeapMgr::getCurrentHeap(), 1, false);   // 0x004A107C
    sead::Heap* previous = nullptr;
    if (heap)
        previous = sead::HeapMgr::setCurrentHeap_(heap);
    readProject(nullptr);
    readTexts();
    readFlowChart();
    if (!heap)   // FIX (A): docs/fixes.md
        originalFaults(0x004AF268, "no room for the message manager's frame heap: its slot +0x14 read through null");
    heap->adjust();
    sead::HeapMgr::setCurrentHeap_(previous);
}

// 0x004ADEDC
void MsgMgr::readProject(sead::Heap* heap) {
    void* block = sead::allocFromCurrentHeap(MsgProject::k3dsSize, sizeof(MsgProject));   // 0x0010BAB4
    project = block ? new (block) MsgProject : nullptr;
    sead::ResourceLoadArg arg = loadArg(kProjectPath, kWorldMessage, 0, 1);
    arg.heap2 = heap;
    sead::NamedResource* const file = loadFile(arg);
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(0x004ADFB4, "no message project file: its bytes are read through null");
    if (!project) {   // FIX (A): docs/fixes.md. The library reads the file first, then its answer is stored.
        sProjectHeap = heap;
        lms::setAllocator(projectAlloc, freeBlock);
        lms::initProject(file->data, file->dataSize);
        originalFaults(0x00490754, "no room for the message project's object: written through null");
    }
    project->load(file->data, file->dataSize, heap);
}

// 0x004AE144
void MsgMgr::readTexts() {
    messageByaml = loadFile(loadArg(kMessageByaml, kWorld, 4, 1));
    if (!messageByaml)   // FIX (A): docs/fixes.md
        originalFaults(0x004AE1D8, "no Message.byaml: its bytes are read through null");
    const ByamlIter root(messageByaml->data, messageByaml->dataSize);   // 0x003C7A20
    ByamlIter boot;                              // 0x003C7A70
    if (!root.tryGetIterByKey(&boot, kBoot))     // 0x00560EF8
        return;
    const int32_t n = boot.getSize();   // 0x0056128C
    texts.makeNodes(n);
    for (int32_t i = 0; i < n; ++i) {
        const char* name = nullptr;
        if (!boot.tryGetStringByIndex(&name, i))   // 0x0056122C
            continue;
        sead::FormatFixedSafeString<64> path(kMsbtFormat, name);   // 0x00689794
        void* block = sead::allocFromHeap(MsgText::k3dsSize, nullptr, 4, sizeof(MsgText));   // 0x0010CF28
        MsgText* const text = block ? new (block) MsgText : nullptr;   // 0x004AF390
        if (!text)   // FIX (A): docs/fixes.md
            originalFaults(0x004AF364, "no room for a message file's object: written through null");
        text->load(sead::SafeString(path.cstr()), 1, nullptr);   // answers true, so the original's delete never runs
        texts.put(sead::SafeString(name), text);
    }
}

// 0x004AE4E0
void MsgMgr::readSet(const sead::SafeString& name) {
    if (courseTexts.nodes)
        return;
    if (!messageByaml)   // FIX (A): docs/fixes.md
        originalFaults(0x004AE500, "no Message.byaml: its bytes are read through null");
    const ByamlIter root(messageByaml->data, messageByaml->dataSize);   // 0x003C7A20
    ByamlIter set;                              // 0x003C7A70
    if (!root.tryGetIterByKey(&set, name.cstr()))
        return;
    const int32_t n = set.getSize();
    courseTexts.makeNodes(n);
    for (int32_t i = 0; i < n; ++i) {
        const char* file = nullptr;
        if (!set.tryGetStringByIndex(&file, i))
            continue;
        sead::FormatFixedSafeString<64> path(kMsbtFormat, file);   // 0x00689794
        void* block = sead::allocFromHeap(MsgText::k3dsSize, nullptr, 4, sizeof(MsgText));   // 0x0010CF28
        MsgText* const text = block ? new (block) MsgText : nullptr;   // 0x004AF390
        if (!text)   // FIX (A): docs/fixes.md
            originalFaults(0x004AF364, "no room for a message file's object: written through null");
        text->load(sead::SafeString(path.cstr()), 3, nullptr);   // answers true, so the original's delete never runs
        courseTexts.put(sead::SafeString(file), text);
    }
}

// 0x00582328
const MsgText* MsgMgr::findTexts(const sead::SafeString& name) const {
    if (courseTexts.nodes)
        if (const MessageTexts::Node* const node = courseTexts.find(name.cstr()))   // 0x0069149C
            return node->value;
    const MessageTexts::Node* const node = texts.find(name.cstr());
    return node ? node->value : nullptr;
}

namespace {

// The length 0x005826A4 counts for the texts of its own, in bytes: up to 0x40000 characters.
int32_t bytesOf(const char16_t* text) {
    for (int32_t i = 0; i <= sead::SafeString::kMaximumLength; ++i)
        if (!text[i])
            return 2 * i;
    return 0;
}

}  // namespace

// 0x005826A4
bool MsgMgr::findMessage(FoundMessage* out, const sead::SafeString& file, const sead::SafeString& label) const {
    if (!label.cstr()[0] || !file.cstr()[0] || !out)
        return false;
    const MsgText* const texts_ = findTexts(file);
    const int32_t i = texts_ ? texts_->labelIndex(label) : -1;
    if (i < 0) {
        const char16_t* const text = texts_ ? sNoLabelText : sNoFileText;
        out->text = reinterpret_cast<const uint16_t*>(text);
        out->length = bytesOf(text);
        out->textEnd = out->text + out->length / 2 + 1;
        return false;
    }
    out->length = texts_->textLength(i);
    out->text = reinterpret_cast<const uint16_t*>(texts_->text(i));
    out->file = texts_;
    out->index = i;
    const lms::Message& m = *texts_->message;
    if (out->text) {
        const std::ptrdiff_t left = m.data + m.size - reinterpret_cast<const uint8_t*>(out->text);
        out->textEnd = out->text + (left > 0 ? left / 2 : 0);
    } else {
        out->textEnd = nullptr;
    }
    return true;
}

bool MsgMgr::findIn(const MsgMgr* mgr, FoundMessage* out, const sead::SafeString& file, const sead::SafeString& label) {
    if (mgr)
        return mgr->findMessage(out, file, label);
    if (label.cstr()[0] && file.cstr()[0] && out)
        originalFaults(0x005826DC, "a message looked for with no message manager");
    return false;
}

// 0x005823E0
bool MsgMgr::findByPath(const MsgMgr* mgr, FoundMessage* out, const sead::SafeString& path) {
    // a path too long to be counted is as one with no text, so its "/" isn't found
    const auto* const slash = static_cast<const char*>(std::memchr(path.cstr(), '/', size_t(path.calcLength())));
    if (slash == path.cstr())
        return false;
    sead::FixedSafeString<0x40> file;
    file.copy(path, slash ? int32_t(slash - path.cstr()) : -1);
    return findIn(mgr, out, sead::SafeString(file.cstr()), sead::SafeString(slash ? slash + 1 : path.cstr()));
}

// 0x00583794
int32_t FoundMessage::copyPlain(uint16_t* out, int32_t room) const {
    if (!out || !text || room < 1)
        return 0;
    const auto* const end = reinterpret_cast<const uint8_t*>(textEnd);
    const auto unitAt = [end](const uint8_t* p, uint32_t reader) {
        if (end - p < 2)   // FIX (A): the original reads on
            originalFaults(reader, "a message copied past the end of its file");
        uint16_t v;
        std::memcpy(&v, p, 2);
        return v;
    };
    int32_t n = 0;
    out[room - 1] = 0;
    for (const auto* p = reinterpret_cast<const uint8_t*>(text);;) {
        const uint16_t c = unitAt(p, 0x005837E4);
        if (c == 0xE || c == 0xF) {   // a tag, with the bytes it is given, or a tag's end
            p += c == 0xE ? 8 + unitAt(p + 6, 0x00583874) : 6;
            continue;
        }
        if (n >= room) {
            out[room - 1] = 0;
            return n;
        }
        out[n++] = c;
        if (!c)
            return n;
        p += 2;
    }
}

// 0x004AE81C
void MsgMgr::readFlowChart() {
    flowChart = loadFile(loadArg(kFlowChartByaml, kWorld, 4, 1));
    if (!flowChart)   // FIX (A): docs/fixes.md
        originalFaults(0x004AE8AC, "no FlowChart.byaml: its bytes are read through null");
    const ByamlIter root(flowChart->data, flowChart->dataSize);
    ByamlIter table;
    root.tryGetIterByKey(&table, kTable);
    ByamlIter list;
    if (table.tryGetIterByKey(&list, kFile)) {
        const int32_t n = list.getSize();
        if (n > 0) {
            void* block = sead::allocFromHeap(8 * uint32_t(n), nullptr, 4, sizeof(FlowFile) * std::size_t(n));   // new[]
            if (block) {
                FlowFile* array = static_cast<FlowFile*>(block);
                for (int32_t i = 0; i < n; ++i)
                    new (&array[i]) FlowFile;   // 0x004AF178
                fileCount = n;
                files = array;
            }
        }
        for (int32_t i = 0; i < n; ++i) {
            const char* name = nullptr;
            if (!list.tryGetStringByIndex(&name, i))
                continue;
            HeapSafeString* s = nullptr;
            if (void* b = sead::allocFromCurrentHeap(HeapSafeString::k3dsSize, sizeof(HeapSafeString))) {   // 0x0010BAB4
                s = new (b) HeapSafeString;
                const int32_t size = textLength(name) + 1;
                char* buffer = static_cast<char*>(sead::allocFromHeap(uint32_t(size), nullptr, 4, std::size_t(size)));
                if (buffer)
                    std::memset(buffer, 0, std::size_t(size));   // 0x001164A8
                else   // FIX (A): docs/fixes.md
                    originalFaults(0x004AEA84, "no room for a flow file's name: its last byte written through null");
                s->buffer = buffer;
                s->size = size;
                buffer[size - 1] = '\0';
                int32_t length = textLength(name);
                if (s->size <= length)
                    length = s->size - 1;
                std::memcpy(buffer, name, std::size_t(length));   // 0x0010E3C4
                buffer[length] = '\0';
            }
            if (!files)   // FIX (A): docs/fixes.md
                originalFaults(0x004AEB34, "no room for the flow chart's file list: written through null");
            files[i < fileCount ? i : 0].name = s;
        }
    }

    ByamlIter entries;
    if (table.tryGetIterByKey(&entries, kEntry)) {
        const int32_t n = entries.getSize();
        flowEntries.makeNodes(n);
        for (int32_t i = 0; i < n; ++i) {
            ByamlIter entry;
            if (!entries.tryGetIterByIndex(&entry, i))   // 0x005610A8
                continue;
            const char* name = nullptr;
            if (!entry.tryGetStringByIndex(&name, 0))
                continue;
            int32_t value = 0;
            if (!entry.tryGetIntByIndex(&value, 1))   // 0x00560FA0
                continue;
            flowEntries.put(sead::SafeString(name), value);
        }
    }

    ByamlIter loads;
    root.tryGetIterByKey(&loads, kLoad);
    ByamlIter boot;
    if (!loads.tryGetIterByKey(&boot, kBoot))
        return;
    const int32_t n = boot.getSize();
    for (int32_t i = 0; i < n; ++i) {
        const char* name = nullptr;
        if (!boot.tryGetStringByIndex(&name, i))
            continue;
        sead::FormatFixedSafeString<64> path(kMsbfFormat, name);
        loadFile(loadArg(path.cstr(), kWorldFlow, 0, 0));   // kept by the resource root, not here
        for (int32_t k = 0; k < fileCount; ++k) {
            HeapSafeString* const s = files[k].name;
            if (!s)   // FIX (A): docs/fixes.md
                originalFaults(0x004AEF48, "a flow file with no name: its slot read through null");
            s->buffer[s->size - 1] = '\0';   // its slot +0x08 (0x00691BD0), twice
            if (s->buffer == name || sead::SafeString(s->buffer).isEqual(sead::SafeString(name))) {
                files[k].state = 0;
                break;
            }
        }
    }
}

// 0x004AF000
void MsgMgr::loadFlows(const sead::SafeString& name) {
    if (!flowChart)   // FIX (A): docs/fixes.md
        originalFaults(0x004AF010, "no FlowChart.byaml: its bytes are read through null");
    const ByamlIter root(flowChart->data, flowChart->dataSize);
    ByamlIter loads;
    root.tryGetIterByKey(&loads, kLoad);   // 0x0069E978
    ByamlIter list;
    name.assureTermination();
    if (!loads.tryGetIterByKey(&list, name.cstr()))
        return;
    const int32_t n = list.getSize();
    for (int32_t i = 0; i < n; ++i) {
        const char* file = nullptr;
        if (!list.tryGetStringByIndex(&file, i))
            continue;
        const sead::FormatFixedSafeString<64> path(kMsbfFormat, file);   // 0x00689794
        loadFile(loadArg(path.cstr(), kWorldFlow, 3, 0));
    }
}

// 0x004ADFE4
void MsgMgr::prepareKind(MsgMgr* self, const sead::SafeString& name) {
    sead::FrameHeap* const heap =
        sead::FrameHeap::create(0, "MsgMgr::Course", sead::HeapMgr::getCurrentHeap(), 1, false);   // 0x004A107C
    sead::Heap* previous = nullptr;
    if (heap)
        previous = sead::HeapMgr::setCurrentHeap_(heap);
    if (!self)   // FIX (A): docs/fixes.md
        originalFaults(0x004AF00C, "no message manager: its flow chart read through null");
    self->loadFlows(name);
    self->readSet(name);
    void* block = sead::allocFromCurrentHeap(CourseEnd::k3dsSize, sizeof(CourseEnd));   // 0x0010BAB4
    self->m60 = block ? new (block) CourseEnd(sead::Heap::address3ds(block)) : nullptr;
    if (heap)
        sead::HeapMgr::setCurrentHeap_(previous);
    else   // FIX (A): docs/fixes.md
        originalFaults(0x004AE08C, "no room for the course's message heap: its slot +0x14 read through null");
    heap->adjust();
    block = sead::allocFromCurrentHeap(Shown::k3dsSize, sizeof(Shown));
    self->m64 = block ? new (block) Shown(sead::Heap::address3ds(block)) : nullptr;
    Shown::makeHeap(self->m64, nullptr);
}

// 0x002CB0C0
void MsgMgr::Shown::makeHeap(Shown* self, sead::Heap* parent) {
    sead::ExpHeap* const made = sead::ExpHeap::create(0x800, "MsgFlowHeap", parent, 1, false);   // 0x0010B954
    if (!self)   // FIX (A): docs/fixes.md
        originalFaults(0x002CB0F8, "no room for what shows the messages: its heap written through null");
    self->heap = made;
    self->m18 = 0;
}

// 0x002CB15C
MsgMgr::Shown::~Shown() {
    m18 = 1;
    if (open)
        open->ownsFile = 0;
    if (!heap)   // FIX (A): docs/fixes.md
        originalFaults(0x002CB188, "no heap for the messages shown: destroyed through null");
    heap->destroy();
}

// 0x004ADDA8
void MsgMgr::dropKind(MsgMgr* self) {
    if (!self)   // FIX (A): docs/fixes.md
        originalFaults(0x004ADDB4, "no message manager: its course's message files read through null");
    self->courseTexts.clear();
}

}  // namespace albw
