#include "message.h"

#include <algorithm>
#include <cctype>
#include <cstring>

namespace albw_assets {
namespace {
uint32_t le32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint32_t le16(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
const size_t kMaxSections = 16;
const uint32_t kMaxGroups = 65536;
}  // namespace

const char* msg_status_text(MsgStatus s) {
    switch (s) {
    case MsgStatus::Ok: return "ok";
    case MsgStatus::TooShort: return "shorter than a message header";
    case MsgStatus::NotMessageFile: return "not a message file";
    case MsgStatus::BadHeader: return "the message header is not one this reader takes";
    case MsgStatus::Unsupported: return "a text encoding other than UTF-16";
    case MsgStatus::BadSection: return "a section that does not fit the file";
    case MsgStatus::BadLabels: return "a bad LBL1 section";
    case MsgStatus::BadAttributes: return "a bad ATR1 section";
    case MsgStatus::BadText: return "a bad TXT2 section or message";
    }
    return "?";
}

bool MsgTag::u16_at(size_t o, uint16_t* out) const {
    if (o + 2 > params.size()) return false;
    *out = (uint16_t)le16(params.data() + o);
    return true;
}
bool MsgTag::u32_at(size_t o, uint32_t* out) const {
    if (o + 4 > params.size()) return false;
    *out = le32(params.data() + o);
    return true;
}

std::string Message::plain() const {
    std::string s;
    for (const MsgRun& r : runs)
        if (!r.is_tag) s += r.text;
    return s;
}
size_t Message::tag_count() const {
    size_t n = 0;
    for (const MsgRun& r : runs) n += r.is_tag;
    return n;
}

void utf8_append(std::string* s, uint32_t c) {
    if (c > 0x10FFFF || (c >= 0xD800 && c <= 0xDFFF)) c = 0xFFFD;
    if (c < 0x80) s->push_back((char)c);
    else if (c < 0x800) { s->push_back((char)(0xC0 | c >> 6)); s->push_back((char)(0x80 | (c & 0x3F))); }
    else if (c < 0x10000) { s->push_back((char)(0xE0 | c >> 12)); s->push_back((char)(0x80 | (c >> 6 & 0x3F))); s->push_back((char)(0x80 | (c & 0x3F))); }
    else { s->push_back((char)(0xF0 | c >> 18)); s->push_back((char)(0x80 | (c >> 12 & 0x3F))); s->push_back((char)(0x80 | (c >> 6 & 0x3F))); s->push_back((char)(0x80 | (c & 0x3F))); }
}

uint32_t MessageFile::hash(const std::string& label, uint32_t buckets) {
    uint32_t h = 0;
    for (unsigned char ch : label) h = h * 0x492u + (uint32_t)(int32_t)(int8_t)ch;     // 0x0011F198: ldrsb, so a byte over 0x7F is negative
    return buckets ? h % buckets : 0;
}

bool MessageFile::find(const std::string& label, uint32_t* index) const {
    if (!group_count || label.size() > 255) return false;
    const uint32_t b = hash(label, group_count);
    if (b >= buckets.size()) return false;
    for (uint32_t li : buckets[b]) {
        const Label& l = labels[li];
        if (l.name == label) { *index = l.index; return true; }
    }
    return false;
}

MsgStatus MessageFile::message(const std::string& label, Message* out) const {
    uint32_t i;
    *out = Message();
    if (!find(label, &i)) return MsgStatus::BadLabels;
    return message(i, out);
}

bool MessageFile::attribute(uint32_t index, const uint8_t** bytes) const {
    if (!attribute_size || index >= message_count || (uint64_t)index * attribute_size + attribute_size > atr_size) return false;
    *bytes = data.data() + atr_at + (uint64_t)index * attribute_size;
    return true;
}

// The text of a message (the game walks it the same way, 0x0011EC9C and on): UTF-16 units to a NUL; 0x000E starts a tag, a header of
// group, type and a parameter byte count (all u16) and then that many bytes; 0x000F closes a tag with group and type only.
MsgStatus MessageFile::message(uint32_t index, Message* out) const {
    *out = Message();
    if (index >= message_count) return MsgStatus::BadText;
    const uint8_t* sec = data.data() + txt_at;
    const uint64_t start = le32(sec + 4 + 4 * (uint64_t)index);
    if (start >= txt_size || start % 2) return MsgStatus::BadText;
    uint64_t p = start;
    std::string cur;
    auto flush = [&]() { if (!cur.empty()) { MsgRun r; r.text = cur; out->runs.push_back(r); cur.clear(); } };
    while (true) {
        if (p + 2 > txt_size) return MsgStatus::BadText;    // no terminating NUL inside the section
        const uint32_t u = le16(sec + p);
        p += 2;
        if (u == 0) break;
        if (u == 0x0E) {
            if (p + 6 > txt_size) return MsgStatus::BadText;
            MsgRun r;
            r.is_tag = true;
            r.tag.group = (uint16_t)le16(sec + p);
            r.tag.type = (uint16_t)le16(sec + p + 2);
            const uint32_t n = le16(sec + p + 4);
            p += 6;
            if (p + n > txt_size || n % 2) return MsgStatus::BadText;     // the game steps by n bytes (0x0011ED24); an odd n would leave the text off its units
            r.tag.params.assign(sec + p, sec + p + n);
            p += n;
            flush();
            out->runs.push_back(r);
        } else if (u == 0x0F) {
            if (p + 4 > txt_size) return MsgStatus::BadText;
            MsgRun r;
            r.is_tag = true;
            r.tag.closing = true;
            r.tag.group = (uint16_t)le16(sec + p);
            r.tag.type = (uint16_t)le16(sec + p + 2);
            p += 4;
            flush();
            out->runs.push_back(r);
        } else if (u >= 0xD800 && u < 0xDC00) {
            // a high surrogate: joined with the low one that follows, else a replacement character
            if (p + 2 <= txt_size) {
                const uint32_t lo = le16(sec + p);
                if (lo >= 0xDC00 && lo < 0xE000) {
                    utf8_append(&cur, 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00));
                    p += 2;
                    continue;
                }
            }
            utf8_append(&cur, 0xFFFD);
        } else {
            utf8_append(&cur, u);     // a lone low surrogate becomes U+FFFD in utf8_append
        }
    }
    flush();
    return MsgStatus::Ok;
}

MsgStatus msg_read(const uint8_t* d, size_t n, MessageFile* out) {
    *out = MessageFile();
    if (n < 0x20) return MsgStatus::TooShort;
    if (memcmp(d, "MsgStdBn", 8)) return MsgStatus::NotMessageFile;
    // 0x0011F064 (the game's reader): the byte at +0x0C is the encoding (0, 1, 2), the u16 at +0x0E the section count, the u32 at
    // +0x12 the file size; the sections follow from 0x20, each with a 0x10-byte header, the next at the next multiple of 16.
    if (le16(d + 8) != 0xFEFF) return MsgStatus::BadHeader;       // bytes FF FE: little-endian, the only order in the dump
    if (d[12] != 1) return MsgStatus::Unsupported;                // 0 UTF-8 and 2 UTF-32 are not in the dump
    const uint32_t count = le16(d + 14), fsize = le32(d + 18);
    if (count > kMaxSections || fsize != n) return MsgStatus::BadHeader;
    uint64_t pos = 0x20, lbl_at = 0, lbl_size = 0;
    bool have_lbl = false, have_txt = false;
    for (uint32_t i = 0; i < count; i++) {
        if (pos + 0x10 > n) return MsgStatus::BadSection;
        const uint64_t size = le32(d + pos + 4), at = pos + 0x10;
        if (size > n - at) return MsgStatus::BadSection;
        if (!memcmp(d + pos, "LBL1", 4) && !have_lbl) { have_lbl = true; lbl_at = at; lbl_size = size; }
        else if (!memcmp(d + pos, "TXT2", 4) && !have_txt) { have_txt = true; out->txt_at = at; out->txt_size = size; }
        else if (!memcmp(d + pos, "ATR1", 4) && !out->atr_size && !out->atr_at) { out->atr_at = at; out->atr_size = size; }
        pos = (at + size + 15) & ~(uint64_t)15;
    }
    if (!have_lbl || !have_txt) return MsgStatus::BadSection;
    out->data.assign(d, d + n);
    const uint8_t* b = out->data.data();
    // TXT2: a count, then that many u32 offsets from the section's start
    if (out->txt_size < 4) return MsgStatus::BadText;
    out->message_count = le32(b + out->txt_at);
    if ((uint64_t)out->message_count * 4 > out->txt_size - 4) return MsgStatus::BadText;
    for (uint32_t i = 0; i < out->message_count; i++) {
        const uint32_t o = le32(b + out->txt_at + 4 + 4 * (uint64_t)i);
        if (o >= out->txt_size || o % 2) return MsgStatus::BadText;
    }
    // ATR1: a count and a size per message, then count x size bytes
    if (out->atr_at) {
        if (out->atr_size < 8) return MsgStatus::BadAttributes;
        const uint32_t ac = le32(b + out->atr_at), as = le32(b + out->atr_at + 4);
        if (ac) {
            if (ac != out->message_count || (uint64_t)ac * as > out->atr_size - 8) return MsgStatus::BadAttributes;
            out->attribute_size = as;
            out->atr_at += 8;
            out->atr_size -= 8;
        } else {
            out->atr_at = out->atr_size = 0;
        }
    }
    // LBL1: a bucket count, then (label count, offset from the section's start) per bucket; each label is a length byte, the bytes
    // and a u32 message index
    if (lbl_size < 4) return MsgStatus::BadLabels;
    const uint32_t groups = le32(b + lbl_at);
    if (groups > kMaxGroups || (uint64_t)groups * 8 > lbl_size - 4) return MsgStatus::BadLabels;
    out->group_count = groups;
    out->buckets.resize(groups);
    for (uint32_t g = 0; g < groups; g++) {
        const uint32_t cnt = le32(b + lbl_at + 4 + 8 * (uint64_t)g), off = le32(b + lbl_at + 8 + 8 * (uint64_t)g);
        uint64_t p = off;
        if (cnt == 0) continue;
        if (off < 4 + (uint64_t)groups * 8 || off >= lbl_size) return MsgStatus::BadLabels;
        for (uint32_t i = 0; i < cnt; i++) {
            if (p + 1 > lbl_size) return MsgStatus::BadLabels;
            const uint32_t len = b[lbl_at + p];
            if (p + 1 + len + 4 > lbl_size) return MsgStatus::BadLabels;
            MessageFile::Label l;
            l.name.assign((const char*)b + lbl_at + p + 1, len);
            l.index = le32(b + lbl_at + p + 1 + len);
            l.group = g;
            if (l.index >= out->message_count) return MsgStatus::BadLabels;
            out->buckets[g].push_back((uint32_t)out->labels.size());
            out->labels.push_back(l);
            p += 1 + len + 4;
        }
    }
    return MsgStatus::Ok;
}

// ---- language selection ----
std::string language_of_folder(const std::string& folder) {
    const size_t u = folder.rfind('_');
    return u == std::string::npos ? folder : folder.substr(u + 1);
}

std::string canonical_language(const std::string& name) {
    std::string s;
    for (char c : name) {
        if (c == '.' || c == '@') break;           // "en_US.UTF-8"
        s.push_back((char)std::tolower((unsigned char)c));
    }
    while (!s.empty() && std::isspace((unsigned char)s.back())) s.pop_back();
    while (!s.empty() && std::isspace((unsigned char)s.front())) s.erase(s.begin());
    std::string head = s.substr(0, s.find_first_of("_-"));
    if (head == "en" || head == "english") return "English";
    if (head == "fr" || head == "french" || head == "francais" || head == "fran\xC3\xA7" "ais") return "French";
    if (head == "de" || head == "german" || head == "deutsch") return "German";
    if (head == "it" || head == "italian" || head == "italiano") return "Italian";
    if (head == "es" || head == "spanish" || head == "espanol" || head == "espa\xC3\xB1" "ol") return "Spanish";
    return name;
}

std::string choose_language(const std::vector<std::string>& available, const std::string& setting, const std::string& system) {
    if (available.empty()) return std::string();
    auto has = [&](const std::string& lang) -> const std::string* {
        for (const std::string& a : available)
            if (canonical_language(language_of_folder(a)) == canonical_language(lang)) return &a;
        return nullptr;
    };
    std::string s = setting;
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    if (!s.empty() && s != "auto") {
        if (const std::string* a = has(setting)) return *a;
    }
    if (!system.empty())
        if (const std::string* a = has(system)) return *a;
    if (const std::string* a = has("English")) return *a;
    return *std::min_element(available.begin(), available.end());
}

}  // namespace albw_assets
