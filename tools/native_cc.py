#!/usr/bin/env python3
"""Compiler launcher for the native build: compile one upstream source with the textual fixes a PC compiler needs.

CMake runs `native_cc.py <compiler> <flags> -o <obj> -c <source>` (CMAKE_CXX_COMPILER_LAUNCHER). The source and the
headers it includes are never edited. Most sources compile as they are, and are compiled once, plain. Only a source
whose first compile fails with one of the known messages (NEEDS_FIX) takes the two steps:

1. The preprocessor runs on the source, with `#include` lines of armcc's own headers pointed at the host's.
2. The preprocessed text gets the rewrites that have no compiler switch (the allocation operators' size type, the
   thread-local-block register), and is compiled.
3. A name that clang reports as declared with conflicting types (several per-function sources joined in one file, each in
   its own namespace, each declaring the same extern "C" callee its own way, which armcc does not check) loses the
   extern "C" of its declarations in that file, so each namespace has its own function of that name. The text is
   compiled again, up to four times. A C-style `extern int f();` with no parameters, which the later definition of f
   contradicts, is dropped.

Diagnostics keep the original file names and line numbers (line markers are kept).
"""
import os
import re
import subprocess
import sys

# armcc's own header folder is not in the repo; the host has the same headers.
INCLUDES = [(re.compile(r'#\s*include\s*"[^"]*tools/armcc/[^"]*/(stdarg|stddef|stdint|string|math)\.h"'),
             r"#include <\1.h>")]

# armcc's size_t is a 32-bit unsigned int, so the sources declare the allocation operators with a u32 size; a 64-bit
# compiler insists on size_t there. The first parameter's type becomes the host's size_t.
NEW_RX = re.compile(r"\boperator\s+new\s*(\[\s*\])?\s*\(")
TYPE_WORDS = {"int", "unsigned", "long", "short", "char", "signed", "const", "u32", "uint32_t", "s32", "size_t", "uint"}


def rewrite_new(text):
    out, pos = [], 0
    for m in NEW_RX.finditer(text):
        start = m.end()
        depth, i = 0, start
        while i < len(text) and not (depth == 0 and text[i] in ",)"):
            depth += text[i] == "("
            depth -= text[i] == ")"
            i += 1
        param = text[start:i].strip()
        words = param.replace("\n", " ").split()
        name = words[-1] if len(words) > 1 and words[-1] not in TYPE_WORDS and words[-1].isidentifier() else ""
        # a declaration has a return type before `operator`; a call has `=`, `(`, `return` or the like
        before = text[max(0, m.start() - 40):m.start()].rstrip()
        last = before.split()[-1] if before.split() else ""
        if not words or not (before.endswith("*") or last in ("void", "inline", "static", "extern", '"C"')) \
                or "*" in param or "&" in param or "(" in param:
            continue
        out.append(text[pos:start])
        out.append("decltype(sizeof(0)) " + name)   # the host's size_t; this text is already preprocessed, so a predefined macro would not expand
        pos = i
    out.append(text[pos:])
    return "".join(out)


# The 3DS's thread-local block is read from a coprocessor register (cp15 c13, the user read-only thread ID). Natively
# it is a function the platform layer provides (declared in src/crt/armcc_compat.h).
TLS_RX = re.compile(r'\bregister\s+([A-Za-z_][\w\s]*?)\s+(\w+)\s*__asm\s*\(\s*"cp15:0:c13:c0:3"\s*\)\s*;')


# what a first, plain compile says when one of the fixes is needed
NEEDS_FIX = re.compile(r"conflicting types for|takes type size_t|no matching 'operator new'|cp15:0:c13|tools/armcc/[^\n]*file not found")


def unwrap_c_blocks(text, name):
    """Remove the `extern "C" { ... }` wrapper from each block that declares `name`, leaving its declarations."""
    out, pos = [], 0
    for m in re.finditer(r'extern\s+"C"\s*\{', text):
        if m.start() < pos:
            continue
        depth, i = 1, m.end()
        while i < len(text) and depth:
            depth += {"{": 1, "}": -1}.get(text[i], 0)
            i += 1
        body = text[m.end():i - 1]
        if re.search(r"\b" + name + r"\s*\(", body):
            out += [text[pos:m.start()], body]
            pos = i
    return "".join(out) + text[pos:]


def main():
    args = sys.argv[1:]
    # most sources compile as they are: try that first and only take the slow path for what the fixes below are for
    first = subprocess.run(args, capture_output=True)
    err = first.stderr.decode(errors="replace")
    if first.returncode == 0 or not NEEDS_FIX.search(err):
        sys.stderr.write(err)
        return first.returncode
    src = args[args.index("-c") + 1]
    obj = args[args.index("-o") + 1]
    drop = {args.index("-c"), args.index("-c") + 1, args.index("-o"), args.index("-o") + 1}
    if "-x" in args:
        drop |= {args.index("-x"), args.index("-x") + 1}
    flags = [a for i, a in enumerate(args) if i > 0 and i not in drop]
    # the first step gets every flag; the second only the ones that change code generation or parsing
    pre, comp, i = [], [], 0
    while i < len(flags):
        a = flags[i]
        i += 1
        takes_value = a in ("-MT", "-MF", "-include", "-isystem", "-iquote", "-I", "-D")
        value = flags[i:i + 1] if takes_value else []
        i += len(value)
        pre += [a] + value
        if not takes_value and not a.startswith(("-I", "-D", "-isystem", "-MD", "-MMD")):
            comp.append(a)
    text = open(src, errors="surrogateescape").read()
    for rx, rep in INCLUDES:
        text = rx.sub(rep, text)
    lang = "c++" if src.endswith((".cpp", ".cc")) else "c"
    if "-x" in args:    # CMake says so for a .c file it was told is C++
        lang = {"c++": "c++", "c": "c"}.get(args[args.index("-x") + 1], lang)
    srcdir = os.path.dirname(os.path.abspath(src))
    p1 = subprocess.run([args[0]] + pre + ["-iquote", srcdir, "-E", "-x", lang, "-"],
                        input=('#line 1 "%s"\n' % src.replace("\\", "/") + text).encode(errors="surrogateescape"), capture_output=True)
    if p1.returncode:
        sys.stderr.write(p1.stderr.decode(errors="replace"))
        return p1.returncode
    pp = p1.stdout.decode(errors="replace")
    pp = TLS_RX.sub(r"\1 \2 = (\1)albw_tls();", pp)
    if lang == "c++":
        pp = rewrite_new(pp)
    p2 = subprocess.run([args[0]] + comp + ["-x", lang + "-cpp-output" if lang == "c++" else "cpp-output", "-c", "-", "-o", obj],
                        input=pp.encode(errors="surrogateescape"), capture_output=True)
    for _ in range(4):
        names = set(re.findall(r"conflicting types for '(\w+)'", p2.stderr.decode(errors="replace")))
        if p2.returncode == 0 or not names:
            break
        for n in names:
            pp = re.sub(r"\bextern\s+[\w\s\*]*?\b" + n + r"\s*\(\s*\)\s*;", "", pp)  # C's `extern int f();`
            pp = unwrap_c_blocks(pp, n)
            pp = re.sub(r'extern\s+"C"(\s+[^;{}()"]*?\b' + n + r'\s*\()', r'\1', pp)
        p2 = subprocess.run([args[0]] + comp + ["-x", lang + "-cpp-output" if lang == "c++" else "cpp-output", "-c", "-", "-o", obj],
                            input=pp.encode(errors="surrogateescape"), capture_output=True)
    sys.stderr.write(p2.stderr.decode(errors="replace"))
    return p2.returncode


if __name__ == "__main__":
    sys.exit(main())
