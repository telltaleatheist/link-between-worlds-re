// The string table: every piece of text we write (menus, options, the HUD, setup, messages) lives in shared/strings.csv,
// a UTF-8 CSV that opens in any spreadsheet app and diffs in git. Columns: key, context (a note for translators), then
// one column per language (en first). Code refers to the key, never the text. Placeholders are named ({count}) so a
// translation can reorder them. The game's own dialogue is the game's data, read from the player's copy: it never goes
// in this table. Not called by the game yet.
#pragma once
#include <map>
#include <string>
#include <vector>

namespace albw_text {

// Splits CSV text into rows of fields: quoted fields may hold commas, doubled quotes and newlines; rows end at LF, CRLF
// or CR; a UTF-8 byte-order mark at the start is dropped; a row with no fields at all (a blank line) is skipped.
// An unterminated quote is reported in `problems` (when not null) and keeps what was read.
std::vector<std::vector<std::string>> parse_csv(const std::string& text, std::vector<std::string>* problems);

class StringTable {
public:
    // Replaces the table with this CSV text. The first row is the header: it must
    // have "key", and may have "context"; every other column is a language, named by its header (en, de, es ...).
    // Problems (a missing key column, a repeated key, a row with no key) go to `problems`; the rest of the table loads.
    // Returns false when there is no key column.
    bool load_text(const std::string& csv, std::vector<std::string>* problems);
    // A file that is missing gives an empty table and false; every lookup then returns the key itself.
    // The path is UTF-8.
    bool load_file(const std::string& path, std::vector<std::string>* problems);

    void set_language(const std::string& language) { language_ = language; }
    const std::string& language() const { return language_; }
    const std::vector<std::string>& languages() const { return languages_; }
    bool has_key(const std::string& key) const { return rows_.count(key) != 0; }
    size_t size() const { return rows_.size(); }

    // The text for `key` in the requested language; when that cell is empty or the language has no column, in "en";
    // when that is empty too, the key itself, so a missing string shows on screen.
    std::string get(const std::string& key) const;

    // get(), then fill(): names in {braces} are replaced from `args`.
    std::string format(const std::string& key, const std::map<std::string, std::string>& args) const;

    // `{name}` becomes args[name]; `{{` and `}}` are literal braces; a name that is not in args is left as written, so
    // the gap shows; a lone `{` or `}` is kept as it is.
    static std::string fill(const std::string& text, const std::map<std::string, std::string>& args);

private:
    std::string language_ = "en";
    std::vector<std::string> languages_;
    std::map<std::string, std::map<std::string, std::string>> rows_;   // key -> language -> text
};

}  // namespace albw_text
