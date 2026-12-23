// A course file (World/Byaml/<name>_course.byaml) read into its kind of the object at 0x0070C8E0 (world_objects.h),
// decompiled by hand. docs/stages.md, "The game's course reader".
#include <cstring>
#include <new>

#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"

namespace albw {

namespace {

const char kWorld[] = "World";                                 // 0x0069E200
const char kCourseFormat[] = "Byaml/%s_course.byaml";          // 0x001BB274
const char kFieldLight[] = "Byaml/FieldLight_course.byaml";    // 0x001BB298
const char kFieldDark[] = "Byaml/FieldDark_course.byaml";      // 0x001BB2B8

// Whether the kind is Lorule's or one of the dungeons and rooms with it (the tables at 0x001BAD74 and 0x001BBFA4).
bool isDark(int32_t kind) {
    switch (kind) {
    case 0x01: case 0x03: case 0x05: case 0x0D: case 0x0E: case 0x0F: case 0x10: case 0x11: case 0x13: case 0x14:
    case 0x15: case 0x17: case 0x18: case 0x19: case 0x1A:
        return true;
    default:
        return false;
    }
}

// The kinds with a world map of their own or their world's: 0 to 5 and 0x16 to 0x1A.
bool isField(int32_t kind) { return uint32_t(kind) <= 5 || uint32_t(kind) - 0x16 <= 4; }

// The file at `path` in World through the resource root (0x001E1EDC), loaded anew and read; `at` reads its bytes.
ByamlIter loadCourse(const char* path, uint32_t at) {
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path);
    arg.alignment = 0x20;
    arg.archiveName = sead::SafeString(kWorld);
    arg.b34 = 7;
    arg.b35 = 0xFF;
    arg.b36 = 0xF;
    arg.b37 = 0;
    arg.b38 = 1;
    if (!ResourceRoot::sInstance)   // FIX (A): docs/fixes.md
        originalFaults(0x001E1F8C, "no resource root: its load reads its slot through null");
    const sead::NamedResource* const file = ResourceRoot::sInstance->load(arg);
    if (!file)   // FIX (A): docs/fixes.md
        originalFaults(at, "no course file: its bytes are read through null");
    return ByamlIter(file->data, file->dataSize);
}

// The bit of an icon's kind (the table at 0x001BBB28).
uint32_t iconKind(int32_t type) {
    switch (type) {
    case 0: return 0x20000001;
    case 1: return 0x20000002;
    case 2: return 0x20000004;
    case 3: return 0x20000008;
    case 4: return 0x00000010;
    case 5: return 0x00000020;
    case 6: return 0x00000040;
    case 7: return 0x00000080;
    case 8: return 0x00000100;
    case 9: return 0x10000200;
    case 10: return 0x10000400;
    case 11: return 0x20000800;
    case 12: return 0x20001000;
    case 20: return 0x00100000;
    case 21: return 0x00200000;
    case 22: return 0x00400000;
    default: return 0x40000000;
    }
}

// sead's HeapSafeString made with a copy of `text`, inlined at 0x001BBD5C to 0x001BBEF8; null with no room for it.
HeapSafeString* copyText(const char* text) {
    void* block = sead::allocFromCurrentHeap(HeapSafeString::k3dsSize, sizeof(HeapSafeString));   // 0x0010BAB4
    if (!block)
        return nullptr;
    HeapSafeString* s = new (block) HeapSafeString;
    const int32_t length = sead::SafeString(text).calcLength();
    const int32_t size = length + 1;
    char* buffer = static_cast<char*>(sead::allocFromHeap(uint32_t(size), nullptr, 4, std::size_t(size)));
    if (!buffer)   // FIX (A): docs/fixes.md
        originalFaults(0x001BBE68, "no room for an icon's text: its last byte written through null");
    std::memset(buffer, 0, std::size_t(size));   // 0x001164A8
    s->buffer = buffer;
    s->size = size;
    std::memcpy(buffer, text, std::size_t(length));   // 0x0010E3C4
    buffer[length] = '\0';
    return s;
}

// The room a dungeon's course sets (0x001BB02C to 0x001BB17C), by its kind less 9.
Room dungeonRoom(int32_t dungeon) {
    static const struct {
        int8_t kind;
        int32_t number;
        int16_t m08;
    } kRooms[13] = {{0, 0x13, 0}, {0, 0x22, 0}, {0, 2, 3},   {0, 0x11, 0}, {1, 0x13, 5}, {1, 0x20, 0}, {1, 0, 0xA},
                    {1, 0xF, 5},  {1, 4, 0},    {0, 0x1E, 2}, {1, 0x22, 6}, {1, 0x11, 0}, {1, 0x11, 0}};
    Room r;
    r.kind = kRooms[dungeon].kind;
    r.number = kRooms[dungeon].number;
    r.m08 = kRooms[dungeon].m08;
    r.m0A = 1;
    return r;
}

}  // namespace

// 0x001BBF3C
void MapKind::loadFlags(int32_t kind) {
    const SaveData* const save = SaveData::sInstance;
    if (!save)   // FIX (A): docs/fixes.md
        originalFaults(0x001BBF50, "no save data: its current slot read through null");
    if (!save->current)   // FIX (A): docs/fixes.md
        originalFaults(0x001BBF58, "no current save slot: its +0x1600 read through null");
    if (save->current->bytes()[0x1600] != 0)
        return;
    if (kind >= 0x20 || kind == -1)
        return;
    if (kind < 0)   // FIX (A): docs/fixes.md
        originalFaults(0x001BBF84, "a kind below -1: the original copies the words before the save's entries");
    std::memcpy(&bits11C[0], save->entries[kind].words, 0x20);   // 0x0010E3C4
    if (isField(kind))
        kind = isDark(kind) ? 1 : 0;
    std::memcpy(&bits11C[16], &save->entries[kind].words[8], 0x10);
}

// 0x001BC07C
void MapKind::saveFlags(int32_t kind) const {
    SaveData* const save = SaveData::sInstance;
    if (!save)   // FIX (A): docs/fixes.md
        originalFaults(0x001BC090, "no save data: its current slot read through null");
    if (!save->current)   // FIX (A): docs/fixes.md
        originalFaults(0x001BC098, "no current save slot: its +0x1600 read through null");
    if (save->current->bytes()[0x1600] != 0)
        return;
    if (kind >= 0x20 || kind == -1)
        return;
    if (kind < 0)   // FIX (A): docs/fixes.md
        originalFaults(0x001BC0C4, "a kind below -1: the original writes over the words before the save's entries");
    std::memcpy(save->entries[kind].words, &bits11C[0], 0x20);   // 0x0010E3C4
    if (isField(kind))
        kind = isDark(kind) ? 1 : 0;
    std::memcpy(&save->entries[kind].words[8], &bits11C[16], 0x10);
}

// 0x001BAAF4
void MapKind::dropCourse(int32_t kind) {
    saveFlags(kind);
    stages.clear();
    const auto giveBack = [](auto*& array, uint32_t& count) {
        if (!array)
            return;
        sead::freeBlock(array);   // 0x0058FA08
        array = nullptr;
        count = 0;
    };
    giveBack(icons.icons, icons.count);
    giveBack(otherIcons.icons, otherIcons.count);
    giveBack(clips, clipCount);
    giveBack(counters, counterCount);
}

// 0x001BB788
void MapKind::readMaiamai(const ByamlIter& course) {
    if (void* block = sead::allocFromHeap(9 * 4, nullptr, 4, 9 * sizeof(int32_t))) {   // 0x0010CEE0
        counters = static_cast<int32_t*>(block);
        counterCount = 9;
    }
    if (counterCount)   // 0x001164F4
        std::memset(counters, 0, counterCount * sizeof(int32_t));
    ByamlIter list;
    if (!course.tryGetIterByKey(&list, "KST"))   // 0x0069E208
        return;
    const int32_t n = list.getSize();
    for (int32_t i = 0; i < n; ++i) {
        ByamlIter entry;
        if (!list.tryGetIterByIndex(&entry, i))
            return;
        int32_t number = 0, group = 0;
        if (!entry.tryGetIntByIndex(&number, 0) || !entry.tryGetIntByIndex(&group, 1))
            continue;
        const uint32_t word = uint32_t(number) >> 5;
        if (word >= 4)   // FIX (A): docs/fixes.md
            originalFaults(0x001BB898, "a Maiamai's number past the kind's flags: the original reads the next kind's");
        if (bits11C[16 + word] & 1u << (number & 31))
            continue;
        if (!counters)   // FIX (A): docs/fixes.md
            originalFaults(0x001BB8B8, "no room for the Maiamai counters: read through null");
        ++counters[uint32_t(group) < counterCount ? group : 0];
        if (uint32_t(number) >= kMaiamaiNumbers)   // FIX (A): docs/fixes.md
            originalFaults(0x001BB8D4, "a Maiamai's number past the groups: the original writes over the kind's rows");
        groups[number] = int16_t(group);
    }
}

// 0x001BB924
void MapKind::readIcons(MapIcons& list, const ByamlIter& course, uint32_t flag) {
    ByamlIter icn;
    if (!course.tryGetIterByKey(&icn, "ICN"))   // 0x001BBCEC
        return;
    const int32_t n = icn.getSize();
    if (n <= 0)
        return;
    if (void* block = sead::allocFromHeap(MapIcon::k3dsSize * uint32_t(n), nullptr, 4, sizeof(MapIcon) * std::size_t(n))) {
        MapIcon* made = static_cast<MapIcon*>(block);
        for (int32_t i = 0; i < n; ++i)   // the array constructor 0x00100118 with 0x001BAA38
            new (&made[i]) MapIcon;
        list.icons = made;
        list.count = uint32_t(n);
    }
    for (int32_t i = 0; i < n; ++i) {
        // Icon i for the write at `at`.
        auto icon = [&](uint32_t at) -> MapIcon& {
            if (!list.icons)   // FIX (A): docs/fixes.md
                originalFaults(at, "no room for the course's icons: written through null");
            if (uint32_t(i) >= list.count)   // FIX (A): docs/fixes.md
                originalFaults(at, "no room for the course's icons: the original writes past the list's earlier ones");
            return list.icons[i];
        };
        ByamlIter entry;
        if (!icn.tryGetIterByIndex(&entry, i))
            return;
        ByamlIter part;
        float f = 0.0f;
        if (entry.tryGetIterByKey(&part, "POS")) {   // 0x001BBD04
            if (part.tryGetFloatByIndex(&f, 0))
                icon(0x001BBA40).pos[0] = f;
            if (part.tryGetFloatByIndex(&f, 1))
                icon(0x001BBA5C).pos[1] = f;
            if (part.tryGetFloatByIndex(&f, 2))
                icon(0x001BBA70).pos[2] = f;
        }
        if (entry.tryGetIterByKey(&part, "SCR")) {   // 0x001BBD08
            if (part.tryGetFloatByIndex(&f, 0))
                icon(0x001BBABC).scr[0] = f;
            if (part.tryGetFloatByIndex(&f, 1))
                icon(0x001BBAD0).scr[1] = f;
        }
        if (entry.tryGetIterByKey(&part, "ARG")) {   // 0x001BBD0C
            int32_t v = 0;
            if (part.tryGetIntByIndex(&v, 0))
                icon(0x001BBC08).kind = iconKind(v);
            if (part.tryGetIntByIndex(&v, 1))
                icon(0x001BBC2C).m1A = int16_t(v);
            if (part.tryGetIntByIndex(&v, 2))
                icon(0x001BBC48).m28 = v;
            if (part.tryGetIntByIndex(&v, 3))
                icon(0x001BBC64).m2C = int16_t(v);
            if (part.tryGetIntByIndex(&v, 4))
                icon(0x001BBC80).m30 = uint8_t(v);
            if (part.tryGetIntByIndex(&v, 5))
                icon(0x001BBCA4).m31 = uint8_t(v);
            if (part.tryGetIntByIndex(&v, 6))
                icon(0x001BBCC8).m32 = int16_t(v);
            if (part.tryGetIntByIndex(&v, 7))
                icon(0x001BBD24).m34 = int16_t(v);
            icon(flag ? 0x001BBD34 : 0x001BBD38).m24 = flag ? 1 : 0;
        }
        const char* text = nullptr;
        if (entry.tryGetStringByKey(&text, "MSG")) {   // 0x001BBF20
            HeapSafeString* const s = copyText(text);
            icon(0x001BBEFC).msg = s;
        }
        icon(0x001BBF00).index = i;
    }
}

// 0x001BAD4C
void MapKind::readCourse(int32_t kind, int32_t stageCount) {
    loadFlags(kind);
    const bool dark = isDark(kind);
    const uint32_t dungeon = uint32_t(kind) - 9;
    stages.makeNodes(stageCount);

    if (uint32_t(kind) >= 0x40)   // FIX (A): docs/fixes.md
        originalFaults(0x001001A6, "a kind outside the 64 with a name: what lies past their table is read as a text");
    const sead::FormatFixedSafeString<0x100> path(kCourseFormat, lightSettingName(kind).cstr());   // 0x004994B0
    const ByamlIter course(loadCourse(path.cstr(), 0x001BAF58));
    if (isField(kind)) {
        readMaiamai(course);
        const ByamlIter other(loadCourse(dark ? kFieldLight : kFieldDark, 0x001BB000));
        readIcons(otherIcons, other, dark ? 0 : 1);
    }
    if (dungeon <= 0xC) {
        // FIX (A): the bytes at +0x31 to +0x33 and +0x3B get whatever the registers held; ours has no place for them.
        Object00709DF8* const o = Object00709DF8::sInstance;
        if (!o)   // FIX (A): docs/fixes.md
            originalFaults(0x001BB174, "no object at 0x00709DF8: a dungeon's room written through null");
        o->room30 = dungeonRoom(int32_t(dungeon));
    }

    ByamlIter list;
    if (course.tryGetIterByKey(&list, "FLR")) {   // 0x001BB2DC
        int32_t v = 1;
        for (int32_t i = 0; i < 5; ++i)
            if (list.tryGetIntByIndex(&v, i))
                floors[i] = int16_t(v);
    }
    if (course.tryGetIterByKey(&list, "SET")) {   // 0x001BB2E0
        const int32_t n = list.getSize();
        // FIX (A): a coordinate the file leaves out keeps the entry before's, as in the original; before any it is
        // what the registers held there, 0 here.
        StageOrigin origin;
        for (int32_t i = 0; i < n; ++i) {
            ByamlIter entry;
            if (!list.tryGetIterByIndex(&entry, i))
                break;
            const char* name = nullptr;
            if (!entry.tryGetStringByKey(&name, "NME"))   // 0x001BB698
                continue;
            ByamlIter pos;
            if (entry.tryGetIterByKey(&pos, "POS"))   // 0x001BB69C
                for (int32_t k = 0; k < 3; ++k)
                    pos.tryGetFloatByIndex(&origin.v[k], k);
            stages.put(sead::SafeString(name), origin);
        }
    }
    if (course.tryGetIterByKey(&list, "CLP")) {   // 0x001BB6A0
        const int32_t n = list.getSize();
        if (n > 0) {
            if (void* block = sead::allocFromHeap(4 * uint32_t(n), nullptr, 4, sizeof(MapClip) * std::size_t(n))) {
                MapClip* made = static_cast<MapClip*>(block);
                for (int32_t i = 0; i < n; ++i)   // the array constructor 0x00100118 with 0x002DFF6C
                    new (&made[i]) MapClip;
                clips = made;
                clipCount = uint32_t(n);
            }
        }
        for (int32_t i = 0; i < n; ++i) {
            ByamlIter entry;
            if (!list.tryGetIterByIndex(&entry, i))
                break;
            const uint32_t at = clipCount > uint32_t(i) ? uint32_t(i) : 0;
            int32_t v = 0;
            if (entry.tryGetIntByIndex(&v, 0)) {
                if (!clips)   // FIX (A): docs/fixes.md
                    originalFaults(0x001BB6B8, "no room for the course's clips: written through null");
                clips[at].m00 = int16_t(v);
            }
            if (entry.tryGetIntByIndex(&v, 1)) {
                if (!clips)   // FIX (A): docs/fixes.md
                    originalFaults(0x001BB6F4, "no room for the course's clips: written through null");
                clips[at].m02 = int16_t(v);
            }
        }
    }
    readIcons(icons, course, dark ? 1 : 0);
}

}  // namespace albw
