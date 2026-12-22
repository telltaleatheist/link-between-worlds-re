"""What a differential test is made of: a registry, checks that collect their failures, and the inputs they draw.

A test module registers its tests with @test(name, sources=[...]) (the repo sources it reaches: the ledger's
fingerprint covers them, and everything they include). A build that compiles more than its tests can list by hand
(all of src/game) registers its own list with build(file, sources), `file` being the one that holds the build's
command: every test that lists that file reaches the build's whole list too (sources_of). run_tests.py runs them and
prints `ok <name>` or `FAIL <name>`.
"""
import random
import re
import struct

TESTS = {}


BUILDS = {}   # the file holding a build's command -> the repo files that build compiles


def test(name, sources=()):
    def reg(fn):
        TESTS[name] = (fn, tuple(sources), fn.__module__)
        return fn
    return reg


def build(holder, sources):
    """Register what the build whose command is in `holder` compiles (repo-relative paths, the build's own list)."""
    BUILDS[holder] = sorted(set(BUILDS.get(holder, ())) | set(sources))
    return list(sources)


def sources_of(name):
    """A test's listed sources, its module, and the whole list of every build it names."""
    fn, src, mod = TESTS[name]
    out = set(src) | {'tests/differential/%s.py' % mod}
    for holder, files in BUILDS.items():
        if holder in out:
            out |= set(files)
    return sorted(out)


# What makes an emulator, or reaches Unicorn's library, past arm_original.Emulator (docs/testing.md, "Hooks and limits").
_PAST = re.compile(r'\bUc\s*\(|\bUcAArch32\b|\bUcIntel\b|import[^\n#]*\bUc\b|\bunicorn\.Uc\b|\buclib\b|\bunicorn_py3\b'
                   r'|\bunicorn\b[^\n]*import\s+\*')
_EMULATOR = ('tests/differential/arm_original.py', 'tests/differential/test_emulator.py')   # it, and its own test


def past_emulator(rel, text):
    """The places in a Python file (its path in the repo, its text) that do."""
    if rel in _EMULATOR:
        return []
    return [m.group(0) for line in text.splitlines() for m in [_PAST.search(line)] if m]


class Checks:
    """Failed checks are collected, with the first few lines kept for the report."""

    def __init__(self):
        self.failed = 0
        self.total = 0
        self.lines = []

    def check(self, ok, what):
        self.total += 1
        if not ok:
            self.failed += 1
            if len(self.lines) < 8:
                self.lines.append(what)
        return ok


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def is_nan_bits(b):
    return (b & 0x7F800000) == 0x7F800000 and (b & 0x007FFFFF) != 0


def same_float(a, b):
    """Equal as bit patterns, or both NaN: the 3DS's default-NaN mode gives 0x7FC00000, and a host without that
    mode gives a different NaN pattern for the same invalid operation."""
    return a == b or (is_nan_bits(a) and is_nan_bits(b))


# Float bit patterns drawn on purpose: zeros, denormals, the normal limits, the int limits as floats, infinities, NaNs.
SPECIAL_F32 = [
    0x00000000, 0x80000000,                      # +0, -0
    0x00000001, 0x80000001, 0x00000400, 0x007FFFFF, 0x807FFFFF,   # denormals
    0x00800000, 0x80800000,                      # smallest normals
    0x3F800000, 0xBF800000, 0x3F000000, 0xBF000000, 0x3EFFFFFF,   # 1, -1, 0.5, -0.5, just under 0.5
    0x42700000, 0x4278F5C3,                      # 60, 62.24
    0x4B000000, 0x4B7FFFFF, 0x4F000000, 0xCF000000, 0x4EFFFFFF, 0xCEFFFFFF,   # 2^23, 2^24-1, 2^31, -2^31, just inside
    0x4F800000, 0x5F000000, 0xDF000000,          # 2^32, 2^63, -2^63
    0x7F7FFFFF, 0xFF7FFFFF,                      # largest finite
    0x7F800000, 0xFF800000,                      # infinities
    0x7FC00000, 0xFFC00000, 0x7FC12345, 0x7F800001, 0xFFBFFFFF,   # quiet and signaling NaNs, with payloads
]


def float_inputs(count, seed):
    """The special patterns, then `count` more from a fixed seed: random bit patterns and random patterns
    near the specials (one bit flipped)."""
    rng = random.Random(seed)
    out = list(SPECIAL_F32)
    for _ in range(count):
        if rng.random() < 0.5:
            out.append(rng.getrandbits(32))
        else:
            out.append(rng.choice(SPECIAL_F32) ^ (1 << rng.randrange(0, 32)))
    return out
