#!/usr/bin/env python3
"""Build docs/port-inventory.tsv and docs/inventory.md: every function, its size, its state
and its subsystem, with the evidence for the subsystem.

    python3 tools/inventory.py [--analysis DIR] [--out-tsv FILE] [--out-md FILE]

Inputs (all addresses and names, no game bytes): funcs.json (function starts), functions.json
(upstream's status and source path), shared/symbols.jsonl (names), shared/sdk_areas.tsv (areas
from albw-native), and the Ghidra exports in analysis-output/ (functions.tsv, edges.txt), which
come from the player's own code.bin and are git-ignored.

A subsystem is only given where evidence says so; everything else stays "unknown".
Evidence kinds, strongest first (the TSV says which one decided each row):
  sdk        the function is in albw-native's SDK area list
  symbol     its name in shared/symbols.jsonl
  string     strings it uses that only one subsystem uses (see STRING_RULES)
  vtable     the other members of its class's vtable are labelled, all one subsystem
  sandwich   the nearest labelled functions before and after it, with at most SANDWICH_MAX
             functions between, agree (the linker keeps one class's methods together)
  sandwich-wide  the same with up to WIDE_MAX between: weaker, tried last
  callers    at least two functions call it and all are labelled with the same subsystem
Then the labels are decided again with two more kinds fixed first, so that no sandwich carries a label across them:
  range      a known run of code (RANGE_RULES: the NPCs, the shared solver, the pickups), where the first pass said
             player or nothing
  actor-base the first pass said player only by propagation, but the function sits in the vtables of two or more
             classes: base-class code many actors share, not Link's (ALBW-197)
"""
import argparse
import collections
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import port_progress  # noqa: E402
import starts as start_list  # noqa: E402
import upstream_root  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LABELS = ["engine", "graphics-code", "player", "actor-base", "shared", "enemies", "npcs", "objects", "world",
          "game-ui", "sdk/system", "sound-lib", "crt/runtime"]
NO_VOTE = {"actor-base", "shared"}   # say nothing about a class: not counted in a vtable's vote

# Runs of code a survey named (first and last function start, inclusive): label, why. They replace only a first-pass
# label of player or none, so a function with its own evidence for another subsystem keeps it.
RANGE_RULES = [
    (0x0060B7D8, 0x0063AB84, "npcs", "upstream's NpcBase and Npc<> template (npc_state_tmpl.h), ALBW-197"),
    (0x001EA96C, 0x001EA96C, "shared", "one 80,724-byte function called from enemies and others, ALBW-197"),
    (0x004DA300, 0x004E8900, "objects", "the pickup objects (heart, rupee, fairy), ALBW-197"),
]
SANDWICH_MAX = 12  # unlabelled functions allowed between two agreeing labelled neighbors
MAX_SHARED = 20    # a function with this many callers or more is a shared helper: neighbors say nothing
MIN_CALLERS = 2    # a single caller says too little (held-out precision about half)
WIDE_MAX = 40      # the same, as the weaker "sandwich-wide" evidence, tried last

SDK_AREA = {  # albw-native area -> our label (None: not evidence)
    "math": "engine", "os-memory/heap": "engine", "framework": "engine",
    "crt/libc": "crt/runtime",
    "gfx-middleware": "graphics-code",
    "snd/dsp": "sound-lib",
    "gsp/graphics": "sdk/system", "os-threads/sync": "sdk/system", "fs": "sdk/system",
    "apt": "sdk/system", "hid": "sdk/system", "cfg": "sdk/system", "time": "sdk/system",
    "system-other": "sdk/system",
    "game": None, "other/unknown": None,
}

# Names (shared/symbols.jsonl): first matching rule wins.
SYMBOL_RULES = [
    ("player", r"^(void |bool |s32 |u32 )?(Player|Link)\b"),
    ("enemies", r"(Enemy|Boss|Gimos|GueldMan|Moldworm|Kokko)"),
    ("sound-lib", r"(SndObj|SoundMgr|Sound)"),
    ("engine", r"^(void |bool |s32 |u32 |const )?(sead::|StateMgr|operator (new|delete)|checkDerivedRuntimeType|__cxa)"),
    ("graphics-code", r"\bModel\w*(\(\*[^)]*\))?::|\bShader\w*::"),
]

# Strings: identifiers that mark one subsystem. A function's votes are counted; ties are unknown.
STRING_RULES = [
    ("game-ui", r"^([NLTP]_\w+_\d\d|Touch(On|Decide)|UIMgr\w*|\w+\.bc?flyt|\w+\.bc?lan)$"),
    ("objects", r"^SE_PL_(HEART|RUPEE|FAIRY|LIVER)_GET$"),   # pickups play Link's get sounds (ALBW-197)
    ("player", r"^(SE_PL_\w+|Link_\w*|FlatLink\w*)$"),
    ("enemies", r"^(SE_EN_\w+|Enemy\w+|Gimos\w*|GueldMan|Moldworm)$"),
    ("npcs", r"^(Npc\w+|npc_\w+)$"),
    ("objects", r"^(SE_OBJ_\w+|Door\w*|TreasureBox\w*|Barrier\w*|Quicksand\w*|WaterSurface\w*|MapParts\w*)$"),
    ("world", r"^(Course\w*|dgn_\w+|Demo\w*|locator\w*|loc_\w+|LocationName\w*|TaskStage\w*|\w+\.msbt)$"),
    ("graphics-code", r"^(TexMtx|TexTran|TexcMap|MatAmbi|MatDiff|FieldLight|Shader\w*|dmp_\w+|\w+\.bfl)$"),
    ("sound-lib", r"^(bx(war|wsd|stm|seq|bnk)|\w+\.bcsar)$"),
    ("engine", r"^(sead\w*|ArcHeap|RootHeap|Archive|Byaml|%s/%s)$"),
    ("sdk/system", r"^(fs:|hid:|APT:|srv:|cfg:|ptm:|cecd|ndm:|ngword|\$coin|err:)\w*$"),
]
SYMBOL_RULES = [(l, re.compile(r)) for l, r in SYMBOL_RULES]
STRING_RULES = [(l, re.compile(r)) for l, r in STRING_RULES]


KINDS = ["sdk", "symbol", "string", "range", "actor-base", "vtable", "sandwich", "sandwich-wide", "callers"]
PROPAGATED = {"vtable", "sandwich", "sandwich-wide", "callers"}
NPC_REACH = {"vtable": "vtable-mates", "callers": "all callers", "sandwich": "neighbors", "sandwich-wide": "neighbors"}


def hx(a):
    return "%08X" % a


def inline_data():
    """function address (8 hex digits) -> bytes of inline data inside it (shared/inline_data.tsv)."""
    out = collections.Counter()
    path = os.path.join(ROOT, "shared", "inline_data.tsv")
    if os.path.exists(path):
        for line in open(path):
            if line.startswith(("#", "address")):
                continue
            f = line.rstrip("\n").split("\t")
            out[f[2]] += int(f[1])
    return out


def pointer_classes():
    """function address -> its pointer class, free, casts or layout (shared/pointer_classes.tsv, tools/pointer_layout.py)."""
    out = {}
    path = os.path.join(ROOT, "shared", "pointer_classes.tsv")
    if os.path.exists(path):
        for line in open(path):
            if line.startswith(("#", "address")):
                continue
            f = line.rstrip("\n").split("\t")
            out[f[0]] = f[1]
    notes = os.path.join(ROOT, "shared", "pointer_class_notes.tsv")   # free functions found to depend on the pointer size
    if os.path.exists(notes):
        for line in open(notes):
            if not line.startswith(("#", "address")):
                f = line.rstrip("\n").split("\t")
                out[f[0]] = f[1]
    return out


def load(analysis):
    starts = sorted(start_list.load())
    upstream = json.load(open(upstream_root.up("functions.json")))
    strings = {}
    for line in open(os.path.join(analysis, "functions.tsv")):
        p = line.rstrip("\n").split("\t")
        strings[int(p[0], 16)] = [s for s in p[4].split("|") if s] if len(p) > 4 else []
    calls = collections.defaultdict(set)   # callee -> callers
    vt = []
    for line in open(os.path.join(analysis, "edges.txt")):
        a, b, k = line.split()
        if a.startswith("@"):
            vt.append((int(a[1:], 16), int(b, 16)))
        elif k == "C":
            calls[int(b, 16)].add(int(a, 16))
    vt.sort()
    syms = {}
    for line in open(upstream_root.up("shared", "symbols.jsonl")):
        d = json.loads(line)
        syms[int(d["addr"], 16)] = d["name"]
    sdk = {}
    for line in open(os.path.join(ROOT, "shared", "sdk_areas.tsv")):
        if line.startswith("#"):
            continue
        a, area, _conf = line.rstrip("\n").split("\t")
        sdk[int(a, 16)] = area
    return starts, upstream, strings, calls, vt, syms, sdk


def direct_labels(starts, strings, syms, sdk):
    lab, ev = {}, {}
    fset = set(starts)
    for a, area in sdk.items():
        l = SDK_AREA.get(area)
        if l and a in fset:
            lab[a], ev[a] = l, "sdk: albw-native area '%s'" % area
    for a, name in syms.items():
        if a in lab or a not in fset:
            continue
        for l, r in SYMBOL_RULES:
            if r.search(name):
                lab[a], ev[a] = l, "symbol: %s" % re.sub(r"[\t|]", " ", name)[:60]
                break
    for a in starts:
        if a in lab:
            continue
        votes = collections.Counter()
        why = {}
        for s in strings.get(a, []):
            for l, r in STRING_RULES:
                if r.match(s):
                    votes[l] += 1
                    why.setdefault(l, s[:40])
                    break
        if votes:
            top = votes.most_common(2)
            if len(top) == 1 or top[0][1] > top[1][1]:
                lab[a], ev[a] = top[0][0], "string: %s (%d)" % (why[top[0][0]], top[0][1])
    return lab, ev


def vtable_groups(vt):
    """Consecutive vtable slots (4 bytes apart) are one class's vtable."""
    groups, cur = [], []
    for slot, fn in vt:
        if cur and slot - cur[-1][0] > 4:
            groups.append(cur)
            cur = []
        cur.append((slot, fn))
    if cur:
        groups.append(cur)
    return groups


def propagate(starts, lab, ev, calls, vt):
    fset = set(starts)
    groups = vtable_groups(vt)
    # vtable: unlabelled members take the label the rest of the table agrees on
    member_of = collections.defaultdict(list)
    for gi, g in enumerate(groups):
        for _, fn in g:
            member_of[fn].append(gi)
    changed = True
    while changed:
        changed = False
        for fn, gis in member_of.items():
            if fn in lab or fn not in fset:
                continue
            votes = collections.Counter()
            for gi in gis:
                for _, other in groups[gi]:
                    if other in lab and other != fn and lab[other] not in NO_VOTE:
                        votes[lab[other]] += 1
            if len(votes) == 1:
                l, n = votes.most_common(1)[0]
                lab[fn], ev[fn] = l, "vtable: %d labelled in its table(s) agree" % n
                changed = True
    # sandwich: neighbors before and after (nearest labelled) agree and are close
    idx = {a: i for i, a in enumerate(starts)}

    def sandwich(limit, kind, lowest):
        labelled = sorted(idx[a] for a in lab)
        new = {}
        for lo, hi in zip(labelled, labelled[1:]):
            gap = hi - lo - 1
            if lowest < gap <= limit and lab[starts[lo]] == lab[starts[hi]]:
                for i in range(lo + 1, hi):
                    if len(calls.get(starts[i], ())) >= MAX_SHARED:
                        continue
                    new[starts[i]] = (lab[starts[lo]], "%s: %d unlabelled between %s and %s"
                                      % (kind, gap, hx(starts[lo]), hx(starts[hi])))
        for a, (l, e) in new.items():
            lab[a], ev[a] = l, e

    sandwich(SANDWICH_MAX, "sandwich", 0)
    def callers():
        # every function that calls it is labelled, all the same
        changed = True
        while changed:
            changed = False
            for a in starts:
                if a in lab:
                    continue
                cs = calls.get(a)
                if cs and len(cs) >= MIN_CALLERS and all(c in lab for c in cs) and len({lab[c] for c in cs}) == 1:
                    l = lab[next(iter(cs))]
                    lab[a], ev[a] = l, "callers: all %d callers are %s" % (len(cs), l)
                    changed = True

    callers()
    sandwich(WIDE_MAX, "sandwich-wide", SANDWICH_MAX)
    callers()
    return lab, ev


def fixed_labels(starts, lab1, ev1, vt):
    """The second pass's fixed labels, from the first pass: the RANGE_RULES and actor-base (see the docstring)."""
    fixed = {}
    for a in starts:
        if lab1.get(a) not in (None, "player"):
            continue
        for lo, hi, l, why in RANGE_RULES:
            if lo <= a <= hi:
                fixed[a] = (l, "range: %s" % why)
                break
    tables = collections.defaultdict(set)
    for gi, g in enumerate(vtable_groups(vt)):
        for _, fn in g:
            tables[fn].add(gi)
    for a in starts:
        if a not in fixed and lab1.get(a) == "player" and ev1[a].split(":")[0] in PROPAGATED and len(tables.get(a, ())) >= 2:
            fixed[a] = ("actor-base", "actor-base: in %d classes' vtables, player only by %s" % (len(tables[a]), ev1[a].split(":")[0]))
    return fixed


def label(starts, strings, syms, sdk, calls, vt):
    """(labels, evidence, the direct labels' hold-out results): the two passes."""
    lab0, ev0 = direct_labels(starts, strings, syms, sdk)
    held = holdout(starts, lab0, ev0, calls, vt)
    lab1, ev1 = propagate(starts, dict(lab0), dict(ev0), calls, vt)
    lab, ev = dict(lab0), dict(ev0)
    for a, (l, e) in fixed_labels(starts, lab1, ev1, vt).items():
        lab[a], ev[a] = l, e
    lab, ev = propagate(starts, lab, ev, calls, vt)
    npc_runs = [(lo, hi) for lo, hi, l, _ in RANGE_RULES if l == "npcs"]
    for a in starts:   # npcs reached from the NPC range, said on the row so it can be audited (ALBW-217)
        k = ev.get(a, "").split(":")[0]
        if lab.get(a) == "npcs" and k in PROPAGATED and not any(lo <= a <= hi for lo, hi in npc_runs):
            ev[a] += "; npcs by %s, beyond the NPC range" % NPC_REACH[k]
    return lab, ev, held


def holdout(starts, lab0, ev0, calls, vt, folds=8):
    """Hide a fifth of the direct labels, propagate, and see how often each rule gets them right."""
    import random
    res = collections.defaultdict(lambda: [0, 0])
    direct = sorted(lab0)
    for seed in range(folds):
        rnd = random.Random(seed)
        hidden = set(rnd.sample(direct, len(direct) // 5))
        lab = {a: l for a, l in lab0.items() if a not in hidden}
        ev = {a: e for a, e in ev0.items() if a not in hidden}
        lab, ev = propagate(starts, lab, ev, calls, vt)
        for a in hidden:
            if a in lab:
                k = ev[a].split(":")[0]
                res[k][0] += 1
                res[k][1] += lab[a] == lab0[a]
    return res


def state_of(a, upstream):
    u = upstream.get(hx(a))
    if not u:
        return "unmatched", ""
    return u["status"], u.get("path", "")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--analysis", default=os.path.join(ROOT, "analysis-output"))
    ap.add_argument("--out-tsv", default=os.path.join(ROOT, "docs", "port-inventory.tsv"))
    ap.add_argument("--out-md", default=os.path.join(ROOT, "docs", "inventory.md"))
    a = ap.parse_args()
    starts, upstream, strings, calls, vt, syms, sdk = load(a.analysis)
    code_end = starts[-1] + 4
    lab, ev, held = label(starts, strings, syms, sdk, calls, vt)

    rows = []
    for i, s in enumerate(starts):
        size = (starts[i + 1] if i + 1 < len(starts) else code_end) - s
        st, path = state_of(s, upstream)
        rows.append((hx(s), size, st, path, lab.get(s, "unknown"), ev.get(s, "no evidence"), "", ""))
    ported = port_progress.read_ported()
    rows = [tuple(r) for r in port_progress.fill_columns([list(r) for r in rows], ported)]
    inl = inline_data()
    pcl = pointer_classes()
    kinds = start_list.load()
    falls = {hx(a): hx(b) for a, b in start_list.falls_into().items()}
    os.makedirs(os.path.dirname(a.out_tsv), exist_ok=True)
    with open(a.out_tsv, "w") as f:
        f.write("address\tsize\tupstream_status\tupstream_source\tsubsystem\tevidence\tported_where\treaching_tests"
                "\tinline_data\tpointer_class\tkind\tfalls_into\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\t%s\t%s\t%s\t%s\n" % (
                inl.get(r[0]) or "", pcl.get(r[0], ""), kinds.get(int(r[0], 16), ""), falls.get(r[0], "")))
    write_md(a.out_md, rows, held, inl)
    kinds = collections.Counter(r[5].split(":")[0] for r in rows)
    print("functions %d; labelled %d; unknown %d" % (len(rows), sum(1 for r in rows if r[4] != "unknown"),
                                                      kinds["no evidence"]))
    print("evidence:", dict(kinds))


def npc_reach_note(rows):
    reach = [r for r in rows if "beyond the NPC range" in r[5]]
    by = collections.Counter(r[5].split("; npcs by ")[1].split(",")[0] for r in reach)
    return ("- **npcs beyond the NPC range**: %s functions outside the NPC range are npcs by propagation from npcs code, "
            "nearly all of it the range (%s). Each row says so in its evidence (\"npcs by vtable-mates, beyond the NPC "
            "range\"); for example %s. Before ALBW-217 most of them were player, through the same members." % (
                format(len(reach), ","), ", ".join("%d by %s" % (n, k) for k, n in by.most_common()),
                reach[0][0] if reach else "none"))


def ported_section(rows):
    ported = port_progress.read_ported()
    size = {r[0]: r[1] for r in rows}
    sub = {r[0]: r[4] for r in rows}
    full = [a for a, p in ported.items() if p["status"] == "full"]
    kb = sum(size[a] for a in full) / 1024.0
    allkb = sum(r[1] for r in rows) / 1024.0
    out = ["", "## What we have ported", "",
           "From `docs/ported.tsv` (`tools/port_progress.py` prints the totals and per-story table). **%d functions, %.2f KB of %.0f KB (%.2f%%)** "
           "are reproduced in full: every branch, checked against the original by a differential test (the original's code in Unicorn, "
           "ours on the same inputs). A function reproduced in part is listed below and not counted." % (len(full), kb, allkb, 100 * kb / allkb), ""]
    out += ["**The rule:** a story that ports a function fills `docs/ported.tsv` in the same commit (address, `full`, where, the "
            "ledger test names, story) and runs `python3 tools/port_progress.py --fill`. Full means every branch is reproduced and "
            "checked; one branch, one table or one piece of a function is `partial` with what is missing. Our platform code that does "
            "an SDK function's job differently is `replacement`, counted apart and never as ported. A check-in's size is the KB of the "
            "story's `full` rows (`tools/port_progress.py --stories`).", "",
            "Functions and KB per story (full rows only; the story is the one whose commit added the port and its test):", "",
            "| Story | Functions | KB |", "|---|---:|---:|"]
    per = collections.OrderedDict()
    for a, p in ported.items():
        if p["status"] == "full":
            f = per.setdefault(p["story"], [0, 0])
            f[0] += 1
            f[1] += size[a]
    for k in sorted(per):
        out.append("| %s | %d | %.2f |" % (k, per[k][0], per[k][1] / 1024.0))
    out += ["", "A story's number here can differ from what its check-in claimed: ALBW-68 claimed 1.55 KB for 11 functions; 0x414730 "
            "(588 bytes) is partial and the two setters 0x413ECC and 0x414428 (140 bytes) belong to ALBW-67's tested path, so 0.84 KB "
            "counts under ALBW-68. ALBW-23's three functions are upstream's matched sources built natively and tested; "
            "ALBW-27's float helpers (`src/crt/arm_float.h`) are not game functions and have no row.", "",
            "| Partial | Where | What is missing |", "|---|---|---|"]
    for a, p in ported.items():
        if p["status"] == "partial":
            out.append("| `%s` | %s | %s |" % (a, p["ported_where"], p["note"]))
    out += ["", "**Not marked, not checked:** other game addresses appear in comments of our code (the saves and Play Coin files, the "
            "message, font, layout and region readers, the pan curve byte table 0x4140E4 inside 0x414038); they are read, tested by "
            "C++ tests or carry a FIX, and none has a differential run of the whole function or a recorded check of every path, so "
            "none is counted. **Replacements:** none is marked yet. Our mixer replaces the sound chip's work and the platform layer "
            "the SDK services (`docs/platform-replacements.md`), but no row has been tied to an address of ours; a row set to "
            "`replacement` in `docs/ported.tsv` is reported apart by `tools/port_progress.py` once one is.", ""]
    return out


def write_md(path, rows, held, inl):
    tot = collections.defaultdict(lambda: [0, 0, 0, 0])  # funcs, bytes, matched bytes, matched funcs
    for _, size, st, _, l, _, _, _ in rows:
        t = tot[l]
        t[0] += 1
        t[1] += size
        if st in ("honest", "hack"):
            t[2] += size
            t[3] += 1
    allb = sum(t[1] for t in tot.values())
    data = collections.Counter()
    for r in rows:
        data[r[4]] += inl.get(r[0], 0)
    evk = collections.defaultdict(collections.Counter)
    for r in rows:
        evk[r[4]][r[5].split(":")[0]] += 1
    out = ["# Function inventory", "",
           "Generated by `tools/inventory.py` into `docs/port-inventory.tsv` (one row per function: address, size to the "
           "next function start, upstream's status, its source path, subsystem, the evidence for it, the bytes of inline "
           "data inside it, and the pointer class of upstream's source: free, casts or layout, from `shared/pointer_classes.tsv`, "
           "`tools/pointer_layout.py`, docs/64bit.md; `free*: ...` marks a free one found to depend on the pointer size after "
           "all, `shared/pointer_class_notes.tsv`, docs/upstream-linked.md). "
           "\"Matched\" means upstream has a byte-exact source (honest or hack). Sizes are in KB of the original code.", "",
           "| Subsystem | Functions | KB | of it inline data | KB matched | KB left | Share of code |",
           "|---|---:|---:|---:|---:|---:|---:|"]
    for l in sorted(tot, key=lambda k: (k == "unknown", -tot[k][1])):
        n, b, m, _ = tot[l]
        out.append("| %s | %s | %.0f | %.1f | %.0f | %.0f | %.1f%% |" % (
            l, format(n, ","), b / 1024, data[l] / 1024, m / 1024, (b - m) / 1024, 100 * b / allb))
    n = sum(t[0] for t in tot.values())
    m = sum(t[2] for t in tot.values())
    out.append("| **total** | %s | %.0f | %.1f | %.0f | %.0f | 100%% |" % (
        format(n, ","), allb / 1024, sum(data.values()) / 1024, m / 1024, (allb - m) / 1024))
    unk = tot["unknown"][1]
    out += ["", "\"Of it inline data\" is the part of the KB that is not code: string pools, constant tables and address "
            "tables sitting inside a function (`shared/inline_data.tsv`, found by `tools/inline_data.py` in the functions "
            "over 8 KB). Most of it is in npcs, where one function holds 21 KB of names and tables."]
    out += ["", "**Still unknown: %.1f%% of the code (%s functions).** Unknown is an honest answer; it means no evidence "
            "below reached the function." % (100 * unk / allb, format(tot["unknown"][0], ",")), "",
            "## How labels were decided", "",
            "Evidence kinds, strongest first (the `evidence` column names the one that decided each row):", "",
            "- **sdk**: the function is in albw-native's SDK area list (`shared/sdk_areas.tsv`; GPL-2.0-or-later, spacestate1), "
            "mapped to our labels: math, memory/heap and framework to engine; libc to crt/runtime; model/animation middleware to "
            "graphics-code; sound DSP to sound-lib; GPU command buffer, threads, files, apt, hid, cfg, time and the other system "
            "services to sdk/system.",
            "- **symbol**: its name in `shared/symbols.jsonl` (upstream's names) matches a class family.",
            "- **string**: it uses strings that only one subsystem uses (UI pane names, `SE_PL_`/`SE_EN_`/`SE_OBJ_` sound names, "
            "archive and shader names; the rules are in `tools/inventory.py`). Strings shared by all game entities (state names such "
            "as `cState_Wait`) are not used.",
            "- **vtable**: the other members of the function's class vtable are labelled and all agree.",
            "- **sandwich**: the nearest labelled functions before and after it (at most 12 unlabelled between) agree. The linker keeps one "
            "class's methods together.",
            "- **sandwich-wide**: the same, with up to 40 unlabelled between; weaker, tried last.",
            "- **callers**: at least two functions call it and every caller has the same label (one caller is not enough: held-out, such labels were right about half the time).",
            "",
            "Then the labels are decided a second time, with two kinds fixed before the propagation rules run, so that no "
            "sandwich carries a label across them (ALBW-197 found two thirds of the old player label was not Link's):",
            "",
            "- **range**: a run of code a survey named, where the first pass said player or nothing: the NPCs (upstream's "
            "NpcBase and Npc<> template), the one 79 KB function enemies and others call (shared), and the pickups (objects). "
            "The pickups elsewhere are found by string: they play Link's `SE_PL_HEART_GET`, `_RUPEE_GET`, `_FAIRY_GET` and "
            "`_LIVER_GET`.",
            "- **actor-base**: the first pass said player only by propagation, and the function sits in two or more classes' "
            "vtables: base-class code many actors share. Link's own methods (Player::calc, ~Player) are each in one. "
            "actor-base and shared are not counted in a vtable's vote.",
            npc_reach_note(rows), "",
            "Rows by evidence kind, per label:", "", "| Subsystem | " + " | ".join(
                KINDS) + " |", "|---|" + "---:|" * len(KINDS)]
    for l in sorted(tot, key=lambda k: (k == "unknown", -tot[k][1])):
        if l == "unknown":
            continue
        out.append("| %s | %s |" % (l, " | ".join(str(evk[l][k]) for k in KINDS)))
    out += ["", "## How well each rule does", "",
            "Hold-out test: a fifth of the direct labels (sdk, symbol, string) are hidden, the propagation rules run, and their "
            "guesses for the hidden functions are compared with the hidden labels (8 random folds). Direct labels are not tested "
            "this way; their evidence is in the table above. The hidden functions all have strings, so they are a little easier "
            "than the average unlabelled one.", "", "| Rule | Guesses | Right | Precision |", "|---|---:|---:|---:|"]
    for k in ["vtable", "sandwich", "sandwich-wide", "callers"]:
        n, ok = held.get(k, [0, 0])
        out.append("| %s | %d | %d | %s |" % (k, n, ok, "%.0f%%" % (100 * ok / n) if n else "-"))
    out += ["", "## Tried and not used", "",
            "- **Upstream's source paths**: the 113 folders under `src/` are named for upstream's workspaces, not for parts of the game, "
            "and the file names are addresses. They say nothing about a subsystem.",
            "- **Words in upstream's matched sources** (`Npc`, `Obj`, `En`, `Player`, `Link`, `Layout`, ...): their authors "
            "chose struct names while matching. Checked against the string, symbol and SDK labels on the same functions, "
            "`Obj` agreed on 1 of 53 and `Npc` on 1 of 22, so the words were dropped.",
            "- **A single caller** (see above), and strings every game entity shares (state names such as `cState_Wait`).", "",
            "Caveats: labels follow a function's own evidence or its neighbors', so a wrong direct label spreads to its neighbors. "
            "The labels size the epics; they are not a final classification. ported_where and reaching_tests come from "
            "`docs/ported.tsv` (the record of what is reproduced in full)."] + ported_section(rows)
    open(path, "w").write("\n".join(out) + "\n")


if __name__ == "__main__":
    sys.exit(main())
