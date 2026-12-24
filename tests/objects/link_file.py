"""Made-up files of links (docs/effects.md, "The links"), laid out as the game's own are: the effects' ("eflk", version 9) and the
sounds' ("SLNK", version 0x32). No game data.

  effects(users, magic, version) -> bytes    users [(name, user(...))]
  user(calls, groups, values, slots, words, version, head) -> bytes
      calls   [dict]: 'material', 'option', 'light', 'set', 'place', 'pause' names; 'b30', 'b32', 'b37', 'b3a' bytes;
              'scale' a float's bits, 'turn' and 'move' three each
      groups  [(name, first, last)]: which calls go by it; values [(group, name)], or [(group, name, m04, from, to, once)]; slots [(name, first, last)]: which values
      words   how many words each call has after them all; head {place: word} put over the header's
  sounds(users, magic, version) -> bytes     users [name, for one with nothing, or (name, sound_user(...))]
  sound_user(groups, slots, calls, slot_calls, own, head)
      groups, slots   [(name, first, last)]: which calls, or slots' calls; calls [dict]: 'material', 'option', 'sound', 'place'
              names, 'id' the sound's number, 'b42'; slot_calls [dict]: 'sound' a name, 'called' a number, 'flags'
      own     its names are after it, not among the file's (a place's always is)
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
        p[0x37] = c.get('b37', 0x99)
        for off, key in ((0x3C, 'scale'), (0x40, 'move'), (0x4C, 'turn')):
            if key in c:
                v = c[key] if key != 'scale' else [c[key]]
                p[off:off + 4 * len(v)] = b''.join(struct.pack('<I', b) for b in v)
        body += bytes(p)
    body += b'\x77' * (4 * words * len(calls))
    for name, first, last in groups:
        body += struct.pack('<4I2h', names(name), 0x55, 0x66, 0x88, first, last)
    for slot, name, *when in values:
        p = bytearray(b'\x44' * 0x3C)
        struct.pack_into('<I', p, 8, names(slot))
        struct.pack_into('<I', p, 0x1C, names(name))
        if when:
            struct.pack_into('<I', p, 4, when[0])
            struct.pack_into('<2i', p, 0x10, *when[1:3])
            p[0x1A] = when[3]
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


def sound_user(groups=(), slots=(), calls=(), slot_calls=(), own=False, head=None):
    """A sounds' user, made with the file's names once they are all known: names -> bytes."""
    def build(shared, name):
        mine = _Names()
        if own:   # their first word is not 0
            mine('its own')
        names = mine if own else shared
        body = b''
        for ranges in (groups, slots):
            for one, first, last in ranges:
                body += struct.pack('<2I2h', names(one), 0x33, first, last)
        for c in calls:
            p = bytearray(b'\x99' * 0x44)
            struct.pack_into('<I', p, 0, 0)
            for off, key in ((8, 'material'), (0x10, 'option'), (0x18, 'sound')):
                struct.pack_into('<I', p, off, names(c.get(key, '')))
            struct.pack_into('<I', p, 0x1C, c.get('id', 0))
            struct.pack_into('<I', p, 0x3C, shared(c.get('place', '')))
            p[0x42] = c.get('b42', 0)
            body += bytes(p)
        for c in slot_calls:
            p = bytearray(b'\x88' * 0x3C)
            struct.pack_into('<2I', p, 8, c.get('called', 0), names(c.get('sound', '')))
            struct.pack_into('<H', p, 0x18, c.get('flags', 0xFFEF))
            body += bytes(p)
        blob = mine.blob + bytes(-len(mine.blob) % 4) if own else bytes(4)
        h = [1, 0x3C + len(body), shared(name), len(groups), len(slots), len(calls), len(slot_calls)] + [0x55] * 8
        for i, v in (head or {}).items():
            h[i] = v & 0xFFFFFFFF
        return struct.pack('<15I', *h) + body + blob
    return build


def sounds(users, magic=b'SLNK', version=0x32):
    users = [u if isinstance(u, tuple) else (u, sound_user()) for u in users]
    names = _Names()
    names('')
    for name, build in users:   # the names first: their size says where the users are
        build(names, name)
    blob = names.blob + bytes(-len(names.blob) % 4)
    table, bodies, at = b'', b'', 0x10 + 4 * len(users) + len(blob)
    for name, build in users:
        table += struct.pack('<I', at + len(bodies))
        bodies += build(names, name)
    return magic + struct.pack('<3I', 0x100, version, len(users)) + table + blob + bodies
