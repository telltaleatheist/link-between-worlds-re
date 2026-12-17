#include "romfs.h"

#include <algorithm>
#include <mutex>

#include "rekit/ds_dump.h"

namespace albw_fs {

// The open dump: the kit's reader, which seeks inside one stream, so reads are taken one at a time.
class RomfsSource {
public:
    rekit::ds::Dump dump;
    std::mutex lock;
};

namespace {

const std::string kRomfsPrefix = "romfs/";

// Splits "a/b/c" into components; false for ".", ".." (never found). Empty components are skipped.
bool normalize(const std::string& path, std::string* out) {
    out->clear();
    size_t i = 0;
    while (i < path.size()) {
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        const std::string c = path.substr(i, j - i);
        if (c == "." || c == "..") return false;
        if (!c.empty()) *out += "/" + c;
        i = j + 1;
    }
    return true;
}

}  // namespace

RomFs::RomFs() {}
RomFs::~RomFs() {}

bool RomFs::fail(const std::string& why) {
    close();
    error_ = why;
    return false;
}

void RomFs::close() {
    src_.reset();
    nodes_.clear();
    paths_.clear();
    open_ = false;
    files_ = dirs_ = total_ = 0;
}

const rekit::ds::Info& RomFs::info() const {
    static const rekit::ds::Info none;
    return src_ ? src_->dump.info() : none;
}

bool RomFs::open(const std::string& path) {
    close();
    error_.clear();
    auto src = std::make_shared<RomfsSource>();
    std::string err;
    if (!src->dump.open(path, &err)) return fail(err);
    const auto& files = src->dump.files();
    nodes_.emplace_back();   // the root
    nodes_[0].is_dir = true;
    paths_[""] = PathInfo{true, 0, 0};
    dirs_ = 1;
    for (size_t k = 0; k < files.size(); k++) {
        const auto& f = files[k];
        if (f.path.compare(0, kRomfsPrefix.size(), kRomfsPrefix) != 0) continue;
        const std::string rel = f.path.substr(kRomfsPrefix.size());
        uint32_t parent = 0;
        std::string full;
        size_t i = 0;
        while (i < rel.size()) {
            size_t j = rel.find('/', i);
            const bool last = j == std::string::npos;
            if (last) j = rel.size();
            const std::string name = rel.substr(i, j - i);
            full += "/" + name;
            auto it = paths_.find(full);
            if (last) {
                if (it != paths_.end()) return fail("the dump lists " + full + " twice, or as both a file and a directory");
                const uint32_t n = (uint32_t)nodes_.size();
                Node node;
                node.name = name;
                node.size = f.size;
                node.file = k;
                nodes_.push_back(node);
                nodes_[parent].children.push_back(n);
                paths_[full] = PathInfo{false, f.size, n};
                files_++;
                total_ += f.size;
            } else if (it == paths_.end()) {
                const uint32_t n = (uint32_t)nodes_.size();
                Node node;
                node.is_dir = true;
                node.name = name;
                nodes_.push_back(node);
                nodes_[parent].children.push_back(n);
                paths_[full] = PathInfo{true, 0, n};
                dirs_++;
                parent = n;
            } else if (!it->second.is_dir) {
                return fail("the dump lists " + full + " as both a file and a directory");
            } else {
                parent = it->second.node;
            }
            i = j + 1;
        }
    }
    src_ = src;
    open_ = true;
    return true;
}

const RomFs::PathInfo* RomFs::find(const std::string& path) const {
    if (!open_) return nullptr;
    std::string n;
    if (!normalize(path, &n)) return nullptr;
    auto it = paths_.find(n);
    return it == paths_.end() ? nullptr : &it->second;
}

bool RomFs::exists(const std::string& path) const { return find(path) != nullptr; }
bool RomFs::is_dir(const std::string& path) const { const PathInfo* p = find(path); return p && p->is_dir; }
bool RomFs::is_file(const std::string& path) const { const PathInfo* p = find(path); return p && !p->is_dir; }

std::unique_ptr<RomFile> RomFs::open_file(const std::string& path) const {
    const PathInfo* p = find(path);
    if (!p || p->is_dir) return nullptr;
    const Node& n = nodes_[p->node];
    return std::unique_ptr<RomFile>(new RomFile(src_, n.file, n.size));
}

bool RomFs::list(const std::string& path, std::vector<RomfsEntry>* out) const {
    const PathInfo* p = find(path);
    if (!p || !p->is_dir) return false;
    out->clear();
    for (uint32_t c : nodes_[p->node].children) {
        RomfsEntry e;
        e.name = nodes_[c].name;
        e.is_dir = nodes_[c].is_dir;
        e.size = nodes_[c].size;
        out->push_back(e);
    }
    return true;
}

bool RomFile::seek(uint64_t pos) {
    if (pos > size_) return false;
    pos_ = pos;
    return true;
}

size_t RomFile::read_at(uint64_t offset, void* buf, size_t n) const {
    if (offset >= size_) return 0;
    if (n > size_ - offset) n = (size_t)(size_ - offset);
    if (!n) return 0;
    std::lock_guard<std::mutex> g(src_->lock);
    return src_->dump.read(src_->dump.files()[file_], offset, n, (uint8_t*)buf) ? n : 0;
}

size_t RomFile::read(void* buf, size_t n) {
    const size_t got = read_at(pos_, buf, n);
    pos_ += got;
    return got;
}

}  // namespace albw_fs
