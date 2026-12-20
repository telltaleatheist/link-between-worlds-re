#!/usr/bin/env python3
"""Try every function of shared/upstream_linked.tsv as its test will (tests/upstream/upstream_run.py), and write the ones
that cannot be in the batch to shared/upstream_excluded.tsv with the reason and the inputs that show it.

    ALBW_CODE_BIN=... <python with unicorn and capstone> tools/upstream_trial.py [--only ADDR,...]

Then tools/upstream_batch.py --exclude shared/upstream_excluded.tsv makes the batch without them (and without their callers).
This chooses what goes in; it records no pass. The passes are the ledger's (tests/differential/test_upstream_linked.py).
Reasons (docs/upstream-linked.md):

- does not build: its source (or a callee's) fails in the native build (a pointer cast to a 32-bit integer that the measure's
  -O1 drops as dead code still fails the build's -Werror);
- wraps: ours stopped on a memory fault where the original ran; an index wrapped a 32-bit address in the original, so the
  function depends on the pointer size after all (inventory class "free*: wraps");
- differs: ours gave another result or left other bytes than the original (reported, never fixed in upstream's source);
- differs on NaN only: every differing case had a NaN among its inputs (armcc's fast mode answers a float compare on a NaN
  its own way); out of the batch until the owner's decision #693;
- no case: no drawn case ran on the original without touching memory outside its own buffers (an integer used as an address);
- not covered: the drawn cases did not reach every instruction and both ways of every condition of the original.
"""
import argparse
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, "tests", "differential"), os.path.join(ROOT, "tests", "upstream")]

import upstream_run as up  # noqa: E402
from check import Checks  # noqa: E402

OUT = os.path.join(ROOT, "shared", "upstream_excluded.tsv")


def reason(c, miss, out):
    for line in c.lines:
        if "memory fault" in line:
            return "wraps", line
    for line in c.lines:
        if "no case ran" in line:
            return "no case", line
    if c.failed and out.nan_only():
        return "differs on NaN only", "%d cases, each with a NaN among its inputs: %s" % (out.diff_nan, " | ".join(c.lines[:1]))
    if c.failed:
        return "differs", " | ".join(c.lines[:2])
    if miss:
        return "not covered", "; ".join(miss[:4])
    return None, ""


def ported(story):
    """Add a docs/ported.tsv row for every function of the batch that has none: full, its upstream source, its ledger test,
    the story that brought it in; and correct the test group of the rows that have one."""
    path = os.path.join(ROOT, "docs", "ported.tsv")
    lines = open(path).read().splitlines()
    have = {l.split("\t")[0] for l in lines[1:]}
    rows = up.rows()
    group = {addr: name for name, addrs in up.groups(rows).items() for addr in addrs}
    moved = 0
    for k, line in enumerate(lines):        # groups are cut in address order: a new function moves the ones after it
        f = line.split("\t")
        if f[0] in group and f[3].startswith("upstream_") and f[3] != group[f[0]]:
            f[3] = group[f[0]]
            lines[k] = "\t".join(f)
            moved += 1
    added = 0
    for name, addrs in up.groups(rows).items():
        for addr in addrs:
            if addr in have:
                continue
            lines.append("\t".join([addr, "full", "%s (upstream source, built natively)" % rows[addr]["source"], name, story,
                                    "upstream's matched source linked as it is; against the original in Unicorn on drawn "
                                    "inputs reaching every instruction and both ways of every condition"]))
            added += 1
    open(path, "w").write("\n".join(lines) + "\n")
    print("ported.tsv: %d rows added, %d rows' test group corrected" % (added, moved))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only")
    ap.add_argument("--ported", action="store_true", help="add the batch's rows to docs/ported.tsv and stop")
    ap.add_argument("--story", default="ALBW-88", help="with --ported: the story the new rows came in with")
    a = ap.parse_args()
    if a.ported:
        return ported(a.story)
    rows = up.rows()
    addrs = a.only.split(",") if a.only else sorted(rows)
    failed = {}
    up.build(addrs, failed)
    found = {}
    for addr in addrs:      # a source that does not build natively, and every caller of it
        bad = [src for src in up.sources_of([addr], rows) if src in failed]
        if bad:
            found[addr] = "%s\tdoes not build\t%s: %s\n" % (addr, bad[0], failed[bad[0]])
    addrs_ok = [x for x in addrs if x not in found]
    lib, cli, canon = up.build(addrs_ok)
    old = {}
    if os.path.exists(OUT) and a.only:
        for line in open(OUT):
            if not line.startswith(("#", "address")):
                old[line.split("\t")[0]] = line
    for k, addr in enumerate(addrs_ok):
        c = Checks()
        out = up.Outcome()
        n, miss = up.test_function(c, addr, rows[addr], cli, lib, canon[addr], outcome=out,
                                   globals_=up.globals_with_spans([addr], rows))
        why, detail = reason(c, miss, out)
        if why:
            found[addr] = "%s\t%s\t%s\n" % (addr, why, detail.replace("\t", " ")[:600])
        if k % 200 == 199:
            print("%d/%d, %d out" % (k + 1, len(addrs), len(found)), file=sys.stderr)
    for addr in addrs:
        old.pop(addr, None)
    old.update(found)
    with open(OUT, "w") as f:
        f.write("# upstream's linked candidates left out of the batch after a trial in Unicorn (tools/upstream_trial.py; "
                "docs/upstream-linked.md)\naddress\treason\tdetail\n")
        for addr in sorted(old):
            f.write(old[addr])
    counts = {}
    for line in old.values():
        counts[line.split("\t")[1]] = counts.get(line.split("\t")[1], 0) + 1
    print("tried %d; left out %d: %s" % (len(addrs), len(found), counts))


if __name__ == "__main__":
    main()
