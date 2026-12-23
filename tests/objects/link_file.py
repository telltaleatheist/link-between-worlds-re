"""Made-up files of links (docs/effects.md, "The links"), laid out as the game's own are: the effects' ("eflk", version 9) and the
sounds' ("SLNK", version 0x32), which only what looks a user up reads. No game data.

  effects(users, magic, version) -> bytes    users [(name, user(...))]
  user(calls, groups, values, slots, words, version, head) -> bytes
      calls   [dict]: 'material', 'option', 'light', 'set', 'place', 'pause' names; 'b30', 'b32', 'b3a' bytes
      groups  [(name, first, last)]: which calls go by it; values [(slot, name)]; slots [(name, first, last)]: which values
      words   how many words each call has after them all; head {place: word} put over the header's
  sounds(users, magic, version) -> bytes     users [name]
"""
import struct


class _Names:
    def __init__(self):
        self.at, self.blob = {}, b''

    def __call__(self, name):
        if name not in self.at:
            self.at[name] = len(self.blob)
            self.blob += name.encode() + b'\0'
        return self.at[name]


def user(calls=(), groups=(), values=(), slots=(), words=0, version=9, head=None):
    names = _Names()
    names('')
    body = b''
    for c in calls:
        p = bytearray(b'\x99' * 0x68)
        for off, key in ((8, 'material'), (0x10, 'option'), (0x18, 'light'), (0x20, 'set'), (0x28, 'place'), (0x2C, 'pause')):
            struct.pack_into('<I', p, off, names(c.get(key, '')))
        p[0x30], p[0x32], p[0x3A] = c.get('b30', 0), c.get('b32', 0), c.get('b3a', 0)
        body += bytes(p)
    body += b'\x77' * (4 * words * len(calls))
    for name, first, last in groups:
        body += struct.pack('<4I2h', names(name), 0x55, 0x66, 0x88, first, last)
    for slot, name in values:
        p = bytearray(b'\x44' * 0x3C)
        struct.pack_into('<I', p, 8, names(slot))
        struct.pack_into('<I', p, 0x1C, names(name))
        body += bytes(p)
    for name, first, last in slots:
        body += struct.pack('<2I2h', names(name), 0x33, first, last)
    h = [version, len(calls), len(values), len(groups), len(slots), 0x1C + len(body), words]
    for i, v in (head or {}).items():
        h[i] = v & 0xFFFFFFFF
    out = struct.pack('<7I', *h) + body + names.blob
    return out + bytes(-len(out) % 4)


def effects(users, magic=b'eflk', version=9):
    names = _Names()
    table, bodies, at = b'', b'', 0x10 + 8 * len(users)
    for name, body in users:
        table += struct.pack('<2I', at + len(bodies), names(name))
        bodies += body
    return magic + struct.pack('<3I', version, len(users), at + len(bodies)) + table + bodies + names.blob


def sounds(users, magic=b'SLNK', version=0x32):
    names = _Names()
    table, bodies, at = b'', b'', 0x10 + 4 * len(users)
    offsets = [names(name) for name in users]
    at += len(names.blob) + -len(names.blob) % 4
    for i in range(len(users)):
        table += struct.pack('<I', at + len(bodies))
        bodies += struct.pack('<2I', 0, 0) + struct.pack('<I', offsets[i]) + bytes(0x20)
    blob = names.blob + bytes(-len(names.blob) % 4)
    return magic + struct.pack('<3I', 0x100, version, len(users)) + table + blob + bodies
