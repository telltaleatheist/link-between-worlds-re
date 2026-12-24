"""The Link harness (docs/link.md, "The harness"): a piece of Link's code run as the original in Unicorn and as ours
(tests/link/link_cli.cpp), on the same named state, with every call it makes out of the piece answered by a stub that
prints a tag instead of running.

A case is a list of commands, the same text for both sides:

    block NAME TYPE [COUNT]        an object of a known TYPE (COUNT of them for an array), zeroed
    set NAME[.I] FIELD VALUE       a field of it (element I of an array): a hex word, f:<float>, x,y,..  for a matrix,
                                   @NAME[.I] for a block, or 0
    ret STUB VALUE...              what the stub answers, in turn (hex words or @NAME[.I]); then its default
    dump                           every block's fields

and the commands a story adds (the effect slots' `slot` and `call`: tests/differential/test_link_effect_slots.py).

Both sides answer with lines: `T <stub> <args>` for each stub call, `R <hex>` for a call's answer, and after `dump`
`D <block>[.I] <field> <value>` for every field of every block. A pointer is printed as the block it points into
(`NAME`, `NAME.I` for an element, `NAME+field` for a field of one), `L` for an object on the caller's stack, a
string's text as `'text'`, `@<address>` for the original's own data, 0 for null. The two outputs are compared line
by line.

TYPES gives each type's size in the original and its fields as name: (offset, kind), kind `u` a word, `f` a float,
`p` a pointer, `b` a byte, `h` a halfword, `m` a 3x4 matrix (12 floats), `-` named only (a pointer to it prints as
`NAME+field`, but it is not dumped). The native program has the same types and
fields, in the same order, on our structures.
"""
import struct

from unicorn import UC_HOOK_CODE

import arm_original

# The types every Link story meets. A story adds its own with add_type().
TYPES = {
    # The Player (0x728 bytes, made by 0x0060456C with the constructor 0x001DEA54), the fields read so far.
    'Player': (0x728, {'m2CC': (0x2CC, 'u'), 'm324': (0x324, '-'), 'm344': (0x344, 'u'), 'm3D0': (0x3D0, 'f'),
                       'm3D4': (0x3D4, 'f'), 'm3D8': (0x3D8, 'f'), 'm3DC': (0x3DC, 'f'), 'm3E0': (0x3E0, 'f'),
                       'm3E4': (0x3E4, 'f'), 'm3E8': (0x3E8, 'u'), 'm40C': (0x40C, '-'), 'm434': (0x434, 'u'),
                       'm438': (0x438, 'u'), 'm440': (0x440, 'u'), 'm444': (0x444, 'u'), 'm450': (0x450, 'u'),
                       'm454': (0x454, 'u'), 'm458': (0x458, 'u'), 'm4A4': (0x4A4, 'u'), 'm4B4': (0x4B4, 'u'), 'm598': (0x598, 'b'), 'm59C': (0x59C, 'f'),
                       'm5A0': (0x5A0, 'f'), 'm5A4': (0x5A4, 'f'), 'm5AC': (0x5AC, 'b'), 'm5A8': (0x5A8, 'f'),
                       'm5B4': (0x5B4, 'f'), 'm5B8': (0x5B8, 'f'), 'm5BC': (0x5BC, 'f'), 'm5C0': (0x5C0, 'u'), 'm5B0': (0x5B0, 'u'),
                       'm5F4': (0x5F4, 'p'), 'm5F8': (0x5F8, 'p'), 'm5FC': (0x5FC, 'p'), 'model': (0x600, 'p'),
                       'm604': (0x604, 'p'), 'm608': (0x608, 'p'), 'm614': (0x614, 'p'), 'm618': (0x618, 'p'), 'm61C': (0x61C, 'p'), 'm620': (0x620, 'u'),
                       'm624': (0x624, 'u'), 'm628': (0x628, 'u'), 'm62C': (0x62C, 'u'),
                       'm644': (0x644, 'p'), 'm654': (0x654, 'u'), 'm69B': (0x69B, 'b'), 'm6A5': (0x6A5, 'b'), 'm6A7': (0x6A7, 'b'),
                       'm6B1': (0x6B1, 'b'), 'm6B3': (0x6B3, 'b'), 'm6BC': (0x6BC, 'b'), 'm6BD': (0x6BD, 'b'), 'm6BF': (0x6BF, 'b'),
                       'm6C1': (0x6C1, 'b'), 'm6C6': (0x6C6, 'b'), 'm610': (0x610, 'p'), 'm6E4': (0x6E4, 'p'),
                       'm704': (0x704, 'b')}),
    # The Player's object at +0x40C: every effect slot's owner.
    'PlayerState': (0x40, {'m28': (0x28, 'u'), 'm2C': (0x2C, 'u')}),
    'Player614': (0xA0, {'m42': (0x42, 'h'), 'm9C': (0x9C, 'u')}),
    'Model': (0x100, {}),
    'Mtx34': (0x30, {'m': (0, 'm')}),
    'Word': (4, {'w': (0, 'u')}),
}


def add_type(name, size, fields):
    TYPES[name] = (size, fields)


class Stub:
    """A function the piece calls, answered here instead of run. `args` says what its tag prints, one letter per
    argument register (then the stack): p a pointer, i a word, s a sead::SafeString (its text, the pointer at +4), n a
    C string, l an object on the caller's stack (printed L), - nothing; or a function (world, regs) -> list of strings.
    `fill` (optional, fill(world, regs)) writes what the function would into memory. It answers the case's `ret`
    values in turn, then `default` (None: 0; 'r0': its first argument). A silent stub prints no tag."""

    def __init__(self, name, args, fill=None, default=None, silent=False):
        self.name, self.args, self.fill, self.default, self.silent = name, args, fill, default, silent


class ArmWorld:
    """The original's side of a case. A story subclasses it for its own commands (a method c_<command> each) and
    gives its stubs as {address: Stub}."""

    def __init__(self, stubs):
        self.o = o = arm_original.original()
        o.reset_heap()
        o.write(arm_original.DATA, o.data_as_loaded)   # each case starts from the data as loaded
        self.blocks = {}      # name -> (address, type, count)
        self.out = []
        self.rets = {}
        self.stubs = stubs
        self.hooks = []
        for addr, st in stubs.items():
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._hit, user_data=(addr, st), begin=addr, end=addr))
        o.uc.ctl_flush_tb()   # code translated before the hooks were added would run past them

    def close(self):
        for h in self.hooks:
            self.o.uc.hook_del(h)

    # --- memory ---
    def addr(self, ref):
        """@NAME, @NAME.I or a hex word."""
        if ref.startswith('@'):
            name, _, i = ref[1:].partition('.')
            a, t, _ = self.blocks[name]
            return a + (int(i) * TYPES[t][0] if i else 0)
        return int(ref, 16) & 0xFFFFFFFF

    def name_of(self, a):
        if a == 0:
            return '0'
        lo, hi = arm_original.STACK_TOP - arm_original.STACK_SIZE, arm_original.STACK_TOP
        if lo <= a < hi:
            return 'L'
        for name, (base, t, n) in self.blocks.items():
            size = TYPES[t][0]
            if base <= a < base + size * n:
                i, off = divmod(a - base, size)
                head = name + ('.%d' % i if n > 1 else '')
                if off == 0:
                    return head
                for f, (o, _) in TYPES[t][1].items():
                    if o == off:
                        return head + '+' + f
                return head + '+?'
        return '@%X' % a

    def cstr(self, a):
        b = self.o.read(a, 64)
        return "'" + b.split(b'\0')[0].decode('latin1') + "'"

    # --- the stubs ---
    def _hit(self, uc, address, size, user):
        addr, st = user
        A = arm_original.A
        regs = [uc.reg_read(A.UC_ARM_REG_R0 + i) for i in range(4)]
        sp = uc.reg_read(A.UC_ARM_REG_SP)
        args = []
        for k, kind in enumerate(st.args if isinstance(st.args, str) else ''):
            v = regs[k] if k < 4 else struct.unpack('<I', self.o.read(sp + 4 * (k - 4), 4))[0]
            if kind == 'p':
                args.append(self.name_of(v))
            elif kind == 'i':
                args.append('%X' % v)
            elif kind == 's':
                args.append(self.cstr(struct.unpack('<I', self.o.read(v + 4, 4))[0]))
            elif kind == 'n':
                args.append(self.cstr(v) if v else '0')
            elif kind == 'l':
                args.append('L')
        if not isinstance(st.args, str):
            args = st.args(self, regs)
        if st.fill:
            st.fill(self, regs)
        if not st.silent:
            self.out.append(('T ' + st.name + ' ' + ' '.join(args)).rstrip())
        q = self.rets.get(st.name, [])
        r = self.addr(q.pop(0)) if q else regs[0] if st.default == 'r0' else st.default or 0
        uc.reg_write(A.UC_ARM_REG_R0, r)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    # --- the commands ---
    def run(self, lines):
        for line in lines:
            w = line.split()
            if not w:
                continue
            getattr(self, 'c_' + w[0])(*w[1:])
        return self.out

    def c_block(self, name, t, n='1'):
        size = TYPES[t][0]
        a = self.o.alloc(size * int(n), 8)
        self.o.write(a, bytes(size * int(n)))
        self.blocks[name] = (a, t, int(n))

    def _field(self, ref, field):
        name, _, i = ref.partition('.')
        a, t, _ = self.blocks[name]
        size, fields = TYPES[t]
        off, kind = fields[field]
        return a + (int(i) * size if i else 0) + off, kind

    def c_set(self, ref, field, value):
        at, kind = self._field(ref, field)
        if value.startswith('f:'):
            self.o.write(at, struct.pack('<f', float(value[2:])))
        elif kind == 'b':
            self.o.write(at, bytes([int(value, 16) & 0xFF]))
        elif kind == 'h':
            self.o.write(at, struct.pack('<H', int(value, 16) & 0xFFFF))
        elif kind == 'm':
            self.o.write(at, struct.pack('<12f', *[float(x) for x in value.split(',')]))
        else:
            self.o.write(at, struct.pack('<I', self.addr(value)))

    def c_ret(self, stub, *values):
        self.rets.setdefault(stub, []).extend(values)

    def hidden(self, t, at, field):   # a field this world leaves out of a dump (one another kind of object holds)
        return False

    def c_dump(self):
        for name, (base, t, n) in self.blocks.items():
            size, fields = TYPES[t]
            for i in range(n):
                head = name + ('.%d' % i if n > 1 else '')
                for f, (off, kind) in fields.items():
                    at = base + i * size + off
                    if kind == '-' or self.hidden(t, base + i * size, f):
                        continue
                    if kind == 'b':
                        v = '%X' % self.o.read(at, 1)[0]
                    elif kind == 'h':
                        v = '%X' % struct.unpack('<H', self.o.read(at, 2))[0]
                    elif kind == 'm':
                        v = ','.join('%08X' % x for x in struct.unpack('<12I', self.o.read(at, 48)))
                    elif kind == 'p':
                        v = self.name_of(struct.unpack('<I', self.o.read(at, 4))[0])
                    else:
                        v = '%X' % struct.unpack('<I', self.o.read(at, 4))[0]
                    self.out.append('D %s %s %s' % (head, f, v))


def compare(ours, original):
    """The lines that differ, as (index, ours, original), up to the longer list's end."""
    diff = []
    for i in range(max(len(ours), len(original))):
        a = ours[i] if i < len(ours) else '(none)'
        b = original[i] if i < len(original) else '(none)'
        if a != b:
            diff.append((i, a, b))
    return diff
