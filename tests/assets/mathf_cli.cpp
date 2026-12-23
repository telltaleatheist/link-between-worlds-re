// src/crt/arm_mathf.h driven from the test (tests/differential/test_mathf.py): one call per line, floats as bit patterns
// in hex, in the 3DS's float mode. Lines: "sin x", "cos x", "tan x", "exp x", "pow x y", "atan2 y x", "fmod x y", "rem x y" (the remainder's bits), "rred x"; each answers the result's bits and the
// errno it left (0 before each call); "rred" answers the reduced value and the quadrant.
#include <cstddef>
#include <cstdio>
#include <cstring>

#include "../native/quiet_faults.h"
#include "arm_float.h"
#include "arm_mathf.h"

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    albw_float_mode_set();
    char op[8];
    unsigned a, b;
    while (std::scanf("%7s %x", op, &a) == 2) {
        albw_crt::game_errno() = 0;
        const float x = albw_f32_from_bits(a);
        float r;   // computed before errno is read: a call's arguments are evaluated in no set order
        int32_t second;
        if (!std::strcmp(op, "fmod") || !std::strcmp(op, "rem")) {
            if (std::scanf("%x", &b) != 1)
                return 2;
            if (op[0] == 'r') {
                std::printf("%08x 0\n", albw_crt::mathf_detail::remainderBits(a, b));
                continue;
            }
            r = albw_crt::fmodf(x, albw_f32_from_bits(b));
        } else if (!std::strcmp(op, "pow")) {
            if (std::scanf("%x", &b) != 1)
                return 2;
            r = albw_crt::powf(x, albw_f32_from_bits(b));
        } else if (!std::strcmp(op, "atan2")) {
            if (std::scanf("%x", &b) != 1)
                return 2;
            r = albw_crt::atan2f(x, albw_f32_from_bits(b));
        } else if (!std::strcmp(op, "sin")) {
            r = albw_crt::sinf(x);
        } else if (!std::strcmp(op, "tan")) {
            r = albw_crt::tanf(x);
        } else if (!std::strcmp(op, "cos")) {
            r = albw_crt::cosf(x);
        } else if (!std::strcmp(op, "exp")) {
            r = albw_crt::expf(x);
        } else if (!std::strcmp(op, "tables")) {   // every word of the computed tables (arm_mathf_tables.h), in order
            const albw_crt::mathf_tables::Tables& t = albw_crt::mathf_tables::tables();
            const uint32_t* w = &t.twoOverPi[0];
            for (size_t i = 0; i < sizeof(t) / 4; ++i)
                std::printf("%08x%c", w[i], i + 1 < sizeof(t) / 4 ? ' ' : '\n');
            continue;
        } else if (!std::strcmp(op, "rred")) {
            int32_t q = 0;
            r = albw_crt::mathf_detail::reduceLarge(x, &q);
            std::printf("%08x %d\n", albw_f32_bits(r), q);
            continue;
        } else {
            return 2;
        }
        second = albw_crt::game_errno();
        std::printf("%08x %d\n", albw_f32_bits(r), second);
    }
    return 0;
}
