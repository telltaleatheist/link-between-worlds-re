// The lists in the model files as they are told to our renderer (src/platform/gfx/record/file_lists.h; docs/draw-record.md, "The lists in the model
// files"), on files made here from nothing, against their own words (file_words.h). `file_lists_tests dump` does the same with every list of every
// model file in the dump ALBW_DUMP names and prints how many there are and why some aren't told. `file_lists_tests <name>` runs one; prints a line
// per failed check and "N checks, M failed".
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../../src/platform/gfx/record/file_lists.h"
#include "../native/quiet_faults.h"
#include "file_words.h"

using namespace albw_gfx::record;
using albw_tests::FileWords;
using Bytes = std::vector<uint8_t>;

static int g_checks = 0, g_failed = 0;
static void check(bool ok, const std::string& what) {
    ++g_checks;
    if (ok)
        return;
    ++g_failed;
    if (g_failed <= 40)
        printf("FAILED %s\n", what.c_str());
}

// One command: values written from a register on (or all to it), with which of its bytes, and which of the values is a pointer of what kind.
struct Command {
    uint32_t reg;
    std::vector<uint32_t> values;
    uint32_t mask = 0xF;
    bool next = true;
    int pointer = -1;   // the kind, of the first value
};
using Commands = std::vector<Command>;
static uint32_t wide(float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; }

// What a made-up file has: a material, one mesh with two groups, one lighting table and one texture.
struct Spec {
    Commands surface, textures, inputs, end, bytes, halves, table, units[3];
};
static Spec spec() {
    Spec s;
    s.surface = {{0x40, {1}}};
    const uint32_t stages[] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
    for (uint32_t i = 0; i < 6; ++i)
        s.surface.push_back({stages[i], {0x03210FED - i, 0x00765432 - i, 0x00030004 + i, 0x40302010 + i, i % 3 << 16 | (i + 1) % 3}});
    for (const Command& c : Commands{{0xE0, {0x2500}, 2}, {0xFD, {0x0A0B0C0D}}, {0x100, {0x100}, 3}, {0x101, {0x76540201}}, {0x102, {5}}, {0x103, {0x11223344}}, {0x104, {0x8061}, 3},
                                     {0x105, {0x55667751}}, {0x106, {0x321}}, {0x107, {0x1541}}, {0x110, {1}}, {0x111, {1}}, {0x112, {0}, 1}, {0x113, {0xF}, 1}, {0x114, {2}, 1}, {0x115, {1}, 1},
                                     {0x2C0, {0x8000000B, wide(4), wide(3), wide(2), wide(1), wide(8), wide(7), wide(6), wide(5)}}, {0x23D, {1}}})
        s.surface.push_back(c);
    s.textures = {{0x80, {0x00012000}}, {0x23D, {1}}};
    // 4 attributes: a position of floats, two bytes and a normal of shorts from the vertices, with 4 bytes left out after the floats, and a constant
    s.inputs = {{0x2B9, {0xA0000003}, 0xB}, {0x242, {3}, 1}, {0x2BB, {0x3140}}, {0x2BC, {0}},
                {0x200, {0}, 0xF, true, 14}, {0x201, {0x0A5B, 0x30080000}}, {0x203, {0x40}, 0xF, true, 6}, {0x204, {0x21C0, 0x401C0000}},
                {0x232, {3, 0x3F0000, 0x3E0000, 0x3D0000}}, {0x2C0, {0x80000006, wide(0.5f), wide(3), wide(2), wide(1)}}, {0x23D, {1}}};
    s.end = {{0x203, std::vector<uint32_t>(36, 0)}, {0x232, {3, 0, 0, 0}}, {0x232, {9, 0, 0, 0}}, {0x23D, {1}}};
    const auto group = [](uint32_t kind, uint32_t at, uint32_t count, uint32_t on) {
        return Commands{{0x2B0, {0x7FFF0000 | on}}, {0x25F, {1}}, {0x227, {at}, 0xF, true, int(kind)}, {0x228, {count}}, {0x245, {0}, 1}, {0x22F, {1}}, {0x245, {1}, 1},
                        {0x231, {1}}, {0x25E, {0}, 8}, {0x23D, {1}}};
    };
    s.bytes = group(8, 0x100, 6, 0x15);
    s.halves = group(12, 0x20, 9, 0x8002);
    s.table = {};
    for (uint32_t i = 0; i < 256; i += 128) {
        Command c{0x1C8, {}, 0xF, false};
        for (uint32_t k = i; k < i + 128; ++k)
            c.values.push_back(k * 16 | (k + 1) << 12 | (k & 1) << 23);
        s.table.push_back(c);
    }
    s.table.push_back({0x23D, {1}});
    const uint32_t formats[] = {0x8E, 0x96, 0x9E}, at[] = {0x82, 0x92, 0x9A};
    for (uint32_t i = 0; i < 3; ++i)
        s.units[i] = {{at[i], {0x00400080u + i}}, {at[i] + 2, {0x10000 * (i + 1)}, 4}, {at[i] + 3, {0x80}, 0xF, true, 5}, {formats[i], {0xC + i % 2}}, {0x23D, {1}}};
    return s;
}

// A material's list with textures: how each is read, and none of them.
static Commands sampled() {
    Commands c = {{0x80, {0x11005}}};
    const uint32_t at[] = {0x81, 0x91, 0x99}, format[] = {0x8E, 0x96, 0x9E};
    for (uint32_t i = 0; i < 3; ++i)
        for (const Command& k : Commands{{at[i], {0}}, {at[i] + 1, {0}}, {at[i] + 2, {i ? 0x1200 + i * 0x1000 : 0x30002120}}, {at[i] + 3, {0}}, {at[i] + 4, {0}}, {format[i], {i ? i : 0xC}}})
            c.push_back(k);
    c.push_back({0x23D, {1}});
    return c;
}

static Bytes build(const Spec& s) {
    std::vector<uint32_t> contents(0x110), commands, relocations, data(0x80), ext(0x20);
    const auto pointer = [&](uint32_t in, uint32_t at, uint32_t kind) { relocations.push_back(in << 29 | kind << 25 | at / 4); };
    const auto put = [&](uint32_t at, uint32_t to) { contents[at / 4] = to; pointer(0, at, 0); };
    const auto list = [&](uint32_t at, const Commands& all) {
        while (commands.size() % 4)
            commands.push_back(0);
        const uint32_t start = uint32_t(commands.size());
        for (const Command& c : all) {
            const uint32_t more = uint32_t(c.values.size() - 1);
            if (c.pointer >= 0)
                pointer(2, 4 * uint32_t(commands.size()), uint32_t(c.pointer));
            commands.push_back(c.values[0]);
            commands.push_back(c.reg | c.mask << 16 | more << 20 | (c.next && more ? 0x80000000 : 0));
            commands.insert(commands.end(), c.values.begin() + 1, c.values.end());
            if (more % 2)
                commands.push_back(0);
        }
        contents[at / 4] = 4 * start;
        contents[at / 4 + 1] = uint32_t(commands.size()) - start;
        pointer(0, at, 2);
    };
    // the contents: the models' list and the tables', then the model, its material and mesh, and the table
    put(0x00, 0xC0); contents[0x04 / 4] = 1;
    put(0x30, 0xC4); contents[0x34 / 4] = 1;
    put(0xC0, 0xD0);
    put(0xC4, 0x3C0);
    put(0x24, 0xC8); contents[0x28 / 4] = 1;
    put(0xC8, 0x400);
    put(0xD0 + 0x34, 0x180); contents[(0xD0 + 0x38) / 4] = 1;
    put(0xD0 + 0x40, 0x1C0); contents[(0xD0 + 0x44) / 4] = 1;
    put(0x180, 0x280);
    list(0x190, s.textures);
    list(0x280 + 0xC8, s.surface);
    list(0x1C8, s.inputs);
    put(0x1D0, 0x200); contents[0x1D4 / 4] = 2;
    list(0x1D8, s.end);
    list(0x200 + 0x2C, s.bytes);
    list(0x234 + 0x2C, s.halves);
    put(0x3C0, 0x3D0); contents[0x3C4 / 4] = 0x10000001;
    list(0x3D4, s.table);
    for (uint32_t i = 0; i < 3; ++i)
        list(0x400 + 8 * i, s.units[i]);
    std::vector<uint32_t> file(0x44 / 4 + 3);   // the parts start at a multiple of 16
    std::memcpy(file.data(), "BCH", 4);
    file[1] = 0x21;
    int part = 0;
    for (const std::vector<uint32_t>* p : {&contents, static_cast<std::vector<uint32_t>*>(nullptr), &commands, &data, &ext, &relocations}) {
        file[2 + part] = 4 * uint32_t(file.size());
        file[8 + part++] = p ? 4 * uint32_t(p->size()) : 0;
        if (p)
            file.insert(file.end(), p->begin(), p->end());
    }
    Bytes b(4 * file.size());
    std::memcpy(b.data(), file.data(), b.size());
    return b;
}

static const char* const kNames[] = {"a surface", "textures", "a mesh's opening", "a mesh's end", "a group", "a lighting table", "a texture"};
struct Told {
    std::map<uint32_t, const char*> why;   // by the list's place: null for one that is told
    FileWords words;
};
// The file's lists told at the places, each called by itself and compared with its words; one that isn't told has to be missed.
static Told compare(Recorder& r, const Bytes& file, const FileLists& lists, const FilePlaces& places, const std::string& what) {
    Told t;
    t.words = albw_tests::fileWords(file.data(), places.data, places.data_ext);
    told = &r;
    tell_file_lists(lists, places);
    told = nullptr;
    for (const auto& [at, why] : places_of(lists))
        t.why[at] = why;
    check(t.why.size() == places_of(lists).size(), what + ": a list is read twice");
    check(t.why.size() == t.words.lists.size(), what + ": " + std::to_string(t.why.size()) + " lists read, the file has " + std::to_string(t.words.lists.size()));
    for (const FileWords::List& l : t.words.lists) {
        const auto why = t.why.find(l.at);
        Frame f;
        const std::vector<std::string> said = checkFileList(t.words, l, r, places.lists, &f);
        const std::string name = what + ", " + kNames[l.kind] + ": ";
        if (why == t.why.end())
            check(false, name + "not read");
        else if (why->second)
            check(f.lists_not_told > 0, name + "called and not missed");
        else
            check(said.empty() && !f.lists_not_told, name + (said.empty() ? "missed" : said[0]));
    }
    return t;
}
static const FilePlaces kPlaces{0x14123450, 0x20345680, 0x18200080};

static void made() {
    Recorder r;
    const Bytes file = build(spec());
    const auto lists = read_file_lists(file.data(), file.size());
    check(lists != nullptr, "the file is read");
    if (!lists)
        return;
    const Told t = compare(r, file, *lists, kPlaces, "a file");
    check(t.words.lists.size() == 10, "ten lists");
    for (const auto& [at, why] : t.why)
        check(!why, std::string("a list isn't told: ") + (why ? why : ""));
    // two groups with one list
    Bytes shared = file;
    std::memcpy(&shared[0x50 + 0x234 + 0x2C], &shared[0x50 + 0x200 + 0x2C], 8);
    const auto once = read_file_lists(shared.data(), shared.size());
    check(once && places_of(*once).size() == 9, "a list two groups have is read once");
    Spec more = spec();
    more.textures = sampled();
    const Bytes with = build(more);
    Recorder other;
    const auto textures = read_file_lists(with.data(), with.size());
    check(textures != nullptr, "one with textures is read");
    if (textures)
        for (const auto& [at, why] : compare(other, with, *textures, kPlaces, "with textures").why)
            check(!why, std::string("with textures, a list isn't told: ") + (why ? why : ""));
    // and by hand
    std::vector<Drawn> drawn;
    r.forget_settings();
    for (const FileWords::List& l : t.words.lists)
        if (l.kind != FileWords::Table && l.kind != FileWords::End)
            r.call(Place(kPlaces.lists + l.at));
    r.close();
    for (const Event& e : r.end_frame().events)
        if (const Drawn* d = std::get_if<Drawn>(&e))
            drawn.push_back(*d);
    check(drawn.size() == 2, "two draws");
    if (drawn.size() != 2)
        return;
    const Draw &a = drawn[0].draw, &b = drawn[1].draw;
    check(a.index == Draw::Bytes && a.indices == kPlaces.data + 0x100 && a.count == 6 && a.pieces.size() == 1 && a.pieces[0].count == 6, "the first group");
    check(b.index == Draw::Halves && b.indices == kPlaces.data_ext + 0x20 && b.count == 9, "the second");
    const State& s = drawn[1].state;
    check(drawn[0].state.switches[0] == 0x15 && s.switches[0] == 0x8002, "their switches");
    check(s.input[0].address == kPlaces.data + 0x40 && s.input[0].count == 3 && s.input[0].type == Input::Float && s.input[0].stride == 0x1C, "the position");
    check(s.input[4].address == kPlaces.data + 0x50 && s.input[4].count == 2 && s.input[4].type == Input::UInt8, "the bytes");
    check(s.input[1].address == kPlaces.data + 0x52 && s.input[1].count == 3 && s.input[1].type == Input::Int16, "the shorts");
    check(s.input[3].from == Input::Same && s.input_value[3].v[0] != 0, "the constant");
    check(s.rows[0][6].v[0] == 1 && s.rows[0][6].v[3] == 0.5f && s.rows[0][12].v[2] == 7, "rows");
    check(s.cull == Cull::CounterClockwise && s.mixing == Mixing::Blend && s.blend.color == BlendOp::Subtract && s.blend.target_alpha == Factor::OneMinusSourceAlpha,
          "how it is mixed");
    check(s.texture_use.third_takes_second_place && !s.texture_use.on[0], "no textures");
    r.draw(Draw());
    r.close();
    const Frame after = r.end_frame();
    const Drawn* const last = after.events.empty() ? nullptr : std::get_if<Drawn>(&after.events.back());
    check(last && last->state.image[2].address[0] == kPlaces.data + 0x80 && last->state.size[2].width == 0x40 && last->state.size[2].height == 0x82 &&
              last->state.levels[2].last == 3 && last->state.format[2].format == albw_gfx::TexFormat::ETC1,
          "a texture put in the third unit");
}

// The parts at other places: told anew from what was read, with the file's bytes gone.
static void moved() {
    Recorder r;
    const Bytes file = build(spec());
    Bytes held = file;
    const auto lists = read_file_lists(held.data(), held.size());
    std::fill(held.begin(), held.end(), uint8_t(0xCC));
    check(lists != nullptr, "the file is read");
    if (!lists)
        return;
    compare(r, file, *lists, kPlaces, "at first");
    compare(r, file, *lists, {0x1F012340, 0x18345600, 0x20445680}, "moved");
    r.freed(0x1F012340u, 0x1000u);
    const FileWords words = albw_tests::fileWords(file.data(), kPlaces.data, kPlaces.data_ext);
    for (const FileWords::List& l : words.lists) {
        Frame f;
        checkFileList(words, l, r, 0x1F012340, &f);
        check(f.lists_not_told > 0, std::string(kNames[l.kind]) + ": forgotten where the memory is let go");
    }
    tell_file_lists(*lists, kPlaces);   // with no one to tell
}

// A list with anything these aren't known to have isn't told, and says why; the others stay.
static void refused() {
    using Change = std::function<void(Spec&)>;
    const auto set = [](Commands Spec::*list, uint32_t reg, uint32_t value) {
        return [=](Spec& s) { for (Command& c : s.*list) if (c.reg == reg) c.values[0] = value; };
    };
    const auto add = [](Commands Spec::*list, Command c) { return [=](Spec& s) { (s.*list).insert((s.*list).begin(), c); }; };
    const auto drop = [](Commands Spec::*list, uint32_t reg) {
        return [=](Spec& s) { (s.*list).erase(std::remove_if((s.*list).begin(), (s.*list).end(), [&](const Command& c) { return c.reg == reg; }), (s.*list).end()); };
    };
    const auto kind = [](Commands Spec::*list, uint32_t reg, int pointer) { return [=](Spec& s) { for (Command& c : s.*list) if (c.reg == reg) c.pointer = pointer; }; };
    const auto S = &Spec::surface, T = &Spec::textures, I = &Spec::inputs, E = &Spec::end, G = &Spec::bytes, L = &Spec::table;
    const auto unit = [](auto change) { return [=](Spec& s) { for (Command& c : s.units[0]) change(c); }; };
    const char *const kRegister = "a register such a list isn't known to write", *const kBits = "bits such a list isn't known to have", *const kPart = "a register written in part, or whole where it is known in part",
                      *const kMissing = "a register every such list writes is missing", *const kAfter = "something after its end", *const kUnfinished = "a constant left unfinished",
                      *const kNoSuch = "a constant the shader doesn't have", *const kCounts = "counts of the attributes that differ";
    const struct { const char* what; Change change; FileWords::Kind kind; const char* why; } kCases[] = {
        {"the fog", add(S, {0xE1, {0}}), FileWords::Surface, kRegister},
        {"a list called", add(S, {0x23C, {1}}), FileWords::Surface, kRegister},
        {"the fog's switch with the buffer's", [](Spec& s) { for (Command& c : s.surface) if (c.reg == 0xE0) c.mask = 3; }, FileWords::Surface, kPart},
        {"culling with more", set(S, 0x40, 5), FileWords::Surface, kBits}, {"no such culling", set(S, 0x40, 3), FileWords::Surface, "a way to cull the hardware doesn't have"},
        {"no such blending", set(S, 0x101, 5), FileWords::Surface, "a way to blend the hardware doesn't have"},
        {"no such factor", set(S, 0x101, 0xF0000), FileWords::Surface, "a way to blend the hardware doesn't have"},
        {"a shadow", set(S, 0x100, 0x103), FileWords::Surface, kBits}, {"half the colors", set(S, 0x113, 3), FileWords::Surface, "only some of the color buffer's parts read or written"},
        {"no depth", drop(S, 0x107), FileWords::Surface, kMissing}, {"after the end", [](Spec& s) { s.surface.push_back({0x40, {1}}); }, FileWords::Surface, kAfter},
        {"half a row", add(S, {0x2C0, {0x80000001, 1, 2}}), FileWords::Surface, kUnfinished}, {"row 96", add(S, {0x2C0, {0x80000060, 1, 2, 3, 4}}), FileWords::Surface, kNoSuch},
        {"a texture with nothing said of it", set(T, 0x80, 0x11001), FileWords::Textures, kMissing}, {"a border", add(T, {0x81, {0}}), FileWords::Textures, kRegister},
        {"a texture given", [&](Spec& s) { s.textures = sampled(); s.textures[2].values[0] = 0x00400040; }, FileWords::Textures, kBits},
        {"no way to repeat", [&](Spec& s) { s.textures = sampled(); s.textures[3].values[0] = 0x4000; }, FileWords::Textures, "a way to repeat a texture the hardware doesn't have"},
        {"no format 14", [&](Spec& s) { s.textures = sampled(); s.textures[6].values[0] = 14; }, FileWords::Textures, "a format the hardware doesn't have"},
        {"another buffer", add(I, {0x206, {0}}), FileWords::Inputs, kRegister}, {"the outputs", set(I, 0x2B9, 0xA0000103), FileWords::Inputs, kBits},
        {"one attribute less", set(I, 0x242, 2), FileWords::Inputs, kCounts}, {"and the other", set(I, 0x2B9, 0xA0000002), FileWords::Inputs, kCounts},
        {"two of one input", set(I, 0x2BB, 0x3040), FileWords::Inputs, "an input there isn't, or one given twice"}, {"input 12", set(I, 0x2BB, 0x314C), FileWords::Inputs, "an input there isn't, or one given twice"},
        {"no constant", drop(I, 0x232), FileWords::Inputs, "a fixed attribute with no value"}, {"a constant for no attribute", add(I, {0x232, {4, 0, 0, 0}}), FileWords::Inputs, "a value for an attribute there isn't"},
        {"off its alignment", set(I, 0x204, 0xC201), FileWords::Inputs, "an attribute or a gap off its own alignment"}, {"a gap off its own", set(I, 0x204, 0x2C10), FileWords::Inputs, "an attribute or a gap off its own alignment"},
        {"vertices in no part", kind(I, 0x203, 2), FileWords::Inputs, "vertices that aren't in the file's data"}, {"counted from 0", kind(I, 0x200, -1), FileWords::Inputs, "vertices not counted from where they are in every file"},
        {"a buffer kept", set(E, 0x203, 1), FileWords::End, kBits}, {"half a value", add(E, {0x232, {1, 2}}), FileWords::End, kUnfinished},
        {"buffers not let go", drop(E, 0x203), FileWords::End, "a buffer that isn't let go"},
        {"two draws", add(G, {0x22F, {1}}), FileWords::Indices, "more than one draw"}, {"triangles by strips", set(G, 0x25E, 0x01000000), FileWords::Indices, kBits},
        {"indices in no part", kind(G, 0x227, 2), FileWords::Indices, "indices that aren't in the file's data"}, {"no count", drop(G, 0x228), FileWords::Indices, kMissing},
        {"129 steps", [](Spec& s) { s.table[1].values.resize(1); }, FileWords::Table, "another number of steps than 256"}, {"which table", add(L, {0x1C5, {0}}), FileWords::Table, kRegister},
        {"a side of 2048", unit([](Command& c) { if (c.reg == 0x82) c.values[0] = 0x08000040; }), FileWords::Texture, kBits},
        {"the levels whole", unit([](Command& c) { if (c.reg == 0x84) c.mask = 0xF; }), FileWords::Texture, kPart},
        {"no such format", unit([](Command& c) { if (c.reg == 0x8E) c.values[0] = 0xE; }), FileWords::Texture, "a format the hardware doesn't have"},
        {"an image in no part", unit([](Command& c) { if (c.reg == 0x85) c.pointer = 2; }), FileWords::Texture, "an image that isn't in the file's data"},
        {"its sampling", unit([](Command& c) { if (c.reg == 0x8E) c.reg = 0x83; }), FileWords::Texture, kRegister},
    };
    for (const auto& c : kCases) {
        Recorder r;
        Spec s = spec();
        c.change(s);
        const Bytes file = build(s);
        const auto lists = read_file_lists(file.data(), file.size());
        check(lists != nullptr, std::string(c.what) + ": the file is read");
        if (!lists)
            continue;
        const Told t = compare(r, file, *lists, kPlaces, c.what);
        bool done = false;
        for (const FileWords::List& l : t.words.lists) {
            const char* const why = t.why.count(l.at) ? t.why.at(l.at) : nullptr;
            if (l.kind == c.kind && !done) {   // the first group
                check(why && !strcmp(why, c.why), std::string(c.what) + ": " + (why ? why : "told"));
                done = true;
            } else if (l.kind == FileWords::End && c.kind == FileWords::Inputs) {
                check(why && !strcmp(why, "what opens the mesh isn't known"), std::string(c.what) + ": its end is " + (why ? why : "told"));
            } else {
                check(!why, std::string(c.what) + ": " + kNames[l.kind] + " isn't told: " + (why ? why : ""));
            }
        }
    }
    Bytes file = build(spec());
    check(!read_file_lists(file.data(), 0x20), "a file cut short");
    file[4] = 0x20;
    check(!read_file_lists(file.data(), file.size()), "another version");
    // a list told, and then one at its place that isn't: the old one is forgotten
    Recorder r;
    Spec s = spec();
    const Bytes good = build(s);
    s.surface[0].values[0] = 3;
    const Bytes bad = build(s);
    const auto first = read_file_lists(good.data(), good.size()), second = read_file_lists(bad.data(), bad.size());
    check(first && second, "both are read");
    if (first && second) {
        compare(r, good, *first, kPlaces, "the good one");
        compare(r, bad, *second, kPlaces, "one that isn't known, in its place");
    }
}

static bool ends(const std::string& s, const char* e) { return s.size() >= strlen(e) && !s.compare(s.size() - strlen(e), strlen(e), e); }

static void dump() {
    const char* const path = getenv("ALBW_DUMP");
    albw_fs::RomFs fs;
    if (!path || !fs.open(path))
        return check(false, "no dump to read");
    long files = 0, others = 0, count[FileWords::kKinds] = {};
    std::map<std::string, long> why;
    const auto one = [&](const std::string& where, const uint8_t* data, size_t size) {
        if (size < 0x44 || memcmp(data, "BCH", 4))
            return;
        if (data[4] != 0x21) {
            ++others;
            return;
        }
        ++files;
        const Bytes file(data, data + size);
        const auto lists = read_file_lists(file.data(), file.size());
        check(lists != nullptr, where + ": not read");
        if (!lists)
            return;
        Recorder r;
        const Told t = compare(r, file, *lists, kPlaces, where);
        for (const FileWords::List& l : t.words.lists) {
            ++count[l.kind];
            if (const char* const w = t.why.count(l.at) ? t.why.at(l.at) : nullptr)
                ++why[std::string(kNames[l.kind]) + ": " + w];
        }
    };
    std::vector<std::string> names;
    fs.for_each_file([&](const std::string& p, uint64_t) { names.push_back(p); });
    for (const std::string& p : names) {
        const bool archive = ends(p, ".szs") || ends(p, ".arc");
        const auto f = archive || ends(p, ".bch") ? fs.open_file(p) : nullptr;
        if (!f)
            continue;
        Bytes raw(size_t(f->size()));
        f->read_at(0, raw.data(), raw.size());
        if (!archive) {
            one(p, raw.data(), raw.size());
            continue;
        }
        Bytes plain = raw;
        if (albw_fs::yaz0_is(raw.data(), raw.size()))
            check(albw_fs::yaz0_decompress(raw.data(), raw.size(), 1u << 29, &plain) == albw_fs::Yaz0Status::Ok, p + ": not unpacked");
        albw_fs::Sarc s;
        check(s.open(std::make_shared<const Bytes>(plain)), p + ": not opened");
        for (const albw_fs::SarcEntry& e : s.entries())
            one(p + "#" + e.name, s.data(e), e.size);
    }
    printf("files %ld, of other versions %ld\n", files, others);
    for (int k = 0; k < FileWords::kKinds; ++k)
        printf("%s: %ld\n", kNames[k], count[k]);
    for (const auto& [what, n] : why)
        printf("not told, %s: %ld\n", what.c_str(), n);
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const std::map<std::string, void (*)()> kTests = {{"made", made}, {"moved", moved}, {"refused", refused}, {"dump", dump}};
    const auto it = kTests.find(argc > 1 ? argv[1] : "");
    if (it != kTests.end())
        it->second();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
