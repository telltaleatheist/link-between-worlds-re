// What the shared source of our shaders (src/platform/gfx/renderer/shaders/*.hlsli) uses of HLSL, for C++.
#pragma once
#include <algorithm>
#include <cmath>
namespace hlsl {
struct float2 { float x = 0, y = 0; float2() = default; float2(float a, float b) : x(a), y(b) {} };
struct float4 { float x = 0, y = 0, z = 0, w = 0; float4() = default; float4(float a, float b, float c, float d) : x(a), y(b), z(c), w(d) {} };
struct int3 { int x = 0, y = 0, z = 0; int3() = default; int3(int a, int b, int c) : x(a), y(b), z(c) {} };
struct int4 { int x = 0, y = 0, z = 0, w = 0; int4() = default; int4(int a, int b, int c, int d) : x(a), y(b), z(c), w(d) {} };
inline int3 operator-(int3 a, int3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline float frac(float v) { return v - std::floor(v); }
inline float dot(float4 a, float4 b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline float4 lerp(float4 a, float4 b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t), lerp(a.z, b.z, t), lerp(a.w, b.w, t)}; }
inline float abs(float v) { return std::fabs(v); }
inline int min(int a, int b) { return std::min(a, b); }
inline int max(int a, int b) { return std::max(a, b); }
inline int clamp(int v, int low, int high) { return std::min(std::max(v, low), high); }
}  // namespace hlsl
