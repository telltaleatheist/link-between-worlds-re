// The Link harness's native side (docs/link.md, "The harness"): the case commands run on our objects, the stubs'
// tags printed as tests/link/link_harness.py prints the original's. A story registers its types (each with
// its fields by name, in the original's order), its stubs' answers and its commands; the world does the rest.
#ifndef ALBW_TESTS_LINK_WORLD_H
#define ALBW_TESTS_LINK_WORLD_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <new>
#include <sstream>
#include <string>
#include <vector>

namespace link_harness {

// A field of a type: its name, kind (u word, f float, b byte, h halfword, m 3x4 matrix, p pointer, - named only: a
// pointer to it prints as NAME+field, but it is not set or dumped) and where it is in an object.
struct Field {
    std::string name;
    char kind;
    std::function<void*(void*)> at;
};

#define LINK_FIELD(T, name, kind, member) \
    ::link_harness::Field { name, kind, [](void* o) -> void* { return static_cast<void*>(&static_cast<T*>(o)->member); } }

struct Type {
    size_t size = 0;                                   // our object's size
    std::function<void*(int)> make;                     // n objects, zeroed (null for a type only `slot` and the like make)
    std::vector<Field> fields;
};

struct Block {
    std::string name, type;
    uint8_t* base;
    int count;
};

class World {
public:
    std::map<std::string, Type> types;
    std::vector<Block> blocks;
    std::map<std::string, std::deque<std::string>> rets;
    std::map<std::string, std::function<void(const std::vector<std::string>&)>> commands;

    World() {
        commands["block"] = [this](const std::vector<std::string>& w) {
            const Type& t = types.at(w[2]);
            const int n = w.size() > 3 ? std::stoi(w[3]) : 1;
            add(w[1], w[2], t.make(n), n);
        };
        commands["set"] = [this](const std::vector<std::string>& w) { set(w[1], w[2], w[3]); };
        commands["ret"] = [this](const std::vector<std::string>& w) {
            for (size_t i = 2; i < w.size(); ++i) rets[w[1]].push_back(w[i]);
        };
        commands["dump"] = [this](const std::vector<std::string>&) { dump(); };
    }

    void add(const std::string& name, const std::string& type, void* base, int n) {
        blocks.push_back({name, type, static_cast<uint8_t*>(base), n});
    }

    const Block& block(const std::string& name) const {
        for (const Block& b : blocks)
            if (b.name == name) return b;
        std::fprintf(stderr, "no block %s\n", name.c_str());
        std::exit(2);
    }

    // @NAME, @NAME.I or 0: the object it names.
    void* ref(const std::string& r) const {
        if (r == "0") return nullptr;
        if (r.empty() || r[0] != '@') {
            std::fprintf(stderr, "not a block: %s\n", r.c_str());
            std::exit(2);
        }
        const size_t dot = r.find('.');
        const Block& b = block(r.substr(1, dot == std::string::npos ? std::string::npos : dot - 1));
        const int i = dot == std::string::npos ? 0 : std::stoi(r.substr(dot + 1));
        return b.base + types.at(b.type).size * size_t(i);
    }

    // A pointer as a case names it: the block (NAME, NAME.I), a field of one (NAME+field), 0, or L (anything else:
    // on our side, an object on the caller's stack).
    std::string name(const void* p) const {
        if (!p) return "0";
        if (p == reinterpret_cast<const void*>(UINTPTR_MAX)) return "@FFFFFFFF";   // the original's -1 in a pointer
        const uint8_t* a = static_cast<const uint8_t*>(p);
        for (const Block& b : blocks) {
            const Type& t = types.at(b.type);
            if (a < b.base || a >= b.base + t.size * size_t(b.count)) continue;
            const size_t i = size_t(a - b.base) / t.size;
            const std::string head = b.name + (b.count > 1 ? "." + std::to_string(i) : "");
            uint8_t* o = b.base + i * t.size;
            if (a == o) return head;
            for (const Field& f : t.fields)
                if (f.at(o) == p) return head + "+" + f.name;
            return head + "+?";
        }
        return "L";
    }

    // The next answer a stub gives, as a word or an object; 0 once they run out.
    std::string nextRet(const std::string& stub) {
        auto it = rets.find(stub);
        if (it == rets.end() || it->second.empty()) return "0";
        std::string r = it->second.front();
        it->second.pop_front();
        return r;
    }
    uint32_t retWord(const std::string& stub) { return uint32_t(std::stoul(nextRet(stub), nullptr, 16)); }
    void* retPtr(const std::string& stub) { return ref(nextRet(stub)); }

    // A stub's tag: `T name args...`.
    void tag(const std::string& stub, const std::vector<std::string>& args) {
        std::string line = "T " + stub;
        for (const std::string& a : args) line += " " + a;
        std::printf("%s\n", line.c_str());
    }
    static std::string hex(uint32_t v) {
        char b[16];
        std::snprintf(b, sizeof b, "%X", v);
        return b;
    }
    static std::string text(const char* s) { return s ? "'" + std::string(s) + "'" : "0"; }

    void set(const std::string& ref_, const std::string& field, const std::string& value) {
        const size_t dot = ref_.find('.');
        const Block& b = block(ref_.substr(0, dot));
        const Type& t = types.at(b.type);
        uint8_t* o = b.base + t.size * size_t(dot == std::string::npos ? 0 : std::stoi(ref_.substr(dot + 1)));
        for (const Field& f : t.fields) {
            if (f.name != field) continue;
            void* at = f.at(o);
            if (!at) {
                std::fprintf(stderr, "%s is not held now\n", field.c_str());
                std::exit(2);
            }
            if (value.compare(0, 2, "f:") == 0) {
                const float x = std::stof(value.substr(2));
                std::memcpy(at, &x, 4);
            } else if (f.kind == 'b') {
                *static_cast<uint8_t*>(at) = uint8_t(std::stoul(value, nullptr, 16));
            } else if (f.kind == 'h') {
                *static_cast<uint16_t*>(at) = uint16_t(std::stoul(value, nullptr, 16));
            } else if (f.kind == 'm') {
                std::stringstream ss(value);
                std::string x;
                float* m = static_cast<float*>(at);
                for (int k = 0; k < 12 && std::getline(ss, x, ','); ++k) m[k] = std::stof(x);
            } else if (f.kind == 'p') {
                *static_cast<void**>(at) = ref(value);
            } else {
                *static_cast<uint32_t*>(at) = uint32_t(std::stoul(value, nullptr, 16));
            }
            return;
        }
        std::fprintf(stderr, "no field %s in %s\n", field.c_str(), b.type.c_str());
        std::exit(2);
    }

    void dump() const {
        for (const Block& b : blocks) {
            const Type& t = types.at(b.type);
            for (int i = 0; i < b.count; ++i) {
                const std::string head = b.name + (b.count > 1 ? "." + std::to_string(i) : "");
                uint8_t* o = b.base + t.size * size_t(i);
                for (const Field& f : t.fields) {
                    if (f.kind == '-') continue;
                    const void* at = f.at(o);
                    if (!at) continue;   // a field the object does not hold now (another kind's)
                    std::string v;
                    uint32_t w;
                    if (f.kind == 'b') {
                        v = hex(*static_cast<const uint8_t*>(at));
                    } else if (f.kind == 'h') {
                        v = hex(*static_cast<const uint16_t*>(at));
                    } else if (f.kind == 'm') {
                        for (int k = 0; k < 12; ++k) {
                            std::memcpy(&w, static_cast<const uint8_t*>(at) + 4 * k, 4);
                            char x[12];
                            std::snprintf(x, sizeof x, "%s%08X", k ? "," : "", w);
                            v += x;
                        }
                    } else if (f.kind == 'p') {
                        v = name(*static_cast<void* const*>(at));
                    } else {
                        std::memcpy(&w, at, 4);
                        v = hex(w);
                    }
                    std::printf("D %s %s %s\n", head.c_str(), f.name.c_str(), v.c_str());
                }
            }
        }
    }

    // Runs a case from `in`, one command a line.
    void run(std::FILE* in) {
        char line[4096];
        while (std::fgets(line, sizeof line, in)) {
            std::stringstream ss(line);
            std::vector<std::string> w;
            std::string x;
            while (ss >> x) w.push_back(x);
            if (w.empty()) continue;
            auto it = commands.find(w[0]);
            if (it == commands.end()) {
                std::fprintf(stderr, "unknown command %s\n", w[0].c_str());
                std::exit(2);
            }
            it->second(w);
        }
        std::fflush(stdout);
    }
};

// A type of plain objects made by `block`.
template <class T>
Type plain(std::vector<Field> fields) {
    Type t;
    t.size = sizeof(T);
    t.make = [](int n) -> void* { return new T[size_t(n)](); };
    t.fields = std::move(fields);
    return t;
}

// The same of a class of the game's that is never constructed here: all zero, and only its fields are used.
template <class T>
Type raw(std::vector<Field> fields) {
    Type t;
    t.size = sizeof(T);
    t.make = [](int n) -> void* {
        void* const at = ::operator new(size_t(n) * sizeof(T), std::align_val_t(alignof(T)));
        std::memset(at, 0, size_t(n) * sizeof(T));
        return at;
    };
    t.fields = std::move(fields);
    return t;
}

}  // namespace link_harness

#endif
