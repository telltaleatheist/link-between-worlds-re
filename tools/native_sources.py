#!/usr/bin/env python3
"""List the upstream sources the native build compiles: shared/native_sources.txt.

    python3 tools/native_sources.py

One line per source file (a file can hold several functions): its path, its upstream status, how many functions it
matches. Taken: every function whose status is "honest", and the "hack" ones whose only reasons are source-shape tricks
(identical_arms, perm_t, dummy_local, volatile_dummy, __schedule_barrier: plain C++ or one armcc intrinsic).
Left out: "hack" entries that use inline assembler or weak linkage (reasons asm, weak), "no_source" and
"excluded_library". functions.json names the one variant of each function that matched, so only those files are listed.
"""
import collections
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402
TRIVIAL = {"identical_arms", "perm_t", "dummy_local", "volatile_dummy", "__schedule_barrier"}


def main():
    funcs = json.load(open(upstream_root.up("functions.json")))
    files = collections.OrderedDict()
    left = collections.Counter()
    for addr in sorted(funcs):
        v = funcs[addr]
        st = v["status"]
        if st == "hack" and not set(v["hack_reasons"]) <= TRIVIAL:
            left["hack (%s)" % "+".join(sorted(set(v["hack_reasons"]) - TRIVIAL))] += 1
            continue
        if st not in ("honest", "hack"):
            left[st] += 1
            continue
        e = files.setdefault(v["path"], [st, 0])
        e[1] += 1
        if st == "hack":
            e[0] = "hack"
    with open(os.path.join(ROOT, "shared", "native_sources.txt"), "w") as f:
        f.write("# Sources the native build compiles (tools/native_sources.py): path, upstream status, functions in it.\n")
        for p, (st, n) in files.items():
            f.write("%s\t%s\t%d\n" % (p, st, n))
    print("%d files, %d functions; left out: %s" % (len(files), sum(e[1] for e in files.values()), dict(left)))


if __name__ == "__main__":
    main()
