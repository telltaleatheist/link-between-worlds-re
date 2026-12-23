"""Collision files (.kcl) for the tests: made up, laid out as the game reads them (docs/collision.md), and the player's own, out of the
archives of the dump."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tools'))
import szs_reader  # noqa: E402

HEADER = 0x3C


def bits(v):
    """A float's bits, or bits as they are."""
    return v if isinstance(v, int) else struct.unpack('<I', struct.pack('<f', v))[0]


def build(corners, normals, faces, radius=1.0, depth=0.5, cells=bytes(8), order='cnfo', places=None, cubes=None):
    """`corners` and `normals`: triples of floats (or their bits); `faces`: (height, corner, normal, side, side, side, kind);
    `order`: which part follows which ('c', 'n', 'f' and 'o', the cells); `places`: the four words at its start, for ones that are
    not so; `cubes`: the nine words at +0x14, the corner the cubes start from, the masks and the shifts."""
    triples = lambda rows: b''.join(struct.pack('<3I', *map(bits, r)) for r in rows)
    parts = {'c': triples(corners), 'n': triples(normals), 'o': cells,
             'f': b''.join(struct.pack('<I6H', bits(f[0]), *f[1:]) for f in faces)}
    at, where, body = HEADER, {}, b''
    for k in order:
        where[k] = at + len(body)
        body += parts[k]
    if places is None:   # the faces are counted from 1
        places = (where['c'], where['n'], where['f'] - 16, where['f'] - 16 + 16 * (len(faces) + 1))
    head = struct.pack('<4II', *places, bits(depth)) + bytes(range(1, 0x25)) + struct.pack('<I', bits(radius))
    if cubes is not None:
        head = head[:0x14] + struct.pack('<9I', *map(bits, cubes)) + head[0x38:]
    return head + body


def cubes_of(start, size, many):
    """The nine words for cubes of 2^size units from the corner `start` on, 2^many[0] of them along x, and so along y and z."""
    return (*start, *(~((1 << size + n) - 1) & 0xFFFFFFFF for n in many), size, many[0], many[0] + many[1])


def cells(root, lists):
    """The part of the cubes: `root` is the largest cubes' list, each either a number of `lists` or a list of eight such."""
    tables, words, leaves = [(root, 0)], [None] * len(root), []
    for table, base in tables:   # it grows as it is gone through
        for i, cube in enumerate(table):
            if isinstance(cube, int):
                leaves.append((base, base + i, cube))
            else:
                words[base + i] = 4 * (len(words) - base)
                tables.append((cube, len(words)))
                words += [None] * 8
    at, body = [], b''
    for faces in lists:   # the first number is passed over
        at.append(4 * len(words) + len(body))
        body += struct.pack('<%dH' % (len(faces) + 2), 0xFFFF, *faces, 0)
    for base, i, cube in leaves:
        words[i] = 0x80000000 | at[cube] - 4 * base
    body += bytes(-len(body) % 4)
    return struct.pack('<%dI' % len(words), *words) + body


def archives():
    """The names of the player's archives."""
    return sorted(n[len('Archive/'):] for n in szs_reader.open_dump(os.environ['ALBW_DUMP']).files if n.startswith('Archive/') and n.endswith('.szs'))


def in_archive(name, dump=None):
    """The collision files in the player's archive `name`, the smallest first."""
    dump = dump or szs_reader.open_dump(os.environ['ALBW_DUMP'])
    data = szs_reader.yaz0_decompress(dump.read('Archive/' + name))
    out = []
    for e in szs_reader.Sarc(data).entries:
        b = bytes(data[e.start:e.end])
        if len(b) < HEADER:
            continue
        c, n, f, o = struct.unpack_from('<4I', b)
        if c == HEADER and c < n <= f + 16 <= o + 16 and o < len(b):
            out.append(b)
    return sorted(out, key=len)
