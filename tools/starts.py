"""The function starts every inventory tool uses: upstream's funcs.json with ours added (shared/our_starts.txt), each with
its kind, and which functions run on into the next (shared/falls_into.tsv). docs/function-starts.md has the evidence.

Kinds: "" an ARM function (the default), "thumb" a Thumb function, "veneer" an ARM-to-Thumb veneer the linker made
(`add ip, pc, #n; bx ip`), "padding" a start upstream lists that is not code (a filler word before an aligned function),
"inside" a start upstream lists that is part of the function before it (a block only its own branches reach): load()
leaves it out, so that function runs on over it.
"""
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
KINDS = ("arm", "thumb", "veneer", "padding", "inside")


def our_starts(path=None):
    """address -> kind ("" for ARM) from shared/our_starts.txt: the address in hex, then a kind word if any, then the
    evidence."""
    out = {}
    path = path or os.path.join(ROOT, "shared", "our_starts.txt")
    if os.path.exists(path):
        for line in open(path):
            f = line.split("#")[0].split()
            if f:
                kind = f[1] if len(f) > 1 and f[1] in KINDS else "arm"
                out[int(f[0], 16)] = "" if kind == "arm" else kind
    return out


def load(ours=None):
    """address -> kind for every start, sorted by address, without the "inside" ones."""
    kinds = {a: "" for a in json.load(open(upstream_root.up("funcs.json")))["starts"]}
    kinds.update(our_starts(ours))
    return dict(sorted((a, k) for a, k in kinds.items() if k != "inside"))


def falls_into(path=None):
    """address -> the next function's address, for every function that runs on into it (shared/falls_into.tsv)."""
    out = {}
    path = path or os.path.join(ROOT, "shared", "falls_into.tsv")
    if os.path.exists(path):
        for line in open(path):
            f = line.split("#")[0].split()
            if len(f) >= 2 and f[0] != "from":
                out[int(f[0], 16)] = int(f[1], 16)
    return out
