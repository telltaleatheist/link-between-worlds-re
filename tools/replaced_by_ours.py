#!/usr/bin/env python3
"""Write shared/replaced_by_ours.tsv: upstream's functions that our own code took over (docs/upstream-linked.md, "Replaced by
ours").

    python3 tools/replaced_by_ours.py

Made from docs/ported.tsv, docs/port-inventory.tsv, shared/native_sources.txt and shared/hand_ported.tsv. tools/inventory.py
writes it too, so a story that regenerates the inventory has it. Apart from tools/port_progress.py because many tests import
that one, and a change there reruns them.
"""
import collections
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_progress  # noqa: E402
OUT = os.path.join(ROOT, "shared", "replaced_by_ours.tsv")

REPLACED_HEAD = """\
# upstream's functions that our own code took over: generated from docs/ported.tsv by tools/replaced_by_ours.py, which
# tools/inventory.py runs (docs/upstream-linked.md, "Replaced by ours"), never edited by hand; tools/merge_check.py checks it.
# left_out: yes, upstream's source is left out of albw_game (CMakeLists.txt reads this); no, its file has other functions
# that are still upstream's. The ones in shared/hand_ported.tsv are not repeated here.
address\tupstream_source\tleft_out\tours\tstory
"""


def replaced_by_ours(rows, ported, native_sources, hand_ported):
    """shared/replaced_by_ours.tsv's text: every full or replacement row whose code is ours while upstream has a source the
    native build compiles. rows: the inventory's; native_sources and hand_ported: those files' texts."""
    count = {l.split("\t")[0]: int(l.split("\t")[2]) for l in native_sources.splitlines() if l and l[0] != "#"}
    hand = {l.split("\t")[0] for l in hand_ported.splitlines() if re.match(r"[0-9A-F]{8}\t", l)}
    ours = []
    for r in rows:
        p, src = ported.get(r[0]), r[3]
        if src in count and p and p["status"] in ("full", "replacement") and not p["ported_where"].startswith(src):
            ours.append((r[0], src, p))
    gone = collections.Counter(src for _, src, _ in ours)
    return REPLACED_HEAD + "".join("%s\t%s\t%s\t%s\t%s\n" % (a, src, "yes" if gone[src] == count[src] else "no",
                                                             p["ported_where"].split(" ")[0], p["story"])
                                   for a, src, p in ours if a not in hand)


def write(rows, ported):
    """rows: the inventory's, as lists or tuples of its columns."""
    with open(os.path.join(ROOT, "shared", "native_sources.txt")) as f, open(os.path.join(ROOT, "shared", "hand_ported.tsv")) as g:
        text = replaced_by_ours(rows, ported, f.read(), g.read())
    with open(OUT, "w") as f:
        f.write(text)


if __name__ == "__main__":
    write(port_progress.read_rows(open(port_progress.INV).read())[1], port_progress.read_ported())
