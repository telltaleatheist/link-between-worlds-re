#include "game_copy.h"

#include <cstdio>
#include <filesystem>
#include <memory>

#include "../platform/fs/sha1.h"
#include "rekit/archive.h"
#include "rekit/ds_dump.h"
#include "rekit/files.h"
#include "rekit/search.h"
#include "rekit/sdl/setup_serve.h"

namespace fs = std::filesystem;

namespace albw_app {

namespace {

constexpr const char* kDumpEndings[] = {".3ds", ".cci", ".cxi", ".cia"};
constexpr const char* kCopyMark = "albw-copy.txt";   // in a folder our setup filled

std::string lower_ending(const std::string& name) {
    std::string e = name.substr(name.find_last_of('.') == std::string::npos ? name.size() : name.find_last_of('.'));
    for (char& c : e)
        c = c >= 'A' && c <= 'Z' ? char(c + 32) : c;
    return e;
}

bool dump_name(const std::string& name) {
    const std::string e = lower_ending(name);
    for (const char* d : kDumpEndings)
        if (e == d)
            return true;
    return false;
}

// The bytes of a find: a plain file's, the file the look unpacked from an archive, or else read from inside the archives,
// in order. Closed with the object.
class Reader {
public:
    bool open(const rekit::Found& f) {
        fs::path plain = f.unpacked ? f.unpacked->path() : f.path;
        std::error_code ec;
        if (f.on_disk || f.unpacked) {
            if (f.on_disk && !f.steps.empty())
                plain /= f.steps.back().entry;   // one in a picked folder
            size_ = int64_t(fs::file_size(plain, ec));
            return (file_ = SDL_IOFromFile(plain.string().c_str(), "rb")) != nullptr;
        }
        for (size_t i = 0; i < f.steps.size(); ++i) {
            archives_.push_back(std::make_unique<rekit::ArchiveReader>());
            if (i == 0 ? !archives_[0]->open_file(f.path) : !archives_[i]->open_stream(archives_[i - 1]->entry_stream()))
                return false;
            rekit::ArchiveReader::Entry e;
            do {
                if (!archives_[i]->next(&e))
                    return false;
            } while (e.dir || e.path != f.steps[i].entry);
            size_ = e.size;
        }
        return !archives_.empty();
    }
    ~Reader() {
        while (!archives_.empty())   // the inner ones read from the outer
            archives_.pop_back();
        if (file_)
            SDL_CloseIO(file_);
    }
    int64_t size() const { return size_; }   // below 0: not known
    int64_t read(uint8_t* to, size_t n) {
        if (!file_)
            return archives_.back()->read(to, n);
        const size_t got = SDL_ReadIO(file_, to, n);
        return got || SDL_GetIOStatus(file_) == SDL_IO_STATUS_EOF ? int64_t(got) : -1;
    }

private:
    std::vector<std::unique_ptr<rekit::ArchiveReader>> archives_;
    SDL_IOStream* file_ = nullptr;
    int64_t size_ = -1;
};

// A dump copied into `out` (from an archive, or a plain one the player wants copied), whole or not at all.
rekit::sdl::InstallResult copy_in(const rekit::Found& f, const std::string& out, const rekit::sdl::ProgressFn& progress, const Release& release,
                                  const albw_text::StringTable& strings) {
    rekit::sdl::InstallResult r;
    const std::string name = "game" + lower_ending(f.steps.empty() ? f.path : f.steps.back().entry);
    const std::string stage = rekit::stage_folder(out);
    std::error_code ec;
    const auto stop = [&](const std::string& key, const std::string& detail) {
        std::error_code e2;
        fs::remove_all(stage, e2);   // the kit's own name for it, made here
        r.summary = strings.format(key, {{"folder", out}});
        r.detail = detail;
        return r;
    };
    fs::create_directories(stage, ec);
    if (ec)
        return stop("setup.copy_failed", ec.message());
    const std::string to = (fs::path(stage) / name).string();
    uint64_t done = 0;
    {
        Reader from;
        if (!from.open(f))
            return stop("setup.copy_failed", "the picked file can't be read again");
        uint64_t needed = 0, room = 0;
        if (!rekit::has_room(stage, from.size(), &needed, &room))
            return stop("setup.copy_no_room", std::to_string(needed) + " bytes needed, " + std::to_string(room) + " free");
        SDL_IOStream* file = SDL_IOFromFile(to.c_str(), "wb");
        if (!file)
            return stop("setup.copy_failed", SDL_GetError());
        std::vector<uint8_t> buffer(1u << 20);
        bool whole = true, stopped = false;
        int64_t n = 0;
        while (whole && !stopped && (n = from.read(buffer.data(), buffer.size())) > 0) {
            whole = SDL_WriteIO(file, buffer.data(), size_t(n)) == size_t(n);
            done += uint64_t(n);
            stopped = progress && !progress({strings.get("setup.copying"), from.size() > 0 ? double(done) / double(from.size()) : 0.0, "", ""});
        }
        whole = SDL_CloseIO(file) && whole && n >= 0 && (from.size() < 0 || done == uint64_t(from.size()) || stopped);
        if (stopped) {
            r.cancelled = true;
            return stop("setup.copy_stopped", "");
        }
        if (!whole)
            return stop("setup.copy_failed", "stopped after " + std::to_string(done) + " bytes");
    }
    std::string why;
    if (!is_the_game(to, release, strings, &why))
        return stop("setup.copy_failed", why);
    const std::string mark = "file=" + name + "\n";
    if (!SDL_SaveFile((fs::path(stage) / kCopyMark).string().c_str(), mark.data(), mark.size()))
        return stop("setup.copy_failed", SDL_GetError());
    if (!rekit::put_in_folder(stage, out, kCopyMark, ec))
        return stop("setup.copy_failed", ec.message());
    r.ok = true;
    r.install_dir = out;
    r.summary = strings.format("setup.copied", {{"folder", out}});
    return r;
}

}  // namespace

bool is_the_game(const std::string& path, const Release& release, const albw_text::StringTable& strings, std::string* why) {
    std::vector<uint8_t> code;
    std::string detail;
    const albw_fs::CodeBinStatus st = albw_fs::load_code_bin_expecting(path, "", release.code_size, release.code_sha1, release.program_id, &code, &detail);
    if (st == albw_fs::CodeBinStatus::Ok)
        return true;
    if (st == albw_fs::CodeBinStatus::Encrypted) {
        *why = strings.get("setup.encrypted");
        return false;
    }
    rekit::ds::Dump dump;
    if (st != albw_fs::CodeBinStatus::WrongRelease || !dump.open(path, &detail)) {
        *why = strings.get("setup.damaged");
        return false;
    }
    const rekit::ds::Info& info = dump.info();
    if (info.program_id == release.program_id)
        *why = strings.get("setup.other_version");
    else if (!release.product.empty() && info.product.rfind(release.product, 0) == 0)
        *why = strings.format("setup.other_region", {{"region", info.region}});
    else
        *why = strings.format("setup.other_game", {{"game", info.title.empty() ? info.product : info.title}});
    return false;
}

rekit::sdl::Game setup_recipe(const albw_text::StringTable& strings, const Release& release) {
    rekit::sdl::Game g;
    g.id = g.folder_key = kGameId;
    g.title = g.folder_name = strings.get("setup.title");
    g.pick_words = strings.get("setup.pick_words");
    g.find_sub = strings.get("setup.find_sub");
    g.find_show = strings.get("setup.find_show");
    g.file_in_place = true;
    g.file_list.on = true;
    g.file_list.folders = false;
    g.file_list.extensions.assign(std::begin(kDumpEndings), std::end(kDumpEndings));

    rekit::ds::register_ds_dump(g.rules);
    rekit::Clue code;
    code.kind = rekit::Clue::kDisc;
    code.path = "exefs/code.bin";
    code.judge = [release](const std::vector<uint8_t>& bytes) {
        rekit::Identity id;
        if (bytes.size() == release.code_size && albw_fs::sha1_hex(bytes.data(), bytes.size()) == release.code_sha1)
            id.game = kGameId, id.rank = 1;
        return id;
    };
    g.rules.clues.push_back(code);
    // Asked of each dump the kit's reader found no game in, one inside an archive too: why, kept for `recognise`.
    auto told = std::make_shared<std::string>();
    g.rules.readers.push_back([told, release, &strings](const std::string& path, const rekit::SourceRules&, rekit::Found*, std::string*) {
        std::string why;
        if (told->empty() && dump_name(path) && !is_the_game(path, release, strings, &why))
            *told = why;
        return false;
    });
    g.recognise = [told](const std::string&) {   // empty (no dump in it): the kit's own words
        std::string why;
        why.swap(*told);
        return why;
    };
    g.describe = [told, &strings](const rekit::Found&) {
        told->clear();
        return strings.get("setup.found");
    };
    // Dumps lying about, by their endings alone; the game's own search, so that the kit's looks for no installed copy and
    // `told` keeps to what the player picks.
    g.hints.endings.assign(std::begin(kDumpEndings), std::end(kDumpEndings));
    g.hints.scan_usb = true;
    g.search = [release, &strings, hints = g.hints] {
        return rekit::find_download(hints, [&](const std::string& path) {
            std::string why;
            return dump_name(path) && is_the_game(path, release, strings, &why);   // it offers disc images too
        });
    };
    g.install = [release, &strings](const rekit::Found& f, const std::string& out, const std::string&, const rekit::sdl::ProgressFn& progress) {
        return copy_in(f, out, progress, release, strings);
    };
    return g;
}

std::string install_folder(const std::string& user_folder) { return (fs::path(user_folder) / "install").make_preferred().string(); }

GameCopy find_copy(const std::string& user_folder, rekit::OwnFileLook look) {
    GameCopy c;
    const rekit::OwnFile own = rekit::own_file(user_folder, look);
    if (own.state == rekit::OwnFile::kReady) {
        c.path = own.path;
        c.in_place = true;
        return c;
    }
    c.words = own.words;
    if (own.state != rekit::OwnFile::kNone)
        return c;
    const fs::path in = install_folder(user_folder);
    std::error_code ec;
    if (look == rekit::OwnFileLook::kStart)
        rekit::finish_fill(in.string());
    if (!fs::is_regular_file(in / kCopyMark, ec) || rekit::filling(in.string()))
        return c;
    for (const char* e : kDumpEndings)
        if (const fs::path p = in / (std::string("game") + e); fs::is_regular_file(p, ec))
            c.path = p.string();
    return c;
}

rekit::Status status_of(const std::string& user_folder, const std::string& given, const std::string& version) {
    rekit::Status s;
    s.game = kGameId;
    s.version = version;
    s.user = user_folder;
    s.setup = rekit::kServedSetup;
    s.play = rekit::kPlayOptions;
#if defined(__linux__)
    s.needs.push_back(rekit::kNeedsVulkan);   // the renderer's only way to draw there
#endif
    const rekit::OwnFile own = given.empty() ? rekit::own_file(user_folder, rekit::OwnFileLook::kStatus) : rekit::OwnFile();
    rekit::own_file_status(own, &s);
    if (own.state != rekit::OwnFile::kNone)
        return s;
    std::error_code ec;
    if (!given.empty()) {
        s.where = given;
        s.in_place = true;
        if (fs::is_regular_file(given, ec))
            s.state = rekit::Status::kReady;
        return s;
    }
    const GameCopy c = find_copy(user_folder, rekit::OwnFileLook::kStatus);
    if (!c.path.empty()) {
        s.state = rekit::Status::kReady;
        s.where = install_folder(user_folder);
    }
    return s;
}

}  // namespace albw_app
