// Tests of src/platform/text: the CSV reader and the string table. Headless, no files except shared/strings.csv, read
// only, found through ALBW_ROOT. Prints one line per failed check and a summary line.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/text/string_table.h"
#include "../native/quiet_faults.h"

using namespace albw_text;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

typedef std::vector<std::vector<std::string>> Rows;
typedef std::vector<std::string> Row;

static void test_csv_quoting() {
    std::vector<std::string> p;
    Rows r = parse_csv("a,b,c\n1,\"x,y\",3\n", &p);
    CHECK(r.size() == 2 && r[1] == Row({"1", "x,y", "3"}), "a comma inside quotes stays in the field");
    r = parse_csv("k,\"say \"\"hi\"\"\"\n", &p);
    CHECK(r.size() == 1 && r[0] == Row({"k", "say \"hi\""}), "doubled quotes are one quote");
    r = parse_csv("k,\"line one\nline two\"\nnext,x\n", &p);
    CHECK(r.size() == 2 && r[0][1] == "line one\nline two" && r[1] == Row({"next", "x"}), "a newline inside quotes stays in the field");
    r = parse_csv("a,b\r\n1,2\r\n", &p);
    CHECK(r.size() == 2 && r[1] == Row({"1", "2"}), "CRLF ends a row and leaves no CR behind");
    r = parse_csv("k,\"a\r\nb\"\r\n", &p);
    CHECK(r.size() == 1 && r[0][1] == "a\r\nb", "a CRLF inside quotes is kept as written");
    r = parse_csv("a,b", &p);
    CHECK(r.size() == 1 && r[0] == Row({"a", "b"}), "no newline at the end of the file");
    r = parse_csv("a,,c\n,,\n", &p);
    CHECK(r.size() == 2 && r[0] == Row({"a", "", "c"}) && r[1] == Row({"", "", ""}), "empty fields are kept");
    r = parse_csv("a\n\n\nb\n", &p);
    CHECK(r.size() == 2 && r[0][0] == "a" && r[1][0] == "b", "blank lines are skipped");
    r = parse_csv("a,\"\"\n", &p);
    CHECK(r.size() == 1 && r[0] == Row({"a", ""}), "a quoted empty field");
    r = parse_csv("caf\xC3\xA9,\xE6\x97\xA5\xE6\x9C\xAC\n", &p);
    CHECK(r[0] == Row({"caf\xC3\xA9", "\xE6\x97\xA5\xE6\x9C\xAC"}), "UTF-8 passes through untouched");
    p.clear();
    r = parse_csv("a,\"never closed\nstill going", &p);
    CHECK(p.size() == 1 && r.size() == 1 && r[0][1] == "never closed\nstill going", "an unclosed quote is reported and keeps what was read");
}

static void test_byte_order_mark() {
    std::vector<std::string> p;
    Rows r = parse_csv("\xEF\xBB\xBFkey,en\nk,v\n", &p);
    CHECK(r[0][0] == "key", "a byte-order mark at the start is dropped (a spreadsheet app writes one)");
    StringTable t;
    CHECK(t.load_text("\xEF\xBB\xBFkey,context,en\nhello,note,Hi\n", &p) && p.empty() && t.get("hello") == "Hi",
          "a table with a byte-order mark loads");
    r = parse_csv("a,\xEF\xBB\xBF" "b\n", &p);
    CHECK(r[0][1] == "\xEF\xBB\xBF" "b", "only a mark at the very start is dropped");
}

static const char* kTable =
    "key,context,en,de,fr\n"
    "menu.start,Main menu,Start,Starten,\n"
    "menu.quit,Main menu,Quit,,\n"
    "msg.found,\"A pickup, with {count}\",You found {count} items.,Du hast {count} Dinge gefunden.,\n"
    "msg.order,Order matters in some languages,{who} gave {what},{what} von {who},\n"
    "only.de,,,Nur deutsch,\n";

static void test_language_fallback() {
    StringTable t;
    std::vector<std::string> p;
    CHECK(t.load_text(kTable, &p) && p.empty(), "the table loads");
    CHECK(t.languages() == std::vector<std::string>({"en", "de", "fr"}), "the language columns, in order; key and context are not languages");
    CHECK(t.get("menu.start") == "Start", "the default language is en");
    t.set_language("de");
    CHECK(t.get("menu.start") == "Starten", "the requested language");
    CHECK(t.get("menu.quit") == "Quit", "an empty cell falls back to en");
    t.set_language("fr");
    CHECK(t.get("menu.start") == "Start", "a language with nothing translated falls back to en");
    t.set_language("xx");
    CHECK(t.get("menu.start") == "Start", "a language with no column falls back to en");
    CHECK(t.get("no.such.key") == "no.such.key", "a key that is not there shows as itself");
    t.set_language("en");
    CHECK(t.get("only.de") == "only.de", "no text in the language or in en: the key itself, so the gap shows");
    t.set_language("de");
    CHECK(t.get("only.de") == "Nur deutsch", "text in the requested language is used even when en is empty");
    CHECK(t.has_key("menu.quit") && !t.has_key("nope") && t.size() == 5, "has_key and size");
}

static void test_placeholders() {
    std::map<std::string, std::string> a{{"count", "3"}, {"who", "Link"}, {"what", "a key"}};
    StringTable t;
    t.load_text(kTable, nullptr);
    CHECK(t.format("msg.found", a) == "You found 3 items.", "a named placeholder is filled");
    CHECK(t.format("msg.order", a) == "Link gave a key", "several placeholders");
    t.set_language("de");
    CHECK(t.format("msg.order", a) == "a key von Link", "a translation may put them in a different order");
    CHECK(StringTable::fill("{count} and {count}", a) == "3 and 3", "a name may repeat");
    CHECK(StringTable::fill("no placeholders", a) == "no placeholders", "text without placeholders is unchanged");
    CHECK(StringTable::fill("{missing} here", a) == "{missing} here", "a name with no value is left as written so the gap shows");
    CHECK(StringTable::fill("{{count}} is literal, {count} is not", a) == "{count} is literal, 3 is not", "doubled braces are literal");
    CHECK(StringTable::fill("a } b { c", a) == "a } b { c", "a lone brace is kept");
    CHECK(StringTable::fill("{count", a) == "{count", "an unclosed brace is kept");
    CHECK(StringTable::fill("{count}{who}", a) == "3Link", "placeholders side by side");
    CHECK(StringTable::fill("{count}", {{"count", "{who}"}}) == "{who}", "a value is not filled again");
    CHECK(t.format("no.such.key", a) == "no.such.key", "a missing key formats as itself");
}

static void test_table_problems() {
    StringTable t;
    std::vector<std::string> p;
    CHECK(!t.load_text("name,en\nx,y\n", &p) && p.size() == 1 && t.size() == 0, "no key column: refused");
    CHECK(!t.load_text("", &p) && t.size() == 0, "an empty file: refused, empty table");
    CHECK(t.load_text("key,en\na,1\na,2\n,3\nb,4\n", &p) && p.size() == 2, "a repeated key and a row with no key are each reported");
    CHECK(t.get("a") == "1" && t.get("b") == "4" && t.size() == 2, "the first of a repeated key is kept; the rest loads");
    CHECK(t.load_text("key,en\nshort\nfull,x,extra\n", &p) && t.get("short") == "short" && t.get("full") == "x",
          "a short row has empty cells; a long row's extra cells are ignored");
    CHECK(t.load_text("en,key\nhello,greeting\n", &p) && t.get("greeting") == "hello", "the columns may be in any order");
    CHECK(!t.load_file("no_such_folder/strings.csv", &p) && p.size() == 1 && t.get("any") == "any", "a missing file gives an empty table; keys show as themselves");
    t.load_text("key,en\na,1\n", nullptr);
    t.load_text("key,en\nb,2\n", nullptr);
    CHECK(!t.has_key("a") && t.has_key("b"), "loading again replaces the table");
}

static void test_shared_table_file() {
    StringTable t;
    std::vector<std::string> p;
    const char* root = getenv("ALBW_ROOT");   // the repo's folder, set by the test runner
    std::string path = std::string(root ? root : ".") + "/shared/strings.csv";
    bool ok = t.load_file(path, &p);
    CHECK(ok && p.empty(), "shared/strings.csv loads with no problem");
    CHECK(t.has_key("example.items_found") && t.format("example.items_found", {{"count", "2"}}) == "You found 2 items.",
          "the example row formats");
}

static void test_non_ascii_folder() {
    const std::string dir = "Zo\xC3\xAB-\xE8\xA8\xAD\xE5\xAE\x9A";   // "Zoë-設定"
    SDL_RemovePath((dir + "/strings.csv").c_str());
    SDL_RemovePath(dir.c_str());
    CHECK(SDL_CreateDirectory(dir.c_str()), "the non-ASCII folder is made");
    std::string path = dir + "/strings.csv";
    SDL_IOStream* f = SDL_IOFromFile(path.c_str(), "wb");
    const char* csv = "key,en\nhi,Hello\n";
    CHECK(f && SDL_WriteIO(f, csv, strlen(csv)) == strlen(csv) && SDL_CloseIO(f), "a table is written in it");
    StringTable t;
    std::vector<std::string> p;
    CHECK(t.load_file(path, &p) && p.empty() && t.get("hi") == "Hello", "and read back from it");
    SDL_RemovePath(path.c_str());
    SDL_RemovePath(dir.c_str());
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"csv_quoting", test_csv_quoting},
        {"byte_order_mark", test_byte_order_mark},
        {"language_fallback", test_language_fallback},
        {"placeholders", test_placeholders},
        {"table_problems", test_table_problems},
        {"shared_table_file", test_shared_table_file},
        {"non_ascii_folder", test_non_ascii_folder},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("text_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
