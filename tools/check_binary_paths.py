#!/usr/bin/env python3
"""Fails when a built program carries a path from the build machine.

    tools/check_binary_paths.py [--also PATH ...] BINARY ...

Looks, as `strings` would, for the repo's own folder (the source tree), each --also folder (the build folder) and the user's home folder in every
BINARY. Prints each hit and exits 1 if there is any. A released program must not hold the builder's local paths (privacy, and it would not find
its data on another machine)."""
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def forbidden(also):
    out = {str(ROOT), str(ROOT.resolve())}
    for a in also:
        out.add(str(a))
        out.add(str(Path(a).resolve()))
    out.add(os.path.expanduser('~'))
    return sorted(p for p in out if len(p) > 4 and p not in ('/', '/Users', '/home'))


def scan(binary, also=()):
    """The forbidden paths found in the file, each with the first offset."""
    data = Path(binary).read_bytes()
    hits = []
    for p in forbidden(also):
        at = data.find(p.encode())
        if at >= 0:
            hits.append((p, at))
    return hits


def main(argv):
    also, bins = [], []
    it = iter(argv)
    for a in it:
        if a == '--also':
            also.append(next(it))
        else:
            bins.append(a)
    bad = 0
    for b in bins:
        for p, at in scan(b, also):
            print('%s: holds the path %s (offset %d)' % (b, p, at))
            bad += 1
    if not bins:
        print('no binary given')
        return 2
    print('checked %d binaries, %d paths found' % (len(bins), bad))
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
