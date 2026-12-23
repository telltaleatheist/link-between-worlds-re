"""Made-up BYAML files (version 1, little-endian) for the tests, in the layout tools/byaml.py reads: the header, the
key-name table, the string table, then the nodes. Values: dict (a hash), list (an array), str, bool, int (s32), float
(f32), None (null), or Raw(type, word) for a value of any type with the word stored as it is (a type the reader does
not expect, a string index past the table).

    data = build({'Common': [{'cmn': 0, 'amb': [0.5, 2.0, -1.0]}]})
"""
import struct

STRING, ARRAY, HASH, TABLE = 0xA0, 0xC0, 0xC1, 0xC2
BOOL, S32, F32, NULL = 0xD0, 0xD1, 0xD2, 0xFF


class Raw:
    def __init__(self, type_, word):
        self.type, self.word = type_, word & 0xFFFFFFFF


def _collect(v, keys, strings):
    if isinstance(v, dict):
        for k, x in v.items():
            keys.add(k)
            _collect(x, keys, strings)
    elif isinstance(v, list):
        for x in v:
            _collect(x, keys, strings)
    elif isinstance(v, str):
        strings.add(v)


def _table(names):
    """A name table: sorted by their bytes, as the game's lookup searches them"""
    blobs = [n.encode() + b'\0' for n in names]
    head = 4 + 4 * (len(blobs) + 1)
    offs, at = [], head
    for b in blobs:
        offs.append(at)
        at += len(b)
    offs.append(at)
    out = struct.pack('<I', TABLE | (len(blobs) << 8)) + b''.join(struct.pack('<I', o) for o in offs) + b''.join(blobs)
    return out + bytes(-len(out) % 4)


def _has_hash(v):
    return isinstance(v, dict) or isinstance(v, list) and any(_has_hash(x) for x in v)


def build(root):
    """The file's bytes. One with a hash but no key gets a key nothing uses: with no key table the game's reader searches
    the header as one (0x00560FDC), 0x142 keys, most of them past the end of the file."""
    keys, strings = set(), set()
    _collect(root, keys, strings)
    if not keys and _has_hash(root):
        keys.add('None')
    names = sorted(keys, key=str.encode)
    texts = sorted(strings, key=str.encode)
    key_at = 16
    key_table = _table(names) if names else b''
    str_at = key_at + len(key_table)
    str_table = _table(texts) if texts else b''
    out = bytearray(str_at + len(str_table))
    out[16:str_at] = key_table
    out[str_at:] = str_table

    def node(v):
        """the node for a container, appended to the file: its offset"""
        at = len(out)
        if isinstance(v, dict):
            items = sorted(v.items(), key=lambda kv: names.index(kv[0]))
            out.extend(bytes(4 + 8 * len(items)))
            struct.pack_into('<I', out, at, HASH | (len(items) << 8))
            for i, (k, x) in enumerate(items):
                t, w = value(x)
                struct.pack_into('<II', out, at + 4 + 8 * i, names.index(k) | (t << 24), w)
        else:
            n = len(v)
            pad = (n + 3) & ~3
            out.extend(bytes(4 + pad + 4 * n))
            struct.pack_into('<I', out, at, ARRAY | (n << 8))
            for i, x in enumerate(v):
                t, w = value(x)
                out[at + 4 + i] = t
                struct.pack_into('<I', out, at + 4 + pad + 4 * i, w)
        return at

    def value(x):
        if isinstance(x, Raw):
            return x.type, x.word
        if isinstance(x, bool):
            return BOOL, int(x)
        if isinstance(x, int):
            return S32, x & 0xFFFFFFFF
        if isinstance(x, float):
            return F32, struct.unpack('<I', struct.pack('<f', x))[0]
        if isinstance(x, str):
            return STRING, texts.index(x)
        if x is None:
            return NULL, 0
        if isinstance(x, dict):
            return HASH, node(x)
        if isinstance(x, list):
            return ARRAY, node(x)
        raise TypeError(x)

    root_at = node(root) if root is not None else 0
    struct.pack_into('<2sHIII', out, 0, b'YB', 1, key_at if names else 0, str_at if texts else 0, root_at)
    return bytes(out)
