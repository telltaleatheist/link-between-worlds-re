#!/usr/bin/env python3
"""Which of upstream's compiled functions depend on the size of a pointer, measured by compiling each source twice.

    python3 tools/pointer_layout.py BUILD_DIR [--jobs N] [--json OUT.json] [--md OUT.md] [--tsv shared/pointer_classes.tsv]

BUILD_DIR is a configured native build (cmake ... -DCMAKE_EXPORT_COMPILE_COMMANDS=ON); every source of `albw_game` in its
compile_commands.json is compiled to LLVM IR at -O1 through tools/native_cc.py, once for a 32-bit target (i386) and once
for a 64-bit one (x86_64), with the pointer-cast error turned off so every source that compiles at all gives IR. Each
source is put in one class, the most demanding of the functions it defines, and that class is given to every function
functions.json says the source holds (docs/64bit.md, "The measure"):

- free: its memory accesses (offsets, sizes, copies) are the same on both targets, it never reads or writes a
  pointer-sized word in memory, and it never casts between pointers and integers. Its meaning is the same under any plan.
- casts: like free, but it casts between pointers and integers (an address held in a 32-bit integer, or an integer
  used as an address). Unchanged where game addresses are host addresses below 4 GiB; needs a conversion where they
  are offsets from a base.
- layout: it reads or writes a pointer-sized word in memory (a pointer member, a vtable, a pointer in a table or a
  local passed by address), uses a struct that holds a pointer, or its offsets or copy sizes differ between the
  targets. Under native objects (#847, docs/native-objects.md) it is rewritten by hand to native classes.

The classes say what the text of the source does on each target, not what the original's machine code does; a source
that reaches an object through raw constant offsets (`*(u32*)((char*)p + 0x1EC)`) gives the same IR on both targets
whatever the object holds, so it lands in free or casts here even when the object holds pointers. Facts only.

The JSON also records, per source, what it refers to outside itself (tools/upstream_batch.py picks candidates from it):
the writable or external data it uses (`globals`), the functions it calls without defining them (`callees`), whether it
has inline assembly (`asm`), and each defined function's linkage and signature (`defs`).
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import upstream_root  # noqa: E402
TARGETS = ("i386-apple-macos10.13", "x86_64-apple-macos10.13")
DEFINE = re.compile(r"^define [^@]*@\"?([^\"(]+)\"?\(")
TYPEDEF = re.compile(r"^(%[\w.\"$:<>,* -]+?) = type (?:<\{|\{)(.*)(?:\}>|\})\s*$")
GEP = re.compile(r"getelementptr (?:inbounds )?(?:nuw )?(?:nusw )?(%[\w.\"$:]+|i\d+|\[[^\]]*\]|float|double|ptr), ptr [^,]+((?:, i(?:32|64) [-\w%.]+)+)")
MEMX = re.compile(r"@llvm\.mem(cpy|move|set)[\w.]*\((.*)\)")
LOAD = re.compile(r"= load (?:atomic )?(?:volatile )?([^,]+), ptr (%[\w.]+|@[\w.\"$]+)")
STORE = re.compile(r"^\s*store (?:atomic )?(?:volatile )?(\S+(?: \S+)*?) (?:%[\w.]+|@[\w.\"$]+|-?\d+|null|undef|poison|true|false|[-\w.+]+|<[^>]*>|\{[^}]*\}|\[[^\]]*\]), ptr (%[\w.]+|@[\w.\"$]+)")
ALLOCA = re.compile(r"^\s*(%[\w.]+) = alloca (.+?)(?:, align \d+)?$")


def inventory():
    out = {}
    with open(os.path.join(REPO, "docs", "port-inventory.tsv")) as f:
        next(f)
        for line in f:
            c = line.rstrip("\n").split("\t")
            out[c[0].upper()] = int(c[1])
    return out


def compile_ir(entry, target, outdir):
    args = shlex.split(entry["command"])
    src = entry["file"]
    keep, i = [], 1
    while i < len(args):
        a = args[i]
        if a == "-arch":
            i += 2
            continue
        if a == "-o":
            i += 2
            continue
        if a.startswith("-Werror") or a in ("-Wint-to-pointer-cast", "-w") or a.startswith("-O"):
            i += 1
            continue
        if a == "-c":
            i += 2
            continue
        keep.append(a)
        i += 1
    out = os.path.join(outdir, target.split("-")[0] + ".ll")
    cmd = [sys.executable, os.path.join(REPO, "tools", "native_cc.py"), args[0], "-target", target] + keep + \
          ["-Wno-everything", "-O1", "-S", "-emit-llvm", "-o", out, "-c", src]
    p = subprocess.run(cmd, cwd=entry["directory"], capture_output=True, text=True)
    if p.returncode != 0 or not os.path.exists(out):
        return None
    with open(out, errors="replace") as f:
        text = f.read()
    os.remove(out)
    return text


def game_entries(build):
    """The compile commands of albw_game's sources, plus upstream's sources that our own code keeps out of albw_game
    (shared/hand_ported.tsv, shared/replaced_by_ours.tsv), each given the command of another source in the same language, so the measures still see them."""
    entries = [e for e in json.load(open(os.path.join(build, "compile_commands.json"))) if "albw_game.dir" in e["command"]]
    have = {os.path.normpath(e["file"]) for e in entries}
    with open(os.path.join(REPO, "shared", "hand_ported.tsv")) as f:
        replaced = [line.rstrip("\n").split("\t")[2] for line in f if re.match(r"[0-9A-F]{8}\t", line)]
    with open(os.path.join(REPO, "shared", "replaced_by_ours.tsv")) as f:
        ours = [line.split("\t") for line in f if re.match(r"[0-9A-F]{8}\t", line)]
    replaced += sorted({r[1] for r in ours if r[2] == "yes"})
    replaced = [r for r in replaced if r != "-"]     # unmatched upstream: no source to add back
    for rel in replaced:
        path = os.path.normpath(upstream_root.up(rel))
        if path in have:
            continue
        ext = os.path.splitext(path)[1]
        like = next(e for e in entries if e["file"].endswith(ext) and "-iquote" not in e["command"])
        entries.append(dict(like, file=path, command=like["command"].replace(like["file"], path)))
    return entries


def ptr_types(text):
    """Names of the struct types that hold a pointer, directly or through a member struct."""
    members = {}
    for line in text.splitlines():
        m = TYPEDEF.match(line)
        if m:
            members[m.group(1)] = m.group(2)
    holds = {}

    def check(name, seen=()):
        if name in holds:
            return holds[name]
        if name in seen:
            return False
        body = members.get(name, "")
        r = bool(re.search(r"\bptr\b", body)) or any(check(t, seen + (name,)) for t in re.findall(r"%[\w.\"$:]+", body))
        holds[name] = r
        return r

    return {n for n in members if check(n)}


def split_top(text):
    """Split at the commas outside brackets."""
    out, depth, cur = [], 0, ""
    for ch in text:
        depth += ch in "([{<"
        depth -= ch in ")]}>"
        if ch == "," and depth == 0:
            out.append(cur.strip())
            cur = ""
        else:
            cur += ch
    return out + ([cur.strip()] if cur.strip() else [])


def signature(define_line):
    """(linkage words, return type with its extension, [parameter type with its extension and any sret, byval, inalloca or
    inreg]) of a `define` or `declare` line."""
    head, _, rest = define_line.partition("@")
    words = head.split()[1:]
    ret = words[-1] if words else "void"
    ext = [w for w in words[:-1] if w in ("zeroext", "signext")]
    linkage = [w for w in words if w in ("internal", "private", "linkonce_odr", "weak_odr", "weak", "available_externally",
                                          "linkonce", "common", "extern_weak")]
    params_text = rest[rest.index("(") + 1:]
    depth, i = 1, 0
    while i < len(params_text) and depth:
        depth += params_text[i] == "("
        depth -= params_text[i] == ")"
        i += 1
    params = []
    for prm in split_top(params_text[:i - 1]):
        if prm == "...":
            params.append("...")
            continue
        t = prm.split()
        e = [w for w in t[1:] if w in ("zeroext", "signext")]
        e += [w.split("(")[0] for w in t[1:] if w.split("(")[0] in ("sret", "byval", "inalloca", "inreg")]
        params.append(" ".join(t[:1] + e))
    return linkage, ret + (" " + ext[0] if ext else ""), params


def module_facts(text):
    """What a module refers to outside itself: the data it declares or defines as writable (game globals: under native objects
    each becomes a typed native global, docs/native-objects.md), the functions it calls that it does not define with the signature it
    declares them with, inline assembly, and each defined function's linkage and signature."""
    data, declared, defs, decls = set(), set(), {}, {}
    for line in text.splitlines():
        m = re.match(r'^@"?([^"\s=]+)"? = (.*)$', line)
        if m and not re.search(r"\b(alias|ifunc)\b", m.group(2).split("(")[0]):
            if re.search(r"\bexternal\b", m.group(2)) or re.search(r"\bglobal\b", m.group(2).split("[")[0].split("{")[0]):
                data.add(m.group(1))
        m = re.match(r'^declare [^@]*@"?([^"(]+)"?\(', line)
        if m and not m.group(1).startswith("llvm."):
            declared.add(m.group(1))
            _, r, p = signature(line)
            decls[m.group(1)] = {"ret": r, "params": p}
        if line.startswith("define "):
            m = DEFINE.match(line)
            if m:
                defs[m.group(1)] = signature(line)
    used_data, callees, asm = set(), set(), False
    for line in text.splitlines():
        if line.startswith(("define ", "declare ", "@", "attributes", "!", ";", "source_filename", "target ")):
            continue
        for name in re.findall(r'@"?([\w.$:]+)"?', line):
            if name in data:
                used_data.add(name)
            elif name in declared:
                callees.add(name)
        if re.search(r"\basm\b", line):
            asm = True
    return {"globals": sorted(used_data), "callees": sorted(callees), "asm": asm,
            "callee_types": {n: decls[n] for n in sorted(callees)},
            "defs": {n: {"linkage": l, "ret": r, "params": p} for n, (l, r, p) in defs.items()}}


def functions(text):
    """{name: [lines]} for every defined function."""
    out, name, body = {}, None, []
    for line in text.splitlines():
        m = DEFINE.match(line)
        if m:
            name, body = m.group(1), []
            continue
        if name is not None:
            if line == "}":
                out[name] = body
                name = None
            else:
                body.append(line)
    return out


def features(lines, ptypes):
    sig, ptr_mem, casts, pstruct, indirect = [], 0, 0, 0, 0
    allocas = {}
    for line in lines:
        m = ALLOCA.match(line)
        if m:
            allocas[m.group(1)] = m.group(2)
            if m.group(2) == "ptr" or m.group(2) in ptypes or "ptr" in m.group(2):
                pstruct += 1          # a local that holds a pointer and whose address is taken (it survived -O1)
            sig.append(("alloca", re.sub(r"\bi(32|64)\b", "iX", m.group(2))))
    for line in lines:
        for m in GEP.finditer(line):
            ty, idx = m.group(1), m.group(2)
            consts = tuple(x.split()[1] if not x.split()[1].startswith("%") else "v" for x in idx.strip(", ").split(", "))
            sig.append(("gep", ty, consts))
            if ty in ptypes or ty == "ptr":
                pstruct += 1
        m = MEMX.search(line)
        if m:
            nums = re.findall(r"i(?:32|64) (\d+)", m.group(2))
            sig.append(("mem", m.group(1), nums[-1] if nums else "v"))
        m = LOAD.search(line)
        if m:
            sig.append(("load", m.group(1)))
            if m.group(1) == "ptr" and m.group(2) not in allocas:
                ptr_mem += 1
        m = STORE.match(line)
        if m:
            sig.append(("store", m.group(1)))
            if m.group(1) == "ptr" and m.group(2) not in allocas:
                ptr_mem += 1
        if re.search(r"\b(atomicrmw|cmpxchg)\b.*\bptr\b.*\bptr\b", line):
            ptr_mem += 1
        if "ptrtoint" in line or "inttoptr" in line:
            casts += line.count("ptrtoint") + line.count("inttoptr")
        if re.search(r"\bcall [^@]*%[\w.]+\(", line):
            indirect += 1
    return sig, ptr_mem, casts, pstruct, indirect


RANK = {"free": 0, "casts": 1, "layout": 2}


def measure(entry, scratch):
    """The class of one source: the most demanding class of the functions it defines (helpers it defines included)."""
    with tempfile.TemporaryDirectory(dir=scratch) as d:
        irs = [compile_ir(entry, t, d) for t in TARGETS]
    if any(ir is None for ir in irs):
        return entry["file"], None
    per = []
    for ir in irs:
        pt = ptr_types(ir)
        per.append({n: features(b, pt) for n, b in functions(ir).items()})
    agg = {"class": "free", "ptr_mem": 0, "casts": 0, "pstruct": 0, "differs": False, "indirect": 0}
    for name, (sig64, ptr_mem, casts, pstruct, indirect) in per[1].items():
        differs = per[0].get(name, (None,))[0] != sig64
        cls = "layout" if (ptr_mem or pstruct or differs) else "casts" if casts else "free"
        if RANK[cls] > RANK[agg["class"]]:
            agg["class"] = cls
        agg["ptr_mem"] += ptr_mem
        agg["casts"] += casts
        agg["pstruct"] += pstruct
        agg["differs"] |= differs
        agg["indirect"] += indirect
    agg.update(module_facts(irs[1]))
    return entry["file"], agg


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("build")
    ap.add_argument("--jobs", type=int, default=10)
    ap.add_argument("--json")
    ap.add_argument("--md")
    ap.add_argument("--tsv", help="write address and class of every function (shared/pointer_classes.tsv, read by tools/inventory.py)")
    ap.add_argument("--limit", type=int, default=0)
    a = ap.parse_args()
    inv = inventory()
    by_file = collections.defaultdict(list)          # the matched variant of each function (functions.json)
    for addr, f in json.load(open(upstream_root.up("functions.json"))).items():
        if f.get("path"):
            by_file[upstream_root.up(f["path"])].append(addr.upper())
    entries = game_entries(a.build)
    if a.limit:
        entries = entries[:a.limit]
    scratch = tempfile.mkdtemp(prefix="pointer_layout_", dir=a.build)
    funcs, failed = {}, []
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for n, (src, res) in enumerate(ex.map(lambda e: measure(e, scratch), entries), 1):
            if res is None:
                failed.append(os.path.relpath(src, upstream_root.UPSTREAM))
            else:
                for addr in by_file.get(os.path.normpath(src), []):
                    if addr in inv:
                        funcs[addr] = dict(res, file=os.path.relpath(src, upstream_root.UPSTREAM))
            if n % 1000 == 0:
                print(f"{n}/{len(entries)}", file=sys.stderr)
    os.rmdir(scratch)
    by = collections.defaultdict(lambda: [0, 0])
    for addr, r in funcs.items():
        by[r["class"]][0] += 1
        by[r["class"]][1] += inv[addr]
    why = collections.Counter()
    for r in funcs.values():
        if r["class"] == "layout":
            why["reads or writes a pointer word"] += bool(r["ptr_mem"])
            why["uses a struct holding a pointer"] += bool(r["pstruct"])
            why["offsets or copy sizes differ"] += r["differs"]
    total_n = sum(v[0] for v in by.values())
    total_b = sum(v[1] for v in by.values())
    lines = [f"Sources: {len(entries)}; compiled on both targets: {len(entries) - len(failed)}; not compiled: {len(failed)}.",
             f"Functions in the compiled sources (functions.json): {total_n}, {total_b / 1024:.1f} KB.", "",
             "| Class | Functions | KB | Share of KB |", "|---|---:|---:|---:|"]
    for c in ("free", "casts", "layout"):
        n, b = by[c]
        lines.append(f"| {c} | {n} | {b / 1024:.1f} | {100 * b / max(total_b, 1):.1f} % |")
    lines += ["", "Layout functions by reason (a function can have several):", ""]
    lines += [f"- {k}: {v}" for k, v in why.most_common()]
    text = "\n".join(lines)
    print(text)
    if a.md:
        open(a.md, "w").write(text + "\n")
    if a.tsv:
        with open(a.tsv, "w") as f:
            f.write("# The pointer class of each of upstream's compiled functions (tools/pointer_layout.py; docs/64bit.md, \"The measure\").\n"
                    "address\tclass\n")
            for addr in sorted(funcs):
                f.write("%s\t%s\n" % (addr, funcs[addr]["class"]))
    if a.json:
        json.dump({"functions": funcs, "failed": failed}, open(a.json, "w"), indent=0, sort_keys=True)


if __name__ == "__main__":
    main()
