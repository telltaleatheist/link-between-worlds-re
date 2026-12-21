// sead's FixedStrTreeMap's key compare (str_tree_map.h).
#include "game/sead/str_tree_map.h"

namespace sead {

// 0x0069190C
int32_t compareKeys(const char* a, const char* b, int32_t n) {
    if (a == b)
        return 0;
    if (n > SafeString::kMaximumLength)
        n = SafeString::kMaximumLength;
    else if (n <= 0)
        return 0;
    for (int32_t i = 0; i < n; ++i) {
        const int8_t c = static_cast<int8_t>(a[i]);
        if (c == 0 && b[i] == 0)
            return 0;
        if (c == 0)
            return -1;
        const int8_t d = static_cast<int8_t>(b[i]);
        if (d == 0)
            return 1;
        if (c < d)
            return -1;
        if (c > d)
            return 1;
    }
    return 0;
}

}  // namespace sead
