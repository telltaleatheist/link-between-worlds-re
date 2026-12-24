#!/usr/bin/env python3
"""The lead's review checklist on one commit, in one command: run it before sending a story, and the lead runs it before merging.

    python3 tools/merge_check.py <sha> [--base origin/main] [--no-ledger] [--no-audit] [--no-build]

Each check prints `pass`, `fail` or `look` (a person reads the lines it shows), with the lines that tripped it. The exit
code is 1 when any check fails, else 0; `look` alone does not fail. The checks, against --base (fetch it first):

  fast-forward   the commit sits on the base, and is one commit (one squashed commit per story)
  author         author and committer are the noreply address; no AI trailer (Co-Authored-By, Claude-Session)
  stat           git diff --stat, for the record
  privacy        added lines with a local path (/Users/, /home/, /Volumes/, /private/tmp, /var/folders, a drive letter), an
                 email that isn't the noreply one, or a word from MERGE_CHECK_PRIVATE_WORDS fail; TODO, WIP, "for now",
                 "claude" and "AI" are a look
  ported         no address twice in docs/ported.tsv
  runs-on        a row of docs/ported.tsv whose function runs on into the next one (shared/falls_into.tsv,
                 docs/function-starts.md) names that one: the port of the first half alone looks done and leaves the
                 second out. A row that does not name it fails; one in RUNS_ON_WAIVED below is let through, and is a
                 look once it names it: take it off the list
  stops          a notPorted() call in src at an address docs/ported.tsv counts as fully ported fails, naming the call
                 and the row: a full row says the game runs our port, the call says it stops there (ALBW-290). Calls
                 in comments are not counted; noLibrary() (no platform library set) is not a notPorted
  inventory      docs/inventory.md's ported headline (functions and KB) is what tools/port_progress.py gives from
                 docs/ported.tsv and docs/port-inventory.tsv at the commit: a stale one fails, naming the stale number
                 and the command that regenerates it (ALBW-228: twice the headline lagged ported.tsv)
  replaced       shared/replaced_by_ours.tsv (upstream's copies our code took over, left out of the build and of the
                 upstream tests) is what tools/replaced_by_ours.py makes from the commit's docs/ported.tsv: a missing or stale
                 row fails, naming it (ALBW-293). So does a row of docs/ported.tsv there whose only tests are upstream_ ones:
                 those no longer run it
  sources        every .cpp of ours that a row of docs/ported.tsv names is in CMakeLists.txt, or in OUTSIDE_PROGRAMS below with
                 the reason: most tests build their own lists of files, so they don't show one missing (ALBW-316). A file on that
                 list that CMakeLists.txt has too is a look: take it off the list
  tests-apart    nothing that ships has a test's code in it, so what only the tests may read stays there, as the reader of the 3DS's
                 GPU words does (tests/gfx/words_check.h; ALBW-397): an #include in src of a file under tests/ fails, and so does
                 a target in CMakeLists.txt that has a file or folder of tests/ or links one that does, unless its name ends in _tests
  file-lists     the lists of GPU words in the player's model files are read once, as a file is, and nowhere else (docs/draw-record.md,
                 "The lists in the model files"): the reader (src/platform/assets/bch_lists.h) is included in src only by the files
                 FILE_LISTS below names for it, and what tells the record from it (record/file_lists.h) only by the game's loader
  link-at-exit   no Link (GAME's link_class) of tests/ is a global or a static held by value, nor held by a struct that is one:
                 he would be destroyed as the tests' program ends, and his end stops it, failing tests far from the one that
                 added him (ALBW-473). Kept<> and Bare<> (tests/objects/made_player.h), references, pointers, locals that are
                 not static and members of what is made with new are fine
  helpers        no op module of tests/objects counts for every start-up test (tools/test_helpers.py, Still): one whose import or whose
                 object changes something not its own makes them all due at each change to it, and fails with the line. One that
                 must is in COUNT_FOR_ALL there, with its reason
  addresses      3DS code addresses as data in src (not in comments, notPorted(), noLibrary() or originalFaults()):
                 look. A named constant, define or enumerator set to one is a look of its own kind (an enum of vtable
                 addresses once slipped past as a "named constant": ALBW-221), and so is a name like Vtable6E88C4 or
                 Addr0040DB4C
  pointers       uintptr_t, and reinterpret_cast to an integer or float pointer, in src: look
  functions      REA's audit-function-list on docs/port-inventory.tsv at the commit, against the player's code.bin: any
                 error (a hidden function, a false start, a short end, an overlap, a padding entry) fails, naming each
                 with the audit's fix (ALBW-287 brought it to 0; ALBW-288). The list REA gets has the kind column, so it
                 reads the Thumb rows as Thumb (ALBW-303). REA and code.bin are found as
                 tools/rea_session.py finds them (ALBW_REA and ALBW_CODE_BIN, or tools/rea.local.toml); where either is
                 missing, as on a machine without REA, it is a look line saying so, not a pass
  programs       albw_startup, albw_viewer and albw_native configured and built from an export of the commit (the submodules'
                 pinned commits from this checkout's, no network) in a temporary folder, removed afterwards: one that does
                 not compile or link fails with the first errors (ALBW-316). It needs cmake, ninja and SDL3 (found as CMake
                 finds it, CMAKE_PREFIX_PATH included); without cmake or ninja it is a look line saying so, not a pass.
                 docs/testing.md has the time it takes
  test-programs  the test programs whose sources the change against --base touches (a source, a header it includes, or the
                 Python file that builds it), found and built from an export of the commit by tools/test_programs.py, and not
                 run: one that does not compile or link fails with the compiler's first error (ALBW-326). A change that touches
                 none builds nothing. A function that builds a test program and could not be asked for its command is a look.
                 It needs the tests' Python (ALBW_TEST_PYTHON) and compiler; without the compiler it is a look saying so.
                 --no-build leaves this out too
  ledger         tools/test_ledger.py status on this exact commit, in a throwaway worktree with the submodules initialized
                 from this checkout's (no network), under a memory cap: every test passed on it, or fail with those that
                 weren't. The worktree is removed whatever happens.

The ledger check takes ALBW_TEST_LEDGER, ALBW_CODE_BIN, ALBW_DUMP and ALBW_TEST_PYTHON from the environment, as
test_ledger does. MERGE_CHECK_PRIVATE_WORDS names a file of extra words, one a line, matched as whole words in any case (machine and
volume names), kept
outside the repository, since the repository is public. The per-game parts are the GAME settings below, each a flag.
"""
import argparse
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "tools"))
import port_progress  # noqa: E402   the owner of the ported totals and of the headline's form
import replaced_by_ours  # noqa: E402   the list of upstream's copies our code took over
import rea_session  # noqa: E402   where REA and code.bin are on this machine

# What is ALBW's; another game gives its own with the flags of the same names.
GAME = {
    "noreply": "110417293+telltaleatheist@users.noreply.github.com",
    "addr_pattern": r"0x00?[1-7][0-9A-Fa-f]{5}\b",
    "addr_range": "0x00100000-0x00800000",   # code, rodata and data: a constant set to a value in it is a look
    "addr_name_pattern": r"\b(Vtable|Addr)_?(0x)?[0-9A-Fa-f]{6,8}\b",
    "ported": "docs/ported.tsv",
    "inventory_md": "docs/inventory.md",
    "inventory_tsv": "docs/port-inventory.tsv",
    "replaced": "shared/replaced_by_ours.tsv",
    "native_sources": "shared/native_sources.txt",
    "hand_ported": "shared/hand_ported.tsv",
    "falls_into": "shared/falls_into.tsv",
    "regenerate": "python3 tools/inventory.py --analysis <the Ghidra exports>",
    "code_load": "0x100000",   # code.bin's first byte
    "code_end": "0x69211C",    # the end of its code (the text segment's last function)
    "code_dirs": "src/",
    "submodules": "extern/albw-decomp-ai,extern/re-setup-kit",
    "link_class": "albw::player::Player",   # the class whose destructor must not run when a test program ends
    "mem_gb": "4",
    "cmake_lists": "CMakeLists.txt",
    "programs": "albw_startup,albw_viewer,albw_native",
    "build_jobs": "4",
    # The checker's own patterns name what they look for; its files are not read for privacy.
    "privacy_skip": "tools/merge_check.py,tests/differential/test_merge_check.py",
    # Folders that are the same on every player's computer: this exact text, and nothing after it but a quote or a space.
    "privacy_shared_folders": "C:/Games/retro-re",
}

# Ported files CMakeLists.txt leaves out, each with the reason. A new ported file goes into CMakeLists.txt; it comes here only
# when no program calls it.
_LEAF = "a leaf no program calls: its differential test builds it"
OUTSIDE_PROGRAMS = {
    "src/game/enemies/point_slots.cpp": _LEAF,
    "src/game/engine/interpolation.cpp": _LEAF,
    "src/game/engine/step_motion.cpp": _LEAF,
    "src/game/input/button_repeat.cpp": _LEAF,
    "src/game/player/frame_times.cpp": _LEAF,
    "src/game/sound/wave_sizes.cpp": _LEAF,
}
# Rows that do not name the function theirs runs on into, each with the reason.
RUNS_ON_WAIVED = {}
LEDGER_ENV = ("ALBW_TEST_LEDGER", "ALBW_CODE_BIN", "ALBW_DUMP", "ALBW_TEST_PYTHON")

CODE_EXT = (".c", ".cc", ".cpp", ".h", ".hh", ".hpp", ".inc", ".inl", ".mm")
PATHS = re.compile(r"/Users/|/home/[a-z]|/Volumes/|/private/tmp|/private/var|/var/folders|(?<![\w])[A-Z]:[\\/]\w")
EMAIL = re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}")
WORDS = re.compile(r"\bTODO\b|\bWIP\b|\bAI\b|(?i:\bfor now\b|claude)")
AI_TRAILER = re.compile(r"^\s*(Co-Authored-By|Claude-Session)\s*:", re.I | re.M)
CONSTANT = re.compile(r"^\s*(#\s*define\b|(static\s+|inline\s+)*(constexpr|const)\b[^=;(]*=|[A-Za-z_]\w*\s*=\s*0x[0-9A-Fa-f]+\s*,?\s*(//.*)?$)")
HEX = re.compile(r"\b0x([0-9A-Fa-f]+)\b")
EXEMPT_CALL = re.compile(r"\b(notPorted|originalFaults|noLibrary)\s*\(")
INT_PTR_CAST = re.compile(r"reinterpret_cast\s*<\s*(const\s+|volatile\s+)*(u?int(8|16|32|64)_t|[us](8|16|32|64)|float|double|f32|f64|"
                          r"(unsigned\s+)?(short|int|long)|uintptr_t)\s*(const\s*)?\*")


class Git:
    def __init__(self, repo):
        self.repo = repo

    def __call__(self, *args, check=True):
        r = subprocess.run(["git", "-C", self.repo] + list(args), capture_output=True, text=True)
        if check and r.returncode:
            raise RuntimeError("git %s: %s" % (" ".join(args), r.stderr.strip()))
        return r


class Report:
    def __init__(self):
        self.results = []

    def add(self, name, verdict, summary, lines=()):
        self.results.append((name, verdict, summary, list(lines)))
        print("%-13s %-4s %s" % (name, verdict, summary))
        for line in lines[:60]:
            print("    " + line)
        if len(lines) > 60:
            print("    ... and %d more" % (len(lines) - 60))

    def failed(self):
        return [n for n, v, _, _ in self.results if v == "fail"]


def added_lines(git, base, sha):
    """[(path, line number, text)] for every line the commit adds against the base."""
    out = git("diff", "-U0", "--no-color", "--no-ext-diff", "%s..%s" % (base, sha)).stdout
    rows, path, n = [], None, 0
    for line in out.splitlines():
        if line.startswith("+++ "):
            path = line[6:] if line.startswith("+++ b/") else None
        elif line.startswith("@@"):
            m = re.search(r"\+(\d+)", line)
            n = int(m.group(1)) if m else 0
        elif line.startswith("+") and path:
            rows.append((path, n, line[1:]))
            n += 1
    return rows


def strip_comments(text, in_block):
    """The code part of one line, and whether a /* */ comment is still open after it."""
    out, i = [], 0
    while i < len(text):
        if in_block:
            j = text.find("*/", i)
            if j < 0:
                return "".join(out), True
            i, in_block = j + 2, False
        elif text.startswith("//", i):
            break
        elif text.startswith("/*", i):
            in_block, i = True, i + 2
        elif text[i] == '"':   # a string: copied whole, so // inside it isn't a comment
            j = i + 1
            while j < len(text) and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        else:
            out.append(text[i])
            i += 1
    return "".join(out), in_block


def check_history(git, rep, base, sha, game):
    if git("merge-base", "--is-ancestor", base, sha, check=False).returncode:
        rep.add("fast-forward", "fail", "%s is not on %s: rebase onto it" % (sha[:8], base))
    else:
        n = int(git("rev-list", "--count", "%s..%s" % (base, sha)).stdout)
        rep.add("fast-forward", "pass" if n == 1 else "fail", "one commit on %s" % base if n == 1 else
                "%d commits on %s: squash them into one" % (n, base),
                git("log", "--format=%h %s", "%s..%s" % (base, sha)).stdout.splitlines() if n != 1 else ())
    who = git("log", "-1", "--format=%an <%ae>%n%cn <%ce>", sha).stdout.splitlines()
    body = git("log", "-1", "--format=%B", sha).stdout
    bad = ["%s: %s" % (role, w) for role, w in zip(("author", "committer"), who) if "<%s>" % game["noreply"] not in w]
    bad += ["trailer: %s" % m.group(0).strip() for m in AI_TRAILER.finditer(body)]
    rep.add("author", "fail" if bad else "pass", "not the noreply address, or an AI trailer" if bad else "noreply author and committer, no AI trailer", bad)
    rep.add("stat", "pass", "the change", git("diff", "--stat", "%s..%s" % (base, sha)).stdout.rstrip().splitlines())


def check_privacy(rep, rows, game, extra_words):
    fails, looks = [], []
    skip = {f.strip() for f in game["privacy_skip"].split(",") if f.strip()}
    private = re.compile(r"(?<![\w-])(%s)(?![\w-])" % "|".join(map(re.escape, extra_words)), re.I) if extra_words else None
    folders = [f.strip() for f in game.get("privacy_shared_folders", "").split(",") if f.strip()]
    shared = re.compile(r"(%s)(?=[\"'`\s]|$)" % "|".join(map(re.escape, folders))) if folders else None
    for path, n, text in rows:
        if path in skip:
            continue
        where = "%s:%d: %s" % (path, n, text.strip()[:160])
        if shared:
            text = shared.sub("", text)
        emails = [e for e in EMAIL.findall(text) if e.lower() != game["noreply"].lower()]
        if PATHS.search(text) or emails or private and private.search(text):
            fails.append(where)
        elif WORDS.search(text):
            looks.append(where)
    if fails:
        rep.add("privacy", "fail", "a local path, an email or a private word in an added line", fails + looks)
    else:
        rep.add("privacy", "look" if looks else "pass", "TODO, WIP, \"for now\", \"claude\" or \"AI\": read them" if looks else
                "no local path, email or flagged word", looks)


def check_ported(git, rep, sha, game):
    r = git("show", "%s:%s" % (sha, game["ported"]), check=False)
    if r.returncode:
        rep.add("ported", "pass", "no %s in this commit" % game["ported"])
        return
    seen, dups = {}, []
    for i, line in enumerate(r.stdout.splitlines(), 1):
        if not line.strip() or line.startswith("#") or i == 1:
            continue
        a = line.split("\t")[0].strip().upper()
        if a in seen:
            dups.append("%s: lines %d and %d" % (a, seen[a], i))
        else:
            seen[a] = i
    rep.add("ported", "fail" if dups else "pass", "addresses listed twice in %s" % game["ported"] if dups else "no address twice", dups)


def check_runs_on(git, rep, sha, game, waived=None):
    """A row names the function its own runs on into. waived (for the tests) replaces RUNS_ON_WAIVED."""
    waived = RUNS_ON_WAIVED if waived is None else waived
    shown = [git("show", "%s:%s" % (sha, game[k]), check=False) for k in ("falls_into", "ported")]
    if any(r.returncode for r in shown):
        rep.add("runs-on", "pass", "no %s or %s in this commit" % (game["falls_into"], game["ported"]))
        return
    pairs = [l.split("#")[0].split() for l in shown[0].stdout.splitlines()]
    into = {f[0].upper(): f[1].upper() for f in pairs if len(f) == 2 and f[0] != "from"}
    bad, spare, n = [], [], 0
    for a, row in port_progress.parse_ported(shown[1].stdout).items():
        a = a.strip().upper()
        if a not in into:
            continue
        n += 1
        text = " ".join(v for k, v in row.items() if k != "address")
        named = re.search(r"(?<![0-9A-Fa-f])%s(?![0-9A-Fa-f])" % into[a], text, re.I)
        if named and a in waived:
            spare.append("%s: its row names 0x%s: take it off RUNS_ON_WAIVED" % (a, into[a]))
        elif not named and a not in waived:
            bad.append("%s runs on into 0x%s: check that our code does that part too, then name 0x%s in its row"
                       % (a, into[a], into[a]))
    rep.add("runs-on", "fail" if bad else "look" if spare else "pass",
            "rows of %s that leave out the function theirs runs on into" % game["ported"] if bad else
            "a waiver no longer needed" if spare else "all %d rows that run on into the next function name it%s" % (
                n, ", but for %d waived" % len(waived) if waived else ""), bad + spare)


STOP_CALL = re.compile(r"\bnotPorted\s*\(\s*0x([0-9A-Fa-f]{6,8})\s*\)")


def check_stops(git, rep, sha, game):
    """A full row says the game runs our port; a notPorted() at the same address says it stops there."""
    r = git("show", "%s:%s" % (sha, game["ported"]), check=False)
    if r.returncode:
        rep.add("stops", "pass", "no %s in this commit" % game["ported"])
        return
    full = {a.strip().upper(): row for a, row in port_progress.parse_ported(r.stdout).items() if row.get("status") == "full"}
    dirs = [d.strip() for d in game["code_dirs"].split(",") if d.strip()]
    g = git("grep", "-n", "-I", "-E", r"notPorted[[:space:]]*\(", sha, "--", *dirs, check=False)
    bad = []
    for line in g.stdout.splitlines():
        path, n, text = line[len(sha) + 1:].split(":", 2)
        if not path.endswith(CODE_EXT):
            continue
        code, _ = strip_comments(text, False)
        for a in STOP_CALL.findall(code):
            a = a.upper().rjust(8, "0")
            if a in full:
                where = full[a].get("ported_where", "") or "no ported_where"
                bad.append("%s:%s stops at 0x%s, which %s counts as ported (%s)" % (path, n, a, game["ported"], where[:100]))
    rep.add("stops", "fail" if bad else "pass", "notPorted() at an address with a full row: wire the call to the port, or "
            "correct the row" if bad else "no notPorted() at a full row's address", bad)


def check_inventory(git, rep, sha, game):
    def show(path):
        r = git("show", "%s:%s" % (sha, path), check=False)
        return None if r.returncode else r.stdout
    md, tsv, ported = show(game["inventory_md"]), show(game["inventory_tsv"]), show(game["ported"])
    if md is None or tsv is None or ported is None:
        rep.add("inventory", "pass", "no %s, %s or %s in this commit" % (game["inventory_md"], game["inventory_tsv"], game["ported"]))
        return
    rows = port_progress.parse_ported(ported)
    sizes = {r[0]: int(r[1]) for r in port_progress.read_rows(tsv)[1]}
    try:
        want = port_progress.headline(sizes, rows)
    except KeyError as e:
        rep.add("inventory", "fail", "%s has a full row at %s, which %s does not list" % (game["ported"], e.args[0], game["inventory_tsv"]))
        return
    m = port_progress.HEADLINE_RE.search(md)
    if not m:
        rep.add("inventory", "fail", "%s has no ported headline (%s)" % (game["inventory_md"], port_progress.HEADLINE % (0, 0, 0, 0, 0, 0, 0)),
                ["regenerate it: %s" % game["regenerate"]])
        return
    if m.group(0) == want:
        rep.add("inventory", "pass", "the headline matches %s: %s" % (game["ported"], want.strip("*")))
        return
    w = port_progress.HEADLINE_RE.match(want)
    stale = [what for i, what in enumerate(port_progress.HEADLINE_PARTS, 1) if m.group(i) != w.group(i)]
    rep.add("inventory", "fail", "%s's headline is stale (%s): regenerate it" % (game["inventory_md"], ", ".join(stale)),
            ["it says   %s" % m.group(0).strip("*"), "it should %s (from %s and %s)" % (want.strip("*"), game["ported"], game["inventory_tsv"]),
             "regenerate: %s" % game["regenerate"]])


def check_replaced(git, rep, sha, game):
    names = [game[k] for k in ("replaced", "inventory_tsv", "ported", "native_sources", "hand_ported")]
    shown = [git("show", "%s:%s" % (sha, p), check=False) for p in names]
    if any(r.returncode for r in shown[1:]):
        rep.add("replaced", "pass", "no upstream build list in this commit")
        return
    have, tsv, ported, native, hand = [r.stdout for r in shown]
    rows = port_progress.parse_ported(ported)
    want = replaced_by_ours.replaced_by_ours(port_progress.read_rows(tsv)[1], rows, native, hand)

    def entries(text):
        return {l.split("\t")[0]: l for l in text.splitlines() if re.match(r"[0-9A-F]{8}\t", l)}
    h, w = entries(have), entries(want)
    lines = ["%s: ours in %s, but upstream's copy is still built (%s)" % (a, rows[a]["ported_where"], w[a].split("\t")[1])
             for a in sorted(set(w) - set(h))]
    lines += ["%s: listed, but its code isn't ours in %s" % (a, game["ported"]) for a in sorted(set(h) - set(w))]
    lines += ["%s: its row is stale" % a for a in sorted(set(h) & set(w)) if h[a] != w[a]]
    lines = lines and lines + ["regenerate: python3 tools/replaced_by_ours.py"]
    for a in sorted(w):
        tests = [t for t in rows[a]["reaching_tests"].split(",") if t]
        if tests and all(t.startswith("upstream_") for t in tests):
            lines.append("%s: only %s tests it, which no longer runs it: name the test of our code" % (a, ", ".join(tests)))
    rep.add("replaced", "fail" if lines else "pass", "%s does not match %s" % (game["replaced"], game["ported"]) if lines else
            "%d upstream copies our code took over, none run" % len(w), lines)


OUR_SOURCE = re.compile(r"(?<![\w./-])src/[\w./-]+?\.cpp(?![\w-]|\.\w)")


def check_sources(git, rep, sha, game, outside=None):
    """Every ported .cpp of ours is built by CMakeLists.txt. outside (for the tests) replaces OUTSIDE_PROGRAMS."""
    outside = OUTSIDE_PROGRAMS if outside is None else outside
    shown = [git("show", "%s:%s" % (sha, game[k]), check=False) for k in ("cmake_lists", "ported")]
    if any(r.returncode for r in shown):
        rep.add("sources", "pass", "no %s or %s in this commit" % (game["cmake_lists"], game["ported"]))
        return
    cmake, ported = (r.stdout for r in shown)
    built = set(OUR_SOURCE.findall("\n".join(line.split("#")[0] for line in cmake.splitlines())))
    ours = set(git("ls-tree", "-r", "--name-only", sha, "--", "src/").stdout.splitlines())   # not upstream's src/ paths
    named = {}
    for a, row in port_progress.parse_ported(ported).items():
        for path in OUR_SOURCE.findall(row.get("ported_where") or ""):
            if path in ours:
                named.setdefault(path, []).append(a)
    left_out = ["%s: %d ported (%s%s), and %s does not build it" % (p, len(a), ", ".join(a[:3]), ", ..." if len(a) > 3 else "", game["cmake_lists"])
                for p, a in sorted(named.items()) if p not in built and p not in outside]
    stale = ["%s: in %s, so take it off OUTSIDE_PROGRAMS" % (p, game["cmake_lists"]) for p in sorted(set(outside) & built)]
    if left_out:
        rep.add("sources", "fail", "ported files no program is built with: add each to %s, or to OUTSIDE_PROGRAMS in tools/merge_check.py "
                "with the reason" % game["cmake_lists"], left_out + stale)
    else:
        rep.add("sources", "look" if stale else "pass", "OUTSIDE_PROGRAMS lists files the programs are built with" if stale else
                "all %d ported files are in %s, but for %d listed with a reason" % (len(named), game["cmake_lists"], len(set(named) - built)), stale)


# A header that reads GPU words, by its name, and the only files of src that may include it.
FILE_LISTS = {
    "bch_lists.h": ("src/platform/assets/bch_lists.cpp", "src/platform/assets/bch_material.cpp", "src/platform/assets/bch_model.cpp",
                    "src/platform/gfx/record/file_lists.cpp"),
    "file_lists.h": ("src/platform/gfx/record/file_lists.cpp", "src/game/graphics/bch_file.cpp"),
}


def check_file_lists(git, rep, sha, game):
    """The reader of the model files' own GPU lists is used where a file is taken in, and nowhere while the game draws."""
    lines = []
    for header, allowed in FILE_LISTS.items():
        found = git("grep", "-nE", r'^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]([^">]*/)?%s[">]' % re.escape(header), sha, "--", game["code_dirs"], check=False)
        lines += [line for line in (l.split(":", 1)[1] for l in found.stdout.splitlines()) if line.split(":", 1)[0] not in allowed]
    if lines:
        rep.add("file-lists", "fail", "the model files' lists are read somewhere else than where a file is taken in", lines)
    else:
        rep.add("file-lists", "pass", "only the files' readers and the loader include %s" % " and ".join(FILE_LISTS))


TESTS_PATH = re.compile(r'(?:^|[/"])tests(?:[/"]|$)')


def check_tests_apart(git, rep, sha, game):
    """No program has a file of tests/ in it: by what src includes, and by what CMakeLists.txt gives each target."""
    lines = []
    found = git("grep", "-nE", r'^[[:space:]]*#[[:space:]]*include[[:space:]]*[<"]([^">]*/)?tests/', sha, "--", game["code_dirs"], check=False)
    lines += [line.split(":", 1)[1] for line in found.stdout.splitlines()]
    shown = git("show", "%s:%s" % (sha, game["cmake_lists"]), check=False)
    cmake = "" if shown.returncode else "\n".join(line.split("#")[0] for line in shown.stdout.splitlines())
    named = set()   # variables with a path of tests/ in them
    for command, inside in re.findall(r"(\w+)\s*\(([^()]*)\)", cmake):
        words, command = inside.split(), command.lower()
        if not words:
            continue
        of_tests = [w for w in words if TESTS_PATH.search(w) or any("${%s}" % v in w for v in named)]
        if command in ("set", "file", "list"):
            if of_tests:
                named.add(words[0] if command == "set" else words[1])
            continue
        if command == "target_link_libraries":
            of_tests += [w for w in words[1:] if w.endswith("_tests")]
        if of_tests and not words[0].endswith("_tests"):
            lines.append("%s: %s(%s ...) has %s" % (game["cmake_lists"], command, words[0], ", ".join(of_tests[:3])))
    if lines:
        rep.add("tests-apart", "fail", "a program has a test's code in it", lines)
    else:
        rep.add("tests-apart", "pass", "no include of tests/ in %s, and only targets named _tests have its files" % game["code_dirs"])


def check_helpers(git, rep, sha, game):
    """No op module counts for every start-up test, but those test_helpers.COUNT_FOR_ALL has a reason for."""
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import test_helpers
    folder = test_helpers.OBJECTS
    names = [n[len(folder):-3] for n in git("ls-tree", "--name-only", sha, folder, check=False).stdout.splitlines() if n.endswith(".py")]
    if folder + "startup_run.py" not in [folder + n + ".py" for n in names]:
        rep.add("helpers", "pass", "no start-up tests")
        return
    texts = {}

    def read(path):
        if path not in texts:
            shown = git("show", "%s:%s" % (sha, path), check=False)
            texts[path] = None if shown.returncode else shown.stdout.encode()
        return texts[path]
    lines = ["%s%s.py: %s" % (folder, m, why) for m, why in test_helpers.loud_helpers(read, names)]
    if lines:
        rep.add("helpers", "fail", 'a test helper counts for every start-up test, used or not (docs/testing.md, "A helper module\'s set-up")', lines)
    else:
        rep.add("helpers", "pass", "every op module counts only for the tests that use it, but for %s" % ", ".join(sorted(test_helpers.COUNT_FOR_ALL)))


def build_errors(log):
    """What the compiler or linker said of each step that failed, without its command line; a log with none gives its end."""
    lines, out, i = log.splitlines(), [], 0
    while i < len(lines):
        if lines[i].startswith("FAILED: "):
            out.append(lines[i])
            i += 2   # the command line
            while i < len(lines) and not re.match(r"\[\d+/\d+\] |FAILED: |ninja: ", lines[i]):
                out.append(lines[i])
                i += 1
        else:
            i += 1
    return [line[:240] for line in out or [l for l in lines if l.strip()][-20:]]


def export(git, sha, game, tmp, to):
    """The commit's own files, and its submodules' pinned commits from this checkout's, in `to`; what is missing, or None."""
    parts = [(git, sha, to)]
    for sub in (s.strip() for s in game["submodules"].split(",") if s.strip()):
        here = os.path.join(git.repo, sub)
        if not os.path.exists(os.path.join(here, ".git")):
            return "not checked: %s is not initialized in this checkout, to copy from (note #895)" % sub
        parts.append((Git(here), git("rev-parse", "%s:%s" % (sha, sub)).stdout.strip(), os.path.join(to, sub)))
    for from_git, commit, folder in parts:
        tar = os.path.join(tmp, "export.tar")
        from_git("archive", "--format=tar", "-o", tar, commit)
        os.makedirs(folder, exist_ok=True)
        subprocess.run(["tar", "-xf", tar, "-C", folder], check=True)
        os.unlink(tar)
    return None


def capped(game):
    """What a build's command goes after: the memory cap and half an hour."""
    return [sys.executable, os.path.join(REPO, "tests", "differential", "run_capped.py"), "--mem-gb", game["mem_gb"], "--secs", "1800", "--"]


def check_programs(git, rep, sha, game, environ=None):
    """The programs built from an export of sha, always removed. environ (for the tests) replaces os.environ."""
    if git("cat-file", "-e", "%s:%s" % (sha, game["cmake_lists"]), check=False).returncode:
        rep.add("programs", "pass", "no %s in this commit" % game["cmake_lists"])
        return
    env = dict(os.environ if environ is None else environ)
    tools = {t: shutil.which(t, path=env.get("PATH")) for t in ("cmake", "ninja")}
    if not all(tools.values()):
        rep.add("programs", "look", "not checked: %s not found on this machine" % " and ".join(t for t in tools if not tools[t]))
        return
    programs = [p.strip() for p in game["programs"].split(",") if p.strip()]
    tmp = tempfile.mkdtemp(prefix="merge-check-programs-")
    start = time.monotonic()
    try:
        src, build = os.path.join(tmp, "src"), os.path.join(tmp, "build")
        missing = export(git, sha, game, tmp, src)
        if missing:
            rep.add("programs", "fail", missing)
            return
        for what, cmd in (("configure", [tools["cmake"], "-S", src, "-B", build, "-G", "Ninja", "-DFETCHCONTENT_FULLY_DISCONNECTED=ON"]),
                          ("build", [tools["ninja"], "-C", build, "-k", "0", "-j", game["build_jobs"]] + programs)):
            r = subprocess.run(capped(game) + cmd, capture_output=True, text=True, errors="replace", env=env)
            if r.returncode:
                log = (r.stdout + r.stderr).replace(os.path.realpath(src) + os.sep, "").replace(src + os.sep, "")
                rep.add("programs", "fail", "%s did not %s (exit %d)" % (", ".join(programs), what, r.returncode), build_errors(log))
                return
    except (RuntimeError, OSError, subprocess.CalledProcessError) as e:
        rep.add("programs", "fail", "the commit could not be exported and built: %s" % e)
        return
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    rep.add("programs", "pass", "%s compile and link (%.0f s)" % (", ".join(programs), time.monotonic() - start))


def check_test_programs(git, rep, base, sha, game, environ=None):
    """The test programs the change touches, built by tools/test_programs.py from an export of sha, always removed, and not
    run. environ (for the tests) replaces os.environ."""
    changed = git("diff", "--name-only", "--no-renames", base, sha).stdout.splitlines()
    subs = [s.strip() for s in game["submodules"].split(",") if s.strip()]
    if not any(p.endswith(CODE_EXT) or p in subs or p.startswith("tests/") and p.endswith(".py") for p in changed):
        rep.add("test-programs", "pass", "nothing to build: no source, header or test helper in the change")
        return
    if git("cat-file", "-e", "%s:tests/objects/build_cache.py" % sha, check=False).returncode:
        rep.add("test-programs", "pass", "no tests/objects/build_cache.py in this commit")
        return
    env = dict(os.environ if environ is None else environ)
    compiler = env.get("CXX", "clang++")   # as tests/differential/native.py
    if not shutil.which(compiler, path=env.get("PATH")):
        rep.add("test-programs", "look", "not checked: %s not found on this machine" % compiler)
        return
    tmp = tempfile.mkdtemp(prefix="merge-check-tests-")
    start = time.monotonic()
    try:
        src, out = os.path.join(tmp, "src"), os.path.join(tmp, "answer.json")
        missing = export(git, sha, game, tmp, src)
        if missing:
            rep.add("test-programs", "fail", missing)
            return
        r = subprocess.run(capped(game) + [env.get("ALBW_TEST_PYTHON") or sys.executable, os.path.join(REPO, "tools", "test_programs.py"),
                                           "--root", src, "--build", os.path.join(tmp, "build"), "--out", out, "--jobs", game["build_jobs"]],
                           input="\n".join(changed), capture_output=True, text=True, errors="replace", env=env)
        if not os.path.isfile(out):
            rep.add("test-programs", "fail", "tools/test_programs.py did not finish (exit %d)" % r.returncode, (r.stdout + r.stderr).splitlines()[-15:])
            return
        with open(out, encoding="utf-8") as f:
            answer = json.load(f)
    except (RuntimeError, OSError, subprocess.CalledProcessError) as e:
        rep.add("test-programs", "fail", "the commit could not be exported and built: %s" % e)
        return
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    built, failed = answer["built"], answer["failed"]
    unknown = ["%s: not asked for its program: %s" % (what, why) for what, why in answer["unknown"]]
    if failed:
        rep.add("test-programs", "fail", "%d of the %d test programs the change touches did not build" % (len(failed), len(failed) + len(built)),
                [line[:240] for name, said in failed for line in ["%s:" % name] + said.splitlines()[:12]] + unknown)
    else:
        done = "%s compile and link, not run (%.0f s)" % (", ".join(name for name, _ in built), time.monotonic() - start)
        rep.add("test-programs", "look" if unknown else "pass", done if built else "nothing to build: no test program reads a changed file", unknown)


def check_functions(git, rep, sha, game, environ=None):
    """REA's audit of the function list at sha (ALBW-288). environ (for the tests) replaces os.environ."""
    r = git("show", "%s:%s" % (sha, game["inventory_tsv"]), check=False)
    if r.returncode:
        rep.add("functions", "pass", "no %s in this commit" % game["inventory_tsv"])
        return
    try:
        env, _ = rea_session.settings(os.environ if environ is None else environ)
    except SystemExit as e:
        rep.add("functions", "look", "not checked: REA's settings could not be read (%s)" % e)
        return
    cmd = shlex.split(env.get("ALBW_REA", "rea"))
    code = env.get("ALBW_CODE_BIN", "")
    exe = cmd[0] if os.path.isabs(cmd[0]) and os.path.isfile(cmd[0]) else shutil.which(cmd[0], path=env.get("PATH"))
    if not exe or not code or not os.path.isfile(code):
        rep.add("functions", "look", "not checked: %s not found on this machine (set rea and code_bin in tools/rea.local.toml, "
                "or ALBW_REA and ALBW_CODE_BIN)" % ("REA (%s)" % cmd[0] if not exe else "code.bin"))
        return
    header, rows = port_progress.read_rows(r.stdout)
    # REA reads a row as Thumb only when the list says so; a list without the column is read as ARM throughout.
    columns = [header.index(c) for c in ("address", "size", "kind") if c in header]
    tmp = tempfile.mkdtemp(prefix="merge-check-functions-")
    try:
        listed = os.path.join(tmp, "functions.tsv")
        with open(listed, "w") as f:
            for row in [header] + rows:
                f.write("\t".join(row[c] if c < len(row) else "" for c in columns) + "\n")
        args = [exe] + cmd[1:] + ["audit-function-list", code, "--instruction-set", "arm32", "--load-address",
                                  game["code_load"], "--code-end", game["code_end"], "--functions", listed,
                                  "--severity", "error", "--limit", "200", "--json"]
        text = ""
        try:
            p = subprocess.run(args, capture_output=True, text=True, env=env, timeout=600)
            text = p.stdout + p.stderr
            result = json.loads(p.stdout)["normalized_result"]
            summary, findings = result["summary"], result["findings"]
        except (OSError, subprocess.TimeoutExpired, ValueError, KeyError, TypeError) as e:
            rep.add("functions", "fail", "REA's audit did not run (%s: %s)" % (type(e).__name__, e),
                    [l for l in text.splitlines() if l.strip()][-10:])
            return
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
    if not summary.get("errors"):
        rep.add("functions", "pass", "REA's audit: 0 errors over the %d rows of %s, %d read as Thumb"
                % (len(rows), game["inventory_tsv"], summary.get("thumb_functions", 0)))
        return
    lines = []
    for x in findings:
        fix = x.get("fix") or {}
        lines.append("%s at %s (listed %s): %s to %s-%s" % (x.get("kind"), x.get("address"), x.get("function"),
                                                             fix.get("action"), fix.get("start"), fix.get("end")))
    rep.add("functions", "fail", "REA's audit gives %d errors in %s: correct the start list (shared/our_starts.txt, "
            "docs/function-starts.md) and regenerate" % (summary["errors"], game["inventory_tsv"]),
            lines + ["regenerate: %s" % game["regenerate"]])


# A Link the tests keep as a global or a static is destroyed as their program ends, and his end tells a sound system that is
# not there: every test in that program's run then fails. What the rule reads is each statement and the scope it is in.
# Not seen: a variable made with parentheses (it reads as a function), and a Link held by what a global owns by pointer (a
# std::unique_ptr of a struct that holds one): the struct is made with new, which is allowed.
_LITERALS = re.compile(r'//[^\n]*|/\*.*?\*/|R"([^\s()\\]*)\(.*?\)\1"|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Za-z_])\'(?:\\.|[^\'\\\n])*\'', re.S)
_DIRECTIVE = re.compile(r"^[ \t]*#(?:[^\n]*\\\n)*[^\n]*", re.M)
_QUALIFIERS = r"(?:(?:static|inline|thread_local|constinit|constexpr|const|volatile|alignas\s*\((?:[^()]|\([^()]*\))*\))\s+)*"
_RECORD = re.compile(r"(?:^|\s)(?:struct|class|union)(?:\s+alignas\s*\([^)]*\))?(?:\s+([\w:]+))?(?:\s+final)?\s*(?::(?!:)[^;=()]*)?$")
_BRACED = re.compile(_QUALIFIERS + r"[\w:]+(?:<[^;(){}]*>)?\s+[\w:]+\s*(?:\[[^\]]*\]\s*)*$")


def statements(text):
    """(scope, the struct's name, line, statement) for every statement of C++ source that a `;` ends: the scope is "file" (a
    namespace's too), "struct" or "function" (any other braces in one)."""
    def blank(m):
        return ('""' if m.group(0)[0] in "\"'R" else " ") + "\n" * m.group(0).count("\n")
    text = _DIRECTIVE.sub(lambda m: "\n" * m.group(0).count("\n"), _LITERALS.sub(blank, text))
    scopes, start, parens, initial, carried = [("file", None)], 0, 0, 0, ""
    for m in re.finditer(r"[{}();]", text):
        c = m.group(0)
        if initial:   # inside a variable's braces: a part of its statement
            initial += 1 if c == "{" else -1 if c == "}" else 0
            continue
        if c in "()":
            parens += 1 if c == "(" else -1
            continue
        if c == ";" and parens > 0:
            continue
        raw = text[start:m.start()]
        head = carried + " ".join(raw.split())
        head = re.sub(r"^(?:(?:public|private|protected)\s*:\s*)+", "", head)
        line = text.count("\n", 0, start + len(raw) - len(raw.lstrip())) + 1
        if c == ";":
            yield scopes[-1][0], scopes[-1][1], line, head
        elif c == "{":
            record = _RECORD.search(head)
            if re.search(r"(?:^|\s)enum\b", head) or head.endswith("=") or not record and _BRACED.match(head) \
                    and not re.match(r"(?:namespace|else|return)\b", head):
                initial = 1
                continue
            if re.search(r'(?:^|\s)namespace(?:\s+[\w:]+)?$|^extern ""$', head):
                scopes.append(("file", None, parens))
            elif record:
                scopes.append(("struct", record.group(1), parens))
            else:
                scopes.append(("function", None, parens))
            parens = 0
        elif len(scopes) > 1:
            closed = scopes.pop()
            parens = closed[2]
            start = m.end()
            carried = closed[1] + " " if closed[0] == "struct" and closed[1] else ""   # struct X {...} x;
            continue
        start, carried = m.end(), ""


def check_link_at_exit(git, rep, sha, game):
    """No Link of the tests is a global or a static held by value, or held by a struct that is one."""
    *spaces, name = game["link_class"].split("::")
    link = r"(?:::)?" + "".join("(?:%s::)?" % s for s in spaces) + name
    shared, own, parsed = set(), {}, {}   # types that hold a Link by value: from headers for all files, from others for their own
    words, sought = {name}, None
    while words != sought:
        sought = set(words)
        found = git("grep", "-lwE", "|".join(sorted(words)), sha, "--", "tests", check=False)
        for path in (line.split(":", 1)[1] for line in found.stdout.splitlines()):
            if not path.endswith(CODE_EXT):
                continue
            if path not in parsed:
                shown = subprocess.run(["git", "-C", git.repo, "show", "%s:%s" % (sha, path)], capture_output=True, check=True)
                parsed[path] = list(statements(shown.stdout.decode("utf-8", "replace")))
            mine = own.setdefault(path, set())
            to = shared if path.endswith((".h", ".hh", ".hpp", ".inc", ".inl")) else mine
            for scope, record, _, text in parsed[path]:
                alias = re.match(r"(?:using\s+(\w+)\s*=\s*(?:%s)|typedef\s+(?:%s)\s+(\w+))$" % (link, link), text)
                held = "|".join([link] + sorted(shared | mine))
                member = scope == "struct" and record and re.match(
                    r"(?!(?:[\w()]+\s+)*static\b)" + _QUALIFIERS + r"(?:%s)(?:\s+const)?\s+\w+\s*(?:\[[^\]]*\]\s*)*(?=$|=|\{|,)" % held, text)
                new = (alias.group(1) or alias.group(2)) if alias else record.split("::")[-1] if member else None
                if new:
                    to.add(new)
                    words.add(new)
    lines = []
    for path, rows in sorted(parsed.items()):
        # a header's name that the file gives to something of its own is that thing there
        defined = {record.split("::")[-1] for scope, record, _, _ in rows if scope == "struct" and record}
        defined |= {m.group(1) for m in (re.match(r"using\s+(\w+)\s*=", row[3]) for row in rows) if m}
        held = "|".join([link] + sorted(shared - defined | own[path]))
        variable = re.compile(r"(?P<q>%s)(?:struct\s+|class\s+)?(?:%s)(?:\s+const)?\s+(?P<name>(?:\w+::)*\w+)\s*(?:\[[^\]]*\]\s*)*(?=$|=|\{|,)"
                              % (_QUALIFIERS, held))
        for scope, _, line, text in rows:
            m = variable.match(text)
            if not m:
                continue
            kept = re.search(r"\b(?:static|thread_local)\b", m.group("q"))
            if scope == "file" or kept and (scope == "function" or re.search(r"\binline\b", m.group("q"))):
                lines.append("%s:%d: %s" % (path, line, text[:160]))
    if lines:
        rep.add("link-at-exit", "fail", "a %s destroyed as the tests' program ends, and his end stops it: use Kept<> or Bare<> "
                "(tests/objects/made_player.h), or a reference to one made with ::new" % name, lines)
    else:
        rep.add("link-at-exit", "pass", "no %s of tests/ is a global or a static held by value" % name)


def check_code(rep, rows, game):
    addr = re.compile(game["addr_pattern"])
    named = re.compile(game["addr_name_pattern"])
    lo, hi = (int(x, 16) for x in game["addr_range"].split("-"))
    dirs = tuple(d.strip() for d in game["code_dirs"].split(",") if d.strip())
    addrs, ptrs, block = [], [], {}
    for path, n, text in rows:
        if not path.startswith(dirs) or not path.endswith(CODE_EXT):
            continue
        # A block comment opened on an earlier added line of the same file stays open; lines the diff doesn't show
        # are not known, so a block comment that started before the hunk is not seen (read the look lines).
        code, block[path] = strip_comments(text, block.get(path, False))
        if not code.strip():
            continue
        where = "%s:%d: %s" % (path, n, text.strip()[:160])
        if EXEMPT_CALL.search(code):
            pass
        elif CONSTANT.search(code) and any(lo <= int(h, 16) < hi for h in HEX.findall(code)):
            addrs.append(where + "  [a named constant set to a 3DS address]")
        elif addr.search(code) and not CONSTANT.search(code):
            addrs.append(where)
        elif named.search(code):
            addrs.append(where + "  [a name made of a 3DS address]")
        if "uintptr_t" in code or INT_PTR_CAST.search(code):
            ptrs.append(where)
    rep.add("addresses", "look" if addrs else "pass", "3DS addresses used as data, or held by a named constant or "
            "name: each must be a table read from the player's code.bin or a pointer the game computes, never a literal 3DS address" if addrs else "no 3DS address as data", addrs)
    rep.add("pointers", "look" if ptrs else "pass", "uintptr_t or a cast to an integer or float pointer: check what "
            "it points at and its width" if ptrs else "no uintptr_t, no integer pointer cast", ptrs)


def check_ledger(git, rep, sha, game, status_cmd=None):
    """test_ledger status on sha in a throwaway worktree, always removed. status_cmd (for the tests) replaces the
    status command; it gets the worktree's path."""
    missing = [v for v in ("ALBW_TEST_LEDGER", "ALBW_CODE_BIN") if not os.environ.get(v)] if status_cmd is None else []
    if missing:
        rep.add("ledger", "fail", "not checked: set %s (Dispatch note #828; the code.bin the tests run against)" % ", ".join(missing))
        return
    tmp = tempfile.mkdtemp(prefix="merge-check-")
    wt = os.path.join(tmp, "wt")
    try:
        git("worktree", "add", "--detach", "--quiet", wt, sha)
        wgit = Git(wt)
        for sub in (s.strip() for s in game["submodules"].split(",") if s.strip()):
            src = os.path.join(git.repo, sub)
            if not os.path.isdir(os.path.join(src, ".git")) and not os.path.isfile(os.path.join(src, ".git")):
                rep.add("ledger", "fail", "not checked: %s is not initialized in this checkout, to copy from (note #895)" % sub)
                return
            wgit("submodule", "init", sub)
            wgit("config", "submodule.%s.url" % sub, src)
            wgit("-c", "protocol.file.allow=always", "submodule", "update", "--quiet", "--reference", src, sub)
        if status_cmd is None:
            py = os.environ.get("ALBW_TEST_PYTHON") or sys.executable
            status_cmd = [sys.executable, os.path.join(wt, "tests", "differential", "run_capped.py"), "--mem-gb", game["mem_gb"],
                          "--secs", "5400", "--", py, os.path.join(wt, "tools", "test_ledger.py"), "status"]
        else:
            status_cmd = [part.replace("{wt}", wt) for part in status_cmd]
        r = subprocess.run(status_cmd, cwd=wt, capture_output=True, text=True,
                           env={k: v for k, v in os.environ.items() if k != "ALBW_TEST"})
        lines = (r.stdout + r.stderr).splitlines()
        passed = [l for l in lines if ": passed on this code" in l]
        other = [l.strip() for l in lines if re.match(r"\s+\S+: (not run|FAILED)", l)]
        if r.returncode or not passed and not other:
            rep.add("ledger", "fail", "the ledger's status did not run (exit %d)" % r.returncode, [l for l in lines if l.strip()][-15:])
        elif other:
            rep.add("ledger", "fail", "%d of %d tests not passed on %s: run them, or give each a reason in the report"
                    % (len(other), len(other) + len(passed), sha[:8]), other)
        else:
            rep.add("ledger", "pass", "all %d tests passed on %s" % (len(passed), sha[:8]))
    finally:
        if os.path.isdir(wt):   # only this worktree: other checkouts' worktrees are never pruned from here
            git("worktree", "remove", "--force", wt, check=False)
        shutil.rmtree(tmp, ignore_errors=True)


def run(argv=None, repo=None, status_cmd=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("sha")
    ap.add_argument("--base", default="origin/main", help="what the commit must fast-forward (default origin/main; fetch first)")
    ap.add_argument("--no-ledger", action="store_true", help="skip the ledger's status (it says so)")
    ap.add_argument("--no-audit", action="store_true", help="skip REA's audit of the function list (it says so)")
    ap.add_argument("--no-build", action="store_true", help="skip the programs' and the test programs' build (it says so)")
    for k, v in GAME.items():
        ap.add_argument("--" + k.replace("_", "-"), default=v, dest=k, help="per game (default %s)" % v)
    a = ap.parse_args(argv)
    game = {k: getattr(a, k) for k in GAME}
    git = Git(repo or REPO)
    try:
        sha = git("rev-parse", "--verify", a.sha + "^{commit}").stdout.strip()
        base = git("rev-parse", "--verify", a.base + "^{commit}").stdout.strip()
    except RuntimeError as e:
        print("merge_check: %s" % e, file=sys.stderr)
        return 2
    words = []
    wf = os.environ.get("MERGE_CHECK_PRIVATE_WORDS")
    if wf and os.path.isfile(wf):
        words = [w.strip() for w in open(wf, encoding="utf-8") if w.strip() and not w.startswith("#")]
    print("merge_check %s against %s (%s)%s" % (sha[:10], a.base, base[:10], "" if words else
          "; no MERGE_CHECK_PRIVATE_WORDS: machine and volume names are not checked"))
    rep = Report()
    check_history(git, rep, base, sha, game)
    rows = added_lines(git, base, sha)
    check_privacy(rep, rows, game, words)
    check_ported(git, rep, sha, game)
    check_runs_on(git, rep, sha, game)
    check_stops(git, rep, sha, game)
    check_inventory(git, rep, sha, game)
    check_replaced(git, rep, sha, game)
    check_sources(git, rep, sha, game)
    check_tests_apart(git, rep, sha, game)
    check_file_lists(git, rep, sha, game)
    check_link_at_exit(git, rep, sha, game)
    check_helpers(git, rep, sha, game)
    if a.no_audit:
        rep.add("functions", "look", "not checked (--no-audit)")
    else:
        check_functions(git, rep, sha, game)
    check_code(rep, rows, game)
    if a.no_build:
        rep.add("programs", "look", "not checked (--no-build)")
        rep.add("test-programs", "look", "not checked (--no-build)")
    else:
        check_programs(git, rep, sha, game)
        check_test_programs(git, rep, base, sha, game)
    if a.no_ledger:
        rep.add("ledger", "look", "not checked (--no-ledger)")
    else:
        check_ledger(git, rep, sha, game, status_cmd)
    bad = rep.failed()
    print("merge_check: %s" % ("FAIL (%s)" % ", ".join(bad) if bad else "pass (read any look lines)"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(run())
