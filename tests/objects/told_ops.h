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
#include <thread>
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
    const uint32_t start = nn::gx::virtualToPhysical(dst), end = start + size;
    for (auto it = vram().begin(); it != vram().end();) {   // what was there before stays where this isn't
        const uint32_t from = it->first, past = from + 4 * uint32_t(it->second.size());
        std::vector<uint32_t> old;
        if (from >= end || past <= start) {
            ++it;
            continue;
        }
        old.swap(it->second);
        it = vram().erase(it);
        if (past > end)
            vram()[end].assign(old.end() - (past - end) / 4, old.end());
        if (from < start)
            vram()[from].assign(old.begin(), old.begin() + (start - from) / 4);
    }
    std::vector<uint32_t>& to = vram()[start];
    to.assign(size / 4, 0);
    std::memcpy(to.data(), src, size / 4 * 4);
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
inline std::vector<const albw::display::BchResource*> loadedResources() {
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
    std::vector<const albw::display::BchResource*> out;
    for (const albw::display::BchResource* r : all)
        if (r && r->h3d && r->h3d->filled && r->h3d->header)
            out.push_back(r);
    return out;
}
inline LoadedFile loadedFile(const albw::display::H3dResource& h) {
    const albw::display::BchPlace* const s = h.sections;
    LoadedFile f;
    f.lists = s[albw::display::kBchCommands].address3ds;
    f.in_vram = s[albw::display::kBchCommands].inVram();
    f.words = albw_tests::fileWords(h.header, nn::gx::virtualToPhysical(s[albw::display::kBchData].address3ds),
                                    nn::gx::virtualToPhysical(s[albw::display::kBchDataExt].address3ds));
    f.size = uint32_t(4 * f.words.commands.size());
    return f;
}
inline std::vector<LoadedFile> loadedFiles() {
    std::vector<LoadedFile> out;
    for (const albw::display::BchResource* r : loadedResources())
        out.push_back(loadedFile(*r->h3d));
    return out;
}

// Words of ours and how many there can be.
struct Words {
    const uint32_t* at = nullptr;
    std::size_t count = 0;
};
// Our bytes of the part of a model file that is at a physical address: its data, the data's extension or its shaders' lists, which the game may
// have put in the GPU's memory.
inline Words wordsInFiles(const std::vector<const albw::display::BchResource*>& files, uint32_t physical) {
    using namespace albw::display;
    for (const BchResource* r : files) {
        const BchPlace* const s = r->sections;
        const struct {
            const BchPlace &read, &placed;
            uint32_t size;   // its word in the header
        } parts[] = {{r->dataRead, s[kBchData], 0x2C}, {r->dataExtRead, s[kBchDataExt], 0x30}, {s[kBchBlockBHeap], s[kBchBlockB], 0x3C}};
        for (const auto& p : parts) {
            uint32_t size;
            std::memcpy(&size, r->h3d->header + p.size, 4);
            const uint32_t at = physical - nn::gx::virtualToPhysical(p.placed.address3ds);
            const uint8_t* const bytes = (p.read.isSet() ? p.read : p.placed).host;
            if (p.placed.address3ds && bytes && at < size)
                return {reinterpret_cast<const uint32_t*>(bytes + at), (size - at) / 4};
        }
    }
    return {};
}

inline std::size_t wordsInHeap(const uint32_t* at) {
    const uint32_t start = sead::Heap::address3dsOf(at);
    std::size_t in = 0, out = start ? 0x4000 : 1;
    while (out - in > 1) {
        const std::size_t n = (in + out) / 2;
        (sead::Heap::address3dsOf(at + n) == start + 4 * n ? in : out) = n;
    }
    return start ? in + 1 : 0;
}
// Our words at a physical address and how many there can be: in a model file, in the GPU's memory, in one of its blocks, or in a heap's block.
inline Words wordsAt(uint32_t physical) {
    if (const Words w = wordsInFiles(loadedResources(), physical); w.at)
        return w;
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

// Lists a test puts where the game would have its own, with other bytes there: each sets the color blended with to its own address. By that.
inline std::map<uint32_t, std::vector<uint32_t>>& standIns() {
    static std::map<uint32_t, std::vector<uint32_t>> s;
    return s;
}
inline void standIn(uint32_t address) {
    std::vector<uint32_t>& words = standIns()[nn::gx::virtualToPhysical(address)];
    words.assign(0x4000, 0);   // however many are called; what follows writes nothing
    words[0] = address;
    words[1] = 0x000F0103;
    albw_gfx::record::tell_list_begins();
    albw_gfx::record::tell(albw_gfx::record::BlendColor{{uint8_t(address), uint8_t(address >> 8), uint8_t(address >> 16), uint8_t(address >> 24)}});
    albw_gfx::record::tell_list_ends(address);
}

constexpr uint32_t kMarks = 0x40;   // the registers below this are what a test's own things write when they are drawn: none is the picture's

// Made before the commands are written, on a GPU that has nothing set yet.
class ToldCheck {
public:
    // `apart`: the commands may be a part of a list being made, so what is told goes in one of its own, which the frame is of.
    explicit ToldCheck(bool apart = false) : apart_(apart) {
        frames([] { recorder().close(); });
        recorder().end_frame();
        recorder().forget_settings();
        if (apart)
            recorder().begin_list();
    }
    ToldCheck(const ToldCheck&) = delete;
    ~ToldCheck() {   // not finished: what was told is let go
        if (apart_ && !finished_) {
            recorder().end_list(this);
            recorder().forget_list(this);
        }
    }
    // A list the commands may call.
    void list(const uint32_t* words) {
        if (words)
            lists_.push_back(words);
    }
    // The commands from `from` to `end` read and compared. A difference goes in the op's answer, which the original's then isn't.
    void finish(const uint32_t* from, const uint32_t* end, std::string& answer) {
        recorder().draw(albw_gfx::record::Draw());
        finished_ = true;
        if (apart_) {
            recorder().end_list(this);
            frames([this] { recorder().call(this); });
        }
        frames([] { recorder().close(); });
        frame = recorder().end_frame();
        recorder().forget_list(this);
        albw_tests::WordsCheck words;
        words.compare_unread = compare_unread;
        words.marks_below = marks_below;
        words.inputs = inputs;
        if (counted_from_vram) {   // as it is from the first frame on
            const uint32_t from_there[] = {0x18000000 >> 3, 0x000F0200};
            words.feed(from_there, 2);
        }
        std::map<uint32_t, LoadedFile> files;   // those with a list that is called, by where their commands are
        const std::vector<const albw::display::BchResource*> resources = loadedResources();
        words.find = [&](uint32_t physical, uint32_t count) -> const uint32_t* {
            for (const albw::display::BchResource* r : resources) {
                const albw::display::H3dResource* const h = r->h3d;
                const uint32_t at = physical - nn::gx::virtualToPhysical(h->sections[albw::display::kBchCommands].address3ds);
                uint32_t size;
                std::memcpy(&size, h->header + 0x28, 4);
                if (at < size && count <= (size - at) / 4)
                    return files.try_emplace(physical - at, files.count(physical - at) ? LoadedFile() : loadedFile(*h)).first->second.words.commands.data() + at / 4;
            }
            for (const uint32_t* l : lists_)
                if (nn::gx::virtualToPhysical(sead::Heap::address3dsOf(l)) == physical)
                    return l;
            if (const auto s = standIns().find(physical); s != standIns().end())
                return count <= s->second.size() ? s->second.data() : nullptr;
            const Words w = wordsAt(physical);
            return count <= w.count ? w.at : nullptr;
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
    // Whose each draw is said to be, which no word has: `right` answers it for a piece. The rows it says are moving were
    // all told here, or none was: the game leaves a matrix standing when the same thing is drawn again.
    template <typename F>
    void whose(std::string& answer, F right) const {
        using namespace albw_gfx::record;
        for (const Event& e : frame.events) {
            const Drawn* const d = std::get_if<Drawn>(&e);
            for (std::size_t i = 0; d && d->draw.count && i < d->draw.pieces.size(); ++i) {
                const Piece& p = d->draw.pieces[i];
                uint32_t rows = 0;
                for (uint32_t r = p.moving_first; r < std::min(uint32_t(p.moving_first) + p.moving_count, 96u); ++r)
                    rows += d->state.known_rows[0][r];
                if (!p.moving_count || p.moving_count % 3 || (rows && rows != p.moving_count) || !right(p)) {
                    char b[96];
                    std::snprintf(b, sizeof b, ";told:a_draw_of_%d.%u.%u_moved_by_%u+%u", int(p.source.kind), p.source.object, p.source.part, p.moving_first, p.moving_count);
                    answer += b;
                    return;
                }
            }
        }
    }
    albw_gfx::record::Frame frame;   // what was told, and at its end a draw of nothing
    bool compare_unread = true;      // words_check.h has these two
    uint32_t marks_below = 0;
    bool inputs = true;              // whether the vertices' layout is compared
    bool counted_from_vram = false;  // the vertices' and corners' places: said once, long before

private:
    // Told to the frame, whatever list is open: by a thread that has none.
    template <typename F>
    static void frames(F f) {
        std::thread(f).join();
    }
    bool apart_, finished_ = false;
    std::vector<const uint32_t*> lists_;
};

// The same for what is written where a cursor stands: meshes, whose layouts follow one another.
class CursorCheck {
public:
    explicit CursorCheck(const albw::gpu::CommandCursor& cursor, uint32_t marks_below = 0) : cursor_(cursor), from_(cursor.at) {
        check.compare_unread = false;
        check.counted_from_vram = true;
        check.marks_below = marks_below;
    }
    void finish(std::string& answer) {
        const uint32_t n = (cursor_.at - from_) / 4;
        const uint32_t* const words = n ? albw::gpu::commandSpace(from_, n, 0) : nullptr;
        check.finish(words, words + n, answer);
        if (places)
            check.bytes(answer);
    }
    ToldCheck check{true};
    bool places = true;   // whether the vertices, corners and textures are looked for where they are said to be

private:
    const albw::gpu::CommandCursor& cursor_;
    uint32_t from_;
};

// The same for what is written in the GPU's block in use, by what calls lists of meshes: a layer, or a model drawn over another picture.
class BlockCheck {
public:
    explicit BlockCheck(uint32_t marks_below = 0) : block_(albw::gpu::State::instance().current), from_(albw::gpu::State::instance().cursor) {
        check.compare_unread = false;
        check.counted_from_vram = true;
        check.marks_below = marks_below;
    }
    void finish(std::string& answer, const std::vector<uint32_t>& made = {}) {
        const albw::gpu::State& g = albw::gpu::State::instance();
        if (!block_ || g.current != block_)
            return;
        const uint8_t* const at = block_->memory.data();
        check.finish(reinterpret_cast<const uint32_t*>(at + (from_ - block_->base)), reinterpret_cast<const uint32_t*>(at + (g.cursor - block_->base)), answer);
        check.bytes(answer, made);
    }
    ToldCheck check;

private:
    const albw::gpu::BlockNode* block_;
    uint32_t from_;
};

// Whether a list has been told of at a place.
inline bool toldAt(const Watch::Place& p) {
    return std::any_of(watch().lists.begin(), watch().lists.end(), [&](const Watch::Place& l) { return l.bytes == p.bytes && l.address == p.address; });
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
    static const char* const kNames[] = {"surfaces", "textures", "openings", "ends", "groups", "tables", "units"};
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
