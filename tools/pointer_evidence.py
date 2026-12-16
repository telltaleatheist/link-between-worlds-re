#!/usr/bin/env python3
"""Sort the native build's pointer-to-32-bit-integer failures and int-to-pointer warnings by pattern.

    python3 tools/pointer_evidence.py --errors DIR_OR_FILE --warnings LOG [--md TABLES.md] [--json OUT.json]

Input: --errors, the compiler output of the failing sources built with -ferror-limit=0 (a folder with one file per
source, or one log); --warnings, a full build's log (the int-to-pointer warnings of every source). Each holds the
source lines clang prints under a diagnostic. Output: counts per (what is cast, where it goes), three examples each.
Facts only: it does not decide how 32-bit pointers will work on a 64-bit host.
"""
import collections
import glob
import json
import os
import re
import sys

CAST = r"\(\s*(?:u32|unsigned(?: int| long)?|int|s32|undefined4|uint|u_int|long|size_t|uintptr_t)\s*\)"
GLOBAL = r"\b(?:data|bss|ro|G|DAT|PTR)_?[0-9A-Fa-f]{6,8}\b"
DIAG = re.compile(r"^(\S+?):(\d+):(\d+): (error|warning): ([^\n]*)\n\s*\d+ \|(.*)\n", re.M)


def read(paths):
    files = []
    for p in paths:
        files += sorted(glob.glob(os.path.join(p, "*"))) if os.path.isdir(p) else [p]
    for f in files:
        yield open(f, errors="replace").read()


def split_assign(src):
    """(left, right) at the first plain `=` of the statement, or (None, src)."""
    m = re.search(r"(?<![=!<>+\-*/&|^%])=(?!=)", src)
    return (src[:m.start()], src[m.end():]) if m else (None, src)


def operand(src, msg):
    m = re.search(CAST + r"\s*\(*\s*([^;,]*)", src)
    o = m.group(1) if m else ""
    if o.lstrip().startswith('"') or re.search(CAST + r'\s*"', src):
        return "address of a string literal"
    if re.search(r"getTls|albw_tls|__asm", src):
        return "the thread-local block (TLS register)"
    if re.search(r"\b(?:func|FUN|sub)_[0-9A-Fa-f]{6,8}\b", o) or "(*)(" in msg or re.search(r"from '[^']*\(\*\)", msg):
        return "address of a function"
    if re.search(GLOBAL, o) or re.search(GLOBAL, src[m.end():m.end() + 40] if m else ""):
        return "address of a game global (data_/bss_/ro_)"
    if re.search(r"reinterpret_cast<\s*(?:unsigned|u32)\s*>", src):
        return "a pointer in offset arithmetic (container-of)"
    if re.match(r"\s*\(?\s*(?:unsigned|u32|int)?\s*\)?\s*(?:this|self|param_\d+|p[A-Z]\w*|[pP]\w*)\s*\)?\s*\+\s*(?:0x[0-9a-fA-F]+|\d+)", o) \
            or re.search(CAST + r"\s*(?:" + CAST + r")?\s*this\b", src):
        return "a base pointer used for a field offset (this, param_N)"
    if o.lstrip().startswith("&") or re.search(r"\blv\b|\blocal_\w+|\bauStack|\bacStack", o):
        return "address of a local (stack)"
    return "a pointer held in a variable, argument or field"


def destination(src):
    m = re.search(CAST, src)
    if re.match(r"\s*typedef\s+char\s+\w+\[", src):
        return "compile-time size or offset check"
    left, right = split_assign(src)
    pos = m.start() if m else 0
    before, after = src[:pos], src[m.end():] if m else ""
    if re.match(r"\s*return\b", src):
        return "returned"
    if left is not None and m and m.start() > len(left):
        if re.search(r"\*|->|\[|\.", left) and not re.match(r"\s*(?:u32|u8|s32|int|unsigned|undefined4|uint|float|f32)\b", left):
            return "stored into memory (a struct field, table or buffer)"
        return "assigned to a local"
    if re.search(r"[A-Za-z_]\w*\s*\([^;]*$", before) and not re.search(r"\b(?:if|while|for|switch)\s*\([^;]*$", before):
        return "passed to a call"
    if re.search(r"(&|\||\^|>>|<<|%|<|>|==|!=|\+|-)\s*$", before) or re.match(r"\s*\)?\s*(&|\||\^|>>|<<|%|<|>|==|!=|\+|-)", after):
        return "integer math or compared"
    if re.search(r"\b(?:if|while|for|switch)\s*\(", before):
        return "integer math or compared"
    return "other"


def warning_pattern(src):
    """What an integer-to-pointer cast in this source line is for (from its text)."""
    if re.search(r"\(\s*[\w\s]+\(\s*\*\s*\)\s*\([^)]*\)\s*\)\s*\(?\w+\)?\s*\(", src) or re.search(r"\(\*\*\s*code\s*\*\*?\)", src) or "(code *)" in src:
        return "a call through a function address held in an integer"
    if re.search(r"\(\s*[\w\s\*]*\*\s*\)\s*\(?\s*0x[0-9A-Fa-f]{5,8}u?\b", src):
        return "a fixed 3DS address used as a pointer"
    if re.search(r"\*\*\s*\)\s*\(", src) or re.search(r"\*\s*\*\s*\)", src):
        return "a pointer read back from an integer field of a struct"
    if re.search(r"\(\s*(?:char|u8|unsigned char|byte)\s*\*\s*\)\s*\w+\s*[-+]", src):
        return "an integer variable plus a byte offset: a field of the struct it points to"
    if re.search(r"\*\s*\)\s*\(+\s*(?:\(\s*\w+\s*\)\s*)?\*?\w+\s*(?:\+|-)", src) or re.search(r"\(\s*0x[0-9A-Fa-f]+u?\s*\)\s*\)?\s*\+\s*\w+", src):
        return "an integer variable plus a byte offset: a field of the struct it points to"
    if re.search(r"\*\s*\)\s*\(+\s*(?:\(\s*\w+\s*\)\s*)?\w+\s*\)", src) or re.search(r"\(\s*[\w\s<>]+\*\s*\)\s*\w+", src):
        return "an integer variable used as a pointer (no offset)"
    return "other"


def example(f, l, src):
    base = os.path.basename(f)
    m = re.match(r"(?:func_|FUN_)?([0-9A-Fa-f]{8})", base)
    return "`%s` %s:%d `%s`" % (m.group(1).upper() if m else "-", base, l, src.replace("|", "\\|")[:90])


def markdown(rows, warn_groups):
    out = []
    byop = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in rows:
        byop[r[2]][r[3]].append(r)
    out.append("| What is cast | Where it goes | Errors | Files | Three examples (address, file, line, text) |")
    out.append("|---|---|---:|---:|---|")
    for op, d in sorted(byop.items(), key=lambda kv: -sum(len(v) for v in kv[1].values())):
        for dest, v in sorted(d.items(), key=lambda kv: -len(kv[1])):
            seen, ex = set(), []
            for r in v:
                if r[0] not in seen and len(ex) < 3:
                    seen.add(r[0])
                    ex.append(example(r[0], r[1], r[4]))
            out.append("| %s | %s | %d | %d | %s |" % (op, dest, len(v), len({r[0] for r in v}), "<br>".join(ex)))
    out.append("")
    out.append("| Integer used as a pointer | Warnings | Files | Three examples |")
    out.append("|---|---:|---:|---|")
    for k, v in sorted(warn_groups.items(), key=lambda kv: -len(kv[1])):
        seen, ex = set(), []
        for w in v:
            if w[0] not in seen and len(ex) < 3:
                seen.add(w[0])
                ex.append(example(w[0], w[1], w[3]))
        out.append("| %s | %d | %d | %s |" % (k, len(v), len({w[0] for w in v}), "<br>".join(ex)))
    return "\n".join(out)


def main():
    args = sys.argv[1:]

    def opt(name):
        if name in args:
            i = args.index(name)
            v = args[i + 1]
            del args[i:i + 2]
            return v
        return None

    out, errs, warns, md = opt("--json"), opt("--errors"), opt("--warnings"), opt("--md")
    err, warn = [], []
    for source, texts in (("e", read([errs]) if errs else []), ("w", read([warns]) if warns else [])):
      for t in texts:
        for m in DIAG.finditer(t):
            f, l, _, kind, msg, src = m.groups()
            f = os.path.normpath(re.sub(r"^.*?/(src|shared|tools)/", r"\1/", f))
            if (source == "e") != (kind == "error"):
                continue
            if kind == "error" and "cast to smaller integer type" in msg:
                err.append((f, int(l), msg, src.strip()))
            elif kind == "warning" and re.match(r"cast to .* from smaller integer type", msg):
                warn.append((f, int(l), msg, src.strip()))
    rows = [(f, l, operand(s, m), destination(s), s) for f, l, m, s in err]
    cell = collections.defaultdict(list)
    for r in rows:
        cell[(r[2], r[3])].append(r)
    print("pointer-to-int errors: %d in %d files" % (len(rows), len({r[0] for r in rows})))
    for k, v in sorted(cell.items(), key=lambda kv: -len(kv[1])):
        print("%5d  %-48s -> %s  (%d files)" % (len(v), k[0], k[1], len({r[0] for r in v})))
    print("int-to-pointer warnings: %d in %d files" % (len(warn), len({w[0] for w in warn})))
    wc = collections.defaultdict(list)
    for w in warn:
        wc[warning_pattern(w[3])].append(w)
    for k, v in sorted(wc.items(), key=lambda kv: -len(kv[1])):
        print("%5d  %-70s (%d files)" % (len(v), k, len({w[0] for w in v})))
    top = collections.Counter((w[0], w[1]) for w in warn if w[0].endswith((".h", ".hpp")))
    print("lines in headers, by how many compiles reach them:")
    for (f, l), n in top.most_common(20):
        print("%5d  %s:%d" % (n, f, l))
    top = collections.Counter((w[0], w[1]) for w in warn)
    print("any line, by how many diagnostics it gives:")
    for (f, l), n in top.most_common(5):
        print("%5d  %s:%d" % (n, f, l))
    if md:
        open(md, "w").write(markdown(rows, wc) + "\n")
    if out:
        json.dump({"errors": rows, "warnings": warn}, open(out, "w"))


if __name__ == "__main__":
    main()
