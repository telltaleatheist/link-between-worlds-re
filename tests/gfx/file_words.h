// For the tests alone: the words of the command lists in a model file as the game's loader leaves them, read apart from the reader of ours that
// tells them (src/platform/assets/bch_lists.h), and one list compared with what was told of it (docs/draw-record.md, "The lists in the model files").
#ifndef ALBW_TESTS_GFX_FILE_WORDS_H
#define ALBW_TESTS_GFX_FILE_WORDS_H

#include <cstdint>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../../src/platform/gfx/record/draw_record.h"
#include "words_check.h"

namespace albw_tests {

struct FileWords {
    enum Kind { Surface, Textures, Inputs, End, Indices, Table, Texture, kKinds };
    struct List {
        Kind kind = Surface;
        uint32_t at = 0, words = 0;   // in the commands
        uint32_t opening = 0, opening_words = 0;   // of an End: what comes before it
    };
    std::vector<uint32_t> commands;   // the relocations done
    std::vector<List> lists;          // each place once
};

// `file` is a version 0x21 one that fits its own tables. The places are the ones the GPU finds the data and its extension at.
inline FileWords fileWords(const uint8_t* file, uint32_t data, uint32_t dataExt) {
    const auto word = [](const uint8_t* p) { uint32_t v; std::memcpy(&v, p, 4); return v; };
    const uint8_t* const contents = file + word(file + 8);
    const uint8_t* const commands = file + word(file + 0x10);
    FileWords out;
    out.commands.resize(word(file + 0x28) / 4);
    if (!out.commands.empty())
        std::memcpy(out.commands.data(), commands, 4 * out.commands.size());
    std::set<uint32_t> pointers;   // the contents' words that are one, to the commands
    const uint8_t* const relocations = file + word(file + 0x1C);
    for (uint32_t i = 0; i < word(file + 0x34) / 4; ++i) {
        const uint32_t r = word(relocations + 4 * i), at = r & 0x1FFFFFF, to = r >> 25 & 0xF, in = r >> 29;
        if (in == 0 && to == 2)
            pointers.insert(4 * at);
        if (in != 2 || at >= out.commands.size())
            continue;
        uint32_t& w = out.commands[at];
        const uint32_t base = to <= 8 ? data : dataExt, fromVram = base - 0x18000000;
        if (to == 5 || to == 10) w = (w + base) >> 3;
        else if (to == 14) w = 0x18000000 >> 3;
        else if (to == 7 || to == 12) w = (w + fromVram) | 0x80000000;
        else w += fromVram;
    }
    std::set<std::pair<int, uint32_t>> seen;
    const auto list = [&](FileWords::Kind kind, uint32_t pointer, FileWords::List l = {}) {
        l.kind = kind;
        l.at = word(contents + pointer);
        l.words = word(contents + pointer + 4);
        if (pointers.count(pointer) && l.words && seen.insert({kind, l.at}).second)
            out.lists.push_back(l);
    };
    const auto each = [&](uint32_t table, auto f) {
        for (uint32_t i = 0; i < word(contents + table + 4); ++i)
            f(word(contents + word(contents + table) + 4 * i));
    };
    each(0, [&](uint32_t model) {
        for (uint32_t i = 0; i < word(contents + model + 0x38); ++i) {
            const uint32_t material = word(contents + model + 0x34) + 0x2C * i;
            list(FileWords::Textures, material + 0x10);
            list(FileWords::Surface, word(contents + material) + 0xC8);
        }
        for (uint32_t i = 0; i < word(contents + model + 0x44); ++i) {
            const uint32_t mesh = word(contents + model + 0x40) + 0x38 * i;
            list(FileWords::Inputs, mesh + 8);
            FileWords::List end;
            end.opening = word(contents + mesh + 8);
            end.opening_words = word(contents + mesh + 12);
            list(FileWords::End, mesh + 0x18, end);
            for (uint32_t g = 0; g < word(contents + mesh + 0x14); ++g)
                list(FileWords::Indices, word(contents + mesh + 0x10) + 0x34 * g + 0x2C);
        }
    });
    each(0x30, [&](uint32_t record) {
        for (uint32_t i = 0; i < (word(contents + record + 4) & 0x0FFFFFFF); ++i)
            list(FileWords::Table, word(contents + record) + 0x10 * i + 4);
    });
    each(0x24, [&](uint32_t record) {
        for (uint32_t unit = 0; unit < 3; ++unit)
            list(FileWords::Texture, record + 8 * unit);
    });
    return out;
}

// The list called at `lists` (where the file's commands are) on a GPU with nothing set but what the game always sets before such a one: what
// differs, a line each. `frame`, when given, gets what was told.
inline std::vector<std::string> checkFileList(const FileWords& f, const FileWords::List& l, albw_gfx::record::Recorder& r, uint32_t lists,
                                              albw_gfx::record::Frame* frame = nullptr) {
    using namespace albw_gfx::record;
    r.close();
    r.end_frame();
    r.forget_settings();
    WordsCheck words;
    words.compare_unread = true;
    const auto feed = [&](uint32_t at, uint32_t n) {
        if (at / 4 + uint64_t(n) <= f.commands.size())
            words.feed(f.commands.data() + at / 4, n);
        r.call(Place(lists + at));
    };
    const uint32_t from[] = {0x18000000 >> 3, 0xF0200};   // where the indices are counted from: a mesh's own list has it too
    words.feed(from, 2);
    if (l.kind == FileWords::End)
        feed(l.opening, l.opening_words);
    if (l.kind == FileWords::Table) {
        const uint32_t which[] = {0x500, 0xF01C5};
        words.feed(which, 2);
        r.set(LightTableNext{albw_gfx::kLutReflectG});
    }
    feed(l.at, l.words);
    r.draw(Draw());
    r.close();
    const Frame told = r.end_frame();
    if (frame)
        *frame = told;
    return words.compare(told);
}

}  // namespace albw_tests

#endif
