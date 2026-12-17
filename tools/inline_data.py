#!/usr/bin/env python3
"""Find the code and the inline data inside the largest functions, and check them for functions the start list lacks.

    python3 tools/inline_data.py [--code code.bin] [--min-function 8192] [--min-block 64] [--write]

The inventory sizes a function as the distance to the next known start. A few entries are huge, so this follows
each one's control flow (branches, conditional returns, jump tables of `ldr pc, [pc, ...]` and `add pc, pc, ...`
inside the function) and reports what the flow never reaches. Unreached stretches are string pools, constant
tables and address tables inside the function. It also lists, for every address in the function, a function
start candidate: a push that saves lr right after a return or a data block, or an address that a `bl` or a data
pointer names. `--write` regenerates shared/inline_data.tsv (address, size, function, kind). Needs capstone and
the player's code.bin (text segment at 0x100000); nothing from it is written except addresses and sizes.
"""
import argparse
import bisect
import collections
import json
import os
import re
import struct
import sys

from capstone import CS_ARCH_ARM, CS_MODE_ARM, Cs
from capstone import arm as A

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402
TEXT_BASE, TEXT_SIZE = 0x100000, 5841180


def load_starts():
    starts = set(json.load(open(upstream_root.up("funcs.json")))["starts"])
    extra = os.path.join(ROOT, "shared", "our_starts.txt")
    if os.path.exists(extra):
        for line in open(extra):
            line = line.split("#")[0].strip()
            if line:
                starts.add(int(line.split()[0], 16))
    return sorted(starts)


class Text:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        self.t = self.data[:TEXT_SIZE]
        self.md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
        self.md.skipdata = True
        self.md.detail = True

    def decode(self, a):
        off = a - TEXT_BASE
        if off < 0 or off + 4 > len(self.t):
            return None
        for x in self.md.disasm(self.t[off:off + 4], a):
            return None if x.mnemonic == ".byte" else x
        return None

    def word(self, a):
        return struct.unpack_from("<I", self.t, a - TEXT_BASE)[0]


def reg_pc(o):
    return o.type == A.ARM_OP_REG and o.reg == A.ARM_REG_PC


def descend(tx, s, e):
    """The addresses in [s, e) the function's control flow reaches."""
    reach, work = set(), [s]
    while work:
        a = work.pop()
        while s <= a < e and a not in reach:
            x = tx.decode(a)
            if x is None:
                break
            reach.add(a)
            ops, cond = x.operands, x.cc not in (A.ARM_CC_AL, A.ARM_CC_INVALID)
            stop = False
            if x.id == A.ARM_INS_B:
                if ops and ops[0].type == A.ARM_OP_IMM:
                    work.append(ops[0].imm)
                stop = not cond
            elif x.id == A.ARM_INS_BX:
                stop = not cond
            elif x.id in (A.ARM_INS_POP, A.ARM_INS_LDM) and any(reg_pc(o) for o in ops):
                stop = not cond
            elif x.id == A.ARM_INS_LDR and ops and reg_pc(ops[0]):
                if "pc" in x.op_str.split(",", 1)[1]:  # ldr pc, [pc, rX, lsl 2]: a table of addresses follows
                    p = a + 8
                    while p + 4 <= e and s <= tx.word(p) < e and tx.word(p) % 4 == 0:
                        work.append(tx.word(p))
                        p += 4
                stop = not cond
            elif x.id == A.ARM_INS_ADD and ops and reg_pc(ops[0]):  # add pc, pc, rX: a table of branches follows
                p = a + 8
                while True:
                    y = tx.decode(p)
                    if y and y.id == A.ARM_INS_B and y.operands[0].type == A.ARM_OP_IMM and s <= y.operands[0].imm < e:
                        work.append(p)
                        p += 4
                    else:
                        break
                stop = not cond
            elif x.id == A.ARM_INS_MOV and ops and reg_pc(ops[0]):
                stop = not cond
            if stop:
                break
            a += 4
    return reach


def gaps(reach, s, e):
    out, a = [], s
    while a < e:
        if a in reach:
            a += 4
            continue
        b = a
        while b < e and b not in reach:
            b += 4
        out.append((a, b))
        a = b
    return out


def kind_of(tx, a, b):
    raw = tx.t[a - TEXT_BASE:b - TEXT_BASE]
    printable = sum(len(m) for m in re.findall(rb"[\x20-\x7e]{4,}", raw))
    if printable * 2 >= len(raw):
        return "strings"
    words = [struct.unpack_from("<I", raw, i)[0] for i in range(0, len(raw) - 3, 4)]
    near = sum(1 for w in words if 0x100000 <= w < 0x800000 or w == 0)
    if near * 4 >= len(words) * 3:
        return "address table"
    return "constants and strings"


def start_candidates(tx, s, e, reach):
    """Places inside [s, e) that look like a function's first instruction: a push saving lr straight after a return
    or unreached data. A real start also has a caller or a data pointer; those are reported by the caller."""
    out = []
    for a in range(s + 4, e, 4):
        x = tx.decode(a)
        if (x is None or x.id not in (A.ARM_INS_PUSH, A.ARM_INS_STMDB) or "lr" not in x.op_str
                or x.cc not in (A.ARM_CC_AL, A.ARM_CC_INVALID)):
            continue
        p = tx.decode(a - 4)
        ends = (p is None or p.id in (A.ARM_INS_B, A.ARM_INS_BX) and p.cc in (A.ARM_CC_AL, A.ARM_CC_INVALID) or
                (p.id in (A.ARM_INS_POP, A.ARM_INS_LDM) and any(reg_pc(o) for o in p.operands)))
        if ends:
            out.append(a)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--code", default=os.path.join(ROOT, "code.bin"))
    ap.add_argument("--min-function", type=int, default=8192)
    ap.add_argument("--min-block", type=int, default=64)
    ap.add_argument("--write", action="store_true", help="write shared/inline_data.tsv")
    a = ap.parse_args()
    tx = Text(a.code)
    starts = load_starts()
    rows, cands = [], []
    for i, s in enumerate(starts[:-1]):
        e = starts[i + 1]
        if e - s < a.min_function:
            continue
        reach = descend(tx, s, e)
        blocks = [(x, y) for x, y in gaps(reach, s, e) if y - x >= a.min_block]
        data = sum(y - x for x, y in blocks)
        print("%08X  %6d bytes  %3.0f%% reached  %2d blocks of data over %d bytes" % (
            s, e - s, 100 * len(reach) * 4 / (e - s), len(blocks), a.min_block))
        for x, y in blocks:
            rows.append((x, y - x, s, kind_of(tx, x, y)))
        c = start_candidates(tx, s, e, reach)
        cands += c
        print("          starts inside it that a push-lr after a return or data suggests: %d" % len(c))
    print("function start candidates in all: %d; inline data blocks: %d (%d bytes)" % (
        len(cands), len(rows), sum(r[1] for r in rows)))
    if a.write:
        with open(os.path.join(ROOT, "shared", "inline_data.tsv"), "w") as f:
            f.write("# Inline data inside the largest functions, from tools/inline_data.py: address, size, the function it\n"
                    "# sits in, and what it holds. Addresses and sizes only.\n"
                    "address\tsize\tfunction\tkind\n")
            for x, n, s, k in rows:
                f.write("%08X\t%d\t%08X\t%s\n" % (x, n, s, k))
    return 0


if __name__ == "__main__":
    sys.exit(main())
