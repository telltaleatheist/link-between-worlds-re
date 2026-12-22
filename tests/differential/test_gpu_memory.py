"""The game's GPU memory bookkeeping (src/game/graphics/gpu_memory.cpp, docs/gfx-memory.md): drawn sequences of the original's
functions in Unicorn and of ours, the answers, the hook and driver calls and the whole state compared after each operation
(tests/objects/gpumem_run.py)."""
import importlib.util
import os
import random


def _load(name):   # the helpers live in tests/objects (not a harness folder): they are sources of these tests only
    here = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')
    import sys
    if here not in sys.path:
        sys.path.insert(0, here)
    spec = importlib.util.spec_from_file_location(name, os.path.join(here, name + '.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


gpumem_run = _load('gpumem_run')
from check import test

ME = ['tests/differential/test_gpu_memory.py']
FROM = gpumem_run.ALLOC_FROM
COUNTERS = [1, 1, 1, 0x1E, 0x1F, 0x20, 0x21, 0x3F, 0x40, 2, 0x7FFFFFFF - 4]
SIZES_A = [0, 8, 0x18, 0x20, 0x40, 0x100, 0x2000, 0x7000]
SIZES_B = [0, 1, 2, 3, 4, 8]


def hx(*v):
    return ' '.join('%x' % (x & 0xFFFFFFFF) for x in v)


class Alloc:
    """The stand-in allocator's next address, to know where a block's memory is."""

    def __init__(self):
        self.next = FROM

    def take(self, size):
        if size >= gpumem_run.FAIL_AT:
            return 0
        a = self.next
        self.next += ((size + 0xFF) & ~0xFF) + 0x100
        return a


def reset(rng, alloc_on=True, free_on=None):
    return 'reset %d %d %x %x' % (1 if alloc_on else 0, rng.choice([1, 1, 0]) if free_on is None else free_on,
                                  rng.choice(COUNTERS), rng.choice(COUNTERS))


@test('gpu_memory_blocks', sources=gpumem_run.SOURCES + ME)
def blocks(c):
    """0x00600148 block ids and nodes (the 32 buckets in id order, a taken id skipped, released ids reused), 0x005FF418
    finding or making a block and making it current (the cursor and end), 0x005FF850 building one (the old memory freed,
    the records cleared), 0x005FF9AC releasing a list, 0x00496204, the flags, the one-shot word and the cursor's
    advance, with the hooks on and off and refusing."""
    rng = random.Random(2201)
    seqs = []
    for k in range(60):
        ops = [reset(rng)]
        cap = None
        for _ in range(rng.randrange(20, 60)):
            r = rng.random()
            if r < 0.18:
                ops.append('mb %x' % rng.randrange(0, 6))
            elif r < 0.36:
                ops.append('sb %x' % rng.choice([0, 1, 2, 3, 0x1F, 0x20, 0x21, 0x22, 0x40, 0x41, rng.randrange(0, 90)]))
                cap = None
            elif r < 0.52:
                a, b = rng.choice(SIZES_A), rng.choice(SIZES_B)
                if rng.random() < 0.06:
                    a, b = rng.choice([0x8000, 0x9000]), 0
                ops.append('bb %x %x' % (a, b))
                cap = b
            elif r < 0.64:
                ids = [rng.choice([0, 1, 2, 3, 4, 0x20, 0x21, 0x22, 0x40, rng.randrange(0, 90)]) for _ in range(rng.randrange(0, 5))]
                ops.append('rl ' + ' '.join('%x' % i for i in ids) if ids else 'rl')
                cap = None
            elif r < 0.72:
                a, b = rng.choice(SIZES_A[:-1]), rng.choice(SIZES_B)
                ops.append('mkb %x %x' % (a, b))
                cap = b
            elif r < 0.78:
                ops.append('rf ffffffff' if rng.random() < 0.5 or not cap else 'rf %x' % rng.randrange(1, cap + 1))
            elif r < 0.84:
                ops.append('os')
            elif r < 0.9:
                ops.append('ac %x' % rng.choice([0, 4, 8, 0x10, 0x20]))
            elif r < 0.94:
                ops.append('w38 %x' % rng.randrange(0, 100))
            elif r < 0.97:
                ops.append('set one %x' % rng.randrange(0, 5))
            elif r < 0.985:
                ops.append('set lb ffffffff')
                ops.append('set m12 1')
                if rng.random() < 0.7:
                    ops.append('rc')
                    cap = None
            else:
                # no allocate hook for a while: only what does not make a node
                ops.append('hk 0 %d 0' % rng.randrange(0, 2))
                ops.append('bb %x %x' % (rng.choice(SIZES_A[:-1]), 0))
                ops.append('rf ffffffff')
                ops.append('hk 1 %d 0' % rng.randrange(0, 2))
                cap = None
        seqs.append({'ops': ops, 'what': 'blocks %d' % k})
    # chains of three in one bucket: an id past all of them, one between, one before; making ids by 0x00600148 behind a chain
    seqs.append({'ops': ['reset 1 1 61 1', 'sb 1', 'sb 21', 'sb 41', 'sb 61', 'sb 31', 'sb 11', 'rl 21 61 1', 'mb 3'],
                 'what': 'a bucket of blocks'})
    seqs.append({'ops': ['reset 1 1 61 1', 'sb 1', 'sb 21', 'sb 41', 'mb 2', 'mb 1'], 'what': 'ids behind a chain'})
    gpumem_run.run(c, 'gpu_memory_blocks', seqs, FUNCTIONS_BLOCKS, waive=WAIVE_BLOCKS)


@test('gpu_memory_buffers', sources=gpumem_run.SOURCES + ME)
def buffers(c):
    """0x0060027C buffer ids and nodes, 0x005FF5DC finding or making one and making it the active index's, 0x005FEF2C
    choosing the index (0x400, 0x401, 0x410), 0x005FFAF0 allocating typed storage (each type's size, the memory types, the old
    storage freed)."""
    rng = random.Random(2202)
    seqs = []
    for k in range(50):
        ops = [reset(rng)]
        for _ in range(rng.randrange(15, 40)):
            r = rng.random()
            if r < 0.2:
                ops.append('mk %x' % rng.randrange(0, 6))
            elif r < 0.3:
                ops.append('sa %x' % rng.choice([0x400, 0x401, 0x410, 0x402, 0x40F, 0x411, 0, 0x3FF]))
            elif r < 0.45:
                ops.append('sk %x' % rng.choice([0, 1, 2, 3, 0x1F, 0x20, 0x21, 0x22, 0x40, rng.randrange(0, 90)]))
            else:
                ops.append('sk %x' % rng.choice([1, 2, 3, 0x1F, 0x20, 0x21, 0x40, rng.randrange(1, 90)]))
                ops.append('tb %x %x %x %x' % (rng.choice([0x8051, 0x8056, 0x8057, 0x8058, 0x8D62, 0x8052, 0x8055, 0x8059, 0x8D61, 0x8D63, 0, 0x7FFF]),
                                              rng.randrange(0, 40), rng.choice([1, 2, 4, 0x10, rng.randrange(0, 60)]),
                                              rng.choice([0x10000, 0x20000, 0x30000, 0x10000, 0x20000, 0x30000, 0x40000, 0, 0x1]) ))
            if rng.random() < 0.04:
                ops.append('os')
        seqs.append({'ops': ops, 'what': 'buffers %d' % k})
    # three buffers in one bucket, then a fourth by 0x0060027C past all three, and one selected past all three
    seqs.append({'ops': ['reset 1 1 1 61', 'sk 1', 'sk 21', 'sk 41', 'mk 1', 'sk 61', 'sk 81', 'sk 31', 'sk 11'],
                 'what': 'a bucket of four'})
    gpumem_run.run(c, 'gpu_memory_buffers', seqs, FUNCTIONS_BUFFERS, waive=WAIVE_BUFFERS)


def block_base(sim_before, total):
    """The base of a block made next: the node first (0x44), then the memory."""
    return sim_before


@test('gpu_memory_records', sources=gpumem_run.SOURCES + ME)
def records(c):
    """0x00601468 appending a record (the markers at the cursor, the record, closing a packet, the flags, the driver's send),
    0x005FFDC0 closing the list's last, 0x005FF064 a copy by lines, 0x00602214 closing a record, and 0x006003D8's fifteen queries."""
    rng = random.Random(2203)
    seqs = []
    for k in range(90):
        if k == 50:   # the rest close the list too (0x005FFDC0), and copy by lines (0x005FF064)
            rng = random.Random(350)
        free_on = rng.choice([0, 1, 1])
        ops = [reset(rng, True, free_on)]
        sim = Alloc()
        cap = count = 0
        base = 0
        size = 0
        m34 = False
        for _ in range(rng.randrange(18, 50)):
            r = rng.random()
            if base == 0 or r < 0.06:
                a, b = rng.choice([0x20, 0x40, 0x80, 0x100, 0x200]), rng.choice([1, 2, 3, 4, 8])
                sim.take(0x44)
                base = sim.take(a + 28 * b)
                ops.append('mkb %x %x' % (a, b))
                cap, count, size = b, 0, a
                m34 = False
                continue
            if r < 0.4 and count < cap:
                how = 'ap' if k < 50 else rng.choice(('ap', 'el', 'el', 'lc'))
                ops.append(how if how != 'lc' else 'lc' + ''.join(' %x' % rng.choice((0, 0x1000, 0xFFFFFFF0, rng.randrange(0, 1 << 32))) for _ in range(7)))
                count += 1
                m34 = m34 and how == 'lc'
            elif r < 0.5:
                ops.append('ac %x' % rng.choice([0, 4, 8, 0x10, 0x18, 0x20, 0x100]))
            elif r < 0.6:
                v = rng.choice([0, base + 0x10, base + 0x18, base + size - 8])
                ops.append('set m34 %x' % v)
                ops.append('set m30 %x' % rng.randrange(0, 0x100))
                m34 = v != 0
            elif r < 0.65:
                ops.append('set m3d %x' % rng.randrange(0, 2))
            elif r < 0.7:
                ops.append('set lb %x' % rng.randrange(0, 4))
                ops.append('set m12 %x' % rng.randrange(0, 2))
                ops.append('set m11 %x' % rng.randrange(0, 2))
            elif r < 0.75:
                if m34:
                    ops.append('cr %x' % rng.randrange(0, cap))
                    m34 = False
            elif r < 0.8:
                ops.append('set ri %x' % rng.randrange(0, cap + 2))
            elif r < 0.84:
                ops.append('set cmd %x %x' % (rng.randrange(0, size, 4) if size else 0, rng.randrange(0, 1 << 32)))
            else:
                ops.append('q %x' % rng.choice(list(range(0x1FF, 0x211))))
        # every query once at the end
        for code in range(0x200, 0x20F):
            ops.append('q %x' % code)
        # the queries with no current block, and each record type
        ops += ['sb 0', 'q 207', 'q 201', 'q 208', 'q 20e']
        seqs.append({'ops': ops, 'what': 'records %d' % k})
    for t in range(0, 7):
        seqs.append({'ops': ['reset 1 1 1 1', 'mkb 40 4', 'ap', 'ap', 'set rtype 1 %x' % t, 'set ri 1', 'q 20c', 'q 20d',
                             'set ri 0', 'q 20c', 'q 20d', 'set lb ffffffff', 'set m12 0', 'set m11 0', 'ap',
                             'set m12 1', 'ap', 'set m11 1', 'q 201', 'q 200', 'set mode 5', 'q 200'],
                     'what': 'a record of type %d' % t})
    # the same two on the list the driver is sending, or not, each of the state's two flags set or not
    ops = ['reset 1 1 1 1', 'mkb 200 10']
    for lb in ('ffffffff', '0'):
        for m12, m11 in ((0, 0), (1, 0), (1, 1), (0, 1)):
            for how in ('el', 'lc 1 2 3 4 5 6 7'):
                ops += ['set lb ' + lb, 'set m12 %d' % m12, 'set m11 %d' % m11, 'ac 8', how, 'q 201']
    seqs.append({'ops': ops, 'what': 'closed and copied while the list is sent'})
    gpumem_run.run(c, 'gpu_memory_records', seqs, FUNCTIONS_RECORDS, waive=WAIVE_RECORDS,
                    data=((0x006003F4, 0x00600430), (0x006004F4, 0x00600508)))   # the jump tables of 0x006003D8 and its 0x20C case


@test('gpu_memory_calls', sources=gpumem_run.SOURCES + ME)
def calls(c):
    """The records of commands that are elsewhere: 0x005FFF7C closing a list whose pieces call each other, 0x005FF104 jumping
    to one and 0x005FEF5C giving one a record of its own; with commands before them or none, an odd and an even number of
    pairs, the end of the commands reached at each of the packets, a packet left open, and the list being sent or not."""
    rng = random.Random(354)
    places = [0x18000000, 0x1F000008, 0x14001230, 0x08000100, 0x1FF80010, 0x20010000, 0]
    sizes = [0, 0x10, 0x18, 0x1230, 0x7FFFFFF8, 0x80000000, 0xFFFFFFF7]
    one = lambda: rng.choice(['ec %x' % rng.choice(sizes), 'li ' + hx(rng.choice(places), rng.choice(sizes)),
                              'ca ' + hx(rng.choice(places), rng.choice(sizes)), 'ca ' + hx(rng.choice(places), rng.choice(sizes))])
    filled = lambda size, records: ['set cmd %x %x' % (at, rng.randrange(0, 1 << 32)) for at in range(size, size + 28 * records, 4)]
    seqs = []
    for k in range(60):
        base = Alloc()
        base.take(0x44)
        at = base.take(0x400 + 28 * 24)
        ops = [reset(rng, True), 'mkb 400 18'] + filled(0x400, 0x18)
        for _ in range(12):
            r = rng.random()
            if r < 0.6:
                ops.append('ac %x' % rng.choice([8, 0x10, 0x18, 0x20]))
            elif r < 0.75:
                ops += ['set m34 %x' % (at + 8 * rng.randrange(0, 0x7E)), 'set m30 %x' % rng.randrange(0, 0x100)]
            elif r < 0.85:
                ops.append('set m3d %x' % rng.randrange(0, 2))
            ops.append(one())
        seqs.append({'ops': ops, 'what': 'calls %d' % k})
    for left in range(0, 0x38, 8):   # the packets that still fit
        for how in ('ec 40', 'ca 18000000 20', 'li 18000000 20'):
            seqs.append({'ops': [reset(rng, True), 'mkb 80 4', 'ac %x' % (0x80 - left), how, how], 'what': '%x bytes left' % left})
    ops = ['reset 1 1 1 1', 'mkb 400 30']
    for lb in ('ffffffff', '0'):
        for m12, m11 in ((0, 0), (1, 0), (1, 1), (0, 1)):
            for how in ('ec 20', 'ca 18000000 20', 'li 18000000 20'):
                for before in (['ac 8'], []):
                    ops += ['set lb ' + lb, 'set m12 %d' % m12, 'set m11 %d' % m11] + before + [how, 'q 201']
    seqs.append({'ops': ops, 'what': 'while the list is sent'})
    gpumem_run.run(c, 'gpu_memory_calls', seqs, FUNCTIONS_CALLS, waive=WAIVE_CALLS)


@test('gpu_memory_list', sources=gpumem_run.SOURCES + ME)
def list_(c):
    """0x005FEEAC making a list node, 0x00590520 starting the list, 0x00106030 clearing the entries that carry a key (and
    flagging the shader object when the entry is in the last node)."""
    rng = random.Random(2204)
    seqs = []
    for k in range(40):
        ops = [reset(rng)]
        started = False
        nodes = 0
        for _ in range(rng.randrange(10, 30)):
            r = rng.random()
            if not started and not ops[1:] and rng.random() < 0.3:
                ops += ['hk %d 1 %d' % (rng.choice([0, 1]), rng.choice([0, 1])), 'ln', 'sl', 'cl 1', 'hk 1 1 0']
                continue
            if not started:
                ops.append('ln' if r < 0.3 else 'sl')
                started = ops[-1] == 'sl'
                nodes = 1 if started else 0
                continue
            if r < 0.2:
                ops.append('lnode')
                nodes += 1
            elif r < 0.55:
                ops.append('lset %x %x %x %x' % (rng.randrange(0, nodes), rng.randrange(0, 2), rng.randrange(0, 4),
                                                 rng.choice([0, 1, 2, 3, 7, 0x10])))
            elif r < 0.85:
                ops.append('cl %x' % rng.choice([0, 1, 2, 3, 7, 0x10]))
            elif r < 0.9:
                ops.append('set sf %x' % rng.randrange(0, 4))
            else:
                ops.append('ln')
        seqs.append({'ops': ops, 'what': 'list %d' % k})
    gpumem_run.run(c, 'gpu_memory_list', seqs, FUNCTIONS_LIST, waive=WAIVE_LIST)


@test('gpu_memory_pictures', sources=gpumem_run.SOURCES + ME)
def pictures(c):
    """0x005FFC18 splitting the list (a record only when commands were written since the last), 0x005FF018 with 0x00601AF0
    copying a picture (every pair of formats, each scale, upside down and not, cut to a smaller one, 32-pixel blocks, sides
    of 0 and past 16 bits), 0x005FF2C8 with 0x00601F38 filling two pieces (each width), and 0x006005BC's four answers; over
    records whose bytes were drawn before, for the bits each keeps."""
    rng = random.Random(2205)
    word = lambda: rng.randrange(0, 1 << 32)
    formats = [0x8051, 0x8056, 0x8057, 0x8058, 0x8D62]
    others = [0, 0x8050, 0x8052, 0x8055, 0x8059, 0x8D61, 0x8D63, 0x80008057, 0xFFFFFFFF]
    side = lambda: rng.choice([1, 7, 8, 0x10, 0xF0, 0x100, 0x140, 0x190, rng.randrange(1, 0x400), rng.randrange(1, 0x20000)])

    def picture(form, out, scale=None, w=None, h=None, ow=None, oh=None, flip=None):
        return 'pc ' + hx(word(), side() if w is None else w, side() if h is None else h, form, word(),
                          side() if ow is None else ow, side() if oh is None else oh, out,
                          rng.choice([0x500, 0x501, 0x502]) if scale is None else scale,
                          rng.choice([0, 0, 1, 1, 0x100]) if flip is None else flip, rng.choice([8, 0x20, 0x20, 0x10, 0]))

    def seq(ops, what):
        size, records = 0x40, len(ops) + 1
        fill = ['set cmd %x %x' % (at, word()) for at in range(size, size + 28 * records, 4)]
        return {'ops': [reset(rng), 'mkb %x %x' % (size, records)] + fill + ops, 'what': what}
    seqs = [seq([picture(a, b, s, flip=f) for s in (0x500, 0x501, 0x502) for f in (0, 1)], 'pictures %x to %x' % (a, b))
            for a in formats for b in formats]
    seqs += [seq([picture(a, 0x8058) for a in others] + [picture(0x8058, a) for a in others] +
                 [picture(0x8058, 0x8051, s) for s in (0x4FF, 0x503, 0, 0xFFFFFFFF)], 'what there is no code for')]
    seqs += [seq([picture(0x8058, 0x8051, None, *z) for z in ((0, 8, 8, 8), (8, 0, 8, 8), (8, 8, 0, 8), (8, 8, 8, 0),
                                                             (0x10000, 8, 8, 8), (8, 8, 0x10000, 8))], 'a side of 0')]
    # upside down, cut each way: as wide and as high, narrower by 8 and 16 and an odd number, lower, wider but lower
    seqs += [seq([picture(0x8058, out, s, w, h, ow, oh, 1) for w, h, ow, oh in (
        (0xF0, 0x190, 0xF0 // k, 0x190), (0x100, 0x190, 0xF0 // k, 0x190), (0xF8, 0x190, 0xF0 // k, 0x190),
        (0xFB, 0x33, 0x78 // k, 0x41), (0xF0, 0x190, 0x100, 0x20), (0xF0, 0x190, 0xF0 // k, 0x18F), (0xF1, 0x190, 0xF0 // k, 1))],
                 'cut pictures to %x at %x' % (out, s)) for out in formats for s, k in ((0x500, 1), (0x501, 2), (0x502, 2))]
    seqs += [seq(['fi ' + hx(word(), word(), word(), w, word(), word(), word(), v) for v in (0x10, 0x18, 0x20, 0, 8, 0x30)],
                 'fills of %x' % w) for w in (0x10, 0x18, 0x20, 0, 8, 0x30)]
    for m12, m11 in ((0, 0), (1, 0), (1, 1)):
        for lb in ('ffffffff', '0'):
            on = ['set lb ' + lb, 'set m12 %d' % m12, 'set m11 %d' % m11]
            seqs += [seq(on + [x] + ['set m11 %d' % m11, x], 'the list sent %d %d %s' % (m12, m11, lb)) for x in (
                picture(0x8058, 0x8051), 'fi ' + hx(*([1] * 8)), 'ac 8')]
            seqs += [{'ops': [reset(rng), 'mkb 200 8'] + on + ['ac 8', 'sp', 'ac 10', 'sp', 'sp'], 'what': 'a split sent'}]
    # splits: nothing written; an odd and an even number of pairs; the end of the commands reached; a packet to close
    for first in (0, 8, 0x10, 0x18, 0x40, 0x68, 0x70, 0x78, 0x80, 0x88):
        for m3d in (0, 1):
            seqs.append({'ops': [reset(rng), 'mkb 80 4', 'sp', 'set m3d %d' % m3d, 'ac %x' % first, 'sp', 'sp',
                                 'ac 8', 'sp'], 'what': 'splits at %x' % first})
    base = Alloc()
    base.take(0x44)
    at = base.take(0x200 + 28 * 4)
    seqs.append({'ops': ['reset 1 1 1 1', 'mkb 200 4', 'ac 20', 'set m30 40', 'set m34 %x' % (at + 8), 'sp', 'ac 10', 'sp'],
                 'what': 'a split closing a packet'})
    seqs.append({'ops': ['reset 1 1 1 1', 'qb 600'] +
                 ['sk 3', 'tb 8051 f0 190 10000'] + ['qb %x' % q for q in (0x5FF, 0x600, 0x601, 0x602, 0x603, 0x604, 0)] +
                 ['sa 401', 'qb 601', 'sk 4', 'qb 600', 'qb 601', 'sa 400', 'qb 603']})
    gpumem_run.run(c, 'gpu_memory_pictures', seqs, FUNCTIONS_PICTURES, waive=WAIVE_PICTURES)


FUNCTIONS_PICTURES = [(0x005FFC18, 0x188), (0x006005BC, 84), (0x005FF018, 72), (0x00601AF0, 0x2A0), (0x005FF2C8, 72),
                      (0x00601F38, 0x130)]
WAIVE_PICTURES = ()
FUNCTIONS_BLOCKS = [(0x00600148, 308), (0x005FF418, 360), (0x005FF850, 232), (0x005FF9AC, 324), (0x005FFBDC, 60),
                    (0x005FEF14, 24), (0x00601378, 24), (0x00601450, 24), (0x00496204, 52)]
FUNCTIONS_BUFFERS = [(0x0060027C, 312), (0x005FF5DC, 264), (0x005FEF2C, 48), (0x005FFAF0, 236)]
FUNCTIONS_RECORDS = [(0x00601468, 408), (0x00602214, 88), (0x006003D8, 472), (0x005FFDC0, 412), (0x005FF064, 156)]
FUNCTIONS_LIST = [(0x005FEEAC, 104), (0x00590520, 68), (0x00106030, 144)]

# Branches that cannot be reached with the original's own memory: no allocate hook makes the original write through null
# (the port stops there with originalFaults, FIX (A) in docs/fixes.md), and branches that test what is already known.
WAIVE_BLOCKS = ((0x00600174, 'held'), (0x00600178, 'held'), (0x005FF470, 'held'), (0x005FF474, 'held'),
                (0x005FF458, 'failed'),    # r4 is the node just found: never null
                (0x005FF4F0, 'failed'), (0x005FF4F4, 'run'),   # r1 was tested non-null at 0x005FF4D4
                (0x005FFA14, 'held'))      # reached only with a node found
WAIVE_BUFFERS = ((0x006002A4, 'held'), (0x005FF62C, 'held'), (0x005FF630, 'held'), (0x005FFBA0, 'held'),
                 (0x005FFBA4, 'held'), (0x005FF6B0, 'failed'), (0x005FF6B4, 'run'))
WAIVE_RECORDS = ()
FUNCTIONS_CALLS = [(0x005FFF7C, 460), (0x005FF104, 420), (0x005FEF5C, 188), (0x00601918, 4)]
WAIVE_CALLS = ((0x005FEF9C, 'held'), (0x005FF00C, 'run'))   # the record before it has just made the two the same
WAIVE_LIST = ()
