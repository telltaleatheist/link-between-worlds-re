#!/usr/bin/env python3
"""Pure-leaf selector: unmatched functions that read and write only registers, the stack and read-only constants.

For every function of docs/port-inventory.tsv that upstream has not matched, the code in the player's code.bin is decoded
(ARM, capstone) and the function is a candidate when
  - it makes no call (bl, blx) except to a function already ported in docs/ported.tsv, takes no svc and no coprocessor
    transfer other than the floating point unit's, and leaves only by bx lr or pop {.., pc} (no tail call, no jump table);
  - it stores only to the stack, and loads only from the stack, from the literal pool after it, or through a register that
    holds an address in the read-only data (0x693000 to 0x6FE5F8, from the exheader), found by following loads of literal
    addresses and the adds and moves that derive from them.
That is a filter on the code, so it does not prove a function never sees a pointer: a pointer argument that is only compared,
or passed back, would pass. The differential test of each function is what shows its behavior needs no memory.

Usage: leaf_candidates.py [--code code.bin] [--write docs/leaf-functions.md]
Counts and addresses only; no game bytes are written.
"""
import argparse
import collections
import os
import struct
import sys

from capstone import CS_ARCH_ARM, CS_MODE_ARM, CS_OP_IMM, CS_OP_MEM, CS_OP_REG, Cs
from capstone import arm_const as A

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_progress  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = 0x100000
TEXT_END = 0x69211C
RO_LO, RO_HI = 0x693000, 0x6FE5F8   # the exheader's read-only segment: 0x693000 + 0x6B5F8

LOADS = {A.ARM_INS_LDR, A.ARM_INS_LDRB, A.ARM_INS_LDRH, A.ARM_INS_LDRSB, A.ARM_INS_LDRSH, A.ARM_INS_VLDR}
STORES = {A.ARM_INS_STR, A.ARM_INS_STRB, A.ARM_INS_STRH, A.ARM_INS_VSTR, A.ARM_INS_STRD}
FPU_COPROC = ("vmrs", "vmsr", "vmov")


def find_code(arg):
    for p in (arg, os.environ.get("ALBW_CODE_BIN"), os.path.join(ROOT, "code.bin")):
        if p and os.path.exists(p):
            return p
    raise SystemExit("code.bin not found (pass --code or set ALBW_CODE_BIN)")


def literal_words(md, code, lo, hi):
    """Addresses of the words in [lo, hi) that a pc-relative load reads."""
    lits = set()
    for a in range(lo, hi, 4):
        w = code[a - BASE:a - BASE + 4]
        for i in md.disasm(w, a):
            if i.mnemonic.startswith(("ldr", "vldr")) and "[pc" in i.op_str:
                for op in i.operands:
                    if op.type == CS_OP_MEM and op.mem.base == A.ARM_REG_PC:
                        lits.add(a + 8 + op.mem.disp)
    return lits


def classify(md, code, lo, hi, ported):
    """(True, calls) for a candidate, (False, reason) otherwise."""
    lits = {x for x in literal_words(md, code, lo, hi) if lo <= x < hi}
    ro = set()       # registers that hold a read-only address, in code order
    arg = {A.ARM_REG_R0, A.ARM_REG_R1, A.ARM_REG_R2, A.ARM_REG_R3}   # registers that may hold a pointer argument (and what is computed from one)
    memarg = [False]
    calls = []
    written = set()
    returns = 0
    a = lo
    while a < hi:
        if a in lits:
            a += 4
            continue
        ins = list(md.disasm(code[a - BASE:a - BASE + 4], a))
        if not ins:
            return False, "undecodable word"
        i = ins[0]
        m = i.mnemonic
        a += 4
        if m.startswith("svc"):
            return False, "svc"
        if m.startswith(("ldrex", "strex", "clrex", "swp")):
            return False, "atomic memory access"
        try:
            rd, wr = i.regs_access()
        except Exception:
            rd, wr = (), ()
        # a callee-saved register read before the function wrote or pushed it carries an argument outside the C convention
        # (the compiler's own runtime helpers do this); such a function is kept apart
        for rg in rd:
            if A.ARM_REG_R4 <= rg <= A.ARM_REG_R11 and rg not in written and not m.startswith(("push", "stm")):
                return False, "arguments outside the C registers"
        written.update(wr)
        if i.id in (A.ARM_INS_BL, A.ARM_INS_BLX):
            t = i.operands[0]
            if t.type != CS_OP_IMM or ("%08X" % t.imm) not in ported:
                return False, "call"
            calls.append("%08X" % t.imm)
            continue
        if i.id in (A.ARM_INS_MRC, A.ARM_INS_MCR, A.ARM_INS_MRRC, A.ARM_INS_MCRR, A.ARM_INS_CDP, A.ARM_INS_LDC, A.ARM_INS_STC):
            return False, "coprocessor"
        if i.id == A.ARM_INS_B or m.startswith("b") and not m.startswith(("bic", "bfc", "bfi")) and i.id != A.ARM_INS_BX:
            t = i.operands[0]
            if t.type == CS_OP_IMM and not (lo <= t.imm < hi):
                return False, "branch out"
            continue
        if i.id == A.ARM_INS_BX:
            if i.operands[0].reg != A.ARM_REG_LR:
                return False, "bx register"
            returns += 1
            continue
        ops = i.operands
        if m.startswith(("ldm", "stm", "push", "pop", "vpush", "vpop", "vldm", "vstm")):
            if m.startswith(("ldm", "stm", "vldm", "vstm")) and ops and ops[0].type == CS_OP_REG and ops[0].reg != A.ARM_REG_SP:
                if ops[0].reg in arg:
                    memarg[0] = True
                    if m.startswith(("ldm", "vldm")):
                        for o in ops[1:]:
                            if o.type == CS_OP_REG:
                                arg.discard(o.reg)
                elif not (m.startswith(("ldm", "vldm")) and ops[0].reg in ro):
                    return False, "block transfer through a pointer"
            if m.startswith("pop") and any(o.type == CS_OP_REG and o.reg == A.ARM_REG_PC for o in ops):
                returns += 1
            for o in ops:
                if o.type == CS_OP_REG and m.startswith(("pop", "ldm")):
                    ro.discard(o.reg)
            continue
        if i.id in LOADS or i.id in STORES:
            mem = [o for o in ops if o.type == CS_OP_MEM]
            if not mem:
                return False, "memory operand"
            b = mem[0].mem.base
            if i.id in STORES and b != A.ARM_REG_SP:
                if b not in arg:
                    return False, "store off the stack"
                memarg[0] = True
            if i.id in LOADS and b not in (A.ARM_REG_SP, A.ARM_REG_PC) and b not in ro:
                if b not in arg:
                    return False, "load through an unknown pointer"
                memarg[0] = True
            if b == A.ARM_REG_PC:
                # literal: its value, if it is a read-only address, makes the destination a read-only pointer
                tgt = a - 4 + 8 + mem[0].mem.disp
                if i.id == A.ARM_INS_LDR and ops[0].type == CS_OP_REG and lo <= tgt < hi:
                    v = struct.unpack_from("<I", code, tgt - BASE)[0]
                    if RO_LO <= v < RO_HI:
                        ro.add(ops[0].reg)
                    else:
                        ro.discard(ops[0].reg)
                    continue
            if i.id in LOADS and ops[0].type == CS_OP_REG:
                if ops[0].reg == A.ARM_REG_PC:
                    return False, "load into pc"
                ro.discard(ops[0].reg)
                arg.discard(ops[0].reg)   # a loaded value is data: using it as an address would be a second indirection
            continue
        # data processing: a read-only pointer survives add/mov/sub with it as a source; any other write clears it
        if ops and ops[0].type == CS_OP_REG and m[:3] in ("add", "sub", "mov", "orr", "bic", "and", "eor", "mvn", "rsb", "lsl", "lsr", "asr", "ror", "mul", "mla", "sxt", "uxt", "clz", "rev", "ubf", "sbf", "bfc", "bfi", "usa", "ssa", "smu", "sml", "umu", "uml", "qad", "qsu", "sel", "pkh"):
            d = ops[0].reg
            srcs = [o.reg for o in ops[1:] if o.type == CS_OP_REG]
            if m[:3] in ("add", "sub", "mov") and any(s in ro for s in srcs):
                ro.add(d)
            else:
                ro.discard(d)
            if m[:3] in ("add", "sub", "mov") and any(s in arg for s in srcs):
                arg.add(d)
            else:
                arg.discard(d)
            if d == A.ARM_REG_PC:
                return False, "write to pc"
    if returns == 0:
        return False, "no return"
    return True, (calls, memarg[0])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--code")
    ap.add_argument("--write")
    ap.add_argument("--matched", action="store_true", help="look at upstream's matched functions instead of the unmatched ones")
    a = ap.parse_args()
    code = open(find_code(a.code), "rb").read()
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    md.skipdata = False
    lines = open(os.path.join(ROOT, "docs", "port-inventory.tsv")).read().splitlines()[1:]
    rows = [l.split("\t") for l in lines]
    ported = {x for x, p in port_progress.read_ported().items() if p["status"] == "full"}
    # a function that calls only candidates (or ported functions) is a candidate too: repeat until nothing is added
    cands, why = [], collections.Counter()
    known = set(ported)
    todo = [r for r in rows if (r[2] in ("honest", "hack")) == a.matched and r[0] not in ported and int(r[0], 16) < TEXT_END]
    while True:
        added = False
        rest = []
        why = collections.Counter()
        for r in todo:
            ad, size, sub = int(r[0], 16), int(r[1]), r[4]
            ok, info = classify(md, code, ad, ad + size, known)
            if ok:
                cands.append((r[0], size, sub, info[0], "scalar-pointer" if info[1] else "pure leaf"))
                known.add(r[0])
                added = True
            else:
                rest.append(r)
                why[info] += 1
        todo = rest
        if not added:
            break
    bysub = collections.defaultdict(lambda: [0, 0])
    bycat = collections.defaultdict(lambda: [0, 0])
    for c in cands:
        bysub[c[2]][0] += 1
        bysub[c[2]][1] += c[1]
        bycat[c[4]][0] += 1
        bycat[c[4]][1] += c[1]
    print("candidates %d, %.2f KB" % (len(cands), sum(c[1] for c in cands) / 1024.0))
    for k, (n, b) in sorted(bysub.items(), key=lambda x: -x[1][1]):
        print("  %-14s %5d functions %8.2f KB" % (k, n, b / 1024.0))
    for k, (n, b) in sorted(bycat.items()):
        print("  category %-15s %5d functions %8.2f KB" % (k, n, b / 1024.0))
    print("rejected by:", dict(why.most_common()))
    if a.write:
        out = ["# Leaf functions: the candidates for the first hand-ported batches", "",
               "From `tools/leaf_candidates.py` (ALBW-70). An unmatched function is a candidate when its code makes no call (or calls only a "
               "function already ported), stores only to the stack, and loads only from the stack, the literal pool or read-only data "
               "(`0x693000` to `0x6FE5F8`). It is a filter on the code, not a proof: a function that is only handed a pointer, "
               "or whose behavior leans on state through a register the filter followed wrongly, is found out by its differential "
               "test and goes back here marked. Counts and addresses only.", "",
               "No hold any more: these candidates were the limit of what could be ported before the 64-bit plan (#834). The owner chose native objects on 2026-12-16 (#847), which lifts that hold: any function may be ported, under the rules of `docs/native-objects.md`. This list stays a source of small, self-contained functions.", "",
               "%d candidates left (those ported are listed at the end), %.2f KB of %d unmatched functions looked at (%s)." % (len(cands), sum(c[1] for c in cands) / 1024.0, sum(1 for r in rows if r[2] not in ("honest", "hack")), "; ".join("%s: %d functions, %.2f KB" % (k, n, b / 1024.0) for k, (n, b) in sorted(bycat.items()))), "",
               "| Subsystem | Functions | KB |", "|---|---:|---:|"]
        for k, (n, b) in sorted(bysub.items(), key=lambda x: -x[1][1]):
            out.append("| %s | %d | %.2f |" % (k, n, b / 1024.0))
        out += ["", "Rejected for: " + ", ".join("%s %d" % kv for kv in why.most_common()) + ".", "",
                "| Address | Bytes | Subsystem | Category | Calls |", "|---|---:|---|---|---|"]
        for ad, size, sub, calls, cat in sorted(cands, key=lambda c: c[0]):
            out.append("| `%s` | %d | %s | %s | %s |" % (ad, size, sub, cat, " ".join(calls)))
        # the ported ones (ALBW-70's batch), by the category their ported.tsv note starts with
        sizes = {r[0]: int(r[1]) for r in rows}
        done = [(ad, sizes.get(ad, 0), p["note"].split(";")[0].strip()) for ad, p in port_progress.read_ported().items()
                if p["story"] == "ALBW-70" and p["status"] == "full"]
        percat = collections.defaultdict(lambda: [0, 0])
        for ad, size, cat in done:
            percat[cat][0] += 1
            percat[cat][1] += size
        out += ["", "## Ported (ALBW-70)", "", "%d functions, %.2f KB (%s)." % (len(done), sum(d[1] for d in done) / 1024.0,
                "; ".join("%s: %d functions, %.2f KB" % (k, n, b / 1024.0) for k, (n, b) in sorted(percat.items()))), "",
                "| Address | Bytes | Category |", "|---|---:|---|"]
        for ad, size, cat in sorted(done):
            out.append("| `%s` | %d | %s |" % (ad, size, cat))
        open(a.write, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
