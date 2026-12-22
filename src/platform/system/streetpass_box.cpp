#include "streetpass_box.h"

#include <cstring>
#include "../ctr/le_bytes.h"

namespace albw_system {

using albw_fs::SaveStatus;

static const char* const kFileName = "StreetPass.bin";

using albw_ctr::le16;
using albw_ctr::le32;
static uint64_t rd64(const uint8_t* p) { return (uint64_t)le32(p) | ((uint64_t)le32(p + 4) << 32); }
static void wr16(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void wr32(uint8_t* p, uint32_t v) { wr16(p, v & 0xFFFF); wr16(p + 2, v >> 16); }
static void wr64(uint8_t* p, uint64_t v) { wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32)); }

const char* add_status_text(AddStatus s) {
    switch (s) {
        case AddStatus::Ok: return "ok";
        case AddStatus::BadHearts: return "hearts must be 3 to 20";
        case AddStatus::BadPart: return "a part must be 0 to 2";
        case AddStatus::BadMode: return "a mode must be 0 to 2";
        case AddStatus::BadItem: return "an item is out of range";
        case AddStatus::BadChallenges: return "challenges must be 0 to 50";
        case AddStatus::BadName: return "the name is not allowed";
        case AddStatus::Full: return "the box is full";
        case AddStatus::SaveFailed: return "the box could not be saved";
    }
    return "?";
}

// 0x004F01F4: 0 for an item index the game accepts, 1 for the rest.
static bool item_index_ok(uint32_t i) { return i <= (uint32_t)kMaxItemIndex; }

bool name_ok(const std::u16string& name) {
    if (name.empty() || name.size() > kNameUnits) return false;
    for (char16_t c : name) {
        bool ok = (c >= u'0' && c <= u'9') || (c >= u'A' && c <= u'Z') || (c >= u'a' && c <= u'z') || c == u' ' || c == u'-' ||
                  c == u'_' || c == u'.' || c == u'!';
        if (!ok) return false;
    }
    return true;
}

// 0x00560AB8: the packed word's ranges, the flag byte, the name.
static BodyCheck check_fields(const uint8_t* b, bool filter_name) {
    uint32_t w = le32(b);
    if (((w & 0x1F) - 3) >= 0x12) return BodyCheck::Invalid;                 // hearts 3 to 20
    uint32_t pa = (w >> 7) & 3, pb = (w >> 9) & 3, ma = (w >> 11) & 3, mb = (w >> 13) & 3;
    if (pa > 2 || pb > 2 || ma > 2 || mb > 2) return BodyCheck::Invalid;
    uint32_t ia = (w >> 15) & 0x1F, ib = (w >> 20) & 0x1F;
    if (ia >= 0x1D || ib >= 0x1D) return BodyCheck::Invalid;
    if (ma != 1 && ia != 0 && !item_index_ok(ia)) return BodyCheck::Invalid;
    if (mb != 1 && ib != 0 && !item_index_ok(ib)) return BodyCheck::Invalid;
    if ((w >> 26) > 0x32) return BodyCheck::Invalid;
    if (b[0x32] != 0) return BodyCheck::Rejected;
    if (filter_name) {
        std::u16string name;
        for (size_t i = 0; i < kNameUnits; i++) {
            char16_t c = (char16_t)le16(b + 4 + 2 * i);
            if (c == 0) break;
            name.push_back(c);
        }
        if (!name_ok(name)) return BodyCheck::Rejected;
    }
    return BodyCheck::Ok;
}

BodyCheck check_body(const uint8_t* body, size_t n, bool filter_name) {
    if (!body || n != kBodySize) return BodyCheck::Invalid;
    if (le16(body + 0x34) != kBodyVersion) return BodyCheck::Invalid;
    if (albw_fs::save_crc32(body, 0x38) != le32(body + 0x38)) return BodyCheck::Invalid;   // 0x003E300C is the standard CRC-32
    return check_fields(body, filter_name);
}

AddStatus build_body(const ShadowLinkFields& f, std::array<uint8_t, kBodySize>* out) {
    if (f.hearts < 3 || f.hearts > 20) return AddStatus::BadHearts;
    for (int p : {f.part_a, f.part_b}) if (p < 0 || p > 2) return AddStatus::BadPart;
    for (int m : {f.mode_a, f.mode_b}) if (m < 0 || m > 2) return AddStatus::BadMode;
    if (f.item_a < 0 || f.item_a >= 0x1D || f.item_b < 0 || f.item_b >= 0x1D) return AddStatus::BadItem;
    if (f.mode_a != 1 && f.item_a != 0 && !item_index_ok((uint32_t)f.item_a)) return AddStatus::BadItem;
    if (f.mode_b != 1 && f.item_b != 0 && !item_index_ok((uint32_t)f.item_b)) return AddStatus::BadItem;
    if (f.challenges < 0 || f.challenges > kMaxChallenges) return AddStatus::BadChallenges;
    if (!name_ok(f.name)) return AddStatus::BadName;
    out->fill(0);
    uint8_t* b = out->data();
    uint32_t w = (uint32_t)f.hearts | ((uint32_t)f.part_a << 7) | ((uint32_t)f.part_b << 9) | ((uint32_t)f.mode_a << 11) |
                 ((uint32_t)f.mode_b << 13) | ((uint32_t)f.item_a << 15) | ((uint32_t)f.item_b << 20) |
                 ((uint32_t)f.challenges << 26);
    wr32(b, w);
    for (size_t i = 0; i < f.name.size(); i++) wr16(b + 4 + 2 * i, f.name[i]);
    wr16(b + 0x34, kBodyVersion);
    wr32(b + 0x38, albw_fs::save_crc32(b, 0x38));
    return AddStatus::Ok;
}

std::vector<uint8_t> build_message(const std::array<uint8_t, kBodySize>& body) {
    std::vector<uint8_t> m(kMessageSize, 0);
    wr16(m.data(), kMessageMagic);
    wr32(m.data() + 4, (uint32_t)kMessageSize);     // the total size
    wr32(m.data() + 8, (uint32_t)kHeaderSize);      // the header, with no extra blocks
    wr32(m.data() + 0xC, (uint32_t)kBodySize);
    memcpy(m.data() + kHeaderSize, body.data(), kBodySize);
    return m;
}

bool check_message(const uint8_t* buf, size_t n, size_t* body_offset, size_t* body_size) {
    if (!buf || n < kHeaderSize || n > 0x19000) return false;
    if (le16(buf) != kMessageMagic) return false;
    uint32_t total = le32(buf + 4), hdr = le32(buf + 8), body = le32(buf + 0xC);
    if (total > n) return false;
    if ((uint64_t)hdr + body + kFooterSize > total) return false;
    if (hdr < kHeaderSize) return false;
    if (body_offset) *body_offset = hdr;
    if (body_size) *body_size = body;
    return true;
}

// ---- the saved file, always kSavedSize bytes: "SPB1", count (u32), next id (u64), kBoxCapacity slots of (id u64, body 60 bytes),
// a CRC-32 of all before it.
const char* StreetPassBox::file_name() { return kFileName; }

bool StreetPassBox::saved_file_ok(const std::string& name, const uint8_t* d, size_t n) {
    if (name != kFileName) return true;
    if (n < 20 || memcmp(d, "SPB1", 4) != 0) return false;
    uint32_t count = le32(d + 4);
    if (count > kBoxCapacity || n != kSavedSize) return false;
    if (albw_fs::save_crc32(d, n - 4) != le32(d + n - 4)) return false;
    for (uint32_t i = 0; i < count; i++)
        if (check_body(d + 16 + (size_t)i * (8 + kBodySize) + 8, kBodySize, false) != BodyCheck::Ok) return false;
    return true;
}

SaveStatus StreetPassBox::load(albw_fs::SaveStore* store) {
    store_ = store;
    store_->set_validator([](const std::string& name, const uint8_t* d, size_t n) {
        return StreetPassBox::saved_file_ok(name, d, n) && albw_fs::game_save_file_ok(name, d, n);
    });
    albw_fs::SaveReadResult r;
    SaveStatus st = store_->read(kFileName, &r);
    messages_.clear();
    next_id_ = 1;
    loaded_ = st == SaveStatus::Ok || st == SaveStatus::NotFound || st == SaveStatus::Corrupt;
    if (st == SaveStatus::Ok && saved_file_ok(kFileName, r.data.data(), r.data.size())) {
        const uint8_t* d = r.data.data();
        uint32_t count = le32(d + 4);
        next_id_ = rd64(d + 8);
        for (uint32_t i = 0; i < count; i++) {
            const uint8_t* p = d + 16 + (size_t)i * (8 + kBodySize);
            Message m;
            m.id = rd64(p);
            memcpy(m.body.data(), p + 8, kBodySize);
            messages_.push_back(m);
        }
        return SaveStatus::Ok;
    }
    if (st == SaveStatus::NotFound || st == SaveStatus::Corrupt) return SaveStatus::Ok;
    return st;
}

SaveStatus StreetPassBox::save() {
    if (!store_) return SaveStatus::NotOpen;
    std::vector<uint8_t> b(kSavedSize, 0);
    memcpy(b.data(), "SPB1", 4);
    wr32(b.data() + 4, (uint32_t)messages_.size());
    wr64(b.data() + 8, next_id_);
    for (size_t i = 0; i < messages_.size(); i++) {
        uint8_t* p = b.data() + 16 + i * (8 + kBodySize);
        wr64(p, messages_[i].id);
        memcpy(p + 8, messages_[i].body.data(), kBodySize);
    }
    wr32(b.data() + b.size() - 4, albw_fs::save_crc32(b.data(), b.size() - 4));
    SaveStatus st = SaveStatus::Ok;
    if (!store_->exists(kFileName)) {
        st = store_->create(kFileName, b.size());
    }
    if (st == SaveStatus::Ok) st = store_->write(kFileName, 0, b.data(), b.size());
    if (st == SaveStatus::Ok) st = store_->commit();
    else store_->rollback();
    last_save_ = st;
    dirty_ = st != SaveStatus::Ok;
    return st;
}

SaveStatus StreetPassBox::clear() {
    if (store_ && store_->exists(kFileName)) {
        SaveStatus st = store_->remove(kFileName);
        if (st == SaveStatus::Ok) st = store_->commit();   // the commit keeps the file and its backup before it decides
        else store_->rollback();
        last_save_ = st;
        if (st != SaveStatus::Ok) return st;
    }
    messages_.clear();
    next_id_ = 1;
    dirty_ = false;
    return SaveStatus::Ok;
}

SaveStatus StreetPassBox::flush() { return dirty_ ? save() : SaveStatus::Ok; }

AddStatus StreetPassBox::add_body(const std::array<uint8_t, kBodySize>& body, uint64_t* id) {
    if (check_body(body.data(), kBodySize, true) != BodyCheck::Ok) return AddStatus::BadName;
    if (messages_.size() >= max_pending_) return AddStatus::Full;
    Message m;
    m.id = next_id_++;
    m.body = body;
    messages_.push_back(m);
    if (id) *id = m.id;
    if (store_ && save() != SaveStatus::Ok) return AddStatus::SaveFailed;
    return AddStatus::Ok;
}

AddStatus StreetPassBox::add_shadow_link(const ShadowLinkFields& f, uint64_t* id) {
    std::array<uint8_t, kBodySize> body;
    AddStatus st = build_body(f, &body);
    if (st != AddStatus::Ok) return st;
    return add_body(body, id);
}

std::vector<uint64_t> StreetPassBox::list_ids() const {
    std::vector<uint64_t> v;
    for (const Message& m : messages_) v.push_back(m.id);
    return v;
}

bool StreetPassBox::read_message(uint64_t id, std::vector<uint8_t>* out) const {
    for (const Message& m : messages_)
        if (m.id == id) {
            if (out) *out = build_message(m.body);
            return true;
        }
    return false;
}

bool StreetPassBox::remove(uint64_t id) {
    for (size_t i = 0; i < messages_.size(); i++)
        if (messages_[i].id == id) {
            messages_.erase(messages_.begin() + (long)i);
            if (store_) save();
            else dirty_ = true;
            return true;
        }
    return false;
}

IpcReply StreetPassBox::ipc_read(const uint32_t request[9], const uint8_t* info, uint8_t* out_buf) const {
    IpcReply r;
    if (request[0] != kCommandRead) { r.result = kResultUnsupported; return r; }
    uint32_t info_size = request[3], out_size = request[4];
    if (request[5] != ((info_size << 4) | 0xA) || request[7] != ((out_size << 4) | 0xC)) { r.result = kResultUnsupported; return r; }
    if (info_size < 8 || !info || out_size < kMessageSize || !out_buf) { r.result = kResultBadSize; return r; }
    if ((request[2] & 0xFF) != 0) { r.result = kResultNoMessage; return r; }   // only the received box is served
    std::vector<uint8_t> m;
    if (!read_message(rd64(info), &m)) { r.result = kResultNoMessage; return r; }
    memcpy(out_buf, m.data(), m.size());
    r.bytes = (uint32_t)m.size();
    return r;
}

SaveStatus StreetPassBox::send(const uint8_t* msg, size_t n) {
    (void)msg;
    (void)n;
    dropped_++;
    return SaveStatus::Ok;
}

}  // namespace albw_system
