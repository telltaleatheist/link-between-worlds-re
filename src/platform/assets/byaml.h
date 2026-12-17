// A BYAML reader for the program: the binary tree format the game's stage, course and table files use. Read-only and safe on hostile
// input: every offset and size is checked against the buffer before it is used, a container may not hold itself, nesting and node counts
// are capped, and a bad file gives a message and no tree. The rules are tools/byaml.py's (the layout is in its header and in docs/assets.md);
// one difference: a string that is not valid UTF-8 is kept byte for byte (the tool tries Shift-JIS first), which only matters for developer
// comments in a few string tables.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace albw_assets {

enum class ByamlKind : uint8_t { Null, Bool, Int, UInt, Float, Int64, UInt64, Double, String, Binary, Array, Hash };

struct ByamlField;   // a hash entry; defined after ByamlNode, which a standard library may not hold in a std::pair while it is incomplete

struct ByamlNode {
    ByamlKind kind = ByamlKind::Null;
    bool b = false;
    int64_t i = 0;                 // Int and Int64
    uint64_t u = 0;                // UInt and UInt64
    double f = 0;                  // Float (exactly the 32-bit value) and Double
    std::string s;                 // String; Binary holds its bytes here too
    std::vector<ByamlNode> items;  // Array
    std::vector<ByamlField> fields;   // Hash, in the file's order (sorted by key index)

    bool is_number() const { return kind == ByamlKind::Int || kind == ByamlKind::UInt || kind == ByamlKind::Float || kind == ByamlKind::Int64 ||
                                    kind == ByamlKind::UInt64 || kind == ByamlKind::Double; }
    // The value as a double or an integer, whatever number kind it is; 0 for a non-number.
    double as_double() const;
    int64_t as_int() const;
    // A hash field by name, or null.
    const ByamlNode* find(const std::string& key) const;
};

struct ByamlField {
    std::string first;   // the key
    ByamlNode second;    // the value
};

constexpr int kByamlMaxDepth = 64;
constexpr size_t kByamlMaxNodes = 5000000;

// Parses `data`. Returns true and fills *root (a Null node for an empty file with root offset 0); false with *error set otherwise.
bool byaml_parse(const uint8_t* data, size_t size, ByamlNode* root, std::string* error);

}  // namespace albw_assets
