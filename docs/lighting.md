# Fragment lighting, as a CPU reference

`src/platform/gfx/lighting/lighting.*` is a CPU reference of the PICA200's per-pixel lighting unit: `light(config, luts,
fragment)` gives the two colors (primary, secondary) the texture combiner takes as the "fragment lighting" sources
(`docs/combiner.md`). No GPU code, and the game does not call it yet. Its job is the answer any shader we generate is checked
against. The structs mirror the registers, so a config can later drive shader generation: `LightingConfig::from_registers` takes
the 0xC0 words from 0x140 to 0x1FF, and `LightingLuts::write` does what the data registers do. `tests/gfx/lighting_tests.cpp`
is the test program; `tests/differential/test_lighting.py` registers each of its tests with the ledger (`lighting_*`).

The arithmetic is 32-bit floats. Where the console uses fixed point is not known (hardware question 1).

## The registers (block at 0x140, 0xC0 words)

| Words | Meaning |
|---|---|
| 0x140 + 0x10 * n, light n | 0 specular 0, 1 specular 1, 2 diffuse, 3 ambient (10-bit fields: red 20-29, green 10-19, blue 0-9; 255 is 1.0); 4 position x (bits 0-15) and y (16-31), 5 z: 16-bit floats (1.5.10); 6 spot x (0-12) and y (16-28), 7 spot z (0-12): 13-bit signed, 2047 is 1.0, the inverse spotlight direction; 9 flags: bit 0 directional, 1 two-sided diffuse, 2 geometric factor 0, 3 geometric factor 1; 10 distance bias and 11 distance scale: 20-bit floats (1.7.12) |
| 0x1C0 | global ambient |
| 0x1C2 | bits 0-2: lights - 1 |
| 0x1C3 | bit 0 shadow, 2 primary alpha, 3 secondary alpha, 4-7 configuration number (0 to 6, 8), 16 shadow primary, 17 shadow secondary, 18 shadow invert, 19 shadow alpha, 22-23 bump texture, 24-25 shadow texture, 27 clamp highlights, 28-29 bump mode (0 none, 1 normal map, 2 tangent map), 30 no bump renormalization |
| 0x1C4 | bits 0-7 per-light shadow off, 8-15 per-light spot off, 16 D0 off, 17 D1 off, 19 Fresnel off, 20 RR off, 21 RG off, 22 RB off, 24-31 per-light distance off |
| 0x1C5 | table write position: index bits 0-7, table 8-12 (each write to 0x1C8-0x1CF puts a word in the table and moves on) |
| 0x1D0 | bit (4 * k + 1) set: table k reads a signed input (the register's name is "disable absolute"); k = D0, D1, spot, Fresnel, RB, RG, RR |
| 0x1D1 / 0x1D2 | per table k, bits 4k..4k+2: its input (0 N.H, 1 V.H, 2 N.V, 3 L.N, 4 spot, 5 cos phi) / its scale (0 x1, 1 x2, 2 x4, 3 x8, 6 x1/4, 7 x1/2) |
| 0x1D9 | light slot n (bits 4n..4n+2) holds the light it uses |

Table ids: 0 D0, 1 D1, 3 Fresnel, 4 reflect blue, 5 reflect green, 6 reflect red, 8 + n spotlight of light n, 16 + n distance of
light n. A table entry is a 24-bit word: value in bits 0-11 (0 to 4095 is 0.0 to 1.0), the step to the next entry in bits 12-22
(0 to 2047 is 0.0 to 1.0) and its sign in bit 23 (sign and magnitude, not two's complement).

Sources for the layout: albw-native `native/render/fraglight.c`, `fraglight.h`, `fraglight_lut.h` (GPL-2.0-or-later, credit
spacestate1) and the Azahar register header (`LightingRegs`), which agree on every field above. 3dbrew answered 403 to a script,
so it was not consulted.

## The rules and where each comes from

| Rule | Value | Source |
|---|---|---|
| Light vector | the position (directional) or position + view (point), normalized; the unnormalized length is kept for distance attenuation | Azahar `ComputeFragmentsColors`; albw-native `fl_compute` |
| Half vector | normalized view + light vector (normalized again where an input needs a unit one) | both |
| Frame | the fragment's quaternion rotates (0, 0, 1) to the normal and (1, 0, 0) to the tangent: v + 2 * cross(q.xyz, cross(q.xyz, v) + v * q.w) | Azahar. The quaternion (0, s, 0, s), s = 0.70710678, turns +z into +x: cross((0, s, 0), (0, 0, 1)) = (s, 0, 0); + (0, 0, s) = (s, 0, s); cross((0, s, 0), (s, 0, s)) = (s^2, 0, -s^2) = (0.5, 0, -0.5); times 2 and added to (0, 0, 1): (1, 0, 0) |
| Inputs | N.H, V.H, N.V, L.N, L.(spot / 2047), and for input 5 only in configuration 8: (unit half vector minus its part along N) . tangent; input 5 reads 0 in the other configurations | Azahar; albw-native computes it in any configuration (question 4) |
| Absolute index | x is |x| for a two-sided light and max(x, 0) for a one-sided one (for every table, not only diffuse); position x * 256, floored, 0..255; fraction x * 256 - index | Azahar (question 2) |
| Signed index | floor(x * 128) clamped to -128..127 and stored as two's complement; fraction x * 128 - that | Azahar; albw-native the same |
| Table value | value + step * fraction, times the table's scale | both |
| Tables by configuration | D0 not in 1; D1 not in 0, 1, 5; spot not in 2, 3; Fresnel not in 0, 2, 4; RR not in 3; RG and RB only in 4, 5, 8 | Azahar `IsLightingSamplerSupported`; albw-native's header lists the same sets |
| Specular | (spec0 * D0 * [geo0] + spec1 * D1 * refl * [geo1]) * clamp * distance * spot * shadow; D0 and D1 are 1 when the table is off; refl.x is RR or 1, refl.y and refl.z are RG and RB or a copy of RR | both; the order of terms is Azahar's |
| Diffuse | (diffuse * dot * shadow + ambient) * distance * spot; dot is |L.N| for a two-sided light, max(L.N, 0) otherwise | both |
| Clamp highlights | the specular term is 0 where the diffuse dot product is 0 | both |
| Geometric factor | min(dot / |H|^2, 1), 0 when H is 0 | both |
| Distance attenuation | table 16 + n at scale * |unnormalized light vector| + bias, clamped to 0..1, absolute indexing with fraction | both |
| Spot attenuation | table 8 + n by the spot input, when the light's spot bit is on and the configuration has the table | Azahar; albw-native the same |
| Fresnel | only the last light slot; its value replaces the alpha of the primary and/or secondary color (their enable bits) | both |
| Global ambient | added to the diffuse sum after the lights | both |
| Output | each channel clamped to 0..1, times 255, truncated; alphas start at 1.0 | Azahar |
| Bump, normal map | texel / 127.5 - 1; z = sqrt(max(1 - x^2 - y^2, 0)) unless renormalization is off (then the texel's z is used and the normal is not unit length); frame normal = that, tangent = +x | Azahar; albw-native the same |
| Bump, tangent map | normal +z, tangent = the texel decoded the same way | Azahar; albw-native the same |
| Shadow | texel / 255 (inverted when asked) multiplies the primary and/or secondary color of lights without their shadow bit off, and the Fresnel alpha with "shadow alpha" | Azahar; albw-native does not do shadows |
| Zero-length vectors | stay zero | ours (question 6) |

## Where the sources disagree (hardware questions)

Nobody here has a 3DS that can run a probe, so each stays a question; the reference follows the row marked "ours".

1. **Precision.** Azahar and albw-native both use floats; the console uses fixed point somewhere (the table values are 12-bit,
   the spot direction 13-bit, the positions 16-bit floats). Where it rounds is not known, so a result can differ from
   hardware by a unit of the last bit, and the final truncation (`* 255`, drop the fraction) can turn that into 1 in a byte.
   Tests avoid values near a boundary.
2. **Absolute indexing and the light's sidedness.** Azahar takes |x| for a two-sided light and max(x, 0) for a one-sided one,
   for every table (a spot table too). albw-native always takes |x|. Ours: Azahar's.
3. **Inputs above 1.** An unnormalized normal (a normal map with renormalization off) can give a dot product above 1. Azahar
   lets the fraction run past 1 (x = 2 gives index 255 and fraction 257); albw-native clamps x to 1 first. Ours: Azahar's.
   The same applies below -1 for signed tables.
4. **The tangent input outside configuration 8.** Azahar reads 0; albw-native computes it. Ours: Azahar's.
5. **Tables a configuration does not have.** Azahar ignores a table the configuration lacks even when its disable bit is
   clear; albw-native decides from its own mask of the tables the game switched on. Ours: Azahar's, since the configuration
   number is a register.
6. **Zero-length vectors.** Azahar divides by zero (NaN); albw-native guards only the geometric factor. Ours: a zero vector
   stays zero. Not checked on hardware.
7. **Register 0x1C6 (the "disable" word).** Neither source's lighting function reads it; what it does is not known. The binary
   holds its command header next to the lighting enable's (see the local check).
8. **Shadows.** Only Azahar implements them; ours follows it, untested against hardware.
9. **V.H and L.H.** Not a disagreement: since H is the sum of two unit vectors, V.H equals L.H, so a change swapping them
   cannot be detected by any test (the one break that was not caught).

## The local check (counts only, not committed)

A scratch program read every material in the BCH files of the reference dump (albw-native's loader for the material command
words, with a hook on each register write) on 2026-12-16: **3,164 BCH files read** (the 7 of versions 6 and 8 are not read),
**16,561 materials**.

- **No material writes a lighting register.** Not 0x08F (lighting enable), not any of 0x140 to 0x1D9: 0 of 16,561. The registers
  the materials do write are the combiner's (0xC0 to 0xFD), the texture units' (0x080 to 0x09E), cull mode (0x040), and the
  blend, alpha, stencil and depth ones (0x100 to 0x107, 0x110 to 0x115). So the lights, the table inputs and the flags are set
  by the game's code at run time, not by the files, and counting them needs the code or a running game, not the dump's files.
- What the materials do carry: a light set number (0: 13,289; 1: 535; 2: 2,737), a fog index (0: 16,436; 1: 125), five
  named table slots in 15,449 of them (3 in 20, none in 1,092) and the name of a shader program, always the engine's default
  program, in four variants (suffix counts: 9,914, 5,650, 979 and 18). What the suffixes and the slot names mean was not checked.
- 118 BCH files hold lookup-table sections (121 tables in all).
- In the US binary, words equal to a command header with all four bytes of its register written (byte mask 0xF) are in literal
  pools at 0x56291C (0x08F), 0x562920 (0x1C0), 0x562924 (0x1C2), 0x562928 (0x1C3) and 0x56292C (0x1C6) in sequence, and
  other 0x08F and 0x1C6 pairs at 0x3CBC6C and 0x6A8098; 0x1C5 (table write position) is at ten places, from 0x592CD4 and
  0x6A8510. These are the likeliest places the game sets its lights up; they were found by searching the binary for the words
  and not read or named yet ("not checked").

The practical result: this unit cannot be sized from the files. The next step, if the renderer wants it, is a story to read
those writers in the binary (or to capture the register writes of a running game) and count lights, configurations, inputs
and flags from there.
