"""The framework's way into its main loop, against the original in Unicorn after main and the framework's run
(tests/objects/startup_run.py's operations; the 3DS kernel modelled on both sides): slot +0x2C (0x00496678), the wait
for the first task (slot +0x58, 0x0048E7E4) with the task manager's two calls each pass (0x0049D1EC, 0x0049D8E4, and
0x0049D060), the method tree's call (0x00490B60, 0x00490BD8) and the managers' pause (0x004953F8, 0x0049A02C), the
display state's lock (0x0010E0E0, 0x0010E15C, through the framework's callback 0x0010D3D0), the sleep (0x0049BCF4,
0x00104338), the vblank counts and their query (0x006020AC, 0x006020F0, 0x005FF6E4), and the loop's door (0x0049AD58)
and the game's frame (0x00322460) with its calc (0x00323164, 0x00496734), the calc tree called (0x0049A010) and the
list handed to the GPU (0x00601390); from the loop's door both run the game's first 182 frames whole, the
first scene and the fade that ends it, and stop in the next at the first thing of the title's world whose code is not ported (the first effect Link starts by its name, 0x0010F958, once he is made), and whole frames run with the frame's three slots answered. The run's blocks are compared after every
operation."""
import startup_run
from check import test
from test_startup import ROOT_PREPARE_BASE, WHOLE_START

ME = ['tests/differential/test_main_loop.py', 'tests/differential/test_startup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x00496678, 44), (0x0048E7E4, 200), (0x0049AD58, 56), (0x0049D1E8, 4), (0x0049D1EC, 492),
             (0x0049D8E0, 4), (0x0049D8E4, 288), (0x0049D060, 120), (0x00490B60, 120), (0x00490BD8, 88),
             (0x0010E0E0, 124), (0x0010E15C, 108), (0x0010D3D0, 32), (0x004953F8, 116), (0x0049A02C, 348),
             (0x005FF6E4, 124), (0x006020AC, 68), (0x006020F0, 72), (0x0049BCF4, 76), (0x00104338, 40),
             (0x00322460, 0x134), (0x00323164, 0x18), (0x00496734, 0x84), (0x0049A010, 8), (0x00601390, 0x5C),
             (0x00564688, 0x34), (0x00106348, 16), (0x00103C10, 88), (0x00105C7C, 320), (0x0010961C, 20), (0x00109698, 20)]

# The first task made by the test's maker, prepared and started (state 4, in the manager's list 2, the one afterCalc reads
# for tasks asked to die): the pool's request taken, then given back.
FIRST = ['rfac', 'bcalc', 'sleep 1', 'bcalc']

# The whole slot +0x2C with the root task, the libraries its prepare calls answering as in startup_root_prepare: the
# original alone goes on from here (test_first_frames.py).
DOOR = ROOT_PREPARE_BASE + ['door']
WHOLE = WHOLE_START + ['rzinit', 'lvnames', 'lm names', 'rzq bsleep 1', 'rzq bsfill', 'rzq bsput 9b8' + ' 0' * 13, 'rzq bsleep 100000', 'door']
OPS = [
    # the display state's lock, taken twice and let go twice by the framework's callback
    ['run', 'dcb 1', 'dcb 1', 'dcb 0', 'dcb 0', 'dcb 1', 'dcb 0'],
    # the vblank counts and the query: each code, equal counts, either smaller, one wrapped to 0
    ['run', 'vq 400', 'vq 401', 'vq 402', 'vq 403', 'vq 3ff', 'vset 5 3', 'vq 400', 'vq 401', 'vq 402', 'vset 3 5',
     'vq 402', 'vset 7ffffffe 0', 'vq 402', 'vset 0 7ffffffe', 'vq 402', 'vset 7ffffffe 7ffffffe', 'vq 402',
     'vset 7ffffffd 0', 'vq 402', 'vset 0 7ffffffd', 'vq 402', 'vset 80000000 1', 'vq 402', 'vset 7ffffffe 0',
     'vset 1 80000000', 'vq 402', 'vset 7ffffffd 7ffffffe', 'vbl 0', 'vbl 1', 'vbl 0', 'vbl 1', 'vbl 1',
     'vset ffffffff fffffffe', 'vbl 0', 'vbl 1'],
    # ticks into nanoseconds: 10 ms of ticks, the edges of each word, spans below 0
    ['run', 'tns 28e91e 0', 'tns 0 0', 'tns 1 0', 'tns ffffffff 0', 'tns 0 1', 'tns ffffffff ffffffff',
     'tns 0 80000000', 'tns 12345678 9abcdef0', 'tns ffffffff 7fffffff', 'tns 80000000 0', 'tns 3a1c 0'],
    # nn::os's sleep: just under the spin's limit, at it, a long one, one below 0
    ['run', 'nsleep 3476', 'nsleep 0', 'nsleep ffffffff ffffffff', 'nsleep 3477', 'nsleep 0 1', 'sleep 1'],
    # the 3D slider down, partway, up, below 0 and not a number, with the byte that turns it off at 0, 1 and 0xFF
    ['run', 'sl3d 0 0', 'sl3d 3f333333 0', 'sl3d 3f800000 0', 'sl3d 3f333333 1', 'sl3d 3f333333 ff', 'sl3d 3f800000 80',
     'sl3d 0 1', 'sl3d 3f800000 0', 'sl3d bf000000 0', 'sl3d 7fc00000 0', 'sl3d 7fc00000 1'],
    # the method trees' roots paused and not
    ['run', 'mpause 1', 'mpause 0', 'mpause 1', 'mpause 1'],
    # beforeCalc: the root task made by the run's own factory (0x00103C10, 0x00105C7C) and left for the Prepare Thread
    # (its prepare, 0x004ECA48, is startup_root_prepare's)
    ['run', 'bcalc'],
    ['run', 'bcalc', 'bcalc', 'acalc'],
    # with the test's maker: made (state 1), not yet prepared, prepared, started and given back; then an empty pool
    ['run', 'rfac', 'bcalc', 'bcalc', 'acalc', 'sleep 1', 'bcalc', 'bcalc', 'acalc'],
    # the manager's method tree node paused each way: its method, its children, both
    ['run', 'nflag 1', 'acalc', 'nflag 2', 'acalc', 'nflag 3', 'acalc'],
    # a pool whose count is 0, or below 0
    ['run', 'tpool 0', 'bcalc', 'tpool ffffffff', 'bcalc'],
    # afterCalc on tasks asked to die: canDestroy each way, a task moved to state 6 and then killed
    ['run'] + FIRST + ['cand 1', 'tbyte 30 2 1', 'cand 1', 'tbyte 30 4 1', 'cand 1', 'tbyte 30 6 1', 'cand 1',
                       'acalc', 'acalc'],
    ['run'] + FIRST + ['tbyte 30 2 1', 'acalc', 'tbyte 30 6 1', 'tbyte 60 5 1', 'acalc', 'tbyte 60 4 1', 'acalc'],
    # a task asked to die in another list (3): afterCalc leaves it
    ['run'] + FIRST + ['tbyte 30 6 1', 'ins 3 1', 'acalc'],
    # a parent with a child that may not die yet: canDestroy asks the child once and answers false
    ['run'] + FIRST + ['tcreate kind=2 fac=n e0s=800 e1n=1 e2n=1 e3n=1 par=1', 'tbyte 30 6 1', 'cand 1', 'acalc', 'tbyte 30 6 2', 'tbyte 60 3 2', 'cand 1',
                       'acalc'],
    # the wait for the first task with the test's maker, then the whole slot +0x2C to the game's frame
    ['run', 'rfac', 'wait1', 'door'],
    # whole frames, their three slots answered ('gframe', startup_run.py): each count and flag's edges, and
    # the frame's block with nothing to send, a record to send, another mode, an index below 0, the manager busy
    ['run', 'rfac', 'wait1', 'gframe 1 0 0 0 f', 'gframe 1 1 1 1 f', 'gframe 1 2 7 2 f 0 0 0 1', 'gframe 2 3 0 0 f',
     'gframe 1 2 0 fffffffe f 0 0 0 1'],
    ['run', 'rfac', 'wait1', 'gframe 0 2 0 7ffffffe 0 0 300', 'gframe 2 2 0 7fffffff 0 1 300', 'gframe 1 3 0 80000000 1 1 300',
     'gframe 3 ffffffff 0 2 2 1 300', 'gframe 1 80000000 0 0 0 1 301', 'gframe 0 0 0 0 ffffffff 0 300',
     'gframe 0 0 0 0 0 1 300 1', 'gframe 0 0 0 0 0 ffffffff 300', 'glist'],
    # the calc tree with its nodes paused each way (bit 0 the node's method, bit 1 its children)
    ['run', 'rfac', 'wait1', 'cnest', 'gframe 0 0 0 0 f', 'cflag 1 2', 'gframe 0 0 0 0 f'],
    ['run', 'rfac', 'wait1', 'cflag 1 1', 'gframe 0 0 0 0 f', 'cflag 1 2', 'cflag 2 3', 'gframe 0 0 0 0 f', 'cflag 0 1',
     'gframe 0 0 0 0 f', 'cflag 0 2', 'gframe 0 0 0 0 f'],
    # the wait with +0x28 already set: one pass, the task made and not yet prepared
    ['run', 'fbyte 28 1', 'rfac', 'wait1'],
    # the game's own first 182 frames, whole, after the whole start and with no save: the first scene is made, asks for the save
    # and shows itself, fades out over 31 frames and goes; the title is made in the 183rd, with the place behind it, and both stop as it makes the world, at the first effect Link starts by its name (0x0010F958, not ported).
    WHOLE,
]

# Instructions no case can reach, each with its reason.
LOCK_HELD = ('the manager\'s lock is never held by another thread when the main thread runs this: the Prepare Thread '
             'takes it only between kernel calls that do not wait, and runs only while the main thread waits')
NEVER_NULL = 'the pool\'s list is a circle through its own head: its front is never null'
ROOT_HEAPS = 'there is always a root heap (the run has two)'
EVERY_HEAP = ('the start-up\'s only request is main\'s, which asks for a heap in each root heap: no word of the made '
              'task\'s array is null below the root heaps\' count')
ONE_REQUEST = 'main\'s request, the only one, always has its result word (the manager\'s +0x94)'
HOLDERS = ('main\'s request has no slot listening, and the first scene\'s and the next have theirs in use: '
           'startup_fader_calc runs one with no delegate or no holder')
RECHECK = ('the flag tested again under the lock: only another thread could have cleared it since, and none touches '
           'a task\'s flags')
CHILD_LOOP = ('a child that may die makes the loop ask the same child again, forever (the original reads no next '
              'child): no case can run it and return')
NO_HOOK = 'no method tree node has a pause hook (+0x48): nothing in the code sets one (method_tree.h)'
OVERRIDE = 'nothing sets the display state\'s function at +0x34 (0x0049F3DC leaves it null)'
NOT_ZERO = ('the lock\'s owner is this thread only while its count is above 0: the leave that takes the count to 0 '
            'clears the owner')
CALLBACKS = ('nothing sets the GPU state\'s vblank callbacks (+0x15C, +0x160): the 4 KB before each of the 45 '
             'literals of the state\'s address (0x0079CAB8) hold no store to either')
ONE_CLASS = ('dead: the framework\'s own slot +0x30 made the manager, always of the class asked for, and the check\'s '
             'static guard is taken by the one thread that runs it')
ROOM = ('the root task\'s heap is made by 0x0049CEC8 just before, from main\'s argument, with all of the manager\'s '
        'heap left: there is always room for its 0x110 bytes')
ROOT_TEXT = 'the words at 0x00103C58 are the factory\'s text "TaskRoot", not code'
IN_PLACE = ('the compiler\'s test of a delegate\'s place (the task plus 0x98 or 0xE8) for null before building it there: '
            'never null')
NAMED = 'the factory always gives the base constructor a name ("TaskRoot")'


def _waive():
    w = []

    def run(a, b):
        w.extend((pc, 'run') for pc in range(a, b, 4))
    run(0x004967A0, 0x004967A4)   # ONE_CLASS
    for at in (0x00495428, 0x0049A054, 0x0049A090, 0x0049A0CC, 0x0049A0FC, 0x0049A138):   # NO_HOOK
        w.append((at, 'failed'))
        run(at + 4, at + 0x18)
    run(0x00495440, 0x00495444)   # NO_HOOK
    run(0x0049A0E4, 0x0049A0E8)   # NO_HOOK
    for at in (0x00105CC4, 0x00105D00):   # NO_HOOK, in the root task's constructor
        w.append((at, 'failed'))
        run(at + 4, at + 0x18)
    run(0x00103C58, 0x00103C64)   # ROOT_TEXT
    return w


WAIVE = _waive() + [
    (0x0049D204, 'held'), (0x0049D3C8, 'run'), (0x0049D3CC, 'run'),   # LOCK_HELD
    (0x0049D900, 'failed'), (0x0049D904, 'held'), (0x0049DA00, 'run'),   # LOCK_HELD
    (0x0049D224, 'failed'), (0x0049D228, 'failed'),   # NEVER_NULL
    (0x0049D298, 'held'),     # ROOT_HEAPS
    (0x0049D2A8, 'held'),     # EVERY_HEAP
    (0x0049D2F8, 'failed'),   # ONE_REQUEST
    (0x0049D314, 'held'), (0x0049D374, 'held'), (0x0049D384, 'held'),   # HOLDERS
    (0x0049D934, 'failed'),   # RECHECK
    (0x0049D968, 'held'), (0x0049D0B4, 'held'),   # CHILD_LOOP
    (0x00496764, 'held'), (0x00496784, 'held'), (0x0049679C, 'failed'),   # ONE_CLASS
    (0x00495458, 'held'), (0x0049A174, 'held'),   # NO_HOOK
    (0x0010E0F0, 'failed'), (0x0010E0F4, 'run'), (0x0010E0F8, 'run'), (0x0010E0FC, 'run'),   # OVERRIDE
    (0x0010E16C, 'failed'), (0x0010E170, 'run'), (0x0010E174, 'run'), (0x0010E178, 'run'),   # OVERRIDE
    (0x0010E128, 'failed'), (0x0010E12C, 'failed'),   # NOT_ZERO
    (0x006020BC, 'held'), (0x006020C0, 'held'), (0x00602100, 'held'), (0x00602104, 'held'),   # CALLBACKS
    (0x00103C34, 'held'),     # ROOM
    (0x00105D40, 'held'), (0x00105D80, 'held'),   # IN_PLACE
    (0x00105D60, 'failed'), (0x00105DA0, 'failed'),   # NAMED
]


@test('startup_main_loop', sources=startup_run.SOURCES + ME)
def main_loop(c):
    cases = [(NORMAL, o, 'notported@10f958') if o is WHOLE else (NORMAL, o) for o in OPS]
    startup_run.run(c, 'startup_main_loop', cases, waive=WAIVE, functions=FUNCTIONS)
