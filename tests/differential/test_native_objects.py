"""The first native classes (docs/native-objects.md, "The prototype"): the demo's command queue (src/game/demo) and the sead
classes it stands on (src/game/sead), each run as the original code in Unicorn on objects in the 3DS layout and as ours on native
objects made from them by hand-written converters, every byte compared after (tests/objects/objects_run.py)."""
import importlib.util
import os
import random
import struct


def _load(name):   # the helper lives in tests/objects (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects', name + '.py')
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


objects_run = _load('objects_run')
from check import test

ME = ['tests/differential/test_native_objects.py']
TYPE34_VT, TYPE35_VT = 0x006E8AFC, 0x006E11B8
FLOATS = [0x00000000, 0x80000000, 0x3F800000, 0x7F800000, 0xFF800000, 0x7FC00000, 0x7F800001, 0xFFFFFFFF, 0x00000001,
          0x447A0000]


def junk(rng, n):
    return bytes(rng.getrandbits(8) for _ in range(n))


def time_bits(rng):
    return rng.choice(FLOATS) if rng.random() < 0.4 else rng.getrandbits(32)


@test('native_objects_ptr_array_insert', sources=objects_run.SOURCES + ME)
def ptr_array_insert(c):
    """0x0048C378 sead::PtrArrayImpl::insert on arrays of every fill, at every index around them, the words past ptrNum
    left as they were."""
    rng = random.Random(1041)
    cases = []
    for k in range(160):
        L = objects_run.Layout()
        mx = rng.randrange(0, 9)
        num = rng.randrange(0, mx + 1) if k % 5 else mx     # one in five full
        idx = rng.choice([-1, -2, 0, num, num + 1, num + 2, rng.randrange(0, num + 1)])
        ptrs = L.alloc(junk(rng, 4 * mx + 8))
        arr = L.alloc(struct.pack('<iiI', num, mx, ptrs))
        for i in range(num):
            L.put(ptrs + 4 * i, '<I', 0 if rng.random() < 0.15 else rng.getrandbits(32) | 1)
        word = 0 if rng.random() < 0.2 else rng.getrandbits(32) | 1
        cases.append({'entry': 'insert', 'func': 0x48C378, 'r': [arr, idx & 0xFFFFFFFF, word], 'mem': L.pieces(),
                      'what': 'num %d max %d idx %d' % (num, mx, idx)})
    objects_run.run(c, 'insert', cases, [(0x48C378, 100)])


def demo_layout(rng, L, heap=0, num=None, mx=None):
    """A Demo with drawn bytes everywhere but the members the converter reads; returns (demo, ptrs)."""
    demo = L.alloc(junk(rng, 0x2408))
    mx = rng.randrange(0, 9) if mx is None else mx
    num = rng.randrange(0, mx + 1) if num is None else num
    ptrs = L.alloc(junk(rng, 4 * mx + 8))
    L.put(demo + 0x20, '<I', heap)
    L.put(demo + 0x18B4, '<iiI', num, mx, ptrs)
    return demo, ptrs, num


@test('native_objects_demo_discard', sources=objects_run.SOURCES + ME)
def demo_discard(c):
    """0x004B086C Demo::discardQueuedCommands on queues of commands of both real classes and the tests' own, with every type
    number the code tells apart and some it does not, some null, some queued twice; the virtual run (slot 0) reaches 0x0055EC28
    and 0x0054F504 by the object's class, whatever its type number says."""
    rng = random.Random(1042)
    cases = [{'entry': 'discard', 'func': 0x4B086C, 'g': 0, 'mem': {}, 'what': 'no demo'}]
    for k in range(120):
        L = objects_run.Layout()
        demo, ptrs, num = demo_layout(rng, L, num=0 if k % 10 == 0 else None)
        made = []
        for i in range(num):
            if made and rng.random() < 0.1:
                cmd = rng.choice(made)
            elif rng.random() < 0.12:
                cmd = 0
            else:
                vt = rng.choice([TYPE34_VT, TYPE35_VT, objects_run.TEST_VT])
                typ = rng.choice([0x2D, 0x35, 0x34, 0x2C, 0x36, rng.getrandbits(32)])
                cmd = L.alloc(junk(rng, 0x14))
                L.put(cmd, '<III', vt, time_bits(rng), typ)
                if vt == objects_run.TEST_VT:
                    L.put(cmd + 0x10, '<I', rng.choice([0, demo]))
                made.append(cmd)
            L.put(ptrs + 4 * i, '<I', cmd)
        cases.append({'entry': 'discard', 'func': 0x4B086C, 'g': demo, 'mem': L.pieces(), 'what': '%d queued' % num})
    # 0x004B08AC is popBack's own test for an empty array; the loop has tested the count just before, so it cannot hold.
    objects_run.run(c, 'discard', cases, [(0x4B086C, 144), (0x55EC28, 16), (0x54F504, 20)], waive=[(0x4B08AC, 'held')])


@test('native_objects_demo_queue34', sources=objects_run.SOURCES + ME)
def demo_queue34(c):
    """0x004B4914 Demo::queueCommandType34: a command built through operator new (0x0010BAB4) on the demo's heap when it has
    one, else on the thread's current heap (0x0010DB90, 0x0010983C, the thread found through its TLS slot as 0x0010E294
    finds it), the heap put back after; heaps with room, exactly full and too full, some with blocks taken before; no heap
    at all; a full queue, which drops the command it built. The heaps are sead::ExpHeaps, the original's on its side and
    ours on ours, and their headers and lists are compared byte for byte with the rest."""
    rng = random.Random(1043)
    cases = []
    for k in range(120):
        L = objects_run.Layout()
        heaps = []

        def heap(room):
            take = [rng.randrange(0, 0x30) for _ in range(rng.randrange(0, 3))]
            used = sum(max(4, (t + 3) // 4 * 4) + 0x10 for t in take)
            size = 0xA8 + used + (room if room or take else 4)
            a = L.gap(0x74)                        # the heap object's head: the original's create writes it
            L.alloc(junk(rng, size - 0x74), align=4)
            heaps.append({'address': a, 'size': size, 'take': take})
            return a
        room = lambda: rng.choice([0, 4, 8, 0xC, 0x10, 0x1C, 0x20 + 4 * rng.randrange(0, 8)])
        demo_heap = heap(room()) if rng.random() < 0.6 else 0
        thread_heap = heap(room()) if rng.random() < 0.7 else 0
        mx = rng.randrange(0, 6)
        num = mx if k % 6 == 0 else rng.randrange(0, mx + 1)
        demo, ptrs, num = demo_layout(rng, L, heap=demo_heap, num=num, mx=mx)
        for i in range(num):
            L.put(ptrs + 4 * i, '<I', 0)       # the queue's commands are not read
        th = L.alloc(junk(rng, 0x70))
        L.put(th + 0x68, '<I', thread_heap)
        slot = rng.randrange(0, 8)
        mgr = L.alloc(junk(rng, 0x28))
        L.put(mgr + 0x24, '<I', slot)
        tls = L.alloc(junk(rng, 0x20), align=4)
        L.put(tls + 4 * slot, '<I', th)
        src = L.alloc(struct.pack('<I', time_bits(rng)), align=4)
        cases.append({'entry': 'queue34', 'func': 0x4B4914, 'r': [demo, src - 0x19C34], 'mem': L.pieces(),
                      'thread': {'mgr': mgr, 'tls': tls, 'thread': th}, 'heaps': heaps,
                      'what': 'demo heap %s, thread heap %s, queue %d of %d' % (bool(demo_heap), bool(thread_heap), num, mx)})
    objects_run.run(c, 'queue34', cases, [(0x4B4914, 160), (0x10BAB4, 60), (0x10DB90, 32), (0x10983C, 44),
                                          (0x10E294, 16)])
