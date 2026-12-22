#!/usr/bin/env python3
"""Build the native library with every source on its own and sort the failures by cause.

    python3 tools/native_report.py BUILD_DIR [--jobs N] [--log FILE] [--out docs/build-native.md] [--histogram]

BUILD_DIR is a CMake/Ninja build of this repo (cmake -S . -B BUILD_DIR -G Ninja). The script runs `ninja -k 0` there
(or reads --log, an earlier run's output), takes each failed file's first error, puts it under the first matching cause
in CAUSES, then lists undefined symbols of what did compile. It writes the counts and three examples per cause (file and
first error line) into docs/build-native.md between the generated markers. --histogram prints the first errors with
numbers and paths removed, most common first, to write new rules from.
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402

# (cause, regex on the first error message, what a sweep would do). The first match wins.
CAUSES = [
    ("hex literal ending in e, then a minus (0x8e-0xf)", r"invalid suffix '-0x",
     "put spaces round the minus in the one shared header (range.h)"),
    ("operator new declared with a 32-bit size", r"'operator (new|delete)(\[\])?' takes type|no matching 'operator new'",
     "declare the allocation operators with size_t and include <new>"),
    ("missing header", r"'[^']*' file not found",
     "the headers are not in upstream's tree; find where they came from"),
    ("armcc intrinsic or function-like keyword", r"(undeclared (identifier|function)) '__\w+'|"
     r"unknown type name '__\w+'|'__declspec' attributes",
     "a compat header defining each intrinsic (__schedule_barrier, __sqrtf, __current_pc, ...) and keyword"),
    ("inline assembler", r"unknown register name|in asm|unknown directive|invalid instruction",
     "port by hand from the disassembly"),
    ("flexible array member in the middle of a struct", r"flexible array member",
     "give the member a size (armcc allowed a zero-length array anywhere)"),
    ("armcc __svc declaration", r"a type specifier is required for all declarations|expected identifier or '\('|"
     r"expected ';' after top level declarator",
     "a compat header for __svc, plus a host stand-in for each system call"),
    ("pointer stored in a 32-bit integer", r"cast from pointer to smaller type|cast to smaller integer type",
     "the 64-bit pointer plan (fields that hold addresses, casts through u32)"),
    ("struct size checks that assume 32-bit pointers", r"array is too large|declared as an array with a negative size",
     "the 64-bit pointer plan (the checks compare sizeof against the 3DS layout)"),
    ("function declared twice with different types", r"conflicting types for",
     "a source redeclares an extern \"C\" function with a differently named type than the shared header does"),
    ("undeclared function (implicit declaration)", r"call to undeclared function|undeclared identifier",
     "a shared declarations header for the game's functions and globals"),
    ("call with the wrong arguments", r"no matching function for call|too many arguments|too few arguments",
     "usually a declaration that differs between files; case by case"),
    ("goto across an initialization", r"cannot jump from this goto|jump bypasses",
     "C++ rule armcc did not enforce; move the declarations by hand"),
    ("other C++ the host compiler rejects", r"narrowing|address of a temporary|invalid suffix on literal|"
     r"expected parameter declarator|too few arguments|type specifier is required",
     "case by case"),
]
OTHER = ("other", "look at the examples")


def run_build(build, jobs, log):
    if log:
        return open(log, errors="replace").read()
    r = subprocess.run(["ninja", "-C", build, "-k", "0", "-j", str(jobs)], capture_output=True, text=True,
                       errors="replace")
    return r.stdout + r.stderr


def parse(text):
    """{object path: (first error line, error count, all error lines)} for every failed step."""
    failed = {}
    cur, first, n, errs = None, None, 0, []
    for line in text.splitlines():
        if line.startswith("FAILED:"):
            if cur:
                failed[cur] = (first, n, errs)
            cur, first, n, errs = [t for t in line.split()[1:] if not t.startswith("[code=")][0], None, 0, []
        elif cur and re.search(r": (fatal )?error: ", line):
            n += 1
            errs.append(line)
            if first is None:
                first = line
        elif cur and re.match(r"\[\d+/\d+\]", line):
            failed[cur] = (first, n, errs)
            cur = None
    if cur:
        failed[cur] = (first, n, errs)
    return failed


def source_of(obj):
    m = re.match(r"CMakeFiles/albw_game\.dir/(.*)\.o$", obj)
    return m.group(1) if m else obj


def cause_of(msg):
    if msg is None:
        return OTHER[0]
    text = msg.split(": error: ", 1)[-1] if ": error: " in msg else msg.split(": fatal error: ", 1)[-1]
    for name, rx, _ in CAUSES:
        if re.search(rx, text):
            return name
    return OTHER[0]


def normalize(msg):
    t = msg.split("error: ", 1)[-1]
    t = re.sub(r"'[^']*'", "'X'", t)
    return re.sub(r"\d+", "N", t)


def undefined_symbols(build):
    """(objects, undefined symbol names after subtracting every defined one)."""
    objs = []
    for d, _, names in os.walk(os.path.join(build, "CMakeFiles", "albw_game.dir")):
        objs += [os.path.join(d, n) for n in names if n.endswith(".o")]
    defined, used = set(), set()
    for i in range(0, len(objs), 500):
        out = subprocess.run(["nm", "-g", "-P"] + objs[i:i + 500], capture_output=True, text=True, errors="replace").stdout
        for line in out.splitlines():
            f = line.split()
            if len(f) >= 2 and f[1] != "U":
                defined.add(f[0])
            elif len(f) >= 2:
                used.add(f[0])
    return len(objs), used - defined


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("build")
    ap.add_argument("--jobs", type=int, default=(os.cpu_count() or 2) // 2)
    ap.add_argument("--log")
    ap.add_argument("--out", default=os.path.join(ROOT, "docs", "build-native.md"))
    ap.add_argument("--histogram", action="store_true")
    ap.add_argument("--before", help="an earlier native-report.json (or its summary) to show as the before column")
    ap.add_argument("--no-write", action="store_true")
    a = ap.parse_args()
    text = run_build(a.build, a.jobs, a.log)
    failed = parse(text)
    total = sum(1 for _ in open(os.path.join(ROOT, "shared", "native_sources.txt")) if not _.startswith("#"))
    total -= sum(1 for _ in open(os.path.join(ROOT, "shared", "hand_ported.tsv")) if _[:1].isdigit() and _.split("\t")[2] != "-")   # left out of albw_game
    total -= len({_.split("\t")[1] for _ in open(os.path.join(ROOT, "shared", "replaced_by_ours.tsv")) if _[:1].isdigit() and _.split("\t")[2] == "yes"})
    if a.histogram:
        h = collections.Counter(normalize(m) for m, _, _ in failed.values() if m)
        for k, n in h.most_common(80):
            print("%5d  %s" % (n, k[:150]))
        print("failed", len(failed), "of", total)
        return 0
    by = collections.defaultdict(list)
    anyc = collections.Counter()
    for obj, (msg, n, errs) in sorted(failed.items()):
        for c in {cause_of(m) for m in errs}:
            anyc[c] += 1
        by[cause_of(msg)].append((source_of(obj), msg or "(no error line)", n))
    nobj, undef = undefined_symbols(a.build)
    summary = {"sources": total, "compiled": total - len(failed), "failed": len(failed),
               "causes": {k: len(v) for k, v in by.items()}, "any_error_has": dict(anyc), "undefined": len(undef)}
    json.dump({"summary": summary, "failed": {source_of(o): m for o, (m, _, _) in failed.items()}},
              open(os.path.join(a.build, "native-report.json"), "w"), indent=1)
    print(json.dumps(summary, indent=1))
    if a.no_write:
        return 0
    rows = []
    for name, _, sweep in CAUSES + [(OTHER[0], None, OTHER[1])]:
        items = by.get(name, [])
        if not items:
            continue
        rows.append((name, len(items), sweep, items))
    rows.sort(key=lambda r: -r[1])
    before = json.load(open(a.before))["summary"]["causes"] if a.before else {}
    names = [r[0] for r in rows] + [c for c in before if c not in {r[0] for r in rows}]
    byname = {r[0]: r for r in rows}
    out = ["| Cause | Before (first error) | Now (first error) | Now (any error shown) | A sweep would |",
           "|---|---:|---:|---:|---|"]
    for name in sorted(names, key=lambda n: -(byname[n][1] if n in byname else 0)):
        n = byname[name][1] if name in byname else 0
        sweep = byname[name][2] if name in byname else dict((c, w) for c, _, w in CAUSES).get(name, "")
        out.append("| %s | %s | %s | %s | %s |" % (name, format(before.get(name, 0), ",") if a.before else "", format(n, ","),
                                                 format(anyc[name], ","), sweep))
    bf = sum(before.values()) if before else None
    out.append("| **failed** | **%s** | **%s** | | |" % (format(bf, ",") if bf else "", format(len(failed), ",")))
    out.append("| compiled | %s | %s | | |" % (format(total - bf, ",") if bf else "", format(total - len(failed), ",")))
    out.append("")
    for name, n, sweep, items in rows:
        out.append("**%s** (%s files)" % (name, format(n, ",")))
        out.append("")
        for src, msg, _ in [items[0], items[len(items) // 2], items[-1]] if len(items) >= 3 else items:
            line = msg.replace(upstream_root.UPSTREAM + "/", "").replace(ROOT + "/", "")
            out.append("- `%s`: %s" % (os.path.basename(src), line.split(": ", 3)[-1][:160].replace("`", "'")))
        out.append("")
    block = "\n".join(out)
    doc = open(a.out).read() if os.path.exists(a.out) else "<!-- generated:start -->\n<!-- generated:end -->\n"
    doc = re.sub(r"<!-- generated:start -->.*<!-- generated:end -->",
                 lambda m: "<!-- generated:start -->\n" + block + "\n<!-- generated:end -->", doc, flags=re.S)
    open(a.out, "w").write(doc)
    return 0


if __name__ == "__main__":
    sys.exit(main())
