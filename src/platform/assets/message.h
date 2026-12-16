// The game's message files (MSBT, magic "MsgStdBn"): labels through the hash table, attributes, and the UTF-16 text with its control
// codes parsed into structures. Nothing here draws or interprets a tag; the text of a message is the game's own and is read from
// the player's copy at run time. docs/messages.md has the format, the sources and the places they disagree.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace albw_assets {

enum class MsgStatus { Ok, TooShort, NotMessageFile, BadHeader, Unsupported, BadSection, BadLabels, BadAttributes, BadText };
const char* msg_status_text(MsgStatus s);

// One control code: a 0x000E tag (group, type and its parameter bytes), or a 0x000F closing tag (group and type, no parameters).
struct MsgTag {
    uint16_t group = 0, type = 0;
    bool closing = false;
    std::vector<uint8_t> params;
    // Parameters read as little-endian numbers; false when the parameters are too short.
    bool u16_at(size_t offset, uint16_t* out) const;
    bool u32_at(size_t offset, uint32_t* out) const;
};

// A message is a list of runs, each plain text (UTF-8) or a tag, in the order they stand in the message.
struct MsgRun {
    bool is_tag = false;
    std::string text;   // when !is_tag
    MsgTag tag;         // when is_tag
};

struct Message {
    std::vector<MsgRun> runs;
    std::string plain() const;      // the text runs joined, tags left out
    size_t tag_count() const;
};

struct MessageFile {
    struct Label { std::string name; uint32_t index = 0; uint32_t group = 0; };
    std::vector<Label> labels;      // in file order
    uint32_t group_count = 0;       // LBL1's hash buckets
    uint32_t attribute_size = 0;    // bytes per message in ATR1 (0 when the file has none)
    uint32_t message_count = 0;     // TXT2's

    // The hash the game uses for a label (0x0011F198): h = h * 0x492 + c over the bytes taken as signed, then % buckets.
    static uint32_t hash(const std::string& label, uint32_t buckets);

    // The message index for a label, through the hash table as the game does (0x0011EBA8): the bucket's labels are walked and
    // compared by length and bytes. False when there is none.
    bool find(const std::string& label, uint32_t* index) const;
    // The message by index, parsed; MsgStatus::Ok, or BadText when a tag runs past the end of the section.
    MsgStatus message(uint32_t index, Message* out) const;
    // The message found by label.
    MsgStatus message(const std::string& label, Message* out) const;
    // The attribute bytes of message `index` (attribute_size of them); false when the file has none or the index is out of range.
    bool attribute(uint32_t index, const uint8_t** bytes) const;

    // internals (kept as offsets into `data`)
    std::vector<uint8_t> data;
    uint64_t txt_at = 0, txt_size = 0, atr_at = 0, atr_size = 0;
    std::vector<std::vector<uint32_t>> buckets;   // label indices per hash bucket, in file order
};

// Reads the file; the bytes are copied. Every count, offset and length is checked against its section first.
MsgStatus msg_read(const uint8_t* data, size_t n, MessageFile* out);

// Appends a code point as UTF-8; surrogates and values past 0x10FFFF become U+FFFD.
void utf8_append(std::string* s, uint32_t cp);

// ---- language selection ----
// A message set's language from the folder it sits in ("US_English" -> "English"; a name with no underscore is itself).
std::string language_of_folder(const std::string& folder);
// A language name from a setting or the system: "english", "English", "en", "en_US.UTF-8", "fr-CA", "es", "Spanish" ... -> the
// canonical name ("English", "French", "German", "Italian", "Spanish": the five of the European release; the US release has three); anything else comes back as given (a copy with other sets keeps working).
std::string canonical_language(const std::string& name);
// Picks the language to read: `setting` ([text] language; empty or "auto" means the system's), then `system`, then English,
// then the first available. Empty when nothing is available.
std::string choose_language(const std::vector<std::string>& available, const std::string& setting, const std::string& system);

}  // namespace albw_assets
