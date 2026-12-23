// What the game's drawing tells our renderer, checked in the start-up's own cases (docs/draw-record.md, "What the test needs"): the program's one
// recorder, told from its start so that lists made then are known, and a check of the commands an op writes against what was told meanwhile.
#ifndef ALBW_TESTS_OBJECTS_TOLD_OPS_H
#define ALBW_TESTS_OBJECTS_TOLD_OPS_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "../gfx/file_words.h"
#include "../gfx/words_check.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/render_mgr.h"
#include "game/sdk/gx.h"
#include "game/sead/heap.h"

namespace nw {
namespace lyt {
class GameLayout;
}
}

namespace objtest {

inline albw_gfx::record::Recorder& recorder() {
    static albw_gfx::record::Recorder r;
    return r;
}

// Draws a told frame, whose picture is copied to `to`, and compares what it drew (picture_ops.cpp): in the program made with a renderer, else null.
// `layout`: the window's, when the frame shows nothing else. `cover`: the frame is the one before with this color over it.
inline void (*gPicture)(const albw_gfx::record::Frame& frame, const nw::lyt::GameLayout* layout, uint32_t to, const std::string& what, const float* cover,
                        std::string& answer) = nullptr;

// The recorder, with every list told of kept in the order they were made: where it is kept now.
class Watch final : public albw_gfx::record::Listener {
public:
    using Place = albw_gfx::record::Place;
    void set(albw_gfx::record::Setting s) override { recorder().set(std::move(s)); }
    void draw(albw_gfx::record::Draw d) override { recorder().draw(std::move(d)); }
    void fill(const albw_gfx::record::Fill& f) override { recorder().fill(f); }
    void copy(const albw_gfx::record::Copy& c) override { recorder().copy(c); }
    void copy(const albw_gfx::record::ByteCopy& c) override { recorder().copy(c); }
    void close() override {
        open = 0;
        recorder().close();
    }
    void begin_list() override { recorder().begin_list(); }
    void end_list(Place p) override {
        recorder().end_list(p);
        drop(p);
        lists.push_back(p);
    }
    void move_list(Place from, Place to) override {
        recorder().move_list(from, to);
        drop(from);
        drop(to);
        lists.push_back(to);
    }
    void forget_list(Place p) override {
        recorder().forget_list(p);
        drop(p);
    }
    void call(Place p) override {
        ++calls;
        ++open;
        recorder().call(p);
    }
    uint32_t object(const void* o) override { return recorder().object(o); }
    void forget_object(const void* o) override { recorder().forget_object(o); }
    uint32_t program(const std::string& name) override { return recorder().program(name); }
    void changed(const void* bytes, uint32_t address, uint32_t size) override { recorder().changed(bytes, address, size); }
    void freed(const void* bytes, size_t size) override {
        recorder().freed(bytes, size);
        const char* const from = static_cast<const char*>(bytes);
        const std::less<const char*> before;
        dropIf([&](const Place& l) { return l.bytes && !before(static_cast<const char*>(l.bytes), from) && before(static_cast<const char*>(l.bytes), from + size); });
    }
    void freed(uint32_t address, uint32_t size) override {
        recorder().freed(address, size);
        dropIf([&](const Place& l) { return l.address && l.address - address < size; });
    }

    std::vector<Place> lists;
    unsigned calls = 0, open = 0;   // of lists: since a "rltoldfrom", and those that wait to be closed
    bool kept = false;              // since a "rltoldfrom": the test looks at the record itself, and nothing else may start it over

private:
    template <typename F>
    void dropIf(F which) {
        lists.erase(std::remove_if(lists.begin(), lists.end(), which), lists.end());
    }
    void drop(const Place& p) {
        dropIf([&](const Place& l) { return l.bytes == p.bytes && l.address == p.address; });
    }
};
inline Watch& watch() {
    static Watch w;
    return w;
}

// The words given to the GPU's memory, by their physical address there: ours keeps none (RenderMgr::uploadToVram).
inline std::map<uint32_t, std::vector<uint32_t>>& vram() {
    static std::map<uint32_t, std::vector<uint32_t>> v;
    return v;
}
inline void keepVram(const void* src, uint32_t dst, uint32_t size) {
    std::vector<uint32_t>& to = vram()[nn::gx::virtualToPhysical(dst)];
    to.assign(size / 4, 0);
    std::memcpy(to.data(), src, size / 4 * 4);
}

// Our words at a physical address and how many there can be: in the GPU's memory, in one of its blocks, or in a heap's block.
struct Words {
    const uint32_t* at = nullptr;
    std::size_t count = 0;
};
inline std::size_t wordsInHeap(const uint32_t* at) {
    const uint32_t start = sead::Heap::address3dsOf(at);
    std::size_t in = 0, out = start ? 0x4000 : 1;
    while (out - in > 1) {
        const std::size_t n = (in + out) / 2;
        (sead::Heap::address3dsOf(at + n) == start + 4 * n ? in : out) = n;
    }
    return start ? in + 1 : 0;
}
inline Words wordsAt(uint32_t physical) {
    for (const auto& v : vram())
        if (physical - v.first < 4 * v.second.size())
            return {v.second.data() + (physical - v.first) / 4, v.second.size() - (physical - v.first) / 4};
    for (const albw::gpu::BlockNode* b : albw::gpu::State::instance().blocks)
        for (; b; b = b->next)
            if (physical - nn::gx::virtualToPhysical(b->base) < b->size)
                return {reinterpret_cast<const uint32_t*>(b->memory.data() + (physical - nn::gx::virtualToPhysical(b->base))),
                        (b->size - (physical - nn::gx::virtualToPhysical(b->base))) / 4};
    struct Look {
        uint32_t physical;
        const uint8_t* block;   // the one that starts last before it
        uint32_t start;
    } look{physical, nullptr, 0};
    std::vector<const sead::Heap*> todo;
    for (const sead::HeapArray* list : {&sead::HeapMgr::sRootHeaps, &sead::HeapMgr::sIndependentHeaps})
        todo.insert(todo.end(), list->items, list->items + list->count);
    while (!todo.empty()) {
        const sead::Heap* const h = todo.back();
        todo.pop_back();
        h->forEachBlock([](void* block, void* context) {
            Look& l = *static_cast<Look*>(context);
            const uint32_t at = nn::gx::virtualToPhysical(sead::Heap::address3ds(block));
            if (at <= l.physical && at >= l.start) {
                l.block = static_cast<const uint8_t*>(block);
                l.start = at;
            }
        }, &look);
        for (const sead::ListNode* n = h->children.front(); n != h->children.end(); n = n->next)
            todo.push_back(static_cast<const sead::TListNode<sead::Heap>*>(n)->data);
    }
    if (!look.block)
        return {};
    const uint32_t* const at = reinterpret_cast<const uint32_t*>(look.block + (physical - look.start));
    return {at, wordsInHeap(at)};
}

// The clears and picture copies told, against the records the GPU is given of them (28 bytes each: 2 memory filled, in two pieces; 3 a picture
// copied, its flags the formats, the flip and the scale). A difference goes in the answer.
inline void picturesTold(const uint8_t* records, uint32_t count, const albw_gfx::record::Frame& frame, std::string& answer) {
    using namespace albw_gfx::record;
    using albw_gfx::TexFormat;
    std::size_t next = 0;
    const auto say = [&](const std::string& what) { answer += ";told:" + what; };
    const auto word = [&](uint32_t r, uint32_t at) {
        uint32_t v;
        std::memcpy(&v, records + 28 * r + at, 4);
        return v;
    };
    // The value a buffer of the format is filled with, from the color as told.
    const auto pixel = [](const Fill& f) -> uint32_t {
        const albw_gfx::Rgba c = f.value;
        if (f.depth_stencil) {   // a depth of 1 is the top one, and 0 to 1 are cut in 2 to the bits
            const double top = f.depth_bits == 16 ? 65536.0 : 16777216.0;
            const uint32_t d = uint32_t(std::min(top - 1, f.depth > 0 ? double(f.depth) * top : 0.0));
            return d | uint32_t(f.stencil) << 24;
        }
        switch (f.format) {
        case TexFormat::RGBA8: return uint32_t(c.r) << 24 | uint32_t(c.g) << 16 | uint32_t(c.b) << 8 | c.a;
        case TexFormat::RGB5A1: return uint32_t(c.r >> 3) << 11 | uint32_t(c.g >> 3) << 6 | uint32_t(c.b >> 3) << 1 | c.a >> 7;
        case TexFormat::RGB565: return uint32_t(c.r >> 3) << 11 | uint32_t(c.g >> 2) << 5 | c.b >> 3;
        default: return uint32_t(c.r >> 4) << 12 | uint32_t(c.g >> 4) << 8 | uint32_t(c.b >> 4) << 4 | c.a >> 4;
        }
    };
    for (uint32_t r = 0; r < count; ++r) {
        if (records[28 * r] == 2)
            for (const uint32_t at : {4u, 0x10u}) {
                if (!word(r, at) || !(word(r, at + 8) & 0x7FFFFF))
                    continue;
                const Fill* const f = next < frame.events.size() ? std::get_if<Fill>(&frame.events[next++]) : nullptr;
                const uint32_t bits = 0x10 + (word(r, at + 8) >> 20 & 0x18);
                if (!f)
                    say("a_buffer_filled");
                else if (f->address != nn::gx::virtualToPhysical(word(r, at)) || (f->width * f->height * (bits / 8) & 0x7FFFFF) != (word(r, at + 8) & 0x7FFFFF))
                    say("the_buffer_filled");
                else if (f->depth_stencil != (at == 0x10) || pixel(*f) != word(r, at + 4) || (!f->depth_stencil && bits != (f->format == TexFormat::RGBA8 ? 0x20u : 0x10u)))
                    say("what_it_is_filled_with");
            }
        if (records[28 * r] == 3) {
            const Copy* const c = next < frame.events.size() ? std::get_if<Copy>(&frame.events[next++]) : nullptr;
            static const TexFormat kFormats[5] = {TexFormat::RGBA8, TexFormat::RGB8, TexFormat::RGB565, TexFormat::RGB5A1, TexFormat::RGBA4};
            const uint32_t flags = word(r, 0x14), scale = flags >> 7 & 3;
            if (!c)
                say("a_picture_copied");
            else if (c->from != nn::gx::virtualToPhysical(word(r, 4)) || (!c->flip && c->to != nn::gx::virtualToPhysical(word(r, 8))))
                say("where_a_picture_is_copied");
            else if ((uint32_t(c->from_height) << 16 | c->from_width) != word(r, 0xC) ||
                     (uint32_t(c->to_height << c->half_height) << 16 | uint32_t(c->to_width << c->half_width)) != word(r, 0x10))
                say("its_sizes");
            else if (c->from_format != kFormats[flags & 7] || c->to_format != kFormats[flags >> 3 & 7] || c->flip != ((flags & 0x40) != 0) ||
                     c->half_width != (scale > 0) || c->half_height != (scale == 2))
                say("how_it_is_copied");
        }
    }
    if (next != frame.events.size())
        say("more_than_was_done");
}

// Made before the commands are written, on a GPU that has nothing set yet.
class ToldCheck {
public:
    ToldCheck() {
        recorder().close();
        recorder().end_frame();
        recorder().forget_settings();
    }
    // A list the commands may call.
    void list(const uint32_t* words) {
        if (words)
            lists_.push_back(words);
    }
    // The commands from `from` to `end` read and compared. A difference goes in the op's answer, which the original's then isn't.
    void finish(const uint32_t* from, const uint32_t* end, std::string& answer) {
        recorder().draw(albw_gfx::record::Draw());
        recorder().close();
        frame = recorder().end_frame();
        albw_tests::WordsCheck words;
        words.compare_unread = true;
        words.find = [this](uint32_t physical) {
            for (const uint32_t* l : lists_)
                if (nn::gx::virtualToPhysical(sead::Heap::address3dsOf(l)) == physical)
                    return l;
            return wordsAt(physical).at;
        };
        words.feed(from, std::size_t(end - from));
        const std::vector<std::string> said = words.compare(frame);
        if (frame.lists_not_told)
            answer += ";told:" + std::to_string(frame.lists_not_told) + " lists called that no one told of";
        for (std::size_t i = 0; i < said.size() && i < 4; ++i)
            answer += ";told:" + said[i];
        for (char& c : answer)
            c = c == ' ' ? '_' : c;
    }
    // Whether every texture, vertex and index the draws name is somewhere in our memory, by what was told of it, and there where the game has it;
    // but for the textures the GPU makes itself.
    void bytes(std::string& answer, const std::vector<uint32_t>& made = {}) const {
        using namespace albw_gfx::record;
        const auto look = [&](const char* what, uint32_t address) {
            const uint8_t* const at = recorder().bytes(address);
            if (!at || at != reinterpret_cast<const uint8_t*>(wordsAt(address).at)) {
                char b[80];
                std::snprintf(b, sizeof b, ";told:%s_at_%08X_%s", what, address, at ? "is_other_bytes" : "with_no_bytes_told_of");
                if (answer.find(b) == std::string::npos)
                    answer += b;
            }
        };
        for (const Event& e : frame.events) {
            const Drawn* const d = std::get_if<Drawn>(&e);
            if (!d || !d->draw.count)
                continue;
            for (int i = 0; i < 3; ++i)
                if (const uint32_t at = d->state.image[i].address[0];   // 0 for one that isn't loaded
                    d->state.texture_use.on[i] && at && std::find(made.begin(), made.end(), at) == made.end())
                    look("a_texture", at);
            for (const Input& in : d->state.input)
                if (in.from == Input::Array)
                    look("vertices", in.address);
            if (d->draw.index != albw_gfx::record::Draw::InOrder)
                look("indices", d->draw.indices);
        }
    }
    albw_gfx::record::Frame frame;   // what was told, and at its end a draw of nothing

private:
    std::vector<const uint32_t*> lists_;
};

// Whether a list has been told of at a place.
inline bool toldAt(const Watch::Place& p) {
    return std::any_of(watch().lists.begin(), watch().lists.end(), [&](const Watch::Place& l) { return l.bytes == p.bytes && l.address == p.address; });
}

// The model files there are, and the words of the lists in each as its loader puts its parts: ours leaves the file as it was read.
struct LoadedFile {
    uint32_t lists = 0, size = 0;   // where the GPU finds the file's commands
    bool in_vram = false;
    albw_tests::FileWords words;
};
// The resources a test makes by itself, which no heap lists (resload_ops.cpp).
inline std::set<const albw::display::BchResource*>& ownFiles() {
    static std::set<const albw::display::BchResource*> s;
    return s;
}
inline std::vector<LoadedFile> loadedFiles() {
    std::set<const albw::display::BchResource*> all = ownFiles();
    std::vector<const sead::Heap*> todo;
    for (const sead::HeapArray* list : {&sead::HeapMgr::sRootHeaps, &sead::HeapMgr::sIndependentHeaps})
        todo.insert(todo.end(), list->items, list->items + list->count);
    while (!todo.empty()) {
        const sead::Heap* const h = todo.back();
        todo.pop_back();
        for (const sead::ListNode* n = h->disposers.front(); n != h->disposers.end(); n = n->next)
            all.insert(dynamic_cast<const albw::display::BchResource*>(static_cast<const sead::TListNode<sead::IDisposer>*>(n)->data));
        for (const sead::ListNode* n = h->children.front(); n != h->children.end(); n = n->next)
            todo.push_back(static_cast<const sead::TListNode<sead::Heap>*>(n)->data);
    }
    std::vector<LoadedFile> out;
    for (const albw::display::BchResource* r : all) {
        if (!r || !r->h3d || !r->h3d->filled || !r->h3d->header)
            continue;
        const albw::display::BchPlace* const s = r->h3d->sections;
        LoadedFile f;
        f.lists = s[albw::display::kBchCommands].address3ds;
        f.in_vram = s[albw::display::kBchCommands].inVram();
        f.words = albw_tests::fileWords(r->h3d->header, nn::gx::virtualToPhysical(s[albw::display::kBchData].address3ds),
                                        nn::gx::virtualToPhysical(s[albw::display::kBchDataExt].address3ds));
        f.size = uint32_t(4 * f.words.commands.size());
        out.push_back(std::move(f));
    }
    return out;
}

// Those files' lists: how many of each kind are told, and after a "-" how many aren't.
inline std::string fileLists() {
    const std::vector<LoadedFile> files = loadedFiles();
    int told[albw_tests::FileWords::kKinds] = {}, not_told[albw_tests::FileWords::kKinds] = {};
    int vram = 0;
    for (const LoadedFile& f : files) {
        vram += f.in_vram;
        for (const albw_tests::FileWords::List& l : f.words.lists)
            ++(toldAt(f.lists + l.at) ? told : not_told)[l.kind];
    }
    std::string out = std::to_string(files.size()) + " files, " + std::to_string(vram) + " in the GPU's memory:";
    static const char* const kNames[] = {"surfaces", "textures", "openings", "ends", "groups", "tables"};
    for (int k = 0; k < albw_tests::FileWords::kKinds; ++k)
        out += " " + std::string(kNames[k]) + " " + std::to_string(told[k]) + (not_told[k] ? "-" + std::to_string(not_told[k]) : "");
    return out;
}

// Every list told of so far called by itself and compared with its own words: how many there are, how many tell nothing, and what differs.
inline std::string checkLists() {
    std::string answer;
    int empty = 0, noWords = 0;
    const std::vector<LoadedFile> files = loadedFiles();
    for (const Watch::Place& p : watch().lists) {
        const auto file = std::find_if(files.begin(), files.end(), [&](const LoadedFile& f) { return p.address && p.address - f.lists < f.size; });
        if (file != files.end()) {
            const auto l = std::find_if(file->words.lists.begin(), file->words.lists.end(), [&](const auto& at) { return file->lists + at.at == p.address; });
            const std::vector<std::string> said = l == file->words.lists.end() ? std::vector<std::string>{"told of a place in a file where no list is"}
                                                                               : albw_tests::checkFileList(file->words, *l, recorder(), file->lists);
            for (std::size_t i = 0; i < said.size() && i < 4; ++i)
                answer += (i ? ";told:" : "|;told:") + said[i];
            continue;
        }
        Words w;
        if (p.bytes)
            w.count = wordsInHeap(w.at = static_cast<const uint32_t*>(p.bytes));
        else
            w = wordsAt(nn::gx::virtualToPhysical(p.address));
        // Some have no end of their own, and something else after them in their block: a list goes as far as what follows is commands and no
        // other list. One cut short would lack what was told of it.
        for (const Watch::Place& other : watch().lists)
            if (const auto* const at = static_cast<const uint32_t*>(other.bytes); at && std::less<>()(w.at, at) && std::less<>()(at, w.at + w.count))
                w.count = std::size_t(at - w.at);
        for (std::size_t i = 0; i < w.count;) {
            const uint32_t header = i + 1 < w.count ? w.at[i + 1] : 0xFFFF, more = header >> 20 & 0xFF;
            if ((header & 0xFFFF) >= albw_tests::Registers::kCount || (header && !(header & 0xFFFF)))
                w.count = i;
            i += 2 + more + (more & 1);
        }
        if (!w.count) {
            ++noWords;
            continue;
        }
        ToldCheck check;
        recorder().call(p);
        std::string said;
        check.finish(w.at, w.at + w.count, said);
        const auto* const d = std::get_if<albw_gfx::record::Drawn>(&check.frame.events.back());
        empty += d && d->state.known.none() && d->state.known_rows[0].none();
        if (!said.empty())
            answer += "|" + said;
    }
    return std::to_string(watch().lists.size()) + " lists, " + std::to_string(noWords) + " with no words of ours, " + std::to_string(empty) + " empty" + answer;
}

// The layouts' and texts' draws of `f` in words: how each is mixed, its alpha test, its textures and its two colors, then each piece: what it
// came from (its panes and texts numbered as they first come, or by the record's own numbers with `own`), its part, its first vertex, and where its first and last corners are.
inline std::string describe(const albw_gfx::record::Frame& f, bool own = false) {
    using namespace albw_gfx::record;
    std::string out;
    char b[200];
    const auto say = [&](const char* format, auto... v) {
        std::snprintf(b, sizeof b, format, v...);
        out += b;
    };
    std::vector<uint32_t> objects;
    for (const Event& e : f.events) {
        const Drawn* const d = std::get_if<Drawn>(&e);
        if (!d || !d->draw.count)
            continue;
        const State& s = d->state;
        const auto row = [&](float base, uint32_t k) { return s.rows[0][(0x20 + uint32_t(base)) % 96].v[3 - k]; };
        say("%sdraw", out.empty() ? "" : "|");
        if (s.mixing == Mixing::Logic)
            say(" logic %d", int(s.logic));
        else
            say(" blend %d.%d.%d.%d.%d.%d", int(s.blend.color), int(s.blend.alpha), int(s.blend.source_color), int(s.blend.target_color),
                int(s.blend.source_alpha), int(s.blend.target_alpha));
        if (s.alpha.on)
            say(" test %d.%d", int(s.alpha.pass), int(s.alpha_reference.value));
        for (int i = 0; i < 3; ++i)
            if (s.texture_use.on[i])
                say(" tex%d %dx%d.%d", i, int(s.size[i].width), int(s.size[i].height), int(s.format[i].format));
        const auto& white = s.combiner.stage[3].constant;
        const auto& black = s.combiner.stage[4].constant;
        say(" white %d.%d.%d.%d black %d.%d.%d.%d", white.r, white.g, white.b, white.a, black.r, black.g, black.b, black.a);
        for (const Piece& p : d->draw.pieces) {
            const std::size_t at = std::size_t(std::find(objects.begin(), objects.end(), p.source.object) - objects.begin());
            if (at == objects.size())
                objects.push_back(p.source.object);
            say(";%s%d.%u at %u+%u", p.source.kind == Source::Text ? "text" : p.source.kind == Source::Pane ? "pane" : "?", own ? int(p.source.object) : int(at), p.source.part,
                p.first, p.count);
            const float* const v = s.rows[0][(9 + p.first / 6) % 96].v;
            const float left = row(v[2], 2), top = row(v[2], 3), right = left + row(v[2], 0), bottom = top - row(v[2], 1);
            for (int c = 0; c < 2; ++c) {
                const float x = c ? right : left, y = c ? bottom : top;
                float to[2];
                for (int k = 0; k < 2; ++k) {
                    const float* const m = s.rows[0][(p.moving_first + k) % 96].v;
                    to[k] = m[3] * x + m[2] * y + m[0];
                }
                say(" (%g,%g)", double(to[0]), double(to[1]));
            }
            if (v[0] > 1)   // its corners' own colors
                for (uint32_t k = 0; p.source.kind == Source::Pane && k < 4; ++k)
                    say("%s%g.%g.%g.%g", k ? "," : " colors ", double(row(v[0] + float(k), 0) * 255), double(row(v[0] + float(k), 1) * 255),
                        double(row(v[0] + float(k), 2) * 255), double(row(v[0] + float(k), 3) * 255));
            else
                say(" alpha %g", double(v[0] * 255));
        }
    }
    return out;
}

}  // namespace objtest

#endif
