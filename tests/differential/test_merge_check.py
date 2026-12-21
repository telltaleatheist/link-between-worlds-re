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

SRC = ['tests/differential/test_merge_check.py', 'tools/merge_check.py', 'tools/port_progress.py']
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


def check(repo, sha, base, status=PASSED, extra=()):
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        code = merge_check.run([sha, '--base', base, '--submodules', ''] + list(extra), repo=repo, status_cmd=status)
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
        code, v, out = check(repo, ok, base)
        c.check(code == 0 and set(v.values()) == {'pass'} and len(v) == 9, 'a clean commit passes every check: %s' % v)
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
