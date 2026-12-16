#include "message_text.h"

namespace albw_assets {

static bool is_value_tag(const MsgTag& t) {
    if (t.group == 1) return t.type == 0 || t.type == 2 || t.type == 3 || t.type == 4 || t.type == 5 || t.type == 10;
    if (t.group == 2) return t.type <= 2;
    return false;
}

std::string message_display_text(const Message& m, MessageTextReport* report) {
    std::string out;
    int markers = 0, dropped = 0;
    bool text_seen = false;
    for (const MsgRun& r : m.runs) {
        if (!r.is_tag) {
            out += r.text;
            for (char c : r.text) if (c != ' ' && c != '\n' && c != '\r' && c != '\t') text_seen = true;
            continue;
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
        report->only_markers = markers > 0 && !text_seen;
    }
    return out;
}

}  // namespace albw_assets
