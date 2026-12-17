#!/usr/bin/env python3
"""Pick upstream's matched functions that run in our program unchanged (their meaning does not depend on the size of a pointer), and write the list.

    python3 tools/upstream_batch.py POINTER_LAYOUT.json [--out shared/upstream_linked.tsv] [--md OUT.md]

POINTER_LAYOUT.json is tools/pointer_layout.py's output. A function is a candidate (docs/upstream-linked.md) when:

- its source is in the free class (the same memory accesses on 32- and 64-bit, no pointer word in memory, no cast
  between pointers and integers), so it means the same under every option of docs/64bit.md;
- every game global its source uses qualifies under #846 (held by name, holding no pointer, its address never stored), and
  so does its machine code: tools/game_globals.py decides both (--globals, its JSON; without it, a function that uses any
  global is left out), and every start-up initializer that writes the global (shared/game_globals.tsv) is ported in our
  tree (shared/hand_ported.tsv): until then the global's starting value would not be the original's. Its source has no inline assembly, makes no call through a pointer and declares no virtual function
  (objects of such a class hold a vtable pointer, whose stores the measure's -O1 IR can lose);
- its source exports exactly one function, and that function is this address's (the source is functions.json's matched
  variant for the address; a source several identical functions share serves each of them);
- the function's arguments are integers of 32 bits or fewer, pointers and floats, at most four of the first two kinds and
  eight floats, and it returns nothing, such an integer, a 64-bit integer or a float (what tests/upstream/upstream_cli.cpp
  can call on a 64-bit host and what reaches the original in r0-r3 and s0-s7);
- every function it calls is itself a candidate, by the address in the callee's name, and the source declares it with the
  callee's own signature (upstream declares callees loosely; a caller that passes a u32 where the callee takes a pointer is
  not free, though each source on its own is, and gets the note "free*: an integer passed as a pointer"); repeated until
  nothing changes.

- shared/arith_patterns.tsv (tools/arith_patterns.py, its `hand` column) shows none of the arithmetic that clang builds
  differently from armcc and no flag covers, in the source and in the original's machine code both: a shift by a register,
  a float converted to a narrow integer, a division armcc made a reciprocal multiply, a float sum armcc reordered. Those
  are ported by hand with src/crt/arm_arith.h (docs/arm-arithmetic.md).
- it is not listed in shared/hand_ported.tsv: a function ported by hand (the `hand` rows above, the host-dependent ones of docs/arm-arithmetic.md's
  "x86-64") runs from our tree, never from upstream's source.

The list is data for the build of the tests (tests/upstream/upstream_run.py): address, size, subsystem, source, the symbol
the source defines, its signature, the addresses of its callees, and the globals it uses (`address=symbol`, the symbol its
source names; shared/game_globals.tsv has each one's span and initializers).
"""
import argparse
import collections
import json
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402
INT_TYPES = {"i1", "i8", "i16", "i32"}


def inventory():
    out = {}
    with open(os.path.join(ROOT, "docs", "port-inventory.tsv")) as f:
        cols = next(f).rstrip("\n").split("\t")
        for line in f:
            r = dict(zip(cols, line.rstrip("\n").split("\t")))
            out[r["address"]] = r
    return out


def name_address(name, inv, hint=None):
    """The function address a symbol names: eight hex digits in it, or six after `f_` (upstream's `f_100E50`)."""
    found = [m.upper() for m in re.findall(r"(?<![0-9A-Fa-f])([0-9A-Fa-f]{8})(?![0-9A-Fa-f])", name) if m.upper() in inv]
    if not found:
        found = [("00" + m).upper() for m in re.findall(r"f_([0-9A-Fa-f]{6})(?![0-9A-Fa-f])", name) if ("00" + m).upper() in inv]
    if hint and hint in found:
        return hint
    return found[0] if len(set(found)) == 1 else None


def callable_signature(d):
    """Why the harness cannot call it, or None."""
    ints = floats = 0
    for p in d["params"]:
        if set(p.split()[1:]) & {"sret", "byval", "inalloca", "inreg"}:
            return "a struct passed or returned through memory (%s)" % p   # the hosts and the 3DS pass those differently
        t = p.split()[0]
        if t in INT_TYPES or t == "ptr":
            ints += 1
        elif t == "float":
            floats += 1
        else:
            return "argument of type %s" % t
    if ints > 4 or floats > 8:
        return "more arguments than r0-r3 and s0-s7"
    r = d["ret"].split()[0]
    if r not in INT_TYPES | {"void", "i64", "float"}:
        return "returns %s" % r
    return None


def int_for_pointer(declared, d):
    """Whether a declared signature has an integer where the definition has a pointer, or the reverse."""
    def kinds(sig):
        return [t.split()[0] for t in [sig["ret"]] + sig["params"]]
    for x, y in zip(kinds(declared), kinds(d)):
        if (x == "ptr") != (y == "ptr") and "void" not in (x, y) and "float" not in (x, y):
            return True
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("json")
    ap.add_argument("--out", default=os.path.join(ROOT, "shared", "upstream_linked.tsv"))
    ap.add_argument("--md")
    ap.add_argument("--globals", help="tools/game_globals.py's JSON: which functions' globals qualify under #846")
    ap.add_argument("--exclude", help="shared/upstream_excluded.tsv: functions a trial in Unicorn left out (tools/upstream_trial.py)")
    ap.add_argument("--notes", default=os.path.join(ROOT, "shared", "pointer_class_notes.tsv"),
                    help="where to write the class notes for free functions that depend on the pointer size after all")
    a = ap.parse_args()
    ap2 = os.path.join(ROOT, "shared", "arith_patterns.tsv")
    hand = {}           # arithmetic that clang builds differently and no flag covers: hand-ported with the helpers instead
    if os.path.exists(ap2):
        cols = None
        for line in open(ap2):
            if line.startswith("#"):
                continue
            f = line.rstrip("\n").split("\t")
            if cols is None:
                cols = f
                continue
            r = dict(zip(cols, f))
            if r["hand"] != "-":
                hand[r["address"]] = r["hand"].split(",")
    excluded = {}
    if a.exclude:
        for line in open(a.exclude):
            if not line.startswith(("#", "address")):
                f = line.rstrip("\n").split("\t")
                excluded[f[0]] = f[1]
    inv = inventory()
    gverdict = json.load(open(a.globals))["functions"] if a.globals else {}
    ginits = {}             # each global's start-up initializers, and the ones ported in our tree
    for line in open(os.path.join(ROOT, "shared", "game_globals.tsv")) if a.globals else ():
        f = line.rstrip("\n").split("\t")
        if re.match(r"[0-9A-F]{8}$", f[0]):
            ginits[f[0]] = [] if f[4] == "-" else f[4].split(",")
    hand_ported = {line.split("\t")[0] for line in open(os.path.join(ROOT, "shared", "hand_ported.tsv")) if re.match(r"[0-9A-F]{8}\t", line)}
    funcs = json.load(open(a.json))["functions"]
    by_source = collections.defaultdict(list)
    for addr, r in funcs.items():
        by_source[r["file"]].append(addr)

    why = {}
    pick = {}
    for addr, r in sorted(funcs.items()):
        if r["class"] != "free":
            why[addr] = "class " + r["class"]
            continue
        used = []
        if r["globals"]:
            v = gverdict.get(addr)
            if not v or v["verdict"] != "ok":
                why[addr] = "uses a global" + (": " + v["verdict"] if v else "")
                continue
            used = [g.split("=")[::-1] for g in v["globals"]]
            waiting = [(ga, i) for ga, _ in used for i in ginits.get(ga, []) if i not in hand_ported]
            if waiting:
                why[addr] = "uses a global whose initializer is not ported (%s, by %s)" % waiting[0]
                continue
        if r["asm"]:
            why[addr] = "inline assembly"
            continue
        if r["indirect"]:
            why[addr] = "calls through a pointer"
            continue
        if re.search(r"\bvirtual\b", open(upstream_root.up(r["file"]), errors="replace").read()):
            # its objects hold a vtable pointer: the measure's -O1 IR can lose the stores (004942CC writes one at -O2)
            why[addr] = "a class with virtual functions"
            continue
        exported = {n: d for n, d in r["defs"].items() if not d["linkage"]}
        if len(exported) != 1:
            why[addr] = "the source exports %d functions" % len(exported)
            continue
        (sym, d), = exported.items()
        shared = len(by_source[r["file"]]) > 1
        if not shared and name_address(sym, inv, addr) not in (addr, None):
            why[addr] = "the exported function names another address"
            continue
        if addr in hand:
            why[addr] = "arithmetic to port by hand with src/crt/arm_arith.h (%s)" % ", ".join(hand[addr])
            continue
        if addr in hand_ported:
            why[addr] = "ported by hand (shared/hand_ported.tsv)"
            continue
        bad = callable_signature(d)
        if bad:
            why[addr] = bad
            continue
        callees = []
        for c in r["callees"]:
            ca = name_address(c, inv)
            if ca is None:
                why[addr] = "calls %s, which names no function address" % c
                break
            callees.append((c, ca, r.get("callee_types", {}).get(c)))
        else:
            pick[addr] = {"source": r["file"], "symbol": sym, "ret": d["ret"], "params": d["params"], "callees": callees,
                          "globals": used}

    def closure():              # callers of a function that is not a candidate wait
        changed = True
        while changed:
            changed = False
            for addr in list(pick):
                for c, ca, declared in pick[addr]["callees"]:
                    if ca not in pick:
                        why[addr] = "calls %s, which is not a candidate" % ca
                    elif declared is None or (declared["ret"], declared["params"]) != (pick[ca]["ret"], pick[ca]["params"]):
                        # upstream declares callees loosely (only the registers had to match); on a 64-bit host an
                        # integer where the callee has a pointer, or the reverse, is a pointer cut to 32 bits
                        why[addr] = "declares a callee with another signature than the callee's own"
                        if declared and int_for_pointer(declared, pick[ca]):
                            why[addr] = "passes an integer where its callee has a pointer (or the reverse)"
                    else:
                        continue
                    del pick[addr]
                    changed = True
                    break

    closure()
    for addr in [x for x in pick if x in excluded]:     # the trial's, after the reasons the sources give (they say more)
        why[addr] = "left out by the trial: " + excluded[addr]
        del pick[addr]
    closure()

    with open(a.out, "w") as f:
        f.write("# upstream's matched functions that run in our program unchanged (tools/upstream_batch.py; "
                "docs/upstream-linked.md)\n")
        f.write("address\tsize\tsubsystem\tsource\tsymbol\tret\tparams\tcallees\tglobals\n")
        for addr in sorted(pick):
            p = pick[addr]
            f.write("\t".join([addr, inv[addr]["size"], inv[addr]["subsystem"], p["source"], p["symbol"], p["ret"],
                               ",".join(p["params"]) or "-",
                               ",".join("%s=%s" % (ca, c) for c, ca, _ in p["callees"]) or "-",
                               ",".join("%s=%s" % (ga, g) for ga, g in p["globals"]) or "-"]) + "\n")

    notes = {x: "free*: wraps" for x, w in why.items() if w == "left out by the trial: wraps"}
    notes.update({x: "free*: an integer passed as a pointer" for x, w in why.items() if w.startswith("passes an integer")})
    with open(a.notes, "w") as f:
        f.write("# free-class functions that depend on the pointer size after all (tools/upstream_batch.py; docs/upstream-linked.md):"
                " read into the inventory's pointer_class column by tools/inventory.py\naddress\tnote\n")
        for x in sorted(notes):
            f.write("%s\t%s\n" % (x, notes[x]))

    sub = collections.defaultdict(lambda: [0, 0, 0])
    srcs = collections.defaultdict(set)
    for addr in pick:
        s = inv[addr]["subsystem"]
        sub[s][0] += 1
        sub[s][1] += int(inv[addr]["size"])
        srcs[s].add(pick[addr]["source"])
    lines = ["Free-class functions: %d; candidates: %d (%.1f KB) from %d sources; %d of them use globals." % (
        sum(1 for r in funcs.values() if r["class"] == "free"), len(pick),
        sum(int(inv[x]["size"]) for x in pick) / 1024, len({p["source"] for p in pick.values()}),
        sum(1 for p in pick.values() if p["globals"])), "",
        "| Subsystem | Functions | Sources | KB |", "|---|---:|---:|---:|"]
    for s, (n, b, _) in sorted(sub.items(), key=lambda x: -x[1][1]):
        lines.append("| %s | %d | %d | %.2f |" % (s, n, len(srcs[s]), b / 1024))
    reasons = collections.Counter(re.sub(r"[0-9A-F]{8}|_\w+|\w+\(\)", "X", w) if w.startswith("calls") else
                                  "uses a global" if w.startswith("uses a global") else w for w in why.values() if not w.startswith("class"))
    lines += ["", "Free-class functions left out, by the first reason:", ""]
    lines += ["- %s: %d" % (k, v) for k, v in reasons.most_common()]
    text = "\n".join(lines)
    print(text)
    if a.md:
        open(a.md, "w").write(text + "\n")


if __name__ == "__main__":
    main()
