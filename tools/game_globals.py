#!/usr/bin/env python3
"""Which game globals upstream's pointer-free functions may use before the 64-bit plan (decision #846), and which functions use
only those.

    python3 tools/game_globals.py POINTER_LAYOUT.json BUILD_DIR [--tsv shared/game_globals.tsv] [--users shared/global_users.tsv]
                                  [--json-out OUT.json] [--md OUT.md]

POINTER_LAYOUT.json is tools/pointer_layout.py's output and BUILD_DIR the configured native build it measured
(compile_commands.json). #846 allows a global read or written by name that holds no pointer and whose address is never
stored, defined once in src/game/globals with its 3DS address. For every source in the free class that uses data
(`globals` in the JSON), this decides each global and each function (docs/upstream-linked.md, "Globals"):

- From the source's IR (x86-64, -O1, as tools/pointer_layout.py compiles it): every use of the global is a load or a store
  of the global itself or of a constant offset into it, of an integer or float type (no pointer type), and the global's
  declared type holds no pointer. Anything else (its address passed, returned, stored, compared, cast to an integer, indexed
  by a variable, or a pointer loaded from it) leaves the global out. The bytes reached are the offset and width of each load
  and store; a global's span is the most any source reaches.
- From the name: eight hex digits in the symbol give the global's 3DS address, which must be in the original's data or BSS
  (read-only data is the game's, read from the player's copy, and is not a game global; the 3DS's system pages are not the
  game's). A source that defines the global itself (rather than declaring it) leaves it out: one definition only.
- From the original's machine code: in each function that uses it, every register loaded with an address inside the global
  from a literal pool is only ever the base of a load or store with an immediate offset (or of an add of a constant whose
  result is used the same way), never stored, passed in r0-r3 to a call, moved or compared. A forward data flow over the
  function's blocks decides it.
- From the original's start-up: every static constructor in the original's list (self-relative words at 0x006FD2C0, 1,230
  of them, called in order before the game starts) is run in Unicorn, and the bytes each writes are recorded. A global's
  initializers are the constructors that write its span; one that cannot run in Unicorn (it calls the system) and refers to
  the global leaves it out. Its words as loaded and after start-up must not look like addresses into the game's memory.
- Two globals whose spans overlap are left out (two names of one storage need one definition).

A function qualifies when every global its source uses qualifies and its machine code passes; tools/upstream_batch.py reads
the JSON (--globals). The TSV lists every global with its span, region, symbols, initializers, users and verdict; --users
lists every function that uses data with its verdict ("ok", or why not).
"""
import argparse
import collections
import concurrent.futures
import json
import os
import re
import struct
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import upstream_root  # noqa: E402
sys.path.insert(0, os.path.join(ROOT, "tests", "differential"))
import pointer_layout   # noqa: E402

BASE = 0x100000
DATA, DATA_END, BSS_END = 0x6FF000, 0x6FF000 + 166384, 0x6FF000 + 166384 + 555588   # arm_original's segments
GAME_END = BSS_END
INIT_LIST = 0x006FD2C0, 1230            # the static constructors: self-relative words, in the order they are called
WIDTH = {"i1": 1, "i8": 1, "i16": 2, "i32": 4, "i64": 8, "float": 4, "double": 8}


def code_bin():
    return open(os.environ.get("ALBW_CODE_BIN", os.path.join(ROOT, "code.bin")), "rb").read()


def width(t):
    t = t.strip()
    if t in WIDTH:
        return WIDTH[t]
    m = re.match(r"<(\d+) x (\w+)>$", t)
    if m and m.group(2) in WIDTH:
        return int(m.group(1)) * WIDTH[m.group(2)]
    return None


def address_in(name):
    m = re.findall(r"(?<![0-9A-Fa-f])([0-9A-Fa-f]{8})(?![0-9A-Fa-f])", name)
    return int(m[0], 16) if len(set(x.upper() for x in m)) == 1 else None


def copy_offset(args, e):
    """The offset into the global of a memcpy or memmove argument that is the global itself or a constant offset into it."""
    for arg in pointer_layout.split_top(args):
        if re.search(e, arg):
            m = re.search(r"getelementptr (?:inbounds )?(?:nuw )?\(i8, ptr " + e + r", i64 (-?\d+)\)\s*$", arg)
            if m:
                return int(m.group(1))
            return 0 if re.search(r"ptr (?:[\w()]+ )*" + e + r"\s*$", arg) else None
    return None


def ir_globals(text):
    """{symbol: {'kind', 'access': [(offset, width)], 'bad': why or None}} for each writable or external datum the module
    uses."""
    ptypes = pointer_layout.ptr_types(text)
    decl = {}
    for line in text.splitlines():
        m = re.match(r'^@"?([^"\s=]+)"? = (.*)$', line)
        if m and not re.search(r"\b(alias|ifunc)\b", m.group(2).split("(")[0]):
            rest = m.group(2)
            if re.search(r"\bexternal\b", rest) or re.search(r"\bglobal\b", rest.split("[")[0].split("{")[0]):
                decl[m.group(1)] = rest
    body = [l for l in text.splitlines() if not l.startswith(("@", "declare", "attributes", "!", ";", "source_filename", "target "))]
    out = {}
    for g, d in decl.items():
        e = r'@"?' + re.escape(g) + r'"?(?![\w.$])'
        ref = r'(?:' + e + r'|getelementptr (?:inbounds )?(?:nuw )?\(i8, ptr ' + e + r', i64 (-?\d+)\))'
        access, bad, used = [], None, False
        for line in body:
            n = len(re.findall(e, line))
            if not n:
                continue
            used = True
            if line.startswith("define"):
                bad = bad or "named in a function's signature"
                continue
            m = re.search(r"= load (?:volatile )?([^,]+), ptr " + ref + r"(?:,|$)", line)
            if not m:
                m = re.match(r"\s*store (?:volatile )?(\S+|<[^>]+>) [^,]+, ptr " + ref + r"(?:,|$)", line)
            mc = re.search(r"call void @llvm\.mem(?:cpy|move)[\w.]*\((.*), i64 (\d+), i1 (?:false|true)\)", line)
            if mc and n == 1:
                off = copy_offset(mc.group(1), e)
                if off is not None:
                    access.append((off, int(mc.group(2))))      # a copy of a constant size to or from it: its bytes, by name
                    continue
            if m and n == 1:
                w = width(m.group(1))
                if w is None:
                    bad = bad or "a %s loaded or stored through it" % m.group(1).strip()
                else:
                    access.append((int(m.group(2) or 0), w))
                continue
            bad = bad or ("its address passed to a call" if re.search(r"\bcall\b", line) else
                          "its address returned" if re.match(r"\s*ret ptr", line) else
                          "its address stored" if re.match(r"\s*store ptr", line) else
                          "its address cast to an integer" if "ptrtoint" in line else
                          "indexed by a variable" if re.search(r"= getelementptr", line) else
                          "its address used otherwise")
        if not used:
            continue
        kind = "external" if re.search(r"\bexternal\b", d) else "defined"
        ty = re.split(r"\b(?:global|constant) ", d, maxsplit=1)[-1].split(", align")[0].strip()
        if kind == "defined":
            bad = bad or "defined by the source itself"
        if re.search(r"\bconstant\b", d.split("[")[0].split("{")[0]):
            bad = bad or "declared constant (read-only data)"
        if ty == "ptr" or ty in ptypes or re.search(r"\bptr\b", ty):
            bad = bad or "its declared type holds a pointer"
        out[g] = {"kind": kind, "access": access, "bad": bad}
    return out


# --- the original's machine code ---

def function_ranges():
    inv = []
    with open(os.path.join(ROOT, "docs", "port-inventory.tsv")) as f:
        next(f)
        for line in f:
            c = line.split("\t")
            inv.append((int(c[0], 16), int(c[1])))
    return dict(inv)


class Machine:
    def __init__(self, code):
        from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
        self.code = code
        self.md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
        self.md.detail = True

    def insns(self, addr, size):
        import leaf_candidates
        lits = {x for x in leaf_candidates.literal_words(self.md, self.code, addr, addr + size) if addr <= x < addr + size}
        out = []
        for pc in range(addr, addr + size, 4):
            if pc in lits:
                continue
            got = list(self.md.disasm(self.code[pc - BASE:pc - BASE + 4], pc))
            if got:
                out.append(got[0])
        return out

    def escapes(self, addr, size, spans, arity):
        """Why the function's code does something with a global's address other than load or store through it, or None.
        `spans` are (address, size) of the globals the source uses; `arity` gives, for a callee's address, how many of r0-r3
        it takes (from the source's declaration of it; four when unknown): a register past those is dead at the call."""
        from capstone.arm import ARM_OP_MEM, ARM_OP_REG, ARM_REG_PC, ARM_CC_AL
        ins = self.insns(addr, size)
        if not ins:
            return None
        idx = {i.address: k for k, i in enumerate(ins)}
        name = ins[0].reg_name

        def inside(v):
            return any(a <= v < a + s for a, s in spans)

        def literal(i):
            if i.mnemonic.startswith("ldr") and i.mnemonic in ("ldr",) and len(i.operands) == 2 and i.operands[1].type == ARM_OP_MEM \
                    and i.operands[1].mem.base == ARM_REG_PC and i.operands[1].mem.index == 0:
                at = i.address + 8 + i.operands[1].mem.disp
                if BASE <= at < BASE + len(self.code) - 3:
                    return struct.unpack_from("<I", self.code, at - BASE)[0]
            return None

        # blocks: leaders at the start, branch targets and after branches
        leaders = {ins[0].address}
        for k, i in enumerate(ins):
            if i.group(1) or i.mnemonic.startswith(("b", "bx")) and not i.mnemonic.startswith(("bic", "bfc", "bfi")):
                for op in i.operands:
                    if op.type == 2 and addr <= op.imm < addr + size:     # ARM_OP_IMM
                        leaders.add(op.imm)
                if k + 1 < len(ins):
                    leaders.add(ins[k + 1].address)
        order = sorted(a for a in leaders if a in idx)
        blocks = {}
        for n, a in enumerate(order):
            end = order[n + 1] if n + 1 < len(order) else ins[-1].address + 4
            blocks[a] = [i for i in ins[idx[a]:] if i.address < end]
        succ = {}
        for a, b in blocks.items():
            last = b[-1]
            s = []
            is_branch = last.mnemonic.startswith("b") and not last.mnemonic.startswith(("bic", "bfc", "bfi", "bl", "bkpt"))
            for op in last.operands:
                if is_branch and op.type == 2 and op.imm in blocks:
                    s.append(op.imm)
            ret = (last.mnemonic.startswith(("bx", "pop", "ldm")) and "pc" in last.op_str) or last.mnemonic in ("b", "bx")
            if not ret or last.cc != ARM_CC_AL:
                nxt = last.address + 4
                if nxt in blocks:
                    s.append(nxt)
            succ[a] = s
        why = []

        def step(i, tracked):
            """Transfer one instruction; tracked: set of register ids holding an address in a global."""
            regs_r, regs_w = i.regs_access()
            mem = [op for op in i.operands if op.type == ARM_OP_MEM]
            v = literal(i)
            m = i.mnemonic
            if v is not None:
                w = i.operands[0].reg
                if inside(v):
                    return tracked | {w}
                return tracked - {w}
            used = set(regs_r) & tracked
            if used:
                ok = False
                if mem and m.startswith(("ldr", "str", "vldr", "vstr")) and mem[0].mem.base in used and mem[0].mem.index == 0:
                    data = [op.reg for op in i.operands if op.type == ARM_OP_REG]
                    stored = m.startswith(("str", "vstr")) and set(data) & tracked
                    if not stored and (set(regs_r) & tracked) <= {mem[0].mem.base}:
                        ok = True
                elif m.startswith(("ldm", "vldm")) and i.operands[0].reg in used and (set(regs_r) & tracked) == {i.operands[0].reg}:
                    ok = True
                elif m in ("add", "sub") and len(i.operands) == 3 and i.operands[2].type == 2 and i.operands[1].reg in used:
                    if i.cc == ARM_CC_AL:
                        return tracked | {i.operands[0].reg}
                    return tracked | {i.operands[0].reg}
                if not ok:
                    why.append("%08X %s %s uses %s" % (i.address, m, i.op_str, ",".join(name(r) for r in used)))
                    return tracked
            if i.group(1) or m.startswith(("bl", "blx")) and not m.startswith("bic"):   # a call: r0-r3 passed, then clobbered
                target = i.operands[0].imm if i.operands and i.operands[0].type == 2 else None
                n = arity.get(target, 4)
                args = {r for r in tracked if name(r) in ("r0", "r1", "r2", "r3")[:n]}
                if m.startswith("bl") and args:
                    why.append("%08X %s with a global's address in %s" % (i.address, m, ",".join(name(r) for r in args)))
                if m.startswith("bl"):
                    return {r for r in tracked if name(r) not in ("r0", "r1", "r2", "r3", "r12", "lr")}
            if m.startswith("b") and not m.startswith(("bl", "bic", "bfc", "bfi", "bkpt", "bx")) and i.operands \
                    and i.operands[0].type == 2 and not addr <= i.operands[0].imm < addr + size:   # a tail call
                n = arity.get(i.operands[0].imm, 4)
                args = {r for r in tracked if name(r) in ("r0", "r1", "r2", "r3")[:n]}
                if args:
                    why.append("%08X tail call with a global's address in %s" % (i.address, ",".join(name(r) for r in args)))
            if ((m.startswith("bx") and "lr" in i.op_str) or (m.startswith(("pop", "ldm")) and "pc" in i.op_str)) \
                    and {r for r in tracked if name(r) == "r0"}:
                why.append("%08X returns with a global's address in r0" % i.address)
            if i.cc == ARM_CC_AL:
                return tracked - set(regs_w)
            return tracked

        state = {a: set() for a in blocks}
        work = [order[0]]
        seen_in = {order[0]: frozenset()}
        while work:
            a = work.pop()
            t = set(seen_in[a])
            for i in blocks[a]:
                t = step(i, t)
            for s in succ[a]:
                new = frozenset(seen_in.get(s, frozenset()) | t)
                if s not in seen_in or new != seen_in[s]:
                    seen_in[s] = new
                    work.append(s)
        return why[0] if why else None


# --- start-up ---

def constructors(code):
    first, n = INIT_LIST
    return [(first + 4 * k + struct.unpack_from("<I", code, first + 4 * k - BASE)[0]) & 0xFFFFFFFF for k in range(n)]


def run_constructors(code, o=None):
    """Run the original's static constructors in order in Unicorn (`o`, an arm_original.Original, or a new one): {constructor
    address: set of byte addresses it wrote in the data and BSS}, the ones that stopped (address: why), and the data and BSS
    after them all. The caller puts back what it needs: the constructors leave their writes in `o`'s memory."""
    import arm_original as AO
    from unicorn import UC_HOOK_MEM_WRITE
    o = o or AO.Original()
    ctors = constructors(code)
    writes = collections.defaultdict(set)
    cur = [None]

    def hook(uc, access, a, size, value, user):
        if DATA <= a < BSS_END:
            writes[cur[0]].update(range(a, a + size))
    h = o.uc.hook_add(UC_HOOK_MEM_WRITE, hook)
    stopped = {}
    for c in ctors:
        cur[0] = c
        try:
            o.call(c, max_instructions=500_000)
        except RuntimeError as e:
            stopped[c] = str(e).split(":")[1].strip() if ":" in str(e) else str(e)
    o.uc.hook_del(h)
    after = o.read(DATA, BSS_END - DATA)
    return ctors, writes, stopped, after


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("json")
    ap.add_argument("build")
    ap.add_argument("--tsv", default=os.path.join(ROOT, "shared", "game_globals.tsv"))
    ap.add_argument("--users", default=os.path.join(ROOT, "shared", "global_users.tsv"))
    ap.add_argument("--json-out", dest="json_out")
    ap.add_argument("--md")
    ap.add_argument("--jobs", type=int, default=10)
    a = ap.parse_args()
    funcs = json.load(open(a.json))["functions"]
    users = {x: r for x, r in funcs.items() if r["class"] == "free" and r["globals"]}
    files = sorted({r["file"] for r in users.values()})
    entries = {os.path.relpath(os.path.normpath(e["file"]), upstream_root.UPSTREAM): e for e in pointer_layout.game_entries(a.build)}

    def one(f):
        with tempfile.TemporaryDirectory() as d:
            ir = pointer_layout.compile_ir(entries[f], pointer_layout.TARGETS[1], d)
        return f, (ir_globals(ir) if ir is not None else None)
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        per_file = dict(ex.map(one, files))

    code = code_bin()
    sizes = function_ranges()
    ctors, writes, stopped, after = run_constructors(code)
    machine = Machine(code)

    # every global named by an address, with what each source does to it
    glob = collections.defaultdict(lambda: {"symbols": set(), "span": 0, "bad": None, "users": set()})
    fwhy = {}
    for x, r in sorted(users.items()):
        facts = per_file.get(r["file"])
        if facts is None:
            fwhy[x] = "its source gives no IR"
            continue
        for g, f in facts.items():
            ga = address_in(g)
            if ga is None:
                fwhy.setdefault(x, "uses %s, which names no address" % g)
                continue
            e = glob[ga]
            e["symbols"].add(g)
            e["users"].add(x)
            if f["bad"]:
                e["bad"] = e["bad"] or "%s: %s" % (r["file"], f["bad"])
            e["span"] = max([e["span"]] + [o + w for o, w in f["access"]])
    for ga, e in glob.items():
        if e["bad"]:
            continue
        if not (DATA <= ga < BSS_END):
            e["bad"] = ("a function's local static, named for the function" if all(g.startswith(("_ZZ", "_ZGV")) for g in e["symbols"]) else
                        "read-only data" if BASE <= ga < DATA else "not in the game's memory")
        elif e["span"] == 0:
            e["bad"] = "no load or store reaches it"
        elif ga + e["span"] > (DATA_END if ga < DATA_END else BSS_END):
            e["bad"] = "its span leaves its segment"
    spans = sorted((ga, e["span"]) for ga, e in glob.items() if not e["bad"])
    for (x, s), (y, _) in zip(spans, spans[1:]):
        if y < x + s:
            glob[x]["bad"] = glob[x]["bad"] or "overlaps the global at %08X" % y
            glob[y]["bad"] = glob[y]["bad"] or "overlaps the global at %08X" % x
    for ga, e in glob.items():
        span = range(ga, ga + e["span"])
        e["inits"] = sorted(c for c in ctors if writes.get(c, set()) & set(span))
        if e["bad"]:
            continue
        for c, why in stopped.items():
            n = sizes.get(c, 0)
            lits = {struct.unpack_from("<I", code, p - BASE)[0] for p in range(c, c + n, 4)}
            if any(ga <= v < ga + e["span"] for v in lits):
                e["bad"] = "its constructor %08X does not run in Unicorn" % c
        loaded = code[ga - BASE:ga - BASE + e["span"]] if ga < DATA_END else bytes(e["span"])
        now = after[ga - DATA:ga - DATA + e["span"]]
        for words in (loaded, now):
            for k in range(0, e["span"] - 3, 4) if ga % 4 == 0 else ():
                v = struct.unpack_from("<I", words, k)[0]
                if BASE <= v < GAME_END:
                    e["bad"] = e["bad"] or "a word that looks like an address (%08X at +%d)" % (v, k)
    for x, r in sorted(users.items()):
        if x in fwhy:
            continue
        facts = per_file[r["file"]]
        mine = [(address_in(g), g) for g in facts]
        bad = [glob[ga]["bad"] for ga, g in mine if glob[ga]["bad"]]
        if bad:
            fwhy[x] = "uses a global left out: " + bad[0]
            continue
        arity = {}
        for cname, sig in r.get("callee_types", {}).items():
            ca = address_in(cname)
            m = re.search(r"func_([0-9A-Fa-f]{8})", cname)      # a mangled method name: E follows the address
            ca = int(m.group(1), 16) if m else ca
            if ca is not None:
                arity[ca] = sum(1 for t in sig["params"] if t.split()[0] != "float")
        esc = machine.escapes(int(x, 16), sizes[int(x, 16)], [(ga, glob[ga]["span"]) for ga, g in mine], arity)
        fwhy[x] = ("its machine code uses a global's address: " + esc) if esc else "ok"

    with open(a.tsv, "w") as f:
        f.write("# game globals that upstream's pointer-free functions use, and whether they qualify under #846 (tools/game_globals.py; "
                "docs/upstream-linked.md, \"Globals\")\n")
        f.write("address\tspan\tregion\tsymbols\tinitializers\tusers\tverdict\n")
        for ga in sorted(glob):
            e = glob[ga]
            region = "data" if DATA <= ga < DATA_END else "bss" if DATA_END <= ga < BSS_END else "rodata" if BASE <= ga < DATA else "other"
            f.write("\t".join(["%08X" % ga, str(e["span"]), region, ",".join(sorted(e["symbols"])),
                               ",".join("%08X" % c for c in e["inits"]) or "-", str(len(e["users"])), e["bad"] or "ok"]) + "\n")
    with open(a.users, "w") as f:
        f.write("# upstream's free-class functions that use data, and whether every global they use qualifies under #846 "
                "(tools/game_globals.py; docs/upstream-linked.md, \"Globals\")\naddress\tverdict\n")
        for x in sorted(fwhy):
            f.write("%s\t%s\n" % (x, fwhy[x]))
    if a.json_out:
        json.dump({"functions": {x: {"verdict": w, "globals": sorted("%s=%08X" % (g, address_in(g)) for g in (per_file.get(users[x]["file"]) or {})
                                                                     if address_in(g) is not None)} for x, w in fwhy.items()},
                   "stopped": {"%08X" % c: w for c, w in stopped.items()}}, open(a.json_out, "w"), indent=0, sort_keys=True)
    ok_g = [ga for ga, e in glob.items() if not e["bad"]]
    reasons = collections.Counter(re.sub(r"^src/\S+: ", "", e["bad"]).split(" (")[0] for e in glob.values() if e["bad"])
    freasons = collections.Counter(re.sub(r"[0-9A-F]{8}.*", "X", w.split(": ", 1)[0] + (": " + re.sub(r"^src/\S+: ", "", w.split(": ", 1)[1]) if ": " in w else ""))
                                   for w in fwhy.values())
    lines = ["Free-class functions using data: %d; their globals named by an address: %d; qualifying: %d." % (len(users), len(glob), len(ok_g)),
             "Functions whose globals and machine code all qualify: %d." % sum(1 for w in fwhy.values() if w == "ok"),
             "Static constructors run: %d; stopped in Unicorn: %d (%s)." % (len(ctors), len(stopped), ", ".join("%08X" % c for c in sorted(stopped))),
             "", "Globals left out, by the first reason:", ""] + ["- %s: %d" % kv for kv in reasons.most_common()]
    lines += ["", "Functions, by verdict:", ""] + ["- %s: %d" % kv for kv in freasons.most_common(25)]
    text = "\n".join(lines)
    print(text)
    if a.md:
        open(a.md, "w").write(text + "\n")


if __name__ == "__main__":
    main()
