"""The reference tools (tools/ref.py, tools/field_atlas.py; docs/reference-tools.md), on made-up inputs.

Not a differential test: nothing here runs the original or reads a game file. The dossier's joins run over a made-up repository folder (tables,
an edges file, an upstream source); the atlas's declared fields run over made-up C source text; its accessed fields run over a few ARM instruction
words written out by hand in this file; the merge and conflict listing run over records made up for it; the run-on finder runs over a text segment of
ARM words written out by hand."""
import os
import struct
import subprocess
import sys
import tempfile
import time

import native
from check import test

ROOT = native.ROOT
sys.path.insert(0, str(ROOT / 'tools'))
import falls_into  # noqa: E402
import field_atlas  # noqa: E402
import rea_session  # noqa: E402
import ref  # noqa: E402
import starts  # noqa: E402

SRC = ['tests/differential/test_reference_tools.py', 'tools/ref.py', 'tools/field_atlas.py', 'tools/upstream_root.py', 'tools/rea_session.py']

INVENTORY = ('address\tsize\tupstream_status\tupstream_source\tsubsystem\tevidence\tported_where\treaching_tests\tinline_data\tpointer_class\tkind\tfalls_into\n'
             'AAAA0000\t48\thonest\tsrc/w/a.cpp\tplayer\tstring: x\t\tt_up_1\t\tfree\t\tAAAA0030\n'
             'AAAA0030\t20\tunmatched\t\tunknown\tno evidence\tsrc/game/x.cpp porter\tt_own\t\t\t\t\n'
             'AAAA0050\t8\thonest\tsrc/w/c.cpp\tplayer\tno evidence\t\t\t\tlayout\t\t\n'
             'AAAA0060\t8\tunmatched\t\tunknown\tno evidence\t\t\t\t\tthumb\t\n')
PORTED = ('address\tstatus\tported_where\treaching_tests\tstory\tnote\n'
          'AAAA0030\tfull\tsrc/game/x.cpp porter\tt_own,t_both\tALBW-1\tdone by hand\n')
ARITH = ('address\tclass\tsource\tshift\tnarrow\tfcmp_const\tfcmp_const_int\tfcmp\tfdiv_const\tfdiv_recip\tfsum\tfbits\thand\tblocked_by\n'
         'AAAA0000\tfree\tsrc/w/a.cpp\t2\t0\t0\t0\t0\t0\t0\t0\t0\tshift\tAAAA0060 (#1)\n')
BLOCKERS = 'address\tnote\nAAAA0000\tneeds the object model\n'
LINKED = ('address\tsize\tsubsystem\tsource\tsymbol\tret\tparams\tcallees\tglobals\n'
          'AAAA0000\t48\tplayer\tsrc/w/a.cpp\tsym\tvoid\tptr\t-\tBBBB0010=g_thing\n')
GLOBALS = 'address\tspan\tregion\tsymbols\tinitializers\tusers\tverdict\nBBBB0010\t4\tdata\tg_thing\t-\t1\tok\n'
GUSERS = 'address\tverdict\nAAAA0000\tok\n'
EDGES = ('AAAA0050 AAAA0000 C\nAAAA0000 AAAA0030 C\nAAAA0000 AAAA0060 C\nAAAA0000 AAAA0060 D\nAAAA0030 AAAA0030 D\n'
         '@00693008 AAAA0000 V\n@0069300C AAAA0030 V\n@00693010 AAAA0050 V\n@00693100 AAAA0060 V\n')


def make_repo(tmp):
    def w(rel, text):
        p = os.path.join(tmp, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'w').write(text)
    w('docs/port-inventory.tsv', INVENTORY)
    w('docs/ported.tsv', PORTED)
    w('shared/arith_patterns.tsv', ARITH)
    w('shared/blocker_notes.tsv', BLOCKERS)
    w('shared/upstream_linked.tsv', LINKED)
    w('shared/game_globals.tsv', GLOBALS)
    w('shared/global_users.tsv', GUSERS)
    w('docs/glitches.md', '# Glitches\n\n- the wave stops (AAAA0030)\n- unrelated entry (12345678)\n')
    w('up/src/w/a.cpp', 'void func_AAAA0000(void* a) {}\n')
    w('an/edges.txt', EDGES)
    return ref.Data(repo=tmp, upstream=os.path.join(tmp, 'up'), analysis=os.path.join(tmp, 'an'), code_bin=os.path.join(tmp, 'none.bin'))


@test('reftools_dossier', sources=SRC)
def _dossier(c):
    with tempfile.TemporaryDirectory() as tmp:
        data = make_repo(tmp)
        d = ref.dossier(data, '0xaaaa0000', with_source=True)
        c.check(d['address'] == 'AAAA0000', 'an address is read with 0x and any case')
        c.check(d['inventory']['size'] == '48' and d['inventory']['subsystem'] == 'player', 'the inventory row')
        c.check(d['pointer_class'] == 'free', 'the pointer class')
        c.check(d['arith']['shift'] == '2' and d['arith']['hand'] == 'shift', 'the arithmetic patterns')
        c.check(d['blocked_by'] == ['AAAA0060 (#1)', 'needs the object model'], 'blocked_by from the arithmetic table, then the blocker notes: %s' % d['blocked_by'])
        c.check(d['ported'] is None, 'no ported row: None')
        c.check(d['upstream']['present'] and 'func_AAAA0000' in d['upstream']['text'], 'upstream source found in the upstream folder and read on request')
        c.check([n['address'] for n in d['callers']] == ['AAAA0050'] and d['callers'][0]['status'] == 'honest', 'callers with their status')
        c.check([n['address'] for n in d['callees']] == ['AAAA0030', 'AAAA0060'], 'callees: %s' % d['callees'])
        c.check(d['callees'][0]['status'] == 'ported' and d['callees'][1]['status'] == 'unmatched', 'a ported callee reads ported, another its upstream status')
        c.check(d['globals'] == [{'address': 'BBBB0010', 'symbol': 'g_thing', 'region': 'data', 'verdict': 'ok'}], 'the global with its verdict: %s' % d['globals'])
        c.check(d['global_verdict'] == 'ok', 'the global-use verdict of the function')
        c.check(d['tests'] == ['t_up_1'], 'tests from the inventory')
        c.check(d['vtable'] == [{'slot': '00693008', 'table': '00693008', 'index': 0, 'table_slots': 3}], 'its vtable slot: %s' % d['vtable'])
        c.check(d['glitches'] == [], 'no glitch names it')
        p = ref.dossier(data, 'AAAA0030')
        c.check(p['ported']['story'] == 'ALBW-1' and p['ported']['status'] == 'full', 'the ported row')
        c.check(p['tests'] == ['t_own', 't_both'], 'tests from the inventory and the ported table, once each: %s' % p['tests'])
        c.check(p['glitches'] == ['- the wave stops (AAAA0030)'], 'the glitch entry naming it')
        c.check(p['data_references_from'] == ['AAAA0030'], 'data references to it')
        c.check([(n['address'], n.get('how')) for n in p['callers']] == [('AAAA0000', None), ('AAAA0050', 'through AAAA0000')],
                'a function that falls into it is a caller once, and its callers reach it through it: %s' % p['callers'])
        c.check('AAAA0050 honest (through AAAA0000)' in ref.render(p), 'the text says how a caller reaches it')
        c.check(ref.dossier(data, 'AAAA0060')['inventory']['kind'] == 'thumb', 'the kind column is read')
        c.check([v['index'] for v in ref.dossier(data, 'AAAA0050')['vtable']] == [2], 'a later slot of the same table is index 2')
        q = ref.dossier(data, 'AAAA0060')
        c.check(q['vtable'][0]['table'] == '00693100' and q['vtable'][0]['table_slots'] == 1, 'a slot far from the others is its own table')
        # a replacement row (its ported_where filled too, ALBW-267) reads replaced, not ported
        with open(os.path.join(tmp, 'docs/port-inventory.tsv'), 'a') as f:
            f.write('AAAA0070\t8\tunmatched\t\tunknown\tno evidence\tsrc/game/gpu.h stand-in\tt_own\t\t\t\t\n')
        with open(os.path.join(tmp, 'docs/ported.tsv'), 'a') as f:
            f.write('AAAA0070\treplacement\tsrc/game/gpu.h stand-in\tt_own\tALBW-2\tthe GSP queue\n')
        fresh = ref.Data(repo=tmp, upstream=os.path.join(tmp, 'up'), analysis=os.path.join(tmp, 'an'), code_bin=os.path.join(tmp, 'none.bin'))
        c.check(ref.status_of(fresh, 'AAAA0070') == 'replaced' and ref.status_of(fresh, 'AAAA0030') == 'ported',
                'a replacement row reads replaced, a full row ported')
        z = ref.dossier(data, 'ABCD0000')
        c.check(z['inventory'] is None and z['callers'] == [], 'an address the inventory does not know still gives a dossier')
        try:
            ref.norm('not hex')
            c.check(False, 'a bad address is refused')
        except ValueError:
            c.check(True, 'a bad address is refused')
        text = ref.render(d, True)
        c.check('blocked by: AAAA0060 (#1); needs the object model' in text and 'upstream source: extern/albw-decomp-ai/src/w/a.cpp (present)' in text,
                'the text names what the joins found')
        c.check(ref.render(ref.dossier(data, 'AAAA0060')).count('callees (0)') == 1, 'an empty list reads as zero')


def words(*w):
    return struct.pack('<%dI' % len(w), *w)


@test('reftools_disasm_pools', sources=SRC)
def _disasm_pools(c):
    """Pc-relative loads name their pool and its value; an inline pool does not end the listing (hand-encoded, no game bytes)."""
    try:
        import capstone  # noqa: F401
    except ImportError:
        c.check(False, 'capstone is installed')
        return
    code = words(0xE59F0004,   # 00100000 ldr r0, [pc, #4]    -> 0010000C
                 0xE51F1008,   # 00100004 ldr r1, [pc, #-8]   -> 00100004
                 0xE1A00001,   # 00100008 mov r0, r1
                 0x11223344,   # 0010000C pool word (does not decode)
                 0xE1DF20B2,   # 00100010 ldrh r2, [pc, #2]   -> 0010001A
                 0xED9F0B02,   # 00100014 vldr d0, [pc, #8]   -> 00100024
                 0xAABBCCDD, 0, 0xFFFFFFFF, 0x05060708, 0x01020304)
    with tempfile.TemporaryDirectory() as tmp:
        data = make_repo(tmp)
        open(data.code_bin, 'wb').write(code)
        lines = ref.disassemble(data, '00100000', len(code)).splitlines()
        c.check(lines[0].endswith('r0, [pc, #4]  ; [0010000C] = 0x11223344'), 'a forward load names its pool and value')
        c.check(lines[1].endswith('; [00100004] = 0xE51F1008'), 'a backward offset is subtracted')
        c.check(lines[2].endswith('mov      r0, r1'), 'other instructions are unchanged')
        c.check(lines[3].startswith('0010000C  .byte'), 'an undecodable pool word shows as data')
        c.check(lines[4].endswith('; [0010001A] = 0xAABB'), 'a halfword load reads two bytes')
        c.check(lines[5].endswith('; [00100024] = 0x0102030405060708'), 'a double load reads eight bytes')
        c.check(len(lines) == 11, 'the listing runs past the pool to the end')
        short = ref.disassemble(data, '00100014', 4)
        open(data.code_bin, 'wb').write(code[:0x20])
        c.check(ref.disassemble(data, '00100014', 4).endswith('; [00100024]') and short.endswith('0x0102030405060708'),
                'a pool past the end of code.bin gives its address without a value')


@test('reftools_declared_fields', sources=SRC)
def _declared(c):
    text = '''
    /* a comment with struct X { u8 a; }; in it */
    typedef struct Inner { u16 mA; u16 pad[1]; } Inner;
    typedef struct A { u32 vt; u8 pad4[0x2e - 4]; u16 m2E; Inner in; float mensurate[2 * 2]; u32* ptr; int (*cb)(int); } A;
    typedef struct B { u8 m0; u8 pad1[3]; u32 m9; } B;
    typedef struct G { u8 a; u32 b; u16 c; u8 d; double e; } G;
    typedef struct C : A { u32 x; } C;
    typedef struct D { u8 y[N]; u32 z; } D;
    typedef struct E { Unknown u; u32 z; } E;
    struct F { u8 q; };
    extern "C" void func_00123456(A* self, int n) { B* b = (B*)self; C* c = (C*)dynCast(self); }
    '''
    s = field_atlas.parse_structs(text)
    c.check({'Inner', 'A', 'B', 'C', 'D', 'E', 'F'} <= set(s), 'every struct and typedef is found: %s' % sorted(s))
    c.check('X' not in s, 'a struct named inside a comment is not one')
    a = field_atlas.declared_fields(s['A'], s)
    by = {f['offset']: f for f in a}
    c.check([f['name'] for f in a] == ['vt', 'm2E', 'in', 'mensurate', 'ptr', 'cb'], 'padding is skipped, the rest in order: %s' % [f['name'] for f in a])
    c.check(by[0x2E]['size'] == 2 and by[0x2E]['conflicts'] == [], 'm2E is at 0x2E with its size, and its name agrees')
    c.check(by[0x30]['size'] == 4 and by[0x30]['type'] == 'Inner', 'a nested struct is placed after it and has its own size')
    c.check(by[0x34]['size'] == 16 and by[0x34]['elem'] == 4 and by[0x34]['type'] == 'float[4]', 'an array: whole size and element width, the length worked out')
    c.check(by[0x44]['size'] == 4 and by[0x48]['size'] == 4, 'a pointer and a function pointer are 4 bytes')
    b = field_atlas.declared_fields(s['B'], s)
    c.check(b[1]['offset'] == 4 and b[1]['conflicts'] == ['name m9 says offset 0x9, the layout puts it at 0x4'], 'a name that disagrees with its offset is a conflict: %s' % b[1]['conflicts'])
    g = {f['name']: f['offset'] for f in field_atlas.declared_fields(s['G'], s)}
    c.check(g == {'a': 0, 'b': 4, 'c': 8, 'd': 10, 'e': 16}, 'members sit at their natural alignment: %s' % g)
    c.check(field_atlas.declared_fields(s['C'], s) is None, 'a struct with a base class has no known layout')
    c.check(field_atlas.declared_fields(s['D'], s) is None, 'a length that is not a number leaves the layout unknown')
    c.check(field_atlas.declared_fields(s['E'], s) is None, 'a member of an unknown type leaves the layout unknown')
    c.check(field_atlas.first_param_types(text, '00123456') == [('A', 'parameter'), ('B', 'cast'), ('C', 'cast')],
            'the first parameter and what it is cast to: %s' % field_atlas.first_param_types(text, '00123456'))
    c.check(field_atlas.first_param_types(text, '0000FFFF') == [], 'a function the source does not define gives nothing')
    c.check(field_atlas.eval_count('0x10 - 4') == 12 and field_atlas.eval_count('__import__("os")') is None, 'array lengths: arithmetic only')


@test('reftools_accesses', sources=SRC)
def _accesses(c):
    # ldr r1,[r0,#4]; mov r4,r0; ldrh r2,[r4,#0x10]; strb r2,[r4,#0x12]; add r5,r0,#0x20; str r1,[r6,#8]; vldr s0,[r4,#0x14]; vstr d1,[r4,#0x18]
    code = words(0xE5901004, 0xE1A04000, 0xE1D421B0, 0xE5C42012, 0xE2805020, 0xE5861008, 0xED940A05, 0xED841B06, 0xE12FFF1E)
    got = field_atlas.accesses(code, 0x100000)
    c.check((4, 4, 'read') in got, 'a load through r0')
    c.check((0x10, 2, 'read') in got, 'a halfword load through a copy of r0')
    c.check((0x12, 1, 'write') in got, 'a byte store through the copy')
    c.check((0x20, 0, 'address') in got, 'add rd, r0, #imm takes a member address')
    c.check(not any(o == 8 for o, _, _ in got), 'a store through an unrelated register is not a field')
    c.check((0x14, 4, 'read') in got and (0x18, 8, 'write') in got, 'vldr s and vstr d widths: %s' % got)
    # mov r0, #0 overwrites this; a later [r0, #4] is not a field. bl clobbers r0-r3 and r12
    code2 = words(0xE1A04000, 0xE3A00000, 0xE5901004, 0xE5941008, 0xEB000000, 0xE594100C, 0xE12FFF1E)
    got2 = field_atlas.accesses(code2, 0x100000)
    c.check(got2 == [(8, 4, 'read'), (12, 4, 'read')], 'a register written otherwise is not this any more; a call leaves callee-saved copies: %s' % got2)


@test('reftools_installers', sources=SRC)
def _installers(c):
    # a function at 0x100000: ldr r1,[pc,#12] (pool at 0x100014); str r1,[r0]; bx lr; and a second function at 0x10000C that loads the same value but never stores it
    vptr = 0x00693000
    ws = [0xE59F100C, 0xE5801000, 0xE12FFF1E,
          0xE59F1004, 0xE12FFF1E, 0, vptr, 0]
    # words 0..2: function A; 3,4: function B; 5: padding; 6: the pool (address 0x100018): A's ldr is at 0x100000 and reads 0x100008+0xC = 0x100014
    ws[5] = vptr
    ws[6] = 0
    loads = field_atlas.literal_loads(ws)
    c.check((0x100000, 1) in loads[0x100014], 'ldr rd,[pc,#imm] is found with its pool address: %s' % dict(loads))
    pool_index = {vptr: [0x100014]}
    got = field_atlas.installers(ws, [0x100000, 0x10000C], vptr, loads, pool_index)
    c.check(got == [(0x100000, 0x100000, True)], 'the function that loads the table and stores it at offset 0: %s' % got)
    ws2 = list(ws)
    ws2[1] = 0xE1A00000       # nop in place of the store
    got2 = field_atlas.installers(ws2, [0x100000, 0x10000C], vptr, loads, pool_index)
    c.check(got2 == [(0x100000, 0x100000, False)], 'a load with no store after it is reported as such: %s' % got2)
    # the same load written with the pool before it: ldr r1,[pc,#-12] at 0x100010 reads 0x100018-12 = 0x10000C
    ws3 = [0, 0, 0, vptr, 0xE51F100C, 0xE5801000, 0xE12FFF1E]
    loads3 = field_atlas.literal_loads(ws3)
    c.check((0x100010, 1) in loads3.get(0x10000C, []), 'a pool before the load (the offset subtracted): %s' % dict(loads3))
    c.check(field_atlas.installers(ws, [0x100000], 0x00693004, loads, pool_index) == [], 'a table nothing loads has no installer')


@test('reftools_merge', sources=SRC)
def _merge(c):
    def decl(name, size, elem, via='parameter', typ='u32', conflicts=()):
        return ({'offset': 8, 'size': size, 'elem': elem, 'type': typ, 'name': name, 'conflicts': list(conflicts)}, 'S', via, '00000001', 'src/a.cpp')

    def rec(declared=(), accessed=None):
        acc = {}
        for k, v in (accessed or {}).items():
            acc[k] = set(v)
        return {'declared': list(declared), 'accessed': acc, 'structs': {'S'} if declared else set()}

    r = field_atlas.merge_row(8, rec([decl('health', 4, 4)], {(4, 'read'): ['00000001'], (4, 'write'): ['00000002']}))
    c.check(r['confidence'] == 'high' and r['conflicts'] == '-' and r['width'] == '4' and r['names'] == 'health', 'declared and accessed alike: high: %s' % r)
    c.check(r['readers'] == '00000001' and r['writers'] == '00000002', 'readers and writers listed apart')
    r = field_atlas.merge_row(8, rec([decl('hp', 4, 4), decl('life', 4, 4)]))
    c.check(r['conflicts'] == 'declared names differ: hp/life' and r['confidence'] == 'low' and r['names'] == 'hp,life', 'two names are listed, not chosen: %s' % r)
    r = field_atlas.merge_row(8, rec([decl('a', 4, 4), decl('b', 2, 2)]))
    c.check('declared sizes differ: 2/4' in r['conflicts'] and r['width'] == '2/4', 'two sizes are listed: %s' % r['conflicts'])
    r = field_atlas.merge_row(8, rec([decl('flag', 1, 1, typ='u8')], {(4, 'read'): ['00000001']}))
    c.check('accessed with width 4, declared 1' in r['conflicts'] and r['confidence'] == 'low', 'a wider access than the declared type is a conflict: %s' % r)
    r = field_atlas.merge_row(8, rec([decl('table', 16, 4, typ='float[4]')], {(4, 'read'): ['00000001']}))
    c.check(r['conflicts'] == '-' and r['width'] == '16', 'an array compares the width of one element: %s' % r)
    r = field_atlas.merge_row(8, rec(accessed={(4, 'read'): ['00000001'], (8, 'read'): ['00000003']}))
    c.check('accessed with several widths: 4/8' in r['conflicts'], 'two widths with nothing declared: a conflict')
    r = field_atlas.merge_row(8, rec(accessed={(4, 'read'): ['00000001']}))
    c.check(r['confidence'] == 'single access' and r['names'] == '-', 'one access, no declaration: single access')
    r = field_atlas.merge_row(8, rec([decl('m8', 4, 4, conflicts=['name m8 says offset 0x9, the layout puts it at 0x8'])]))
    c.check('name m8 says' in r['conflicts'], 'a declaration\'s own conflict is carried')
    r = field_atlas.merge_row(8, rec([decl('v', 0, 0, typ='Vec3'), decl('w', 4, 4)]))
    c.check('declared sizes differ' not in r['conflicts'], 'an unknown size (0) is not a conflict')
    with tempfile.TemporaryDirectory() as tmp:
        k = field_atlas.Class(0x00693000, [(0x693008, '00000001')])
        k.methods['00000001'] = 'slot 0'
        k.installers = [(0x100000, 0x100000, True)]
        k.fields = {8: rec([decl('hp', 4, 4)], {(4, 'read'): ['00000001']}), 4: rec(accessed={(2, 'write'): ['00000001']})}
        field_atlas.write_atlas([k], tmp)
        rows = [l.split('\t') for l in open(os.path.join(tmp, 'fields.tsv')).read().splitlines()]
        c.check(rows[0] == field_atlas.FIELD_COLS and [r[1] for r in rows[1:]] == ['0x4', '0x8'], 'fields.tsv: the header, then the offsets in order: %s' % [r[1] for r in rows])
        crow = open(os.path.join(tmp, 'classes.tsv')).read().splitlines()[1].split('\t')
        c.check(crow[0] == '00693000' and crow[3] == '00100000' and crow[4] == '2', 'classes.tsv: the class, its installer and field count: %s' % crow)


# A stand-in for REA's MCP server (`rea --mcp`): the replies have REA's shapes (normalized_result; isError with REA's
# error text), and only 0x40db4c is a function. Its
# footprint is FOOTPRINT, given only for the evidence its analyze_function kept. With FAKE_REA_HOG set, it starts a child in a session of its own that
# holds 400 MB, the way REA starts Ghidra's JVM in a process group of its own. With FAKE_REA_UNSET it has no Ghidra: the
# open is refused with REA's text, and `doctor` reports the missing setting the way REA's does.
FAKE_REA = r"""
import json, os, subprocess, sys, time
if 'doctor' in sys.argv:
    print(json.dumps({'scope_checks': [{'name': 'node', 'ok': True}, {'name': 'ghidra', 'ok': False, 'detail': 'GHIDRA_INSTALL_DIR is not set',
                      'remediation': 'Set GHIDRA_INSTALL_DIR to an extracted Ghidra 12.1.x release directory.'}],
                      'informational_checks': [{'name': 'host', 'ok': False, 'detail': 'not about Ghidra'}]}))
    sys.exit(1)
if os.environ.get('FAKE_REA_HOG'):
    subprocess.Popen([sys.executable, '-c', 'b = bytearray(400 << 20)\nfor i in range(0, len(b), 4096): b[i] = 1\nimport time; time.sleep(60)'],
                     start_new_session=True)
def say(i, result):
    sys.stdout.write(json.dumps({'jsonrpc': '2.0', 'id': i, 'result': result}) + '\n'); sys.stdout.flush()
def ok(i, value):
    say(i, {'content': [{'type': 'text', 'text': '{}'}], 'structuredContent': {'normalized_result': value}})
def refuse(i, message):
    err = {'error': {'message': 'Analysis input is invalid.', 'details': {'issues': [{'message': message}]}}}
    say(i, {'content': [{'type': 'text', 'text': json.dumps(err)}], 'isError': True})
open(os.environ['FAKE_REA_LOG'], 'w').write('SEEDS=%s\n' % os.environ.get('REA_GHIDRA_SEED_FILE', '') + open(os.environ['REA_GHIDRA_SEED_FILE']).read())
for line in sys.stdin:
    m = json.loads(line)
    if 'id' not in m:
        continue
    if m['method'] == 'initialize':
        say(m['id'], {'protocolVersion': '2025-06-18', 'capabilities': {}})
        continue
    name, args = m['params']['name'], m['params']['arguments']
    if name == 'open_binary' and os.environ.get('FAKE_REA_UNSET'):
        say(m['id'], {'content': [{'type': 'text', 'text': json.dumps({'error': {'message': 'The selected analysis provider is unavailable.'}})}],
                      'isError': True})
    elif name == 'open_binary':
        ok(m['id'], {'path': args['path'], 'entry_point': args['entry_point']})
    elif name == 'list_segments':
        ok(m['id'], [])
    elif name == 'inspect_analysis_view':
        if args['source'] == {'kind': 'retained-evidence', 'evidence_id': 'ev_40db4c'} and args['view'] == {'kind': 'native', 'facet': 'footprint', 'offset': 0, 'limit': 1}:
            ok(m['id'], {'item': FOOTPRINT})
        else:
            refuse(m['id'], 'no such view: %r' % args)
    elif name == 'xrefs' and args.get('detail') != 'complete':
        refuse(m['id'], 'xrefs asked without detail=complete')
    elif args.get('procedure', args.get('address')) != '0x40db4c':
        refuse(m['id'], 'File offset %s maps to analysis address 0x5eca48, but no procedure starts at or contains that address' % args.get('procedure'))
    elif name == 'procedure_pseudo_code':
        ok(m['id'], 'void FUN_0040db4c(int *param_1)\n{\n}\n')
    elif name == 'analyze_function':
        ok(m['id'], {'parent_evidence_id': 'ev_40db4c'})
    else:
        ok(m['id'], ['0x407db8', '0x6ed804'])
"""


def sites(*s):
    return {'sites': list(s), 'site_count': len(s)}


# A footprint with REA's fields (tools/rea_session.py footprint), one row of each kind.
FOOTPRINT = {
    'coverage': {'uncovered_instruction_count': 1, 'summary': '3 of 5 instructions with a memory operand or call have no decompiler p-code; ...',
                 'candidate_instructions': 5, 'examined_instructions': 9, 'decompiler_dropped_count': 3, 'dead_instructions': 1,
                 'recovered_from_instructions': 1, 'uncovered_instructions': [{'address': '0x40db60', 'instruction': 'ldr r0, [r4,r5]'}],
                 'uncovered_omitted': 0, 'unknowns': ['Memory aliasing is not resolved.']},
    'parameters': [{'ordinal': 0, 'name': 'param_1', 'data_type': '/int *'}],
    'accesses': [{'address': 'param_1+0x18', 'root': 'param_1', 'width': 4, 'access': 'read', 'source': 'decompiler', 'values': [], **sites('0x40db50')},
                 {'address': 'stack-0x34', 'root': 'stack', 'width': 4, 'access': 'write', 'source': 'instruction', 'values': ['stack-0x30'], **sites('0x40db54')}],
    'data_references': [{'address': '0x40dc00', 'name': None, 'access': 'read', 'pointer_to': ['0x70b728'], **sites('0x40db58')}],
    'calls': [{'target': '0x4e2880', 'kind': 'direct', 'name': 'FUN_004e2880', 'source': 'decompiler', **sites('0x40db5c')}],
    'call_arguments': [{'site': '0x40db5c', 'arguments': [{'register': 'r0', 'value': 'param_1'}]}], 'call_arguments_omitted': 0,
    'returns': [{'site': '0x40db68', 'register': 'r0', 'value': '[stack-0x10]'}],
    'dead_branches': [{'start': '0x40db6c', 'end': '0x40db74', 'instruction_count': 3,
                       'entered_from': [{'site': '0x40db58', 'instruction': 'bne 0x0040db6c', 'edge': 'branch'}]}], 'dead_branches_omitted': 0,
    'branches': [{'site': '0x40db58', 'condition': '[param_1+0x18] != 0x0'}],
    'strings': [],
}


def start_session(tmp, mem_gb='5', hog=False):
    fake = os.path.join(tmp, 'fake_rea.py')
    open(fake, 'w').write('FOOTPRINT = %r\n' % FOOTPRINT + FAKE_REA)
    code = os.path.join(tmp, 'code.bin')
    open(code, 'wb').write(bytes(16))
    conf = os.path.join(tmp, 'rea.toml')   # REA and code.bin from the settings file alone, nothing in the environment
    open(conf, 'w').write('rea = "%s %s"\ncode_bin = "%s"\n' % (sys.executable, fake, code))
    env = dict(os.environ, ALBW_REA_CONFIG=conf, ALBW_REA_SOCKET=os.path.join(tmp, 's.sock'), FAKE_REA_LOG=os.path.join(tmp, 'seeds.seen'))
    for var in ('FAKE_REA_HOG', 'ALBW_REA', 'ALBW_CODE_BIN'):
        env.pop(var, None)
    if hog:
        env['FAKE_REA_HOG'] = '1'
    p = subprocess.Popen([sys.executable, str(ROOT / 'tools' / 'rea_session.py'), 'serve', '--mem-gb', mem_gb, '--idle-min', '1'],
                         env=env, stderr=subprocess.PIPE, text=True)
    return p, env


@test('reftools_rea_session', sources=SRC)
def _rea_session(c):
    c.check(rea_session.norm('0040DB4C') == '0x40db4c' and rea_session.norm('0x40db4c') == '0x40db4c', 'addresses in REA\'s form')
    with tempfile.TemporaryDirectory() as tmp:
        inv = os.path.join(tmp, 'inv.tsv')
        open(inv, 'w').write('# a comment\naddress\tsize\n00100000\t36\n0040DB4C\t1244\n')
        c.check(rea_session.seed_lines(inv)[1:] == ['0x100000\tfunction', '0x40db4c\tfunction'], 'one function seed per inventory row')
        open(inv, 'w').write('address\tsize\tkind\n00100110\t8\tveneer\n00100118\t36\tthumb\n00167E44\t4\tpadding\n00167E48\t696\t\n')
        c.check(rea_session.seed_lines(inv)[1:] == ['0x100110\tfunction', '0x167e48\tfunction'],
                'ARM rows and veneers seeded; Thumb and padding rows not: %s' % rea_session.seed_lines(inv))
        conf = os.path.join(tmp, 'rea.toml')
        open(conf, 'w').write('rea = "/conf/rea"\nnode_bin = "/conf/node/bin"\nghidra_install_dir = "/conf/ghidra"\njava_home = "/conf/jdk"\n')
        env, used = rea_session.settings({'ALBW_REA_CONFIG': conf, 'JAVA_HOME': '/env/jdk', 'PATH': '/usr/bin'})
        c.check(used == conf and env['ALBW_REA'] == '/conf/rea' and env['GHIDRA_INSTALL_DIR'] == '/conf/ghidra' and env['JAVA_HOME'] == '/env/jdk',
                'settings: the file fills what the environment leaves unset, and the environment wins: %s' % env)
        c.check(env['PATH'] == '/conf/node/bin' + os.pathsep + '/usr/bin', 'node_bin goes first on REA\'s PATH: %s' % env['PATH'])
        open(conf, 'w').write('rea = "/conf/rea"\njava = "/conf/jdk"\n')
        try:
            rea_session.settings({'ALBW_REA_CONFIG': conf})
            c.check(False, 'an unknown setting is refused, not ignored')
        except SystemExit as e:
            c.check('unknown setting java' in str(e), 'an unknown setting is refused, by name: %s' % e)
        open(conf, 'w').write('# a comment\nrea = "/conf/rea"   # trailing\n\njava_home = /conf/jdk\n')
        try:
            rea_session.settings({'ALBW_REA_CONFIG': conf})
            c.check(False, 'a line that is not key = "value" is refused')
        except SystemExit as e:
            c.check('line 4' in str(e), 'a line that is not key = "value" is refused, by number; comments pass: %s' % e)
    c.check(os.path.isdir(os.path.join(rea_session.main_checkout(), '.git')) and os.path.isdir(os.path.join(rea_session.main_checkout(), 'tools')),
            'the main checkout, where every worktree finds tools/rea.local.toml: %s' % rea_session.main_checkout())
    with tempfile.TemporaryDirectory(dir='/tmp') as tmp:   # short: a Unix socket path has a length limit
        p, env = start_session(tmp)
        try:
            for _ in range(100):   # bounded wait for the socket
                if os.path.exists(env['ALBW_REA_SOCKET']) or p.poll() is not None:
                    break
                time.sleep(0.1)
            cli = [sys.executable, str(ROOT / 'tools' / 'rea_session.py')]
            r = subprocess.run(cli + ['decompile', '0040DB4C'], env=env, capture_output=True, text=True, timeout=60)
            c.check(r.returncode == 0 and r.stdout.startswith('void FUN_0040db4c'), 'the decompile through the session: %r' % (r.stdout or r.stderr))
            r = subprocess.run(cli + ['xrefs', '40db4c'], env=env, capture_output=True, text=True, timeout=60)
            c.check(r.stdout.split() == ['0x407db8', '0x6ed804'], 'the references, one a line, asked with detail=complete: %r' % (r.stdout or r.stderr))
            r = subprocess.run(cli + ['decompile', '004ECA48'], env=env, capture_output=True, text=True, timeout=60)
            c.check(r.returncode == 1 and 'no function at this address' in r.stderr and '0x5eca48' not in r.stderr,
                    'no function there: said plainly, not as REA\'s file-offset retry: %r' % r.stderr)
            seen = open(env['FAKE_REA_LOG']).read()
            seed_dirs = [l.split('=', 1)[1] for l in seen.splitlines() if l.startswith('SEEDS=')]
            c.check('0x40db4c\tfunction' in seen and seen.count('\tfunction') > 20000, 'REA got the inventory\'s starts as seeds')
            os.environ['ALBW_REA_SOCKET'] = env['ALBW_REA_SOCKET']
            try:
                text, how = ref.xrefs('0040DB4C')
                c.check(text == ['00407DB8', '006ED804'] and 'REA' in how, 'ref.py --xrefs reads the session: %s' % text)
                text, how = ref.decompile('0040DB4C') if 'ALBW_REF_DECOMPILE' not in os.environ else (None, '')
                c.check(text is not None and 'FUN_0040db4c' in text, 'ref.py --decompile reads the session')
                fp, how = ref.footprint('0040DB4C')
                c.check(fp == FOOTPRINT and 'REA' in how, 'ref.py --footprint reads the footprint view of analyze_function\'s evidence: %s %s' % (how, fp))
                lines = ref.render_footprint(fp, how)
                c.check(lines[0].startswith('-- footprint (REA') and lines[0].endswith(": 1 instructions' accesses NOT in it --")
                        and lines[1] == FOOTPRINT['coverage']['summary'], 'the coverage count comes first, then its summary: %s' % lines[:2])
                want = ['  missing: 0x40db60  ldr r0, [r4,r5]', 'write      stack-0x34                   4 bytes <- stack-0x30  (instruction; at 0x40db54)',
                        'call direct   0x4e2880 FUN_004e2880  (decompiler; at 0x40db5c)', '  args at 0x40db5c: r0=param_1', 'return at 0x40db68: r0=[stack-0x10]',
                        'dead 0x40db6c..0x40db74 (3 instructions), never entered from: 0x40db58 bne 0x0040db6c (branch)', 'param 0 int * param_1']
                c.check(all(w in lines for w in want), 'each section in a line: %s' % [w for w in want if w not in lines])
                c.check(lines[-1] == 'unknown: Memory aliasing is not resolved.', 'what it cannot say comes last, after the rows: %s' % lines[-1])
                fp, how = ref.footprint('004ECA48')
                c.check(fp is None and ref.render_footprint(fp, how) == ['-- footprint: REA: %s --' % how[5:]] and 'no function at this address' in how,
                        'no function there: the footprint says why: %s' % how)
            finally:
                del os.environ['ALBW_REA_SOCKET']
            r = subprocess.run(cli + ['stop'], env=env, capture_output=True, text=True, timeout=60)
            p.wait(60)
            c.check(p.returncode == 0 and not os.path.exists(env['ALBW_REA_SOCKET']), 'stop ends the session and removes its socket')
            c.check(seed_dirs and not os.path.exists(seed_dirs[0]), 'and its seed file: %s' % seed_dirs)
        finally:
            if p.poll() is None:
                p.kill()
        r = subprocess.run(cli + ['decompile', '0040DB4C'], env=env, capture_output=True, text=True, timeout=60)
        c.check(r.returncode == 3 and 'rea_session.py serve' in r.stderr, 'no session: exit 3, and how to start one')
        p, env = start_session(tmp, mem_gb='0.2', hog=True)
        try:
            p.wait(30)
        except subprocess.TimeoutExpired:
            pass
        finally:
            if p.poll() is None:
                p.kill()
                p.wait(10)
        c.check(p.returncode == 125, 'a child in its own process group still counts toward the cap: exit %s' % p.returncode)
        seeds = [l.split('=', 1)[1] for l in open(env['FAKE_REA_LOG']).read().splitlines() if l.startswith('SEEDS=')]
        c.check(not os.path.exists(env['ALBW_REA_SOCKET']) and seeds and not os.path.exists(seeds[0]),
                'a session stopped by the cap leaves no socket or seed file behind: %s' % seeds)
        time.sleep(0.5)
        left = subprocess.run(['pgrep', '-f', 'bytearray\\(400'], capture_output=True, text=True).stdout.split()
        c.check(not left, 'and it is killed with the rest: %s' % left)
        for pid in left:   # a broken cap leaves the stand-in's child: it goes here, not with the next test
            try:
                os.kill(int(pid), 9)
            except (ProcessLookupError, ValueError):
                pass
        fake = os.path.join(tmp, 'fake_rea.py')
        empty = os.path.join(tmp, 'empty.toml')   # this machine's tools/rea.local.toml stays out of it
        open(empty, 'w').close()
        env = dict(os.environ, ALBW_REA='%s %s' % (sys.executable, fake), ALBW_CODE_BIN=os.path.join(tmp, 'code.bin'), TMPDIR=tmp, ALBW_REA_CONFIG=empty,
                   ALBW_REA_SOCKET=os.path.join(tmp, 's.sock'), FAKE_REA_LOG=os.path.join(tmp, 'seeds.seen'), FAKE_REA_UNSET='1')
        env.pop('FAKE_REA_HOG', None)
        serve = [sys.executable, str(ROOT / 'tools' / 'rea_session.py'), 'serve', '--idle-min', '1']
        r = subprocess.run(serve, env=env, capture_output=True, text=True, timeout=60)
        c.check(r.returncode == 1 and 'ghidra: GHIDRA_INSTALL_DIR is not set' in r.stderr and 'fix: Set GHIDRA_INSTALL_DIR' in r.stderr
                and 'host' not in r.stderr, 'no Ghidra: serve names the missing setting and its fix from REA\'s doctor: %r' % r.stderr)
        # a socket path of 104 bytes is refused before REA starts; one of 103 goes on, here to the REA that isn't there
        for n, want in ((104, 'must be under 104'), (103, 'REA not found')):
            long = os.path.join(tmp, 's' * (n - len(os.fsencode(tmp)) - 1))
            r = subprocess.run(serve, env=dict(env, ALBW_REA=os.path.join(tmp, 'no-such-rea'), ALBW_REA_SOCKET=long), capture_output=True,
                               text=True, timeout=60)
            c.check(len(os.fsencode(long)) == n and r.returncode == 1 and want in r.stderr, 'a socket path of %d bytes: %r' % (n, r.stderr))
        r = subprocess.run(serve, env=dict(env, ALBW_REA=os.path.join(tmp, 'no-such-rea')), capture_output=True, text=True, timeout=60)
        left = [f for f in os.listdir(tmp) if f.startswith('albw-rea-')]
        c.check(r.returncode == 1 and 'REA not found' in r.stderr and 'ALBW_REA' in r.stderr and not left,
                'no REA: serve says how to point at it, and leaves no seed folder: %r %s' % (r.stderr, left))


FALLS_SRC = ['tests/differential/test_reference_tools.py', 'tools/falls_into.py', 'tools/starts.py']


@test('reftools_falls_into', sources=FALLS_SRC)
def _falls_into(c):
    T = falls_into.TEXT
    code = bytearray(falls_into.TEXT_SIZE)
    def put(a, *words):
        struct.pack_into('<%dI' % len(words), code, a - T, *words)
    NOP, BX_LR, PUSH, MOV = 0xE1A00000, 0xE12FFF1E, 0xE92D4010, 0xE1A00001   # mov r0, r0; bx lr; push {r4, lr}; mov r0, r1
    put(T + 0x00, PUSH, MOV, NOP)               # runs on into +0x0C
    put(T + 0x0C, BX_LR, NOP)                   # a return, then padding: not a pair
    put(T + 0x14, 0x13A00001, NOP)              # movne r0, #1 then the nop: a conditional last op still runs on
    put(T + 0x1C, 0xE51F0004, MOV, NOP)         # ldr r0, [pc, #-4] loads +0x20: a pool word that reads as code
    put(T + 0x28, 0xE3A00001, 0x00000005, NOP)  # mov r0, #1 then a small number before the nop: data
    put(T + 0x34, MOV, NOP)                     # runs on into +0x3C, but +0x3C is Thumb
    put(T + 0x3C, 0x47704770)
    kinds = {T: '', T + 0x0C: '', T + 0x14: '', T + 0x1C: '', T + 0x28: '', T + 0x34: '', T + 0x3C: 'thumb', T + 0x40: ''}
    # Functions of one mov r0, r0: listed only if something reaches them.
    def bl(at, to):
        return 0xEB000000 | (((to - at - 8) >> 2) & 0xFFFFFF)
    put(T + 0x40, BX_LR, NOP, BX_LR)            # +0x44: nothing reaches it, padding
    put(T + 0x4C, NOP, BX_LR)                   # +0x4C: a bl goes to it
    put(T + 0x54, NOP, BX_LR)                   # +0x54: a table holds its address
    put(T + 0x5C, NOP)                          # +0x5C: a bl goes to it, and +0x60 is a veneer
    put(T + 0x60, 0xE28FC001, 0xE12FFF1C)
    put(T + 0x68, NOP)                          # +0x68: a bl goes to it, but +0x6C is Thumb
    put(T + 0x6C, 0x47704770)
    put(T + 0x80, bl(T + 0x80, T + 0x4C), bl(T + 0x84, T + 0x5C), bl(T + 0x88, T + 0x68), T + 0x54)
    kinds.update({T + 0x44: '', T + 0x48: '', T + 0x4C: '', T + 0x50: '', T + 0x54: '', T + 0x58: '', T + 0x5C: '',
                  T + 0x60: 'veneer', T + 0x68: '', T + 0x6C: 'thumb', T + 0x80: ''})
    got = falls_into.find(bytes(code), kinds)
    alone = [(a, b) for a, b in got if a >= T + 0x40]
    got = [(a, b) for a, b in got if a < T + 0x40]
    for a, how in ((0x4C, 'a bl goes to'), (0x54, 'a word holds'), (0x5C, 'runs into a veneer')):
        c.check((T + a, T + a + 4) in alone, 'one instruction that %s: %s' % (how, [tuple(map(hex, x)) for x in alone]))
    c.check(len(alone) == 3, 'padding nothing reaches, and one into Thumb code, are not listed: %s' % [tuple(map(hex, x)) for x in alone])
    want = [(T, T + 0x0C), (T + 0x14, T + 0x1C)]
    c.check(got[:2] == want, 'a run-on after code and after a conditional op: %s' % [tuple(map(hex, x)) for x in got])
    c.check(len(got) == 2, 'not after a return and padding, a pool word, a small number, or into Thumb code: %s' % [tuple(map(hex, x)) for x in got])
    with tempfile.TemporaryDirectory() as tmp:
        ours = os.path.join(tmp, 'our_starts.txt')
        open(ours, 'w').write('# a comment\n00100110 veneer add ip, pc, #1\n00100118 thumb 769 BLX\n00300548 arm a push\n'
                              '00167E44 padding a filler word\n00400000 no kind word\n0010E524 inside only memcpy reaches it\n')
        c.check(starts.our_starts(ours) == {0x100110: 'veneer', 0x100118: 'thumb', 0x300548: '', 0x167E44: 'padding', 0x400000: '',
                                            0x10E524: 'inside'},
                'kinds read, ARM and a missing kind as empty: %s' % starts.our_starts(ours))
        loaded = starts.load(ours)
        c.check(0x10E524 not in loaded and 0x10E3C4 in loaded and loaded.get(0x100118) == 'thumb' and 0x400000 in loaded,
                'load leaves an "inside" start out and keeps upstream\'s and the other kinds')
        fl = os.path.join(tmp, 'falls_into.tsv')
        open(fl, 'w').write('# generated\nfrom\tinto\n00407880\t0040789C\n')
        c.check(starts.falls_into(fl) == {0x407880: 0x40789C}, 'the pairs read past the comment and header')
