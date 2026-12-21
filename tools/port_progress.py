#!/usr/bin/env python3
"""KB of the original code ported, from docs/ported.tsv and docs/port-inventory.tsv.

docs/ported.tsv is the record (one row per function: address, status, ported_where, reaching_tests, story, note). Status is
`full` (every branch reproduced and checked against the original), `partial` (listed with what is missing; not counted) or
`replacement` (our platform code does the same job differently: counted apart as replaced, never as ported, and not as
work left, since the platform code SDL and our GPU layer replace is not ported). `--fill` writes ported_where and
reaching_tests of the full and replacement rows into docs/port-inventory.tsv; tools/inventory.py does the same whenever it
regenerates the table. With no option it prints KB ported, replaced and left per subsystem; `--stories` prints functions
and KB per story (full rows only).
"""
import argparse
import collections
import os
import re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INV = os.path.join(ROOT, "docs", "port-inventory.tsv")
PORTED = os.path.join(ROOT, "docs", "ported.tsv")


def read_ported(path=PORTED):
    """address -> dict of the ported.tsv columns."""
    return parse_ported(open(path).read()) if os.path.exists(path) else {}


def parse_ported(text):
    """ported.tsv's text -> address -> dict of its columns."""
    out = {}
    lines = text.splitlines()
    cols = lines[0].split("\t")
    for l in lines[1:]:
        if l.strip():
            r = dict(zip(cols, l.split("\t") + [""] * len(cols)))
            out[r["address"]] = r
    return out


def read_rows(text):
    """docs/port-inventory.tsv's text -> (its header, its rows as lists of columns)."""
    lines = text.splitlines()
    return lines[0].split("\t"), [l.split("\t") for l in lines[1:] if l.strip()]


def totals(sizes, ported, status="full"):
    """(functions, bytes) of the rows with `status` (full: reproduced in full; replacement: replaced): sizes maps an
    address to its size in bytes. Such a row at an address the inventory does not have raises KeyError."""
    rows = [a for a, p in ported.items() if p["status"] == status]
    return len(rows), sum(sizes[a] for a in rows)


# docs/inventory.md's headline (tools/inventory.py writes it; tools/merge_check.py reads it back): what is ported in full
# and its share of the code, what our platform code replaces, and what is left (neither)
HEADLINE = "**%d functions, %.2f KB of %.0f KB (%.2f%%); %d functions, %.2f KB replaced; %.1f KB left**"
HEADLINE_RE = re.compile(r"\*\*(\d+) functions, ([\d.]+) KB of (\d+) KB \(([\d.]+)%\); (\d+) functions, ([\d.]+) KB "
                         r"replaced; ([\d.]+) KB left\*\*")
HEADLINE_PARTS = ("functions", "KB ported", "KB of code", "percent", "functions replaced", "KB replaced", "KB left")


def headline(sizes, ported):
    """The headline as docs/inventory.md should have it for these sizes and ported.tsv rows."""
    n, b = totals(sizes, ported)
    rn, rb = totals(sizes, ported, "replacement")
    allb = sum(sizes.values())
    return HEADLINE % (n, b / 1024.0, allb / 1024.0, 100.0 * b / allb, rn, rb / 1024.0, (allb - b - rb) / 1024.0)


def fill_columns(rows, ported):
    """rows: lists of the inventory's columns; sets ported_where (index 6) and reaching_tests (7) of the full and
    replacement rows."""
    for r in rows:
        p = ported.get(r[0])
        r[6], r[7] = (p["ported_where"], p["reaching_tests"]) if p and p["status"] in ("full", "replacement") else ("", "")
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fill", action="store_true", help="write the two columns into docs/port-inventory.tsv")
    ap.add_argument("--stories", action="store_true", help="functions and KB per story")
    a = ap.parse_args()
    head, rows = read_rows(open(INV).read())
    ported = read_ported()
    missing = [x for x in ported if x not in {r[0] for r in rows}]
    if missing:
        raise SystemExit("not a function start in the inventory: " + " ".join(missing))
    if a.fill:
        rows = fill_columns([r + [""] * (len(head) - len(r)) for r in rows], ported)
        open(INV, "w").write("\n".join(["\t".join(head)] + ["\t".join(r) for r in rows]) + "\n")
    size = {r[0]: int(r[1]) for r in rows}
    sub = {r[0]: r[4] for r in rows}
    if a.stories:
        per = collections.defaultdict(lambda: [0, 0])
        for ad, p in ported.items():
            if p["status"] == "full":
                per[p["story"]][0] += 1
                per[p["story"]][1] += size[ad]
        print("story\tfunctions\tbytes\tKB")
        for s in sorted(per):
            print("%s\t%d\t%d\t%.2f" % (s, per[s][0], per[s][1], per[s][1] / 1024))
        print("total\t%d\t%d\t%.2f" % (sum(v[0] for v in per.values()), sum(v[1] for v in per.values()), sum(v[1] for v in per.values()) / 1024))
        return
    tot = collections.defaultdict(lambda: [0, 0, 0])   # bytes, ported, replaced
    for r in rows:
        tot[r[4]][0] += int(r[1])
    for ad, p in ported.items():
        if p["status"] in ("full", "replacement"):
            tot[sub[ad]][1 if p["status"] == "full" else 2] += size[ad]
    print("%-14s %9s %9s %9s %9s %7s" % ("subsystem", "KB", "ported", "replaced", "left", "share"))
    sk = sp = sr = 0
    for k, (b, pb, rb) in sorted(tot.items(), key=lambda x: -x[1][0]):
        print("%-14s %9.1f %9.2f %9.2f %9.1f %6.2f%%" % (k, b / 1024, pb / 1024, rb / 1024, (b - pb - rb) / 1024,
                                                     100.0 * pb / b if b else 0))
        sk += b
        sp += pb
        sr += rb
    print("%-14s %9.1f %9.2f %9.2f %9.1f %6.2f%%" % ("total", sk / 1024, sp / 1024, sr / 1024, (sk - sp - sr) / 1024,
                                                 100.0 * sp / sk))
    print("full %d, partial %d, replacement %d functions" % tuple(sum(1 for p in ported.values() if p["status"] == s) for s in ("full", "partial", "replacement")))


if __name__ == "__main__":
    main()
