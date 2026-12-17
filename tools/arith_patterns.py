#!/usr/bin/env python3
"""Find, in every upstream source, the arithmetic that comes out differently when clang builds it instead of armcc, and
check each constant compare and constant division against what armcc emitted in the original (read-only; reports).

    python3 tools/arith_patterns.py BUILD_DIR [--jobs 12] [--tsv shared/arith_patterns.tsv] [--md OUT.md] [--layout PL_JSON]
    python3 tools/arith_patterns.py --blocked PL_JSON --tsv shared/arith_patterns.tsv     # only the blocked_by column, again

BUILD_DIR is a configured native build (compile_commands.json); each source of `albw_game` is compiled to LLVM IR for a
32-bit target at -O1 (tools/pointer_layout.py's compile step) and its functions are read for (docs/arm-arithmetic.md,
"What armcc emitted"):

- shift: a shift of a 32-bit integer by an amount that is not a constant (or a constant mask below 32). ARM's register
  shift takes the amount's bottom byte and gives 0 (or the sign) from 32 up; the host shifts by the amount modulo 32.
- narrow: a float converted to an 8- or 16-bit integer. The original converts to 32 bits (saturating) and keeps the low
  bits; C leaves an out-of-range value undefined and the host's conversion differs.
- fcmp_const / fcmp: a float compare with a constant, or between two values. armcc's fast mode does not keep C's answer for
  a NaN: some constant compares are integer compares of the bit patterns (checked below), and its conditions after vcmpe are
  chosen without regard to NaN.
- fdiv_const: a division by a float constant that is not a power of two. armcc's fast mode multiplies by the rounded
  reciprocal where it can (checked below).
- fsum: a float sum carried around a loop. armcc's fast mode may split it across several accumulators (reordering the adds).
- fbits: a float's bits tested as an integer. clang turns some such tests into float compares, which a flushed denormal
  answers differently; -fdenormal-fp-math=preserve-sign (the build's flag) keeps them integer tests.

The original's side, per function (code.bin, literal pools left out): its literal words, and how many vcmp/vcmpe, vdiv and
vmul it has. A constant compare whose constant's bits are a literal of the function while the function has no vcmp is
counted as compared as integers (`fcmp_const_int`); a constant division whose constant's rounded reciprocal is a literal
of the function is counted as multiplied (`fdiv_recip`). The `hand` column lists the patterns of shift, narrow, fdiv_recip
and fsum that the original's machine code shows too (hand_kinds): those functions are ported by hand with
src/crt/arm_arith.h instead of linked from upstream.

The `blocked_by` column says, for a `hand` function not yet ported (docs/ported.tsv), what keeps it from running in our
program: "native object model (ALBW-104)" for the casts and layout classes, else the game globals it uses that #846 does not allow
(shared/game_globals.tsv) and the callees not yet ported, by name and address, from tools/pointer_layout.py's JSON (PL_JSON);
a callee upstream never matched carries what it waits for (shared/blocker_notes.tsv), as "0014D9D8 (#693)". "-" when
nothing does, or the function is ported or not `hand`. A batch tool can take up a function once its blockers are gone.
"""
import argparse
import collections
import concurrent.futures
import json
import math
import os
import re
import struct
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "tools"))
import upstream_root  # noqa: E402
import pointer_layout  # noqa: E402

TARGET = "i386-apple-macos10.13"
PATTERNS = ("shift", "narrow", "fcmp_const", "fcmp_const_int", "fcmp", "fdiv_const", "fdiv_recip", "fsum", "fbits")
FLOAT_HEX = re.compile(r"\b(0x[0-9A-Fa-f]{16})\b")


def f32_bits(v):
    return struct.unpack("<I", struct.pack("<f", v))[0]


def const_float(tok):
    """A float constant of the IR (LLVM writes floats as decimal or as 16-hex-digit doubles) or None."""
    tok = tok.strip()
    m = FLOAT_HEX.fullmatch(tok)
    if m:
        return struct.unpack("<d", struct.pack("<Q", int(tok, 16)))[0]
    try:
        return float(tok)
    except ValueError:
        return None


def scan_function(lines):
    """The patterns of one IR function: {pattern: [constants or 1 per occurrence]}."""
    defs = {}
    for l in lines:
        m = re.match(r"\s*(%[\w.]+) = (.*)$", l)
        if m:
            defs[m.group(1)] = m.group(2)
    out = collections.defaultdict(list)
    float_phis, phi_uses = set(), set()
    for l in lines:
        m = re.match(r"\s*(%[\w.]+) = phi float (.*)$", l)
        if m:
            float_phis.add(m.group(1))
            phi_uses.update(re.findall(r"%[\w.]+", m.group(2)))
    for l in lines:
        m = re.match(r"\s*%[\w.]+ = (shl|lshr|ashr)(?: nuw| nsw| exact)* i32 ([^,]+), (.+)$", l)
        if m:
            amt = m.group(3).strip()
            if not re.fullmatch(r"-?\d+", amt):
                src = defs.get(amt, "")
                mm = re.match(r"and i32 (?:%[\w.]+, (\d+)|(\d+), %[\w.]+)", src)
                if not (mm and int(mm.group(1) or mm.group(2)) < 32):
                    out["shift"].append(1)
        m = re.match(r"\s*%[\w.]+ = (fptosi|fptoui) float [^ ]+ to (i8|i16|i1)\b", l)
        if m:
            out["narrow"].append(m.group(1) + " " + m.group(2))
        m = re.match(r"\s*%[\w.]+ = fcmp (?:\w+ )*(\w+) float ([^,]+), (.+)$", l)
        if m:
            a, b = m.group(2).strip(), m.group(3).strip()
            c = const_float(b) if const_float(a) is None else const_float(a)
            if c is not None:
                out["fcmp_const"].append((m.group(1), c))
            else:
                out["fcmp"].append(m.group(1))
        m = re.match(r"\s*%[\w.]+ = fdiv (?:\w+ )*float ([^,]+), (.+)$", l)
        if m:
            c = const_float(m.group(2))
            if c is not None and c != 0 and math.frexp(abs(c))[0] != 0.5:     # a power of two divides exactly either way
                out["fdiv_const"].append(c)
        m = re.match(r"\s*(%[\w.]+) = f(add|sub) (?:\w+ )*float ([^,]+), (.+)$", l)
        if m and (m.group(3).strip() in float_phis or m.group(4).strip() in float_phis):
            if m.group(1) in phi_uses:      # the sum feeds the phi back: an accumulation around a loop
                out["fsum"].append(1)
        if re.search(r"= bitcast float [^ ]+ to i32", l):
            out["fbits"].append(1)
    return out


def measure(entry, scratch):
    with tempfile.TemporaryDirectory(dir=scratch) as d:
        ir = pointer_layout.compile_ir(entry, TARGET, d)
    if ir is None:
        return entry["file"], None
    agg = collections.defaultdict(list)
    for name, body in pointer_layout.functions(ir).items():
        for k, v in scan_function(body).items():
            agg[k] += v
    return entry["file"], dict(agg)


def original_facts(code, addr, size):
    """Literal words, and counts of vcmp, vdiv, vmul, of one function of code.bin."""
    import leaf_candidates
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    lits = {x for x in leaf_candidates.literal_words(md, code, addr, addr + size) if addr <= x < addr + size}
    words, n = set(), collections.Counter()
    for pc in range(addr, addr + size, 4):
        w = code[pc - 0x100000:pc - 0x100000 + 4]
        if pc in lits:
            words.add(struct.unpack("<I", w)[0])
            continue
        for i in md.disasm(w, pc):
            for k in ("vcmp", "vdiv", "vmul"):
                if i.mnemonic.startswith(k):
                    n[k] += 1
    return words, n


COND = ("eq", "ne", "hs", "lo", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le")


def reachable(md, code, addr, size, lits):
    """The function's instructions reached from its entry (straight on, and through branches inside it; a jump table's
    targets are its words after `ldr pc, [pc, ...]`), in address order, None for words never reached: data inside a
    function's range is not counted as code."""
    ins = [None] * (size // 4)
    todo, seen = [addr], set()
    while todo:
        pc = todo.pop()
        while addr <= pc < addr + size and pc not in seen and pc not in lits:
            seen.add(pc)
            d = list(md.disasm(code[pc - 0x100000:pc - 0x100000 + 4], pc))
            if not d:
                break
            i = d[0]
            ins[(pc - addr) // 4] = i
            m, ops = i.mnemonic, i.op_str
            cond = len(m) > 2 and m[-2:] in COND and m not in ("teq", "vneg") and not m.startswith("vcmp")
            if m.startswith("b") and not m.startswith(("bic", "bfc", "bfi", "bkpt")) and ops.startswith("#"):
                t = int(ops[1:], 16)
                if not m.startswith("bl"):
                    todo.append(t)
                    if m in ("b",):
                        break
            elif (m.startswith("bx") and not cond) or (m.startswith(("pop", "ldm")) and "pc" in ops and not cond):
                break
            elif m.startswith("ldr") and ops.startswith("pc, [pc"):
                k = pc + 8                      # armcc's jump table: the words after it until a branch target
                while k < addr + size and k not in lits:
                    w = struct.unpack_from("<I", code, k - 0x100000)[0]
                    if not (addr <= w < addr + size):
                        break
                    todo.append(w)
                    seen.add(k)
                    k += 4
                todo.append(pc + 4)
                break
            elif ops.startswith("pc,") and not cond:
                break
            pc += 4
    return ins


def hand_kinds(code, addr, size, counts):
    """Which of the source's shift, narrow, fdiv_recip and fsum the original's machine code shows too: those functions are
    ported by hand with src/crt/arm_arith.h rather than linked from upstream (docs/upstream-linked.md). A shift needs a shift
    by a register in the reachable code; a narrowing needs a vcvt.s32.f32 or vcvt.u32.f32; a reciprocal is already read from
    the literal pool; a reordered sum needs more accumulators in a loop of the original (a register both written and read
    by one vadd, vsub, vmla or vmls between a backward branch and its target) than the source has sums."""
    import leaf_candidates
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    lits = {x for x in leaf_candidates.literal_words(md, code, addr, addr + size) if addr <= x < addr + size}
    ins = [i for i in reachable(md, code, addr, size, lits) if i is not None]
    out = []
    if counts.get("shift"):
        for i in ins:
            base = re.sub(r"(%s)$" % "|".join(COND), "", i.mnemonic) if len(i.mnemonic) > 3 else i.mnemonic
            if (re.match(r"^(lsl|lsr|asr|ror)s?$", base) and "#" not in i.op_str and i.op_str.count(",") == 2) or \
                    re.search(r", (lsl|lsr|asr|ror) (r\d+|ip|lr|sb|sl|fp)$", i.op_str):
                out.append("shift")
                break
    if counts.get("narrow") and any(i.mnemonic.startswith(("vcvt.s32.f32", "vcvt.u32.f32")) for i in ins):
        out.append("narrow")
    if counts.get("fdiv_recip"):
        out.append("fdiv_recip")
    if counts.get("fsum"):
        acc = set()
        for j in ins:
            if j.mnemonic.startswith("b") and not j.mnemonic.startswith(("bl", "bx", "bic")) and j.op_str.startswith("#"):
                t = int(j.op_str[1:], 16)
                if addr <= t < j.address:
                    for i in ins:
                        if t <= i.address < j.address and re.match(r"^v(add|sub|mla|mls)\w*\.f32$", i.mnemonic):
                            ops = [x.strip() for x in i.op_str.split(",")]
                            if len(ops) == 3 and (ops[0] in ops[1:] or i.mnemonic.startswith(("vmla", "vmls"))):
                                acc.add(ops[0])
        if len(acc) > counts["fsum"]:
            out.append("fsum")
    return out


def original_scan(code, inv):
    """What armcc emitted for each pattern, over every function of code.bin (literal pools left out): counts and an example
    address per form."""
    import leaf_candidates
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    n, ex = collections.Counter(), {}

    def hit(key, addr):
        n[key] += 1
        ex.setdefault(key, addr)

    for addr_hex, size in sorted(inv.items()):
        addr = int(addr_hex, 16)
        lits = {x for x in leaf_candidates.literal_words(md, code, addr, addr + size) if addr <= x < addr + size}
        ins = reachable(md, code, addr, size, lits)
        for k, i in enumerate(ins):
            if i is None:
                continue
            m, ops = i.mnemonic, i.op_str
            base = re.sub(r"(%s)$" % "|".join(COND), "", m) if len(m) > 3 else m
            if re.match(r"^(lsl|lsr|asr|ror)s?$", base) and ops.count(", r") + ops.count(", ip") + ops.count(", lr") >= 2 \
                    and "#" not in ops:
                hit("shift by register: " + base[:3], i.address)
            elif re.search(r", (lsl|lsr|asr|ror) (r\d+|ip|lr|sb|sl|fp)$", ops):
                hit("shift by register: operand " + re.search(r", (lsl|lsr|asr|ror) ", ops).group(1), i.address)
            if m.startswith("vcvt.s32.f32") or m.startswith("vcvt.u32.f32"):
                dst = ops.split(",")[0].strip()
                for q in ins[k + 1:k + 5]:      # the result moved to a core register, then narrowed or stored narrow
                    if q is None:
                        break
                    if q.mnemonic.startswith("vmov") and q.op_str.endswith(dst):
                        r = q.op_str.split(",")[0].strip()
                        for t in ins[ins.index(q) + 1:ins.index(q) + 4]:
                            if t is None:
                                break
                            if re.match(r"^(sxth|uxth|sxtb|uxtb|strh|strb)", t.mnemonic) and r in t.op_str.split(",")[0 if t.mnemonic[:3] == "str" else 1]:
                                hit("%s then %s" % (m.split()[0][:12], t.mnemonic[:4]), i.address)
                                break
                        break
            if m.startswith("vcmp"):
                for q in ins[k + 1:k + 4]:
                    if q is not None and q.mnemonic == "vmrs":
                        j = ins.index(q)
                        for t in ins[j + 1:j + 8]:
                            if t is None:
                                break
                            mm = re.match(r"^[a-z.0-9]*?(%s)$" % "|".join(COND), t.mnemonic)
                            if mm and t.mnemonic not in ("vmrs",) and not t.mnemonic.startswith(("vcmp", "teq", "cmp")):
                                hit("%s then %s" % (m.split(".")[0], mm.group(1)) + (" (with #0)" if "#0" in ops else ""), i.address)
                                break
                        break
    return n, ex


def ported_addresses():
    with open(os.path.join(REPO, "docs", "ported.tsv")) as f:
        return {line.split("\t", 1)[0] for line in f if re.match(r"[0-9A-F]{8}\t", line)}


def blocker_notes():
    """shared/blocker_notes.tsv: what a blocker upstream never matched waits for."""
    out = {}
    with open(os.path.join(REPO, "shared", "blocker_notes.tsv")) as f:
        for line in f:
            if re.match(r"[0-9A-F]{8}\t", line):
                a, note = line.rstrip("\n").split("\t")[:2]
                out[a] = note
    return out


def usable_globals():
    """The globals ported code may use (shared/game_globals.tsv, verdict ok, under #846), by symbol."""
    out = set()
    path = os.path.join(REPO, "shared", "game_globals.tsv")
    if os.path.exists(path):
        for line in open(path):
            f = line.rstrip("\n").split("\t")
            if re.match(r"[0-9A-F]{8}$", f[0]) and f[-1] == "ok":
                out.update(f[3].split(","))
    return out


def blocked_by(addr, cls, hand, layout, ported, inv, notes=None, usable=()):
    """What keeps a `hand` function from running in our program (the module's doc)."""
    if not hand or addr in ported:
        return "-"
    if cls != "free":
        return "native object model (ALBW-104)"
    import upstream_batch
    notes = notes or {}
    r = layout[addr]
    parts = sorted(g for g in r["globals"] if g not in usable)
    for c in r["callees"]:
        ca = upstream_batch.name_address(c, inv)
        m = re.search(r"func_([0-9A-Fa-f]{8})", c)
        if ca is None and m and m.group(1).upper() in inv:     # a mangled name runs on into hex: _Z13func_004905E0f
            ca = m.group(1).upper()
        if ca is None:
            parts.append(c)
        elif ca not in ported:
            parts.append(ca + (" (%s)" % notes[ca] if ca in notes else ""))
    return ",".join(parts) or "-"


def rewrite_blocked(tsv, layout_json):
    layout = json.load(open(layout_json))["functions"]
    ported, inv = ported_addresses(), {k.upper(): v for k, v in pointer_layout.inventory().items()}
    notes, usable = blocker_notes(), usable_globals()
    lines = open(tsv).read().splitlines()
    out, cols = [], None
    for line in lines:
        if line.startswith("#"):
            out.append(line)
            continue
        f = line.split("\t")
        if cols is None:
            cols = f if "blocked_by" in f else f + ["blocked_by"]
            out.append("\t".join(cols))
            continue
        r = dict(zip(cols, f))
        r["blocked_by"] = blocked_by(r["address"], r["class"], r["hand"] != "-", layout, ported, inv, notes, usable)
        out.append("\t".join(r[c] for c in cols))
    open(tsv, "w").write("\n".join(out) + "\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build", nargs="?")
    ap.add_argument("--jobs", type=int, default=10)
    ap.add_argument("--tsv")
    ap.add_argument("--md")
    ap.add_argument("--code-bin", default=os.environ.get("ALBW_CODE_BIN", os.path.join(REPO, "code.bin")))
    ap.add_argument("--original", action="store_true", help="only the original's side: what armcc emitted, over all of code.bin")
    ap.add_argument("--layout", help="tools/pointer_layout.py's JSON, for the blocked_by column")
    ap.add_argument("--blocked", metavar="PL_JSON", help="only refill the blocked_by column of --tsv from this JSON")
    a = ap.parse_args()
    if a.blocked:
        rewrite_blocked(a.tsv, a.blocked)
        return
    inv = pointer_layout.inventory()
    if a.original:
        n, ex = original_scan(open(a.code_bin, "rb").read(), {"%08X" % int(k, 16): v for k, v in inv.items()})
        for k, v in sorted(n.items()):
            print("%6d  %-36s e.g. %08X" % (v, k, ex[k]))
        return
    by_file = collections.defaultdict(list)
    for addr, f in json.load(open(upstream_root.up("functions.json"))).items():
        if f.get("path"):
            by_file[upstream_root.up(f["path"])].append(addr.upper())
    entries = pointer_layout.game_entries(a.build)
    scratch = tempfile.mkdtemp(prefix="arith_patterns_", dir=a.build)
    found, failed = {}, 0
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for n, (src, res) in enumerate(ex.map(lambda e: measure(e, scratch), entries), 1):
            if res is None:
                failed += 1
            else:
                for addr in by_file.get(os.path.normpath(src), []):
                    if addr in inv:
                        found[addr] = (os.path.relpath(src, upstream_root.UPSTREAM), res)
            if n % 2000 == 0:
                print("%d/%d" % (n, len(entries)), file=sys.stderr)
    os.rmdir(scratch)

    code = open(a.code_bin, "rb").read()
    classes = {}
    cpath = os.path.join(REPO, "shared", "pointer_classes.tsv")
    for line in open(cpath):
        if not line.startswith(("#", "address")):
            f = line.rstrip("\n").split("\t")
            classes[f[0]] = f[1]
    rows = {}
    for addr, (src, res) in found.items():
        if not res:
            continue
        counts = {k: len(v) for k, v in res.items()}
        if res.get("fcmp_const") or res.get("fdiv_const"):
            words, n = original_facts(code, int(addr, 16), inv[addr])
            if res.get("fcmp_const") and not n["vcmp"]:
                counts["fcmp_const_int"] = sum(1 for _, c in res["fcmp_const"] if f32_bits(c) in words)
            if res.get("fdiv_const"):
                counts["fdiv_recip"] = sum(1 for c in res["fdiv_const"] if f32_bits(1.0 / c) in words and not n["vdiv"])
        counts = {k: v for k, v in counts.items() if v}
        if counts:
            hand = hand_kinds(code, int(addr, 16), inv[addr], counts)
            rows[addr] = (src, counts, hand)

    per = collections.defaultdict(lambda: collections.Counter())
    funcs = collections.defaultdict(lambda: collections.Counter())
    for addr, (src, counts, _) in rows.items():
        for k, v in counts.items():
            per[k][classes.get(addr, "?")] += v
            funcs[k][classes.get(addr, "?")] += 1
    lines = ["Sources compiled: %d (%d did not compile); functions with at least one pattern: %d of %d." % (
        len(entries) - failed, failed, len(rows), len(found)), "",
        "| Pattern | Occurrences | Functions | free | casts | layout |", "|---|---:|---:|---:|---:|---:|"]
    for k in PATTERNS:
        lines.append("| %s | %d | %d | %d | %d | %d |" % (k, sum(per[k].values()), sum(funcs[k].values()),
                                                          funcs[k]["free"], funcs[k]["casts"], funcs[k]["layout"]))
    hands = collections.Counter(k for _, _, h in rows.values() for k in h)
    lines += ["", "Shown by the original's machine code too (the `hand` column, ported by hand): " +
              ", ".join("%s %d" % (k, hands[k]) for k in ("shift", "narrow", "fdiv_recip", "fsum")) +
              "; in the free class: %d functions." % sum(1 for a_, (_, _, h) in rows.items() if h and classes.get(a_) == "free")]
    text = "\n".join(lines)
    print(text)
    if a.md:
        open(a.md, "w").write(text + "\n")
    if a.tsv:
        with open(a.tsv, "w") as f:
            f.write("# upstream's functions whose arithmetic clang builds differently from armcc unless a helper or flag covers it "
                    "(tools/arith_patterns.py; docs/arm-arithmetic.md): occurrences per pattern\n")
            f.write("address\tclass\tsource\t" + "\t".join(PATTERNS) + "\thand\tblocked_by\n")
            layout = json.load(open(a.layout))["functions"] if a.layout else None
            ported, invu = ported_addresses(), {k.upper(): v for k, v in inv.items()}
            for addr in sorted(rows):
                src, counts, hand = rows[addr]
                blocked = blocked_by(addr, classes.get(addr, ""), bool(hand), layout, ported, invu, blocker_notes(), usable_globals()) \
                    if layout else "not checked"
                f.write("\t".join([addr, classes.get(addr, ""), src] + [str(counts.get(k, 0)) for k in PATTERNS] +
                                   [",".join(hand) or "-", blocked]) + "\n")


if __name__ == "__main__":
    main()
