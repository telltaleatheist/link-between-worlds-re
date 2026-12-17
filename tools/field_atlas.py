#!/usr/bin/env python3
"""The field atlas: each game class's fields, merged from every source that shows them (docs/reference-tools.md).

    ALBW_CODE_BIN=... ALBW_ANALYSIS=... python3 tools/field_atlas.py --out DIR [--only VTABLE,...]

A class is found the way the machine code shows it: a vtable (a run of function addresses in code.bin's data, edges.txt's 'V' lines) and the
function that installs its address in an object's first word (a literal-pool load of the vtable's start followed by a store at offset 0). Its
fields come from two kinds of evidence, merged by offset and never silently resolved:

  declared  upstream's matched sources each declare a partial struct for the object they touch, padded to 3DS offsets; the struct is taken when it is
            the type of a method's first parameter, or the cast type of that parameter inside the method (the lower confidence "via cast").
  accessed  the machine code of the class's methods: loads and stores through `this` (r0 at entry, and the registers it was copied to), each with
            its offset and width.

Output (addresses, offsets and names only; no game data): classes.tsv, one row per class; fields.tsv, one row per class and offset. A row says
what was seen, by whom, and a confidence; a conflict (sizes, names, a name that disagrees with its own offset, an access narrower or wider than
the declared type) is listed in its own column. The tool gathers evidence for the person writing the class by hand; it writes no C++ for the game (#837).
"""
import argparse
import bisect
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ref  # noqa: E402

TEXT, TEXT_SIZE = 0x100000, 5841180   # code.bin's text segment (docs/code-bin.md)

SIZES = {"u8": 1, "s8": 1, "char": 1, "bool": 1, "uint8_t": 1, "int8_t": 1, "u16": 2, "s16": 2, "short": 2, "uint16_t": 2, "int16_t": 2,
         "u32": 4, "s32": 4, "int": 4, "unsigned": 4, "float": 4, "uint32_t": 4, "int32_t": 4, "long": 4, "u64": 8, "s64": 8, "double": 8,
         "uint64_t": 8, "int64_t": 8, "f32": 4, "f64": 8}


# ---- declared fields: upstream's partial structs ----

def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def match_brace(text, i):
    """Index of the '}' closing the '{' at i."""
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return j
    return -1


def eval_count(expr, consts=None):
    """An array length: hex, decimal, + - * and parentheses, nothing else; None when it is anything else."""
    e = expr.strip()
    if not re.fullmatch(r"[0-9a-fA-FxX+\-*() uUlL]+", e):
        return None
    e = re.sub(r"(?<=[0-9a-fA-F])[uUlL]+\b", "", e)
    try:
        v = eval(e, {"__builtins__": {}}, {})   # only digits and the operators above can reach this
    except Exception:
        return None
    return v if isinstance(v, int) and v >= 0 else None


def parse_structs(text):
    """{name: struct} for every `struct N {...}` and `typedef struct [N] {...} M;` of the text. A struct is
    {'name', 'base': bool, 'members': [(type, name, count or None, is_pointer)], 'aliases': [M, ...]}."""
    text = strip_comments(text)
    out = {}
    for m in re.finditer(r"(typedef\s+)?struct\s+(\w+)?\s*(:[^{;]*)?\{", text):
        end = match_brace(text, m.end() - 1)
        if end < 0:
            continue
        body = text[m.end():end]
        alias = None
        if m.group(1):
            a = re.match(r"\s*(\w+)\s*;", text[end + 1:])
            alias = a.group(1) if a else None
        name = m.group(2) or alias
        if not name:
            continue
        members = []
        depth, cur = 0, ""
        for ch in body:
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
            if ch == ";" and depth == 0:
                members.append(cur.strip())
                cur = ""
            else:
                cur += ch
        decl = []
        for mem in members:
            if not mem or "(" in mem.split("[")[0] and "(*" not in mem.replace(" ", ""):
                continue
            fp = re.fullmatch(r"[\w\s\*]+\(\s*\*\s*(\w+)\s*\)\s*\(.*\)", mem, flags=re.S)
            if fp:
                decl.append(("void*", fp.group(1), None, True))
                continue
            mm = re.fullmatch(r"(?:const\s+|volatile\s+|struct\s+)*([\w:]+)\s*((?:\*\s*)*)(\w+)\s*(?:\[(.*)\])?", mem.replace("\n", " "), flags=re.S)
            if not mm:
                continue
            ptr = bool(mm.group(2).strip())
            cnt = eval_count(mm.group(4)) if mm.group(4) is not None else None
            if mm.group(4) is not None and cnt is None:
                decl.append((mm.group(1), mm.group(3), -1, ptr))   # a length that is not a number: the layout after it is unknown
            else:
                decl.append((mm.group(1), mm.group(3), cnt, ptr))
        rec = {"name": name, "base": bool(m.group(3)), "members": decl, "aliases": [x for x in (alias, m.group(2)) if x]}
        for key in set(rec["aliases"]):
            out[key] = rec
    return out


def layout(struct, structs, _depth=0):
    """[(offset, size, type text, name)] and the total size, or None when the layout is not known (a base class, a length that is not a number)."""
    if struct["base"] or _depth > 8:
        return None
    off, fields = 0, []
    for typ, name, cnt, ptr in struct["members"]:
        if cnt == -1:
            return None
        if ptr:
            size, al = 4, 4
        elif typ in SIZES:
            size = al = SIZES[typ]
        elif typ in structs:
            sub = layout(structs[typ], structs, _depth + 1)
            if sub is None:
                return None
            size, al = sub[1], 4
        else:
            return None
        al = min(al, 8)
        off = (off + al - 1) // al * al
        n = 1 if cnt is None else cnt
        fields.append((off, size * n, typ + ("*" if ptr else "") + ("[%d]" % cnt if cnt is not None else ""), name, size))
        off += size * n
    return fields, off


NAME_OFFSET = re.compile(r"^m([0-9A-Fa-f]+)$")


def declared_fields(struct, structs):
    """The named, non-padding fields of a struct: [{'offset', 'size', 'type', 'name', 'conflicts': [...]}], or None when its layout is not known."""
    lay = layout(struct, structs)
    if lay is None:
        return None
    out = []
    for off, size, typ, name, elem in lay[0]:
        if re.match(r"^_?pad", name) or name.startswith("unk_pad"):
            continue
        conflicts = []
        m = NAME_OFFSET.match(name)
        if m and int(m.group(1), 16) != off:
            conflicts.append("name %s says offset 0x%X, the layout puts it at 0x%X" % (name, int(m.group(1), 16), off))
        out.append({"offset": off, "size": size, "elem": elem, "type": typ, "name": name, "conflicts": conflicts})
    return out


def first_param_types(text, addr):
    """The struct names a function's first parameter stands for in the source: [(name, via)] with via 'parameter' or 'cast'."""
    text = strip_comments(text)
    fn = re.search(r"\b\w*%s\w*\s*\(\s*(?:const\s+)?(\w+)\s*\*\s*(\w+)" % re.escape(addr.upper().lstrip("0") or "0"), text)
    if not fn:
        fn = re.search(r"\b\w*%s\w*\s*\(\s*(?:const\s+)?(\w+)\s*\*\s*(\w+)" % re.escape(addr.upper()), text, flags=re.I)
    if not fn:
        return []
    typ, param = fn.group(1), fn.group(2)
    out = [(typ, "parameter")]
    body = text[fn.end():]
    brace = body.find("{")
    if brace >= 0:
        end = match_brace(body, brace)
        body = body[brace:end + 1 if end > 0 else None]
        for c in re.finditer(r"\(\s*(?:const\s+)?(\w+)\s*\*\s*\)\s*(?:\w+\s*\(\s*)?%s\b" % re.escape(param), body):
            if c.group(1) not in [t for t, _ in out]:
                out.append((c.group(1), "cast"))
    return out


# ---- accessed fields: the machine code ----

LOAD_W = {"ldr": 4, "ldrb": 1, "ldrsb": 1, "ldrh": 2, "ldrsh": 2, "ldrd": 8, "str": 4, "strb": 1, "strh": 2, "strd": 8}


def mnemonic_width(mn, regs_text=""):
    """('read'|'write', width) for a load or store mnemonic (condition codes ignored), or None."""
    base = re.sub(r"(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)$", "", mn)
    if base in LOAD_W:
        return ("read" if base.startswith("ld") else "write"), LOAD_W[base]
    for cand in (mn, base):
        if cand in LOAD_W:
            return ("read" if cand.startswith("ld") else "write"), LOAD_W[cand]
    for pre, kind in (("vldr", "read"), ("vstr", "write")):
        if mn.startswith(pre):
            w = 8 if regs_text.strip().startswith("d") else 4
            return kind, w
    return None


def accesses(code, address):
    """Loads and stores through `this` in the machine code of one function: [(offset, width, 'read'|'write'|'address')].
    `this` is r0 at entry; a register copied from it by mov (or add with 0) is `this` too until it is written otherwise."""
    from capstone import CS_ARCH_ARM, CS_MODE_ARM, CS_OP_IMM, CS_OP_MEM, CS_OP_REG, Cs
    from capstone import arm_const as A
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    this = {A.ARM_REG_R0}
    out = []
    for ins in md.disasm(code, address):
        mn = ins.mnemonic
        ops = ins.operands
        mem = [o for o in ops if o.type == CS_OP_MEM]
        w = mnemonic_width(mn, ins.op_str)
        if mem and w and mem[0].mem.base in this and mem[0].mem.index == 0:
            out.append((mem[0].mem.disp, w[1], w[0]))
        written = set()
        if ops and ops[0].type == CS_OP_REG and not mn.startswith(("str", "cmp", "cmn", "tst", "teq", "b", "vstr", "push")):
            written.add(ops[0].reg)
        base = re.sub(r"(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)$", "", mn)
        if base in ("mov", "add", "sub") and len(ops) >= 2 and ops[0].type == CS_OP_REG:
            src = ops[1]
            if base == "mov" and src.type == CS_OP_REG and src.reg in this and len(ops) == 2:
                this.add(ops[0].reg)
                continue
            if base == "add" and src.type == CS_OP_REG and src.reg in this and len(ops) == 3 and ops[2].type == CS_OP_IMM:
                if ops[2].imm:
                    out.append((ops[2].imm, 0, "address"))
                    this.discard(ops[0].reg)
                else:
                    this.add(ops[0].reg)
                continue
        for r in written:
            this.discard(r)
        if mn.startswith(("bl", "blx")):
            this -= {A.ARM_REG_R0, A.ARM_REG_R1, A.ARM_REG_R2, A.ARM_REG_R3, A.ARM_REG_R12}
    return out


# ---- the classes: vtables and their installers ----

def literal_loads(words, base=TEXT):
    """{pool address: [(instruction address, destination register)]} for every `ldr rd, [pc, #imm]` of the text."""
    out = collections.defaultdict(list)
    for i, w in enumerate(words):
        if (w & 0x0F7F0000) == 0x051F0000 and (w >> 28) != 0xF:
            a = base + 4 * i
            imm = w & 0xFFF
            pool = a + 8 + (imm if (w >> 23) & 1 else -imm)
            out[pool].append((a, (w >> 12) & 0xF))
    return out


def installers(words, starts, vptr, loads_by_pool, pool_index):
    """The functions that load the vtable address `vptr` and store a register at offset 0 of something after it:
    [(function start, instruction address of the load, store found)]."""
    out = []
    for pool in pool_index.get(vptr, ()):
        for a, rd in loads_by_pool.get(pool, ()):
            k = bisect.bisect_right(starts, a) - 1
            if k < 0:
                continue
            fn = starts[k]
            end = starts[k + 1] if k + 1 < len(starts) else TEXT + TEXT_SIZE
            stored = False
            for pc in range(a + 4, min(a + 4 * 24, end), 4):
                w = words[(pc - TEXT) // 4]
                # str rd, [rn]  (cond any, immediate offset 0, no write-back)
                if (w & 0x0FF00FFF) == 0x05800000 and ((w >> 12) & 0xF) == rd:
                    stored = True
                    break
            out.append((fn, a, stored))
    return out


class Class:
    def __init__(self, vptr, slots):
        self.vptr = vptr                 # the address constructors store (the table's start)
        self.slots = slots               # [(slot address, function)]
        self.installers = []             # [(function, load address, store found)]
        self.methods = collections.OrderedDict()   # function -> why it is a method: 'slot N' / 'installer'
        self.fields = {}                 # offset -> field record


def build_classes(data, words):
    """The classes the tables and their installers show: vtables whose start address is loaded by code that stores it."""
    starts = sorted(int(a, 16) for a in data.inventory)
    loads = literal_loads(words)
    pool_index = collections.defaultdict(list)
    for pool in loads:
        if TEXT <= pool < TEXT + TEXT_SIZE:
            pool_index[words[(pool - TEXT) // 4]].append(pool)
    classes, by_vptr = [], {}
    for table in data.tables:
        first = table[0][0]
        for vptr in (first - 8, first - 4, first):     # the vtable starts before its first function slot: two header words
            inst = installers(words, starts, vptr, loads, pool_index)
            if inst:
                if vptr in by_vptr:          # the table's later part: one class, its slots joined
                    by_vptr[vptr].slots = sorted(by_vptr[vptr].slots + table)
                else:
                    c = Class(vptr, table)
                    c.installers = inst
                    classes.append(c)
                    by_vptr[vptr] = c
                break
    return classes, starts


def collect(data, code, classes, only=None):
    """Fill every class's fields from the machine code and upstream's declarations. Returns the conflicts' count."""
    structs_cache = {}
    n_conflicts = 0
    for c in classes:
        if only and "%08X" % c.vptr not in only:
            continue
        for i, (_, fn) in enumerate(c.slots):
            c.methods.setdefault(fn, "slot %d" % i)
        for fn, _, _ in c.installers:
            c.methods.setdefault("%08X" % fn, "installer")
        fields = collections.defaultdict(lambda: {"declared": [], "accessed": collections.defaultdict(set), "structs": set()})
        for fn, why in c.methods.items():
            inv = data.inventory.get(fn)
            size = int(inv["size"]) if inv else 0
            if size and code is not None:
                off = int(fn, 16) - TEXT
                for o, w, kind in accesses(code[off:off + size], int(fn, 16)):
                    if o < 0:
                        continue
                    fields[o]["accessed"][(w, kind)].add(fn)
            src = (inv or {}).get("upstream_source", "")
            path = os.path.join(data.upstream, src) if src else ""
            if src and os.path.isfile(path):
                if path not in structs_cache:
                    text = open(path, encoding="utf-8", errors="replace").read()
                    structs_cache[path] = (text, parse_structs(text))
                text, structs = structs_cache[path]
                for sname, via in first_param_types(text, fn):
                    s = structs.get(sname)
                    if not s:
                        continue
                    df = declared_fields(s, structs)
                    if df is None:
                        continue
                    for f in df:
                        fields[f["offset"]]["declared"].append((f, sname, via, fn, src))
                        fields[f["offset"]]["structs"].add(sname)
        c.fields = dict(fields)
    return n_conflicts


def merge_row(offset, rec):
    """One output row for an offset: what was declared and accessed, the confidence and the conflicts."""
    declared, accessed = rec["declared"], rec["accessed"]
    sizes = sorted({f["size"] for f, *_ in declared})
    elems = sorted({f["elem"] for f, *_ in declared if f["elem"] > 0})      # one element's width: what an access compares with
    known = sorted({s for s in sizes if s > 0})
    types = sorted({f["type"] for f, *_ in declared})
    names = sorted({f["name"] for f, *_ in declared})
    widths = sorted({w for (w, k) in accessed if w})
    readers = sorted({fn for (w, k), fs in accessed.items() if k == "read" for fn in fs})
    writers = sorted({fn for (w, k), fs in accessed.items() if k == "write" for fn in fs})
    addr_taken = sorted({fn for (w, k), fs in accessed.items() if k == "address" for fn in fs})
    conflicts = []
    for f, *_ in declared:
        conflicts += f["conflicts"]
    if len(known) > 1:
        conflicts.append("declared sizes differ: %s" % "/".join(str(s) for s in known))
    real_names = [n for n in names if not NAME_OFFSET.match(n)]
    if len(real_names) > 1:
        conflicts.append("declared names differ: %s" % "/".join(real_names))
    if declared and widths and len(elems) == 1 and not (set(widths) & set(elems)) and elems[0] <= 8:
        conflicts.append("accessed with width %s, declared %s" % ("/".join(map(str, widths)), elems[0]))
    if len(widths) > 1 and not declared:
        conflicts.append("accessed with several widths: %s" % "/".join(map(str, widths)))
    via_param = any(via == "parameter" for _, _, via, _, _ in declared)
    if declared and widths and not conflicts and via_param:
        conf = "high"
    elif declared and (widths or via_param) and not conflicts:
        conf = "medium"
    elif declared or len(readers) + len(writers) > 1:
        conf = "low"
    else:
        conf = "single access" if accessed else "none"
    return {"offset": "0x%X" % offset, "width": "/".join(map(str, sizes or widths)) or "-", "types": ",".join(types) or "-",
            "names": ",".join(names) or "-", "readers": ",".join(readers) or "-", "writers": ",".join(writers) or "-",
            "address_taken_by": ",".join(addr_taken) or "-", "structs": ",".join(sorted(rec["structs"])) or "-",
            "sources": ",".join(sorted({src for *_, src in declared})) or "-", "confidence": conf, "conflicts": "; ".join(conflicts) or "-"}


FIELD_COLS = ["class", "offset", "width", "types", "names", "readers", "writers", "address_taken_by", "structs", "sources", "confidence", "conflicts"]
CLASS_COLS = ["class", "vtable_slots", "methods", "installers", "fields", "conflicted_fields"]


def write_atlas(classes, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    with open(os.path.join(out_dir, "fields.tsv"), "w") as ff, open(os.path.join(out_dir, "classes.tsv"), "w") as cf:
        ff.write("\t".join(FIELD_COLS) + "\n")
        cf.write("\t".join(CLASS_COLS) + "\n")
        for c in sorted(classes, key=lambda x: x.vptr):
            if not c.fields and not c.methods:
                continue
            rows = [merge_row(o, c.fields[o]) for o in sorted(c.fields)]
            for r in rows:
                r["class"] = "%08X" % c.vptr
                ff.write("\t".join(r[k] for k in FIELD_COLS) + "\n")
            cf.write("\t".join([
                "%08X" % c.vptr, str(len(c.slots)), str(len(c.methods)),
                ",".join("%08X%s" % (fn, "" if st else "?") for fn, _, st in c.installers), str(len(rows)),
                str(sum(1 for r in rows if r["conflicts"] != "-"))]) + "\n")


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--out", required=True, help="folder for classes.tsv and fields.tsv")
    ap.add_argument("--only", default="", help="comma-separated vtable addresses")
    a = ap.parse_args(argv)
    data = ref.Data()
    if not os.path.isfile(data.code_bin):
        raise SystemExit("no code.bin at %s (ALBW_CODE_BIN names it)" % data.code_bin)
    code = open(data.code_bin, "rb").read()
    words = struct.unpack("<%dI" % (TEXT_SIZE // 4), code[:TEXT_SIZE])
    classes, _ = build_classes(data, words)
    only = {x.upper() for x in a.only.split(",") if x}
    collect(data, code, classes, only or None)
    if only:
        classes = [c for c in classes if "%08X" % c.vptr in only]
    write_atlas(classes, a.out)
    print("%d classes (a vtable and a function that installs it); written to %s" % (len(classes), a.out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
