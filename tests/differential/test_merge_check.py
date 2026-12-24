"""tools/merge_check.py on made-up commits: each check is fed one commit made to trip it.

Not a differential test: nothing here runs the original or reads a game file. Each case is a commit in a throwaway git
repository; the ledger's status is a stand-in command that prints status lines, so the throwaway worktree and its
removal are real but no test is looked up.
"""
import contextlib
import io
import os
import subprocess
import sys
import tempfile

import native
from check import test

ROOT = native.ROOT
sys.path.insert(0, str(ROOT / 'tools'))
import merge_check  # noqa: E402
import test_helpers  # noqa: E402

SRC = ['tests/differential/test_merge_check.py', 'tools/merge_check.py', 'tools/test_programs.py', 'tests/objects/build_cache.py', 'tools/port_progress.py', 'tools/replaced_by_ours.py', 'tools/rea_session.py', 'tools/test_helpers.py']
NOREPLY = merge_check.GAME['noreply']
PASSED = [sys.executable, '-c', "print('  t1: passed on this code 2026 (fingerprint a)'); print('  t2: passed on this code 2026 (fingerprint b)')"]


def git(repo, *args, email=NOREPLY, msg_env=None):
    env = dict(os.environ, GIT_AUTHOR_NAME='dev', GIT_AUTHOR_EMAIL=email, GIT_COMMITTER_NAME='dev', GIT_COMMITTER_EMAIL=email,
               GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_SYSTEM=os.devnull)
    return subprocess.run(['git', '-C', repo] + list(args), capture_output=True, text=True, env=env, check=True).stdout.strip()


def commit(repo, files, msg='a change', email=NOREPLY):
    for rel, text in files.items():
        p = os.path.join(repo, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'w').write(text)
        git(repo, 'add', rel)
    git(repo, 'commit', '-q', '-m', msg, email=email)
    return git(repo, 'rev-parse', 'HEAD')


def check(repo, sha, base, status=PASSED, extra=None):
    """extra None: --no-audit (the functions check has its own test). The repositories here have no CMakeLists.txt, so nothing is built."""
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = merge_check.run([sha, '--base', base, '--submodules', ''] + (['--no-audit'] if extra is None else list(extra)), repo=repo, status_cmd=status)
    verdicts = {}
    for line in out.getvalue().splitlines():
        f = line.split()
        if len(f) >= 2 and f[1] in ('pass', 'fail', 'look') and not f[0].endswith(':'):
            verdicts[f[0]] = f[1]
    return code, verdicts, out.getvalue()


@test('merge_check_each_check', sources=SRC)
def _each(c):
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        base = commit(repo, {'docs/ported.tsv': 'address\tstatus\n00401000\tfull\n', 'src/a.cpp': 'int a;\n'}, 'base')

        def fresh(files, msg='a change', email=NOREPLY):
            git(repo, 'checkout', '-q', '--detach', base)
            return commit(repo, files, msg, email)

        ok = fresh({'src/b.cpp': 'int b = 1;  // fine\n'})
        code, v, out = check(repo, ok, base, extra=[])
        c.check(code == 0 and set(v.values()) == {'pass'} and len(v) == 20, 'a clean commit passes every check: %s' % v)
        c.check('all 2 tests passed' in out, 'the ledger line counts the passes')

        # fast-forward: two commits, and a commit not on the base
        git(repo, 'checkout', '-q', '--detach', ok)
        two = commit(repo, {'src/c.cpp': 'int c;\n'})
        c.check(check(repo, two, base)[1]['fast-forward'] == 'fail', 'two commits fail')
        git(repo, 'checkout', '-q', '--detach', base)
        moved = commit(repo, {'src/d.cpp': 'int d;\n'})
        c.check(check(repo, ok, moved)[1]['fast-forward'] == 'fail', 'a commit the base has moved past fails')

        # author and trailers
        c.check(check(repo, fresh({'src/e.cpp': 'int e;\n'}, email='someone@example.com'), base)[1]['author'] == 'fail', 'another author fails')
        sha = fresh({'src/e.cpp': 'int e;\n'}, msg='a change\n\nCo-Authored-By: a bot <bot@example.com>')
        c.check(check(repo, sha, base)[1]['author'] == 'fail', 'a Co-Authored-By trailer fails')
        sha = fresh({'src/e.cpp': 'int e;\n'}, msg='a change\n\nClaude-Session: https://example.com/x')
        c.check(check(repo, sha, base)[1]['author'] == 'fail', 'a Claude-Session trailer fails')

        # privacy
        for text, what in (('see /Users/someone/x\n', 'a home folder'), ('on /Volumes/Disk/x\n', 'a volume'),
                           ('mail me at a.person@example.org\n', 'an email'), ('D:\\Games\\x\n', 'a drive path')):
            code, v, _ = check(repo, fresh({'docs/x.md': text}), base)
            c.check(v['privacy'] == 'fail' and code == 1, 'privacy fails on %s' % what)
        c.check(check(repo, fresh({'docs/x.md': 'in "C:/Games/retro-re", for all\n'}), base)[1]['privacy'] == 'pass', 'the folder all players share passes')
        for text in ('C:/Games/retro-re/mine\n', 'C:/Games/other\n', '"C:/Games/retro-re" and /Users/someone/x\n'):
            c.check(check(repo, fresh({'docs/x.md': text}), base)[1]['privacy'] == 'fail', 'but nothing more than it: %s' % text.strip())
        code, v, _ = check(repo, fresh({'docs/x.md': 'TODO: later\n'}), base)
        c.check(v['privacy'] == 'look' and code == 0, 'TODO is a look, not a fail')
        c.check(check(repo, fresh({'docs/x.md': 'a todo list\n'}), base)[1]['privacy'] == 'pass', 'a lower-case todo is not TODO')
        words = os.path.join(repo, '..', 'words-%d.txt' % os.getpid())
        open(words, 'w').write('# private\nsecretbox\n')
        os.environ['MERGE_CHECK_PRIVATE_WORDS'] = words
        try:
            c.check(check(repo, fresh({'docs/x.md': 'built on SecretBox\n'}), base)[1]['privacy'] == 'fail',
                    'a word from MERGE_CHECK_PRIVATE_WORDS fails, in any case')
            c.check(check(repo, fresh({'docs/x.md': 'a topsecretboxes list\n'}), base)[1]['privacy'] == 'pass',
                    'but not inside a longer word')
        finally:
            del os.environ['MERGE_CHECK_PRIVATE_WORDS']
            os.unlink(words)

        # ported.tsv
        sha = fresh({'docs/ported.tsv': 'address\tstatus\n00401000\tfull\n00402000\tfull\n00401000\tpartial\n'})
        code, v, out = check(repo, sha, base)
        c.check(v['ported'] == 'fail' and '00401000: lines 2 and 4' in out, 'an address twice in ported.tsv fails')

        # stops (ALBW-290): a notPorted() at an address the base's ported.tsv counts as full (00401000)
        code, v, out = check(repo, fresh({'src/s.cpp': 'void f() { albw::notPorted(0x00401000); }\n'}), base)
        c.check(v['stops'] == 'fail' and code == 1 and 'src/s.cpp:1' in out and '0x00401000' in out,
                'a notPorted() at a full row fails, naming the call and the address: %s' % out[-300:])
        sha = fresh({'src/s.cpp': 'void f() { notPorted(0x401000); }\n'})
        c.check(check(repo, sha, base)[1]['stops'] == 'fail', 'and with the address written short')
        sha = fresh({'src/s.cpp': 'void f() { albw::notPorted(0x00401000); }\n',
                     'docs/ported.tsv': 'address\tstatus\n00401000\treplacement\n'})
        c.check(check(repo, sha, base)[1]['stops'] == 'pass', 'a replacement row is not a full one')
        for text, what in (('// was albw::notPorted(0x00401000);\n', 'a comment'),
                           ('void f() { albw::noLibrary(0x00401000, "sound library"); }\n', 'noLibrary'),
                           ('void f() { albw::notPorted(0x00402000); }\n', 'an address with no row'),
                           ('void f() { albw::originalFaults(0x00401000, "x"); }\n', 'originalFaults')):
            c.check(check(repo, fresh({'src/s.cpp': text}), base)[1]['stops'] == 'pass', 'no stops fail for %s' % what)
        c.check(check(repo, fresh({'docs/s.md': 'albw::notPorted(0x00401000);\n'}), base)[1]['stops'] == 'pass',
                'docs are not code')

        # inventory.md's headline against ported.tsv (ALBW-228): one function of 1 KB of 3 KB ported at the base
        inv = 'address\tsize\tupstream_status\tupstream_source\tsubsystem\n00401000\t1024\t-\t-\tplayer\n00402000\t2048\t-\t-\tenemies\n'
        head = '# Function inventory\n\n## What we have ported\n\nFrom it. %s are reproduced in full.\n'
        good = {'docs/port-inventory.tsv': inv,
                'docs/inventory.md': head % '**1 functions, 1.00 KB of 3 KB (33.33%); 0 functions, 0.00 KB replaced; 2.0 KB left**'}
        code, v, out = check(repo, fresh(good), base)
        c.check(v['inventory'] == 'pass' and code == 0, 'a headline that matches ported.tsv passes: %s' % out[-300:])
        two = 'address\tstatus\n00401000\tfull\n00402000\tfull\n'
        code, v, out = check(repo, fresh(dict(good, **{'docs/ported.tsv': two})), base)
        c.check(v['inventory'] == 'fail' and code == 1 and '(functions, KB ported, percent, KB left)' in out and '1 functions, 1.00 KB' in out
                and '2 functions, 3.00 KB of 3 KB (100.00%); 0 functions, 0.00 KB replaced; 0.0 KB left' in out
                and 'tools/inventory.py --analysis' in out,
                'a ported.tsv row added without regenerating fails, naming the stale numbers and the command: %s' % out[-500:])
        code, v, out = check(repo, fresh(dict(good, **{'docs/ported.tsv': two, 'docs/inventory.md': head % '**2 functions, 3.00 KB of 3 KB (100.00%); 0 functions, 0.00 KB replaced; 0.0 KB left**'})), base)
        c.check(v['inventory'] == 'pass', 'and passes once regenerated: %s' % out[-300:])
        # a replacement row (ALBW-267): counted as replaced, apart from ported and from what is left
        rep = 'address\tstatus\n00401000\tfull\n00402000\treplacement\n'
        code, v, out = check(repo, fresh(dict(good, **{'docs/ported.tsv': rep})), base)
        c.check(v['inventory'] == 'fail' and '(functions replaced, KB replaced, KB left)' in out
                and '1 functions, 1.00 KB of 3 KB (33.33%); 1 functions, 2.00 KB replaced; 0.0 KB left' in out,
                'a replacement row added without regenerating fails, naming what it replaces and what is left: %s' % out[-500:])
        code, v, out = check(repo, fresh(dict(good, **{'docs/ported.tsv': rep, 'docs/inventory.md': head % '**1 functions, 1.00 KB of 3 KB (33.33%); 1 functions, 2.00 KB replaced; 0.0 KB left**'})), base)
        c.check(v['inventory'] == 'pass', 'and passes once regenerated: %s' % out[-300:])
        code, v, out = check(repo, fresh(dict(good, **{'docs/inventory.md': '# Function inventory\n'})), base)
        c.check(v['inventory'] == 'fail' and 'no ported headline' in out, 'an inventory.md without the headline fails')
        code, v, out = check(repo, fresh(dict(good, **{'docs/ported.tsv': 'address\tstatus\n00401000\tfull\n00409000\tfull\n'})), base)
        c.check(v['inventory'] == 'fail' and '00409000' in out, 'a full row the inventory does not list fails, naming it')

        # addresses
        code, v, out = check(repo, fresh({'src/f.cpp': 'auto* p = (Thing*)0x00712345;\n'}), base)
        c.check(v['addresses'] == 'look' and 'src/f.cpp:1' in out, 'a 3DS address as data is a look')
        for text, what in (('// was at 0x00412345\n', 'a comment'), ('int x; /* 0x00412345 */\n', 'a block comment'),
                           ('albw::notPorted(0x00412345);\n', 'notPorted'), ('albw::originalFaults(0x00412345, "x");\n', 'originalFaults'),
                           ('albw::noLibrary(0x00412345, "sound library");\n', 'noLibrary'),
                           ('const char* s = "// 0x0"; int y = 0x10;\n', 'a small number'),
                           ('constexpr uint32_t kSize = 0x00000100;\n', 'a named constant of a small number'),
                           ('constexpr uint32_t kHeap = 0x00800000;\n', 'a constant just past the range'),
                           ('constexpr uint32_t kHeap = 0x000FFFFC;\n', 'a constant just below it'),
                           ('  kHop = 0x1E,   // 0x0040DB4C\n', 'an enumerator with an address comment')):
            c.check(check(repo, fresh({'src/g.cpp': text}), base)[1]['addresses'] == 'pass', 'no look for %s' % what)
        c.check(check(repo, fresh({'docs/h.md': 'auto* p = (Thing*)0x00712345;\n'}), base)[1]['addresses'] == 'pass', 'docs are not code')
        # ALBW-214's shape (#865): an enum giving a game object's field 3DS vtable addresses as values
        code, v, out = check(repo, fresh({'src/k.h': 'enum class Kind : uint32_t {\n    Vtable6E88C4 = 0x006E88C4,\n    None = 0,\n};\n'}), base)
        c.check(v['addresses'] == 'look' and 'src/k.h:2' in out and 'a named constant set to a 3DS address' in out and 'src/k.h:3' not in out,
                'an enumerator set to a 3DS address is a look: %s' % out[-300:])
        for text, what in (('constexpr uint32_t kRoot = 0x004ECA48;\n', 'a constexpr'), ('#define ROOT 0x004ECA48\n', 'a define'),
                           ('static const int kTable = 0x6C53D8;\n', 'a const of six digits'), ('constexpr uint32_t kTop = 0x007FFFFC;\n', 'the top of the range'),
                           ('constexpr uint32_t kLow = 0x00100000;\n', 'the bottom of the range'), ('  kRoot = 0x004ECA48,\n', 'an enumerator')):
            code, v, out = check(repo, fresh({'src/g.cpp': text}), base)
            c.check(v['addresses'] == 'look' and 'a named constant set to a 3DS address' in out, 'a look for %s' % what)
        code, v, out = check(repo, fresh({'src/m.cpp': 'if (kind == Kind::Addr0040DB4C) run();\n'}), base)
        c.check(v['addresses'] == 'look' and 'a name made of a 3DS address' in out, 'a name made of an address is a look')

        # pointers
        c.check(check(repo, fresh({'src/i.cpp': 'uintptr_t v = 0;\n'}), base)[1]['pointers'] == 'look', 'uintptr_t is a look')
        c.check(check(repo, fresh({'src/i.cpp': 'auto* w = reinterpret_cast<const uint32_t*>(bytes);\n'}), base)[1]['pointers'] == 'look',
                'reinterpret_cast to an integer pointer is a look')
        c.check(check(repo, fresh({'src/i.cpp': 'auto* t = reinterpret_cast<Thing*>(p);\n'}), base)[1]['pointers'] == 'pass',
                'a cast to a class pointer is not')

        # ledger: a test not run fails, the stand-in's crash fails, and the worktree goes either way
        notrun = [sys.executable, '-c', "print('  t1: passed on this code 2026 (fingerprint a)'); print('  t2: not run on this code (fingerprint b)')"]
        code, v, out = check(repo, ok, base, status=notrun)
        c.check(v['ledger'] == 'fail' and code == 1 and 't2: not run' in out, 'a test not run on the commit fails')
        crash = [sys.executable, '-c', 'import sys; sys.exit(3)']
        c.check(check(repo, ok, base, status=crash)[1]['ledger'] == 'fail', 'a status that did not run fails')
        seen = [sys.executable, '-c', "import os; print('  t1: passed on this code 2026 (fingerprint a)' if os.path.isfile('src/b.cpp') else 'no tree')"]
        c.check(check(repo, ok, base, status=seen)[1]['ledger'] == 'pass', 'the status runs in a checkout of the commit')
        listed = git(repo, 'worktree', 'list').splitlines()
        c.check(len(listed) == 1, 'every throwaway worktree is removed, after passes and fails: %s' % listed)
        code, v, _ = check(repo, ok, base, extra=['--no-ledger'])
        c.check(v['ledger'] == 'look' and code == 0, '--no-ledger says it did not check')
        code, v, _ = check(repo, ok, base, extra=['--no-ledger', '--no-audit'])
        c.check(v['functions'] == 'look' and code == 0, '--no-audit says it did not check')
        code, v, _ = check(repo, ok, base, extra=['--no-ledger', '--no-build'])
        c.check(v['programs'] == v['test-programs'] == 'look' and code == 0, '--no-build says it did not check')


# A made-up code image for REA's audit: 0x00100000 tests r0 and returns 0 or r0 + 1 by two paths, and 0x00100020 calls it.
AUDIT_CODE = [0xE92D4010, 0xE1A04000, 0xE3540000, 0x0A000001, 0xE3A00000, 0xE8BD8010,   # push; mov r4, r0; cmp; beq +0x18; ...
              0xE2840001, 0xE8BD8010,                                                 # 0x00100018: add r0, r4, #1; pop
              0xE92D4010, 0xEBFFFFF5, 0xE8BD8010, 0xE1A00000,                          # 0x00100020: push; bl 0x00100000; pop
              # 0x00100030, Thumb: push {r4, lr}; movs r4, r0; movs r1, r0; lsrs r0, r0, #8; pop {r4, pc}; nop. Read as ARM
              # its second word is beq 0x00100040, past its end.
              0x0004B510, 0x0A000001, 0x46C0BD10,
              0xE12FFF1E, 0xE12FFF1E]                                                  # 0x0010003C: bx lr, twice
GOOD_LIST = 'address\tsize\n00100000\t32\n00100020\t16\n'
KINDS_LIST = ('address\tsize\tsubsystem\tkind\n00100000\t32\tx\t\n00100020\t16\tx\t\n00100030\t12\tx\tthumb\n'
              '0010003C\t8\tx\t\n')
PLANTED = 'address\tsize\n00100000\t24\n00100018\t8\n00100020\t16\n'   # 0x00100018: reached only by 0x00100000's beq


@test('merge_check_replaced', sources=SRC)
def _replaced(c):
    """Upstream's copies our code took over: the list must be what docs/ported.tsv gives (ALBW-293)."""
    import port_progress
    import replaced_by_ours
    cols = 'address\tsize\tupstream_status\tupstream_source\tsubsystem\tevidence\tported_where\treaching_tests\n'
    inv = cols + ''.join('%s\t16\thonest\t%s\tx\tx\t\t\n' % r for r in (
        ('00401000', 'up/one.c'), ('00402000', 'up/two.c'), ('00403000', 'up/two.c'), ('00404000', 'up/four.c'), ('00405000', 'up/five.c')))
    native = '# a comment\nup/one.c\thonest\t1\nup/two.c\thonest\t2\nup/four.c\thonest\t1\nup/five.c\thonest\t1\n'
    hand = 'address\tours\tupstream_source\n00405000\tsrc/h.cpp\tup/five.c\n'

    def ported(tests='startup_one'):
        return ('address\tstatus\tported_where\treaching_tests\tstory\tnote\n'
                '00401000\tfull\tsrc/a.cpp One\t%s\tS-1\t\n00402000\treplacement\tsrc/b.cpp Two\t\tS-2\t\n'
                '00403000\tpartial\tsrc/b.cpp Three\tt3\tS-2\thalf\n'
                '00404000\tfull\tup/four.c (upstream source, built natively)\tupstream_x_1\tS-3\t\n'
                '00405000\tfull\tsrc/h.cpp Five\tt5\tS-3\t\n') % tests
    good = replaced_by_ours.replaced_by_ours(port_progress.read_rows(inv)[1], port_progress.parse_ported(ported()), native, hand)
    listed = [l.split('\t')[:3] for l in good.splitlines() if l[:2] == '00']
    c.check(listed == [['00401000', 'up/one.c', 'yes'], ['00402000', 'up/two.c', 'no']],
            "ours is listed, a file with a function still upstream's is kept, upstream's own, partial and hand rows are not: %s" % listed)
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        files = {'docs/port-inventory.tsv': inv, 'shared/native_sources.txt': native, 'shared/hand_ported.tsv': hand}
        base = commit(repo, dict(files, **{'docs/ported.tsv': ported()}), 'base')

        def verdict(text, tests='startup_one'):
            git(repo, 'checkout', '-q', '--detach', base)
            sha = commit(repo, {'shared/replaced_by_ours.tsv': text, 'docs/ported.tsv': ported(tests), 'src/x.cpp': 'int x;\n'})
            _, v, out = check(repo, sha, base)
            return v['replaced'], out
        c.check(verdict(good)[0] == 'pass', 'the generated list passes')
        v, out = verdict(''.join(l for l in good.splitlines(True) if not l.startswith('00401000')))
        c.check(v == 'fail' and '00401000: ours in src/a.cpp One' in out and 'up/one.c' in out, 'an entry removed is named: %s' % out)
        v, out = verdict(good + '00404000\tup/four.c\tyes\tsrc/z.cpp\tS-9\n')
        c.check(v == 'fail' and '00404000: listed' in out, 'an entry whose code is still upstream\'s is named')
        v, out = verdict(good.replace('up/two.c\tno', 'up/two.c\tyes'))
        c.check(v == 'fail' and '00402000: its row is stale' in out, 'a stale row is named')
        v, out = verdict(good, 'upstream_x_2')
        c.check(v == 'fail' and '00401000: only upstream_x_2' in out, 'a row tested only by an upstream test is named')


def report(function, *args, **kw):
    """One check run by itself: its verdict and what it printed."""
    rep = merge_check.Report()
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        function(args[0], rep, *args[1:], **kw)
    return rep.results[0][1], out.getvalue()


@test('merge_check_runs_on', sources=SRC)
def _runs_on(c):
    """A row whose function runs on into the next one names it (ALBW-339)."""
    falls = '# a comment\nfrom\tinto\n00401000\t00401010\n00402000\t00402010\n00403000\t00403010\n'
    head = 'address\tstatus\tported_where\treaching_tests\tstory\tnote\n'
    good = ('00401000\tfull\tsrc/a.cpp One (runs on into 0x00401010)\tt1\tS-1\t\n00401010\tfull\tsrc/a.cpp Two\tt1\tS-1\t\n'
            '00402000\treplacement\tsrc/b.cpp Three\tt1\tS-1\truns on into 0x00402010, the wait\n00404000\tfull\tsrc/c.cpp\tt1\tS-1\t\n')
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        commit(repo, {'docs/ported.tsv': head + good}, 'base')

        def verdict(ported, waived=None):
            sha = commit(repo, {'shared/falls_into.tsv': falls, 'docs/ported.tsv': head + ported, 'src/n.cpp': 'int n%d;\n' % next(turn)})
            return report(merge_check.check_runs_on, merge_check.Git(repo), sha, merge_check.GAME, waived=waived or {})
        turn = iter(range(100))
        v, out = report(merge_check.check_runs_on, merge_check.Git(repo), git(repo, 'rev-parse', 'HEAD'), merge_check.GAME, waived={})
        c.check(v == 'pass' and 'no shared/falls_into.tsv' in out, 'a commit with no list passes: %s' % out)
        v, out = verdict(good)
        c.check(v == 'pass' and 'all 2 rows' in out, 'rows that name it, in any column, pass; one with no row is not asked for: %s' % out)
        v, out = verdict(good.replace('0x00402010', 'the next'))
        c.check(v == 'fail' and '00402000 runs on into 0x00402010: check that our code does that part too, then name 0x00402010 in its row' in out
                and '00401000 runs' not in out, 'a row that leaves it out fails, saying what to do: %s' % out)
        v, out = verdict(good.replace('0x00401010', '0x004010100'))
        c.check(v == 'fail' and '00401000 runs' in out, 'a longer number is not its name: %s' % out)
        v, out = verdict(good.replace('(runs on into 0x00401010)', ''))
        c.check(v == 'fail' and '00401000 runs' in out, "the target's own row does not count: %s" % out)
        v, out = verdict(good.replace('0x00402010', 'the next'), {'00402000': 'why'})
        c.check(v == 'pass' and 'but for 1 waived' in out, 'a waived row passes: %s' % out)
        v, out = verdict(good, {'00402000': 'why'})
        c.check(v == 'look' and '00402000: its row names 0x00402010' in out, 'a waiver no longer needed is a look: %s' % out)
    c.check(all(merge_check.RUNS_ON_WAIVED.values()), "every row on the tool's list has a reason")


@test('merge_check_sources', sources=SRC)
def _sources(c):
    """A ported file CMakeLists.txt leaves out fails (ALBW-316)."""
    head = 'address\tstatus\tported_where\n'
    rows = ('00401000\tfull\tsrc/a.cpp One\n00402000\tpartial\tsrc/b.cpp Two; src/a.cpp Three\n'
            '00403000\tfull\tsrc/work8/up.cpp (upstream source, built natively)\n00404000\tfull\tsrc/crt/h.h Four\n')
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        commit(repo, {'src/a.cpp': 'int a;\n', 'src/b.cpp': 'int b;\n', 'src/c.cpp': 'int c;\n', 'docs/ported.tsv': head + rows}, 'base')

        def verdict(cmake, outside):
            sha = commit(repo, {'CMakeLists.txt': cmake})
            return report(merge_check.check_sources, merge_check.Git(repo), sha, merge_check.GAME, outside=outside)
        v, out = report(merge_check.check_sources, merge_check.Git(repo), git(repo, 'rev-parse', 'HEAD'), merge_check.GAME, outside={})
        c.check(v == 'pass' and 'no CMakeLists.txt' in out, 'a commit with no CMakeLists.txt passes: %s' % out)
        v, out = verdict('add_library(x src/a.cpp\n  src/b.cpp)\n', {})
        c.check(v == 'pass' and 'all 2 ported files' in out and 'src/c.cpp' not in out,
                "every ported file listed passes; upstream's paths, headers and files with no row are not asked for: %s" % out)
        v, out = verdict('add_library(x src/a.cpp)\n', {})
        c.check(v == 'fail' and 'src/b.cpp: 1 ported (00402000)' in out and 'src/a.cpp:' not in out, 'a file left out fails, naming it and its row: %s' % out)
        v, out = verdict('add_library(x src/a.cpp)   # src/b.cpp\n', {})
        c.check(v == 'fail', 'a file named only in a comment is left out')
        v, out = verdict('add_library(x src/a.cpp src/b.cpp.in)\nset(y extern/src/b.cpp)\n', {'src/a.cpp.x': ''})
        c.check(v == 'fail', "another folder's file of the same name is not ours: %s" % out)
        v, out = verdict('add_library(x src/a.cpp )\n', {'src/b.cpp': 'why'})
        c.check(v == 'pass' and 'but for 1 listed with a reason' in out, 'a file left out with a reason passes: %s' % out)
        v, out = verdict('add_library(x src/a.cpp src/b.cpp )\n', {'src/b.cpp': 'why'})
        c.check(v == 'look' and 'src/b.cpp: in CMakeLists.txt' in out, 'a reason no longer needed is a look: %s' % out)
    c.check(all(merge_check.OUTSIDE_PROGRAMS.values()), 'every file on the tool\'s list has a reason')


@test('merge_check_tests_apart', sources=SRC)
def _tests_apart(c):
    """A program with a test's code in it fails (ALBW-397)."""
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        good = ('add_library(core src/a.cpp)   # its tests are in tests/a\nadd_executable(core_tests EXCLUDE_FROM_ALL tests/a.cpp)\n'
                'target_include_directories(core_tests PRIVATE tests/objects)\ntarget_link_libraries(core_tests PRIVATE core)\n'
                'file(GLOB ops CONFIGURE_DEPENDS tests/objects/*_ops.cpp)\nadd_executable(more_tests EXCLUDE_FROM_ALL ${ops})\n')
        files = {'src/a.cpp': '#include "tests.h"\n#include "latests/b.h"\n// #include "../tests/a.h"\n', 'tests/a.h': 'int a;\n', 'CMakeLists.txt': good}

        def verdict(changed):
            sha = commit(repo, dict(files, **changed))
            return report(merge_check.check_tests_apart, merge_check.Git(repo), sha, merge_check.GAME)
        v, out = verdict({})
        c.check(v == 'pass', "the tests' own targets, a comment and names that only look like it pass: %s" % out)
        for text in ('#include "../tests/a.h"\n', '  #  include <tests/a.h>\n', '#include "../../tests/gfx/words_check.h"\n'):
            v, out = verdict({'src/a.cpp': '\n' + text})
            c.check(v == 'fail' and 'src/a.cpp:2:' in out, 'an include of a file of tests/ fails, naming its line: %s' % out)
        for name, line in (('a source', 'add_executable(game src/a.cpp tests/a.cpp)'), ('a source added later', 'target_sources(core PRIVATE\n  tests/a.cpp)'),
                           ('a folder', 'target_include_directories(core PUBLIC tests)'), ('a quoted folder', 'target_include_directories(core PUBLIC "${CMAKE_SOURCE_DIR}/tests")'),
                           ('a folder for all', 'include_directories(tests/objects)'), ('a list of files', 'add_library(game ${ops})'),
                           ('a list set by hand', 'set(more src/a.cpp tests/a.cpp)\nadd_library(game ${more})'),
                           ("a tests' target linked", 'target_link_libraries(core PRIVATE core_tests)'), ('a whole folder', 'add_subdirectory(tests)')):
            v, out = verdict({'CMakeLists.txt': good + line + '\n'})
            c.check(v == 'fail' and 'CMakeLists.txt: ' in out, '%s of tests/ in a program fails: %s' % (name, out))


@test('merge_check_link_at_exit', sources=SRC)
def _link_at_exit(c):
    """A Link of the tests that would be destroyed as their program ends fails (ALBW-473)."""
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')

        def verdict(files):
            git(repo, 'checkout', '-q', '--orphan', 'case%d' % verdict.n)
            git(repo, 'rm', '-rqf', '--ignore-unmatch', '.')
            verdict.n += 1
            sha = commit(repo, files)
            return report(merge_check.check_link_at_exit, merge_check.Git(repo), sha, merge_check.GAME)
        verdict.n = 0
        good = ('#include "made_player.h"\n'
                'using albw::player::Player;\n'
                'Kept<Player> gKept;\n'
                'inline Bare<albw::player::Player> gBare;\n'
                'Player& gRef = *::new Player(nullptr);\n'
                'static albw::player::Player* gPointer = nullptr;\n'
                'extern Player gElsewhere;\n'
                'Player make();\n'
                'void use(Player &him) {\n'
                '    Player local;\n'
                '    static Player& same = him;\n'
                '    const char* text = "Player gText; {";   // Player gComment;\n'
                '}\n'
                '/* Player gBlock; */\n'
                'struct World { Player player; static Player* other; };\n'
                'World& world() { static World* const w = new World; return *w; }\n'
                'std::unique_ptr<World> gOwned;\n')
        v, out = verdict({'tests/objects/a.cpp': good, 'tests/objects/b.cpp': 'struct World { int n; };\nWorld gOther;\n'})
        c.check(v == 'pass', 'what is not destroyed at the end, and a struct of the same name elsewhere without one, pass: %s' % out)
        v, out = verdict({'tests/objects/h.h': 'struct World { albw::player::Player player; };\n',
                          'tests/objects/a.cpp': 'using World = albw::Object00709DF8;\nWorld gWorld;\n',
                          'tests/objects/b.cpp': 'struct World { int n; };\nWorld gOther;\n'})
        c.check(v == 'pass', "a name a header gives to a holder and a file gives to something else passes there: %s" % out)
        for what, text, line in (
                ('a plain global', 'Player gPlayer;', 1), ('a static of its full name', 'static albw::player::Player body;', 1),
                ('an inline one', 'inline Player gX;', 1), ('a braced one', 'namespace {\nPlayer gX{nullptr};\n}', 2),
                ('an array', 'namespace objtest {\n\nalbw::player::Player gAll[2][3];\n}', 3),
                ('an alias', 'using Link = albw::player::Player;\nLink gLink;', 2),
                ('a static local', 'void f() {\n    if (true) {\n        static Player body;\n    }\n}', 3),
                ('a static inline member', 'struct S {\n    static inline Player him;\n};', 2),
                ('a member defined outside', 'struct S { static Player him; };\nPlayer S::him;', 2),
                ('a struct that holds one', 'struct Him {\n    int a = 0;\n    Player player;\n};\nHim gHim;', 5),
                ('a struct in a struct', 'struct Him { Player player; };\nstruct All { Him him[2]; };\nstatic All all{};', 3),
                ('a struct and its variable', 'struct Him {\n    Player player;\n} gHim;', 3)):
            v, out = verdict({'tests/objects/a.cpp': text + '\n'})
            c.check(v == 'fail' and 'tests/objects/a.cpp:%d: ' % line in out, '%s fails, naming its line: %s' % (what, out))
        v, out = verdict({'tests/objects/h.h': 'struct Him { albw::player::Player player; };\n',
                          'tests/objects/a.cpp': '#include "h.h"\nHim gHim;\n'})
        c.check(v == 'fail' and 'tests/objects/a.cpp:2: ' in out, "a global of a header's struct that holds one fails: %s" % out)


@test('merge_check_file_lists', sources=SRC)
def _file_lists(c):
    """The reader of the model files' own GPU lists included anywhere but where a file is taken in fails (ALBW-430)."""
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        files = {'src/platform/assets/bch_model.cpp': '#include "bch_lists.h"\n', 'src/platform/gfx/record/file_lists.cpp': '#include "file_lists.h"\n#include "../../assets/bch_lists.h"\n',
                 'src/game/graphics/bch_file.cpp': '#include "platform/gfx/record/file_lists.h"\n', 'tests/a.cpp': '#include "../src/platform/assets/bch_lists.h"\n',
                 'src/game/graphics/mesh_draw.cpp': '', 'src/platform/gfx/renderer/a.h': '',
                 'src/game/a.cpp': '// #include "platform/assets/bch_lists.h"\n#include "other_bch_lists.h"\n#include "bch_lists.hpp"\n'}

        def verdict(changed):
            sha = commit(repo, dict(files, **changed))
            return report(merge_check.check_file_lists, merge_check.Git(repo), sha, merge_check.GAME)
        v, out = verdict({})
        c.check(v == 'pass', 'the readers, the loader, the tests, a comment and names that only look like it pass: %s' % out)
        for path, text in (('src/game/graphics/mesh_draw.cpp', '#include "platform/assets/bch_lists.h"\n'), ('src/game/graphics/mesh_draw.cpp', ' #  include <bch_lists.h>\n'),
                           ('src/game/graphics/mesh_draw.cpp', '#include "platform/gfx/record/file_lists.h"\n'), ('src/platform/gfx/renderer/a.h', '#include "../record/file_lists.h"\n'),
                           ('src/game/graphics/bch_file.cpp', '#include "platform/assets/bch_lists.h"\n')):
            v, out = verdict({path: '\n' + text})
            c.check(v == 'fail' and path + ':2:' in out, 'an include somewhere else fails, naming its line: %s' % out)


@test('merge_check_helpers', sources=SRC)
def _helpers(c):
    """An op module that changes something not its own as it is imported or made fails (ALBW-472)."""
    with tempfile.TemporaryDirectory() as repo:
        git(repo, 'init', '-q', '-b', 'main')
        run = 'import near\nimport hooks\n\n\nclass _Original:\n    def __init__(self):\n        self.near = near.Ops(self)\n        self.hook = hooks.Ops(self)\n'
        near = "OPS = ('near',)\nTABLE = {}\nfor i in range(3):\n    TABLE[i] = 2 * i\n\n\nclass Ops:\n    def __init__(self, o):\n        self.o = o\n"
        hooks = "OPS = ('hook',)\n\n\nclass Ops:\n    def __init__(self, o):\n        o.uc.hook_add(4, self.seen, None, 8, 8)\n"
        files = {'tests/objects/startup_run.py': run, 'tests/objects/near.py': near, 'tests/objects/hooks.py': hooks, 'tests/objects/table.py': 'T = {}\n'}

        def verdict(changed):
            sha = commit(repo, dict(files, **changed))
            return report(merge_check.check_helpers, merge_check.Git(repo), sha, merge_check.GAME)
        v, out = verdict({})
        c.check(v == 'pass', 'a module that works out its own table, one whose constructor puts a hook on and one with no ops pass: %s' % out)
        for line, text in ((10, near + '        o.near = 1\n'), (10, near + '        o.list.append(self)\n'), (2, near.replace('TABLE = {}', 'import table; TABLE = table.T')),
                           (3, near.replace('for i', 'print(1)\nfor i')), (7, near.replace('class Ops:', '@print\nclass Ops:'))):
            v, out = verdict({'tests/objects/near.py': text})
            c.check(v == 'fail' and 'tests/objects/near.py: line ' in out and 'hooks.py' not in out, 'one that does more fails, with its name and line: %s' % out)
        v, out = verdict({'tests/objects/hooks.py': hooks + '        o.more = 1\n'})
        c.check(v == 'fail' and 'tests/objects/hooks.py: line 7: o.more = 1' in out, 'one that does more than put a hook on fails: %s' % out)
        was = dict(test_helpers.COUNT_FOR_ALL)
        try:
            test_helpers.COUNT_FOR_ALL['near'] = 'a reason'
            v, out = verdict({'tests/objects/near.py': near + '        o.near = 1\n'})
            c.check(v == 'pass', 'one with a reason passes: %s' % out)
            v, out = verdict({})
            c.check(v == 'fail' and 'take it off' in out, 'a reason no longer needed fails: %s' % out)
        finally:
            test_helpers.COUNT_FOR_ALL.clear()
            test_helpers.COUNT_FOR_ALL.update(was)
    c.check(all(test_helpers.COUNT_FOR_ALL.values()), 'every module on the list has a reason')


@test('merge_check_programs', sources=SRC)
def _programs(c):
    """The programs check builds a made-up project with this machine's cmake and ninja (ALBW-316)."""
    import shutil
    c.check(bool(shutil.which('cmake') and shutil.which('ninja')), 'cmake and ninja are found on this machine')
    game = dict(merge_check.GAME, submodules='extern/kit', programs='lib,one,two')
    cmake = ('cmake_minimum_required(VERSION 3.20)\nproject(p LANGUAGES CXX)\nadd_library(lib STATIC %s)\n'
             'target_include_directories(lib PUBLIC extern/kit)\n'
             'foreach(p one two)\n  add_executable(${p} EXCLUDE_FROM_ALL ${p}.cpp)\n  target_link_libraries(${p} PRIVATE lib)\nendforeach()\n')
    with tempfile.TemporaryDirectory() as tmp:
        kit, repo = os.path.join(tmp, 'kit'), os.path.join(tmp, 'repo')
        for r in (kit, repo):
            os.makedirs(r)
            git(r, 'init', '-q', '-b', 'main')
        commit(kit, {'kit.h': 'inline int kit() { return 1; }\n'}, 'the kit')
        git(repo, '-c', 'protocol.file.allow=always', 'submodule', '--quiet', 'add', kit, 'extern/kit')
        files = {'a.cpp': '#include "kit.h"\nint b();\nint a() { return b() + kit(); }\n', 'b.cpp': 'int b() { return 2; }\n',
                 'one.cpp': 'int a();\nint main() { return a(); }\n', 'two.cpp': 'int main() { return 0; }\n'}
        good = commit(repo, dict(files, **{'CMakeLists.txt': cmake % 'a.cpp b.cpp'}), 'a project')
        # the checkout's own files must not matter: only the commit's do
        commit(os.path.join(repo, 'extern', 'kit'), {'kit.h': '#error moved on\n'}, 'a later kit')
        open(os.path.join(repo, 'two.cpp'), 'w').write('#error not committed\n')
        temps = os.path.join(tmp, 'temps')
        os.makedirs(temps)

        def verdict(sha, environ=None, game=game):
            old, tempfile.tempdir = tempfile.tempdir, temps
            try:
                v, out = report(merge_check.check_programs, merge_check.Git(repo), sha, game, environ=environ)
            finally:
                tempfile.tempdir = old
            c.check(os.listdir(temps) == [], 'the build folder is removed: %s' % os.listdir(temps))
            return v, out
        v, out = verdict(good)
        c.check(v == 'pass' and 'lib, one, two compile and link' in out, "programs that link pass, from the commit's own files: %s" % out)
        git(repo, 'checkout', '-q', '--', 'two.cpp')
        left_out = commit(repo, {'CMakeLists.txt': cmake % 'a.cpp'}, 'b.cpp left out')
        v, out = verdict(left_out)
        c.check(v == 'fail' and 'did not build' in out and 'b()' in out and ' one' in out and 'FAILED: two' not in out and tmp not in out,
                'a source left out of the list fails with the linker\'s words, and only for the program that needs it: %s' % out)
        broken = commit(repo, {'CMakeLists.txt': cmake % 'a.cpp b.cpp', 'two.cpp': 'int main() { return nothing; }\n'}, 'a compile error')
        v, out = verdict(broken)
        c.check(v == 'fail' and 'two.cpp:1' in out and 'nothing' in out and '-c ' not in out, 'a compile error fails, naming the line and not the command: %s' % out)
        v, out = verdict(good, game=dict(game, programs='lib,three'))
        c.check(v == 'fail' and 'three' in out.split('\n', 1)[1], 'a program CMakeLists.txt does not have fails: %s' % out)
        v, out = verdict(commit(repo, {'CMakeLists.txt': 'nonsense(\n'}, 'no project'))
        c.check(v == 'fail' and 'did not configure' in out, 'a CMakeLists.txt that does not configure fails: %s' % out)
        v, out = verdict(good, environ=dict(os.environ, PATH=temps))
        c.check(v == 'look' and 'cmake and ninja not found' in out, 'no cmake or ninja is a look saying so, not a pass: %s' % out)
        os.rename(os.path.join(repo, 'extern', 'kit', '.git'), os.path.join(repo, 'extern', 'kit', 'git-gone'))
        v, out = verdict(good)
        c.check(v == 'fail' and 'extern/kit is not initialized' in out, 'a submodule this checkout lacks fails, saying so: %s' % out)


# Two test programs as the tests build theirs: one with its whole command, one through the build cache. Running either
# would leave a file beside it.
ONE_TEST = '''import subprocess
import native

ROOT = native.ROOT


def exe():
    path = native.build_dir() / 'one'
    path.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([native.compiler(), native.std_flag(), '-O1', '-I' + str(ROOT / 'src'), str(ROOT / 'tests/assets/one.cpp'),
                        str(ROOT / 'src/a.cpp'), '-o', str(path)], capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(r.stderr)
    return subprocess.run([str(path)], capture_output=True, text=True).stdout.split()[0]
'''
TWO_RUN = '''import build_cache
import native


def build_cli(extra):
    return build_cache.cached_build(native.build_dir(), 'two', native.compiler(),
                                    [(str(native.ROOT / 'tests/objects/two.cpp'), [native.std_flag()])], [])
'''
RAN = '#include <cstdio>\nint main() { std::fclose(std::fopen("%s", "w")); return %s; }\n'


@test('merge_check_test_programs', sources=SRC)
def _test_programs(c):
    """The test programs a change touches are built with this machine's compiler, the others are not, and none is run
    (ALBW-326)."""
    game = dict(merge_check.GAME, submodules='')
    with tempfile.TemporaryDirectory() as tmp:
        repo, temps, ran = os.path.join(tmp, 'repo'), os.path.join(tmp, 'temps'), os.path.join(tmp, 'ran')
        for d in (repo, temps):
            os.makedirs(d)
        git(repo, 'init', '-q', '-b', 'main')
        real = {p: (ROOT / p).read_text() for p in ('tests/differential/native.py', 'tests/objects/build_cache.py', 'tools/source_closure.py',
                                                    'tools/upstream_root.py', 'tools/cxx_standard.py', 'CMakeLists.txt')}
        one = '#include "a.h"\n' + RAN % (ran, 'a()')
        commit(repo, dict(real, **{'tests/differential/test_one.py': ONE_TEST, 'tests/objects/two_run.py': TWO_RUN, 'tests/assets/one.cpp': one,
                                   'src/a.h': 'int a();\n', 'src/a.cpp': '#include "a.h"\nint a() { return 0; }\n', 'src/no_test.h': 'int n();\n',
                                   'tests/objects/two.cpp': RAN % (ran, '0'), 'notes.md': 'notes\n'}), 'two test programs')

        def verdict(files, environ=None):
            base = git(repo, 'rev-parse', 'HEAD')
            sha = commit(repo, files, 'a change')
            old, tempfile.tempdir = tempfile.tempdir, temps
            try:
                v, out = report(merge_check.check_test_programs, merge_check.Git(repo), base, sha, game, environ=environ)
            finally:
                tempfile.tempdir = old
            c.check(os.listdir(temps) == [], 'the build folder is removed: %s' % os.listdir(temps))
            c.check(not os.path.exists(ran), 'no test program is run')
            return v, out
        v, out = verdict({'notes.md': 'more notes\n'})
        c.check(v == 'pass' and 'no source, header or test helper' in out, 'a change with no source builds nothing: %s' % out)
        v, out = verdict({'src/no_test.h': 'int n(int);\n'})
        c.check(v == 'pass' and 'no test program reads a changed file' in out, 'a header no test program reads builds nothing: %s' % out)
        v, out = verdict({'src/a.h': 'int a();   // changed\n'})
        c.check(v == 'pass' and ' one compile and link, not run' in out, 'a header builds the one program that includes it: %s' % out)
        v, out = verdict({'tests/objects/two_run.py': TWO_RUN + '# changed\n'})
        c.check(v == 'pass' and ' two compile and link, not run' in out, 'a helper builds the program it makes: %s' % out)
        v, out = verdict({'tests/assets/one.cpp': one.replace('return a()', 'return first + second'), 'tests/objects/two.cpp': RAN % (ran, '1')})
        c.check(v == 'fail' and '1 of the 2' in out and "'first'" in out and "'second'" not in out and 'tests/assets/one.cpp:3:' in out and 'merge-check-tests-' not in out,
                'a test source that does not compile fails with the first error alone, naming its line: %s' % out)
        v, out = verdict({'tests/assets/one.cpp': one, 'src/a.cpp': '#include "a.h"\n'})
        c.check(v == 'fail' and 'did not link' in out and 'a()' in out, 'a program that does not link fails with the linker\'s words: %s' % out)
        v, out = verdict({'src/a.cpp': '#include "a.h"\nint a() { return 0; }\n',
                          'tests/objects/three_run.py': 'import native\n\n\ndef build(what):\n    return native.compiler() + what["name"]\n'})
        c.check(v == 'look' and 'three_run.build: not asked for its program: ' in out and ' one compile and link' in out,
                'a function that gives no command is a look, and the rest is built: %s' % out)
        v, out = verdict({'src/a.h': 'int a();\n'}, environ=dict(os.environ, CXX='no-such-compiler'))
        c.check(v == 'look' and 'no-such-compiler not found' in out, 'no compiler is a look saying so, not a pass: %s' % out)


@test('merge_check_functions', sources=SRC)
def _functions(c):
    """The functions check (ALBW-288) runs REA's real audit-function-list on the commit's inventory: this machine's REA,
    found as tools/rea_session.py finds it, on a made-up code image."""
    env, _ = rea_settings()
    import shlex
    import shutil
    rea = shlex.split(env.get('ALBW_REA', 'rea'))[0]
    c.check(bool(shutil.which(rea, path=env.get('PATH')) or os.path.isfile(rea)),
            'REA is found on this machine (tools/rea.local.toml or ALBW_REA): this test runs the real audit')
    with tempfile.TemporaryDirectory() as tmp:
        image = os.path.join(tmp, 'code.bin')
        open(image, 'wb').write(b''.join(w.to_bytes(4, 'little') for w in AUDIT_CODE))
        repo = os.path.join(tmp, 'repo')
        os.makedirs(repo)
        git(repo, 'init', '-q', '-b', 'main')
        base = commit(repo, {'src/a.cpp': 'int a;\n'}, 'base')
        game = dict(merge_check.GAME, code_end='0x100030')
        environ = dict(os.environ, ALBW_CODE_BIN=image)

        def run(sha, environ=environ):
            rep = merge_check.Report()
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                merge_check.check_functions(merge_check.Git(repo), rep, sha, game, environ)
            return rep.results[0][1], out.getvalue()

        v, out = run(base)
        c.check(v == 'pass' and 'no docs/port-inventory.tsv' in out, 'a commit with no inventory passes: %s' % out)
        good = commit(repo, {'docs/port-inventory.tsv': GOOD_LIST}, 'the list')
        v, out = run(good)
        c.check(v == 'pass' and '0 errors over the 2 rows' in out, 'a right list passes: %s' % out)
        planted = commit(repo, {'docs/port-inventory.tsv': PLANTED}, 'a false start')
        v, out = run(planted)
        c.check(v == 'fail' and 'false_start at 0x100018' in out and 'merge to 0x100000-0x100020' in out,
                'a planted false start fails, naming it and the fix: %s' % out)
        v, out = run(planted, dict(environ, ALBW_REA=os.path.join(tmp, 'no-rea')))
        c.check(v == 'look' and 'not checked' in out and 'REA' in out, 'no REA is a look saying so, not a pass: %s' % out)
        v, out = run(planted, dict(environ, ALBW_CODE_BIN=os.path.join(tmp, 'no-code.bin')))
        c.check(v == 'look' and 'code.bin not found' in out, 'no code.bin is a look saying so: %s' % out)
        broken = '%s -c "print(1)"' % sys.executable
        v, out = run(planted, dict(environ, ALBW_REA=broken))
        c.check(v == 'fail' and 'did not run' in out, 'an audit that answers no JSON fails: %s' % out)
        # the kind column reaches REA (ALBW-303)
        game['code_end'] = '0x100044'
        v, out = run(commit(repo, {'docs/port-inventory.tsv': KINDS_LIST}, 'a list with a Thumb row'))
        c.check(v == 'pass' and '0 errors over the 4 rows' in out and '1 read as Thumb' in out, 'a Thumb row is read as Thumb: %s' % out)
        v, out = run(commit(repo, {'docs/port-inventory.tsv': KINDS_LIST.replace('thumb', '')}, 'the same row as ARM'))
        c.check(v == 'fail' and 'short_end at 0x100030' in out, 'and the same row not marked is a false error: %s' % out)
        rows = git(repo, 'worktree', 'list').splitlines()
        c.check(len(rows) == 1, 'nothing left behind in the repository: %s' % rows)


def rea_settings():
    sys.path.insert(0, str(ROOT / 'tools'))
    import rea_session
    return rea_session.settings(os.environ)
