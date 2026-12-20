"""Differential test of the game's Shadow Link bounty rule (src/game/streetpass/bounty_rule.cpp): 0x005583F8 (the rupees a record pays) and 0x004F04C4 (an item's
value) run as the original's machine code in Unicorn and as ours on the same inputs, compared exactly, every instruction reached and both outcomes of every
condition (tests/leaf/leaf_run.py). The program is tests/assets/bounty_cli.cpp, so the shared leaf program is not touched."""
import importlib.util
import os
import random
import subprocess
import sys


def _load_leaf_run():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run_bounty', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
import native
from check import test

SRC = ['tests/differential/test_shadow_bounty.py', 'tests/leaf/leaf_run.py', 'tests/assets/bounty_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/game/streetpass/bounty_rule.h',
       'src/game/streetpass/bounty_rule.cpp']
_exe = []


def _build_cli(_extra):
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('bounty_cli.exe' if sys.platform == 'win32' else 'bounty_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-Wall', '-I' + str(native.ROOT / 'src'), str(native.ROOT / 'tests/assets/bounty_cli.cpp'),
               str(native.ROOT / 'src/game/streetpass/bounty_rule.cpp'), '-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('bounty_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


leaf_run.build_cli = _build_cli


def record(rng, mode):
    b = bytearray(0x40)
    if mode == 0:      # byte 0 set: the Gramps 5
        b[0] = rng.choice([1, 2, 0xFF])
    else:
        for i in (1, 2, 3, 4):
            b[i] = rng.choice([0, 0, 1, 2, 0xFF])
        b[8] = rng.choice([0, 12, 13, 17, 40, 80, 100, 127, 128, 200, 255, rng.getrandbits(8)])
        for i in (9, 10, 11):
            b[i] = rng.choice([0, 1, 2, 3, 4, 0x80, 0xFF, rng.getrandbits(8)])
        b[0xc], b[0xd] = rng.choice([0, 1, 2, 3]), rng.choice([0, 1, 2, 3])
        b[0xe], b[0xf] = rng.choice(list(range(30)) + [31, 200, 255]), rng.choice(list(range(30)) + [31, 200, 255])
    return bytes(b)


@test('shadow_bounty_vs_original', sources=SRC)
def bounty(c):
    rng = random.Random(0x5583F8)
    cases = [{'bufs': [record(rng, 0 if k % 9 == 0 else 1)], 'ptr_regs': [0]} for k in range(1500)]
    # hearts around the 12 boundary, items in every combination, the clamps both ways
    for h in (11, 12, 13, 14, 15, 16, 80, 127):
        for a in (0, 1, 2, 25, 17):
            b = bytearray(0x40); b[8] = h; b[0xe] = a; b[0xc] = 1
            cases.append({'bufs': [bytes(b)], 'ptr_regs': [0]})
    big = bytearray(0x40)
    for i in (1, 2, 3, 4):
        big[i] = 1
    big[8] = 127; big[9] = 3; big[10] = 2; big[11] = 2; big[0xe] = 17; big[0xf] = 16; big[0xc] = 2; big[0xd] = 2
    cases.append({'bufs': [bytes(big)], 'ptr_regs': [0]})
    leaf_run.run(c, 0x5583F8, 'shadow_bounty', SRC, cases, regs=('r0',), size=288)


@test('shadow_item_value_vs_original', sources=SRC)
def item_value(c):
    cases = [{'ints': [lv, idv, 0, 0]} for lv in (0, 1, 2, 3, 255) for idv in list(range(0, 34)) + [100, 0xFFFFFFFF]]
    leaf_run.run(c, 0x4F04C4, 'shadow_item_value', SRC, cases, regs=('r0',), size=216,
               waive=tuple((a, 'run') for a in range(0x4F04D0, 0x4F0544, 4)))   # the 29 words of the jump table at 0x4F04D0 are data the switch loads, not instructions
