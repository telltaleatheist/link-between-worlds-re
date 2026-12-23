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


def build(corners, normals, faces, radius=1.0, depth=0.5, cells=bytes(8), order='cnfo', places=None):
    """`corners` and `normals`: triples of floats (or their bits); `faces`: (height, corner, normal, side, side, side, kind);
    `order`: which part follows which ('c', 'n', 'f' and 'o', the cells); `places`: the four words at its start, for ones that are
    not so."""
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
    return head + body


def in_archive(name):
    """The collision files in the player's archive `name`, the smallest first."""
    dump = szs_reader.open_dump(os.environ['ALBW_DUMP'])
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
