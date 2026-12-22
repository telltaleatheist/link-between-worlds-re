// Operations of each class tools/flush_edge_census.py sorts sites into, one a line, the class named at the line's end
// (tests/differential/test_flush_edge.py compiles this and compares; nothing calls it).
#include "../../src/crt/arm_arith.h"
#include "../../src/crt/arm_mul_fz.h"

static const float kSteps[4] = {0.0f, 0.25f, 0.3f, 1.7f};

float quotient(float a, float b) { return a / b; }                               // divide
float square(float a) { return a * a; }                                          // square
float square_in_memory(const float* p) { return p[1] * p[1]; }                   // square
float written_between(float* p, float* q) {
    const float a = *p;
    *q = 1.0f;
    return a * *p;                                                               // open
}
float large_constant(float a) { return a * 60.0f; }                              // constant
float half(float a) { return a * 0.5f; }                                         // constant
float tenth(float a) { return a * 0.1f; }                                        // constant
float sixtieth(float a) { return a * 0x1.111112p-6f; }                           // open
float whole_sixtieths(int n) { return (float)n * 0x1.111112p-6f; }               // range
float whole_products(short n, int m) { return (float)n * (float)m; }             // range
float from_table(int i, int j) { return kSteps[i & 3] * kSteps[j & 3]; }         // range
float from_sum(int n) { return ((float)n + 0.25f) * 1e-20f; }                    // range
float two_values(float a, float b) { return a * b; }                             // open
float accumulate(float d, float a, float b) { return albw_vfp_mla(d, a, b); }    // open
float accumulate_square(float d, float a) { return albw_vfp_mls(d, a, a); }      // square
float through_helper(float a, float b) { return albw_f32_mul_fz(a, b); }
float of_doubles(double a, double b) { return (float)(a * b); }                  // open open

float dot(const float* a, const float* b) {
    return albw_vfp_mla(a[0] * b[0], a[1], b[1]);                                // open open decides
}
int facing(const float* a, const float* b) { return dot(a, b) > 0.0f; }
int beyond(float a, float b) { return a * b > 30.0f; }                           // open
float inverse(float a, float b) { return 1.0f / (a * b); }                       // divide open decides
float raised(float a, float b) { return 1.0f / (a * b + 1.0f); }                 // divide open
