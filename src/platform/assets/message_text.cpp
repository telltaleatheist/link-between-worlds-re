#include "message_text.h"

namespace albw_assets {

static bool is_value_tag(const MsgTag& t) {
    if (t.group == 1) return t.type == 0 || t.type == 2 || t.type == 3 || t.type == 4 || t.type == 5 || t.type == 10;
    if (t.group == 2) return t.type <= 2;
    return false;
}

static void append_utf8(std::string* out, uint32_t cp) {
    out->push_back((char)(0xF0 | (cp >> 18)));
    out->push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
    out->push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
    out->push_back((char)(0x80 | (cp & 0x3F)));
}

std::string message_display_text(const Message& m, MessageTextReport* report, bool color_marks) {
    std::string out;
    int markers = 0, dropped = 0, colored = 0;
    bool text_seen = false;
    for (const MsgRun& r : m.runs) {
        if (!r.is_tag) {
            out += r.text;
            for (char c : r.text) if (c != ' ' && c != '\n' && c != '\r' && c != '\t') text_seen = true;
            continue;
        }
        if (color_marks && !r.tag.closing && r.tag.group == 0 && r.tag.type == 3 && r.tag.params.size() == 2) {
            const uint32_t n = r.tag.params[0] | (r.tag.params[1] << 8);
            if (n == 0xFFFF) { append_utf8(&out, kMsgColorEnd); colored++; continue; }
            if (n <= kMsgColorMax) { append_utf8(&out, kMsgColorBase + n); colored++; continue; }
        }
        if (r.tag.closing || !is_value_tag(r.tag)) { dropped++; continue; }
        out += "{" + std::to_string(r.tag.group) + "." + std::to_string(r.tag.type);
        if (r.tag.group == 2 && !r.tag.params.empty()) out += ":" + std::to_string((int)r.tag.params[0]);
        out += "}";
        markers++;
    }
    if (report) {
        report->markers = markers;
        report->dropped = dropped;
        report->colored = colored;
        report->only_markers = markers > 0 && !text_seen;
    }
    return out;
}

}  // namespace albw_assets
