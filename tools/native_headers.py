#!/usr/bin/env python3
"""Find the header each source with a missing #include needs, by compiling, and write shared/native_includes.tsv.

    python3 tools/native_headers.py FAILED_LIST [--jobs N] [--report docs/native-headers.md]

FAILED_LIST holds one source path per line (the files whose compile stopped on "file not found"; native_report.py's
native-report.json has them). For each file the script reads the name of the missing header, finds every file in the
repository that name could mean (same trailing path), and compiles the source once per choice, repeating when the next
include is missing too. A choice is kept only when the source then compiles; when several choices compile, their object
files are compared, and the choice is taken only if every one gives the same object (the file does not use anything
that differs between the copies). Otherwise the file is left unresolved, with the reason. Nothing is guessed.

The output has one line per resolved source: its path, then the directories to search for quoted includes (the
native build passes each as -iquote). The upstream tree is not changed.
"""
import argparse
import concurrent.futures
import hashlib
import itertools
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402
FLAGS = ["-std=gnu++14", "-fms-extensions", "-include", os.path.join(ROOT, "src/crt/armcc_compat.h"),
         "-I", os.path.join(ROOT, "src/crt"), "-I", upstream_root.up("shared/include"),
         "-fwrapv", "-ffp-contract=off", "-fno-fast-math", "-fno-exceptions", "-Wno-everything", "-ferror-limit=20",
         "-O3", "-DNDEBUG"]
CC = os.path.join(ROOT, "tools/native_cc.py")
NOT_FOUND = re.compile(r"fatal error: '([^']*)' file not found")


def index_files():
    """{file name: [paths relative to upstream's tree]} for every header-like file under its src/ and shared/."""
    by = {}
    for top in ("src", "shared"):
        for d, _, names in os.walk(upstream_root.up(top)):
            for n in names:
                if n.endswith((".h", ".hpp")):
                    by.setdefault(n, []).append(os.path.relpath(os.path.join(d, n), upstream_root.UPSTREAM))
    return by


def targets(name, by):
    """The files `name` could mean: those whose path ends with the name without its leading ../ parts."""
    rest = name
    while rest.startswith("../"):
        rest = rest[3:]
    rest = os.path.normpath(rest)
    return sorted(p for p in by.get(os.path.basename(rest), []) if p == rest or p.endswith("/" + rest))


def search_dir(name, target):
    """A directory D such that a quoted include `name` searched from D reaches `target`."""
    ups = 0
    rest = name
    while rest.startswith("../"):
        rest, ups = rest[3:], ups + 1
    base = target[: -len(os.path.normpath(rest))].rstrip("/") if target != os.path.normpath(rest) else ""
    def down(d, n):
        if n == 0:
            return d
        for x in sorted(os.listdir(d)):
            if os.path.isdir(os.path.join(d, x)) and not x.startswith("."):
                r = down(os.path.join(d, x), n - 1)
                if r:
                    return r
        return None

    d = down(upstream_root.up(base), ups)  # ups levels down, through any folder there is
    return os.path.relpath(d, upstream_root.UPSTREAM) if d else None


def compile_one(src, dirs, out):
    cmd = [sys.executable, CC, "clang++"] + FLAGS
    for d in dirs:
        cmd += ["-iquote", upstream_root.up(d)]
    r = subprocess.run(cmd + ["-o", out, "-c", upstream_root.up(src)], capture_output=True, text=True, errors="replace")
    return r.returncode, r.stderr


def resolve(src, by, tmp):
    """-> (status, [dirs] or None, detail). status: unique, same, differ, none, nosuch."""
    ok = []  # (dirs, object hash)
    last = ""
    n = [0]

    def walk(dirs, depth):
        nonlocal last
        n[0] += 1
        out = os.path.join(tmp, "%s-%d.o" % (hashlib.md5(src.encode()).hexdigest()[:8], n[0]))
        rc, err = compile_one(src, dirs, out)
        if rc == 0:
            ok.append((list(dirs), hashlib.md5(open(out, "rb").read()).hexdigest()))
            os.unlink(out)
            return
        m = NOT_FOUND.search(err)
        if not m or depth >= 4:
            last = (err.strip().splitlines() or ["compile failed"])[0][-200:]
            return
        cands = targets(m.group(1), by)
        if not cands:
            last = "no file in the repository matches '%s'" % m.group(1)
            return
        for t in cands:
            d = search_dir(m.group(1), t)
            if d:
                walk(dirs + [d], depth + 1)

    walk([], 0)
    if not ok:
        return "none", None, last
    hashes = {h for _, h in ok}
    if len(ok) == 1:
        return "unique", ok[0][0], ""
    if len(hashes) == 1:
        return "same", sorted(ok)[0][0], "%d" % len(ok)
    return "differ", None, "%d choices compile and give %d different objects" % (len(ok), len(hashes))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("failed_list")
    ap.add_argument("--jobs", type=int, default=(os.cpu_count() or 2) // 2)
    ap.add_argument("--out", default=os.path.join(ROOT, "shared", "native_includes.tsv"))
    a = ap.parse_args()
    srcs = [l.strip() for l in open(a.failed_list) if l.strip()]
    by = index_files()
    results = {}
    with tempfile.TemporaryDirectory() as tmp, concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        futs = {ex.submit(resolve, s, by, tmp): s for s in srcs}
        for f in concurrent.futures.as_completed(futs):
            results[futs[f]] = f.result()
    with open(a.out, "w") as f:
        f.write("# Include folders the native build adds for a source whose #include names a header that is not beside it\n"
                "# (tools/native_headers.py): source path, then folders (repository-relative) searched for quoted includes.\n")
        for s in sorted(results):
            st, dirs, _ = results[s]
            if dirs:
                f.write("%s\t%s\n" % (s, "\t".join(dirs)))
    import collections
    print(dict(collections.Counter(r[0] for r in results.values())))
    same = collections.Counter(int(r[2]) for r in results.values() if r[0] == "same")
    print("files where several choices compile to the same object, by how many:", dict(sorted(same.items())))
    for s in sorted(results):
        st, dirs, d = results[s]
        if st in ("none", "differ"):
            print(st, s, d)


if __name__ == "__main__":
    main()
