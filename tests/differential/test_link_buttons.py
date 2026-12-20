"""Link's button and gauge checks (src/game/player/player_buttons, docs/link.md "The button checks"): each runs as the
original's code in Unicorn and as ours (tests/assets/leaf_cli.cpp, its button_<name> entries in
tests/leaf/link_buttons_cli.h) on the same part and state, compared, with every instruction and both outcomes of every
condition reached (tests/leaf/leaf_run.py).

A case's part is buffer 0 (the +0x5FC part's 0x38 bytes, or the +0x5F8 part's 0x3C for the gauge's checks). On the
original's side its +0x10 and +0x14 point at a Player and an input written at fixed places in the test heap, and
[0x00712468], [0x0070B728] and the word at 0x00710DBC are set, all from the case's state buffer (STATE); ours sets the
same on its own objects."""
import importlib.util
import os
import random
import struct

import arm_original
from check import float_inputs, test


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()

SRC = ['src/game/player/player_buttons.h', 'src/game/player/player_buttons.cpp', 'tests/leaf/link_buttons_cli.h',
       'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/differential/test_link_buttons.py']

# The fixed places on the original's side, far past what the runner allocates for the buffers.
INPUT = arm_original.HEAP + 0x200000     # a sead::ControllerBase: padTrig +0x00, padHold +0x10C
PLAYER = arm_original.HEAP + 0x210000    # the Player: +0x5B0, +0x6A5, +0x6B1
ENGINE = arm_original.HEAP + 0x220000    # [0x00712468]: +0x23
SAVE = arm_original.HEAP + 0x230000      # [0x0070B728]: +0x44
BUSY = arm_original.HEAP + 0x240000      # what +0x44 points at when busy
GLOBALS = (0x00712468, 0x0070B728, 0x00710DBC)

# STATE, buffer 1 (2 for 0x0054CB00), 0x14 bytes: padTrig, padHold, the Player's +0x6A5 and +0x6B1, the engine's
# +0x23, busy (nonzero: [0x0070B728]+0x44 set), the word at 0x00710DBC, the Player's +0x5B0.


def sbyte(v):
    return ((v + 128) & 0xFF) - 128


def state(trig=0, hold=0, s1=-1, s2=-1, m23=0, busy=0, dbc=0, m5b0=0):
    return struct.pack('<IIbbBBII', trig & 0xFFFFFFFF, hold & 0xFFFFFFFF, s1, s2, m23, busy, dbc & 0xFFFFFFFF,
                       m5b0 & 0xFFFFFFFF)


def part(rng, m24=0x3F000000, m2c=0):
    b = bytearray(rng.getrandbits(8) for _ in range(0x38))
    struct.pack_into('<II', b, 0x10, PLAYER, INPUT)
    struct.pack_into('<I', b, 0x24, m24)
    struct.pack_into('<I', b, 0x2C, m2c & 0xFFFFFFFF)
    return bytes(b)


class Globals:
    """pre and post for the runner: the state written where the original reads it, the globals put back after."""

    def __init__(self, state_index):
        self.k = state_index
        self.saved = None

    def pre(self, o, cs):
        trig, hold, s1, s2, m23, busy, dbc, m5b0 = struct.unpack('<IIbbBBII', cs['bufs'][self.k])
        self.saved = [o.read_u32(a) for a in GLOBALS]
        inp = bytearray(0x110)
        struct.pack_into('<I', inp, 0, trig)
        struct.pack_into('<I', inp, 0x10C, hold)
        o.write(INPUT, bytes(inp))
        pl = bytearray(0x6C0)
        struct.pack_into('<I', pl, 0x5B0, m5b0)
        pl[0x6A5] = s1 & 0xFF
        pl[0x6B1] = s2 & 0xFF
        o.write(PLAYER, bytes(pl))
        eng = bytearray(0x30)
        eng[0x23] = m23
        o.write(ENGINE, bytes(eng))
        o.write(SAVE, struct.pack('<I', 0) * 0x11 + struct.pack('<I', BUSY if busy else 0))
        o.write(0x00712468, struct.pack('<I', ENGINE))
        o.write(0x0070B728, struct.pack('<I', SAVE))
        o.write(0x00710DBC, struct.pack('<I', dbc))

    def post(self, o, cs, out):
        for a, w in zip(GLOBALS, self.saved):
            o.write(a, struct.pack('<I', w))


def run(c, addr, name, cases, size, regs=('r0',), state_index=1, waive=()):
    g = Globals(state_index)
    leaf_run.run(c, addr, 'button_' + name, SRC, cases, size=size, regs=regs, pre=g.pre, post=g.post, waive=waive)


# Items by the slots: in the first, in the second, in both, in neither (another item, or none: -1).
def slot_cases(rng, item, words, extra=lambda: {}):
    other = 0x7F if item != 0x7F else 1
    out = []
    for s1, s2 in ((item, other), (other, item), (item, item), (other, other), (-1, -1), (other, -1)):
        for w in words:
            out.append(dict(s1=s1, s2=s2, **w, **extra()))
    for _ in range(60):
        out.append(dict(s1=rng.choice([item, other, -1, -128, rng.randrange(-128, 128)]),
                        s2=rng.choice([item, other, -1, rng.randrange(-128, 128)]),
                        trig=rng.choice([0, 0x10, 8, 0x18, rng.getrandbits(32)]),
                        hold=rng.choice([0, 0x10, 8, 0x18, rng.getrandbits(32)]),
                        m23=rng.choice([0, 0, 1, 0xFF]), busy=rng.choice([0, 1])))
    return out


def as_cases(rng, rows, ints=None):
    return [{'ints': list(ints or [0]), 'bufs': [part(rng), state(**r)], 'ptr_regs': [0]} for r in rows]


PRESSED = [  # (address, name, item)
    (0x0054CD04, 'item2Pressed', 2), (0x0054CE94, 'item3Pressed', 3), (0x0054CA88, 'item4Pressed', 4),
    (0x0054CF70, 'item5Pressed', 5), (0x0054CB88, 'item6Pressed', 6), (0x0054CC78, 'item7Pressed', 7),
    (0x0054CD30, 'item8Pressed', 8), (0x0054CC00, 'item9Pressed', 9), (0x0054CCA4, 'item10Pressed', 10),
    (0x0054CE38, 'item11Pressed', 11), (0x0054CFC8, 'item12Pressed', 12), (0x0054CF9C, 'item13Pressed', 13),
    (0x0054D020, 'item14Pressed', 14), (0x0054CB5C, 'item16Pressed', 16), (0x0054CD5C, 'item17Pressed', 17),
]
UP = [  # (address, name, item, size)
    (0x0054CA3C, 'item4Up', 4, 76), (0x0054CF24, 'item5Up', 5, 76), (0x0054CD88, 'item6Up', 6, 76),
    (0x0054CC2C, 'item7Up', 7, 76), (0x0054CAB4, 'item8Up', 8, 76), (0x0054CBB4, 'item9Up', 9, 76),
    (0x0054CEC0, 'item10Up', 10, 100), (0x0054CDD4, 'item11Up', 11, 100),
]
TRIGS = [dict(trig=t) for t in (0, 0x10, 8, 0x18, 0xFFFFFFE7, 0xFFFFFFFF)]
HOLDS = [dict(hold=h, m23=m, busy=b) for h in (0, 0x10, 8, 0xFFFFFFE7) for m in (0, 1) for b in (0, 1)]


@test('link_buttons_item', sources=SRC)
def item_button(c):
    """0x0054CE64: 0x10 for the item in the first slot (+0x6A5, a signed byte), else 8 in the second (+0x6B1), else 0;
    items past a byte's range never match."""
    rng = random.Random(2430)
    rows, ints = [], []
    for item in (0, 1, 2, 11, 17, 0x7F, -1, -128, 0x80, 0xFF, 0x105, 0x7FFFFFFF):
        for s1, s2 in ((item, 0), (0, item), (item, item), (0, 0), (-1, -128), (0x7F, -1)):
            rows.append(dict(s1=sbyte(s1), s2=sbyte(s2)))
            ints.append(item)
    cases = [{'ints': [0, i & 0xFFFFFFFF], 'bufs': [part(rng), state(**r)], 'ptr_regs': [0]} for r, i in zip(rows, ints)]
    run(c, 0x0054CE64, 'itemButton', cases, 48)


@test('link_buttons_pressed', sources=SRC)
def pressed(c):
    """Each item's button pressed this frame (0x0054CE64's bit in padTrig), item 1 with 0x4000 (0x0054CA0C: the
    `orrs` leaves its "no button" branch never taken), and a bottle's (0x0054CCD0: item 0x12 + the bottle as a
    signed byte)."""
    rng = random.Random(2431)
    for addr, name, item in PRESSED:
        run(c, addr, name, as_cases(rng, slot_cases(rng, item, TRIGS)), 44)
    rows = slot_cases(rng, 1, TRIGS + [dict(trig=0x4000), dict(trig=0x4010)])
    # 0x0054CA1C's `moveq`/`beq`: r0 | 0x4000 is never 0
    run(c, 0x0054CA0C, 'item1OrBit14Pressed', as_cases(rng, rows), 48,
        waive=[(0x0054CA20, 'held'), (0x0054CA24, 'held')])
    cases = []
    for bottle in (0, 1, 2, 3, 0x6D, 0x6E, 0xEE, 0xFFFFFFEE, 0x112, rng.getrandbits(32)):
        item = sbyte(bottle + 0x12)
        for r in slot_cases(rng, item, TRIGS[:4]):
            cases.append({'ints': [0, bottle], 'bufs': [part(rng), state(**r)], 'ptr_regs': [0]})
    run(c, 0x0054CCD0, 'bottlePressed', cases, 52)


@test('link_buttons_up', sources=SRC)
def up(c):
    """Each item's button let go: its bit, not in padHold, the engine's +0x23 clear; for 10 and 11 also the object at
    0x0070B728 busy with nothing. And 0x0054CFF4, the hammer's button held."""
    rng = random.Random(2432)
    for addr, name, item, size in UP:
        run(c, addr, name, as_cases(rng, slot_cases(rng, item, HOLDS)), size)
    run(c, 0x0054CFF4, 'item6Held', as_cases(rng, slot_cases(rng, 6, HOLDS)), 44)


@test('link_buttons_fixed', sources=SRC)
def fixed(c):
    """The checks of fixed bits: 0x2000 held and pressed, the shield (0x4000 held, 0x2000 not), 0x10, 8 or 2
    pressed, 8 and 0x10 pressed."""
    rng = random.Random(2433)
    words = [0, 2, 8, 0x10, 0x18, 0x1A, 0x2000, 0x4000, 0x6000, 0xFFFFFFFF, 0xFFFFDFFF, 0xFFFFBFFF, 0xFFFFFFE5]
    rows = [dict(trig=t, hold=h) for t in words for h in words[::3]] + \
           [dict(trig=rng.getrandbits(32), hold=rng.getrandbits(32)) for _ in range(60)]
    for addr, name, size in ((0x0054C970, 'dashHeld', 20), (0x0054C984, 'dashPressed', 20),
                             (0x0054C9CC, 'shieldPressed', 36), (0x0054C9F0, 'slotOrBit1Pressed', 28),
                             (0x0054D108, 'slot2Pressed', 20), (0x0054D11C, 'slot1Pressed', 20)):
        rows_h = rows + [dict(trig=t, hold=h) for h in words for t in words[::3]]
        run(c, addr, name, as_cases(rng, rows_h), size)


@test('link_buttons_way', sources=SRC)
def way(c):
    """0x0054CB00: without padTrig's 2, the fallback and -1; with it, 0 and the fallback, or the part's +0x2C plus the
    word at 0x00710DBC when the Player's +0x5B0 is 1.0 (as a word) and the part's +0x24 is above 0."""
    rng = random.Random(2434)
    specials = float_inputs(24, 2435)
    cases = []
    for _ in range(400):
        m24 = rng.choice([0x3F000000, 0, 0x80000000, 0xBF800000, 0x7FC00000, 0xFFC00000, 0x00000001, 0x7F800000,
                          rng.choice(specials)])
        r = dict(trig=rng.choice([0, 2, 0xFFFFFFFD, 0xFFFFFFFF, rng.getrandbits(32)]), dbc=rng.getrandbits(32),
                 m5b0=rng.choice([0x3F800000, 0x3F800000, 0x3F800001, 0xBF800000, 0, rng.getrandbits(32)]))
        cases.append({'ints': [0, 0, rng.getrandbits(32), PLAYER + 0x5AC],
                      'bufs': [part(rng, m24, rng.getrandbits(32)), struct.pack('<I', rng.getrandbits(32)), state(**r)],
                      'ptr_regs': [0, 1]})
    run(c, 0x0054CB00, 'bit1PressedWay', cases, 92, state_index=2)


GAUGE = [(0x005462AC, 'item2Ready'), (0x005462CC, 'item6Ready'), (0x0054630C, 'item4Ready'),
         (0x0054632C, 'item10Ready'), (0x0054634C, 'item8Ready'), (0x0054636C, 'gaugeReady36C'),
         (0x0054638C, 'item9Ready'), (0x005463AC, 'item7Ready'), (0x005463CC, 'item11Ready'),
         (0x005463EC, 'item3Ready'), (0x0054640C, 'item5Ready')]


@test('link_buttons_gauge', sources=SRC)
def gauge(c):
    """The gauge's checks: the +0x5F8 part's +0x10 at least 0.0; -0.0 is, a NaN is not."""
    rng = random.Random(2436)
    values = [0, 0x80000000, 0x3F800000, 0xBF800000, 1, 0x80000001, 0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00000,
              0x7F800001, 0x44160000] + float_inputs(40, 2437)
    cases = []
    for v in values:
        b = bytearray(rng.getrandbits(8) for _ in range(0x3C))
        struct.pack_into('<I', b, 0x10, v)
        cases.append({'ints': [0], 'bufs': [bytes(b)], 'ptr_regs': [0]})
    for addr, name in GAUGE:
        leaf_run.run(c, addr, 'button_' + name, SRC, cases, size=32, regs=('r0',))
