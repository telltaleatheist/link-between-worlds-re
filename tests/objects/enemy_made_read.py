"""An enemy made, set up and shown (src/game/enemies/enemy.cpp, src/game/actor/placed_actor.cpp) on the original's side of
startup_run.py; tests/objects/enemy_made_ops.cpp runs ours. It is made from life_run.py's record ('lvrec') in course_read.py's 'jheap',
after its 'lvnew', with nothing of a kind's own: what a kind gives the constructor is the test's. One op, 'en' and a verb; numbers are hex.

  on               a frame of its own from here on
  real             that constructor not left out
  spec f m i n b h w c d k [name]   what is given: the flags, its model's, the file, the model in it, five shapes, what is done with it, its name
  make [s]         0x004FD464 in 0x8BC bytes from the current heap; with s it is a kind that hurts s (a float) times as much
  filled           the same in a heap whose free bytes are all A5: which bytes of it, its target, its sight and its hit still are
  setup [x]        its slot +0x14 (0x004F500C); with x something of the test's is called for where it poses its model
  set off n v      its n bytes at off; 'pitch v' how the camera is pitched; 'attack v' its target's +0x30
  show n           0x004F5174
  parts w n        of those the list w ('count') alone: 0x004FCD5C, 0x004FCDF4, 0x004FD038 and 0x004FD238
  scale 0|1|2      0x0058A6B0 for its target, its second, or none
  hit i            0x004F88A0 with the reaction i of its profile, or none (ff)
  change i t       0x0014EE44 the same for its target (0), its second (1) or none (2)
  start i l        0x0014EB8C for its target again, with the reaction i or none, in the room l
  room i l         its target's room l, then 0x004A8BFC into the list i
  out              0x004A9120 for its target
  model k h f      0x004FC798 with its model (k 1) or none, h what is done with it, f how much it leans
  shadow k         0x004FC8D8 the same
  count w n        how many models (m), shadows (s), targets (t) or second targets (u) it is said to have; a u has its target first
  how i h          what is done with its i-th model
  ground k f c w l a b d    0x001501C8 with its model, which does not ask for the ground (k 1) or does (2), or none, its +0x397 f, and what is told of
                   the ground when something is met: the bits c, over water, over lava, its three colors
  size             the sphere round its model (0x004CFF28), its model being as big as 'big x y z' says
  color n          0x004FA000; 'colors a b' the two it chooses from
  slot o a b       its virtual o (50 to 74) with two numbers and a blow of the test's
  room n | left n  a block taken from the heap so that n bytes are left for one block
  gone x           a pointer null: 'world', 'pitch', 'map', 'mgr', 'target', or its target's 'shape'
  drop             its destructor by its table
  does w v ...     one of those that only set its fields (SETS), with these
  reacts w v ...   the same of its reactions' (REACTS), or what one of them answers
  none e x         of its reactions' state None, the start, the frame or the end, with this in the enemy's flags
  blow             its reactions' blow made as new, over other bytes
  list w n b       the list w ('count') has n entries, its own thing where b has a bit and none elsewhere; b its second target
  shapes b h w b h 0x004F9A2C again, with these five shapes
  rows s.t.k ...   its profile's shadows: the shape, whether it is there, the kind; 'goes i l' the list its reaction i puts a target in
  row i            0x0054DD3C and 0x0054DD54 for the shadow i
  states n         its model's materials: none (0), or n that are not there
  number i [x]     0x005330BC for the name of the model i, where that is in the file; with x the file has no models
  effects n        0x0014E428 for a model that is (1) or isn't (0) the one its effects go by
  other            its target put in a second list, then 0x004A9120
  there r          it in the actors' table ('lvtable'), in the room r
  blast s w        a blast so strong (0x004CD1D8): of nobody (n), its own (m) or another's (o)
  x v ...    what the reactions share, with fakes for what it asks of others (reaction_read.py)

But for those that only set something, each compares: its answer; what was called; its model's flags, whether it is shown, its lean, colors and its materials' flags; and
every byte of it and of its parts, with the heap."""
import struct

import arm_original
import life_run
import reaction_read
import stage_read

OPS = ('en',)
AT = arm_original.HEAP + 0x3FB000   # apart from the other modules' areas
SPEC, CODE, TABLE, POSE, LISTENER, LINK, SOUNDS, BLOW, OUT = (AT + a for a in (0, 0x100, 0x200, 0x300, 0x320, 0x340, 0x3A0, 0x400, 0x480))
SCALE, POSED, TOLD, STARTS, ENDS = (CODE + 4 * i for i in range(5))
VTABLE, SIZE = 0x006EDB00, 0x8BC
MAKE, SHOW, SCALE_ATTACK, HIT_AS, CHANGE, START, ADD, OUT_OF, ADD_MODEL, ADD_SHADOW, GROUND, SPHERE, COLOR = (
    0x004FD464, 0x004F5174, 0x0058A6B0, 0x004F88A0, 0x0014EE44, 0x0014EB8C, 0x004A8BFC, 0x004A9120, 0x004FC798, 0x004FC8D8, 0x001501C8,
    0x004CFF28, 0x004FA000)
# What the class calls that is not ported: a state's start, its targets that hurt no one, and what it does as it is told of a blast
NOT_PORTED = (0x002ACF44, 0x004FAD90, 0x004FAF00)
SHAPES, SHADOW_ROW, HAS_SHADOW, MODEL_NUMBER, MAKE_MODEL, INSERT = 0x004F9A2C, 0x0054DD3C, 0x0054DD54, 0x005330BC, 0x0014E428, 0x0010F1DC
SHOW_PARTS = 0x004FCD5C, 0x004FCDF4, 0x004FD038, 0x004FD238
# What only sets its fields, and how many of what each is given are floats
SETS = {'near': (0x004F86FC, 1), 'faces': (0x004FA890, 0), 'wall': (0x004FAB0C, 1), 'flash': (0x004FAB30, 0), 'color': (0x004FAFA0, 0), 'times': (0x004FAFAC, 0),
        '798': (0x004FAFDC, 1), 'cc0': (0x004FB024, 0), 'cc1': (0x004FC178, 0), '657': (0x004FB064, 0), 'blend': (0x004FC5EC, 0), 'life': (0x004FC78C, 0)}
# The same of its reactions (+0x510)
REACTS = {'1e2': 0x002AED70, '18c': 0x002AF604, '2a4': 0x002AFECC, '1f4': 0x002B1448, '158': 0x002B1FBC, '159': 0x002B1FFC, 'share': 0x002B04E8, 'two': 0x002B2010}
NONE_STATE = 0x002ABD44, 0x002AB3DC, 0x002AB92C   # its start, its frame, its end
CLEAR_BLOW, STATES = 0x004F5494, 33
PLAY, PLAY_SOUNDS = 0x0010F958, 0x0010F9AC
WORLD, PITCH, MAP, MGR = 0x00709DF8, 0x0070ADB0, 0x0070C8E0, 0x00709D28
MOST_FREE, TAKE = 0x0058035C, 0x0010CEE0
COLORS = 0x0070A5A4
# The initializers before main that set the class's colors, the names of an actor's effects, and how far behind a collision file's face counts
STATICS = 0x0059FF94, 0x005C2900, 0x005DE4A8
MEDIUM = stage_read.PROFILES + 4 * 0x22C   # the profile whose shadows and reactions the test changes
BUDGET = 2_000_000_000
BX_LR = 0xE12FFF1E


class EnemyMadeOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on = orig, False
        self.enemy, self.left, self.log, self.tell, self.times = 0, [], [], None, 0
        self.told = False   # life_run.py knows of enemies
        for at in (SCALE, POSED, TOLD, STARTS, ENDS, PLAY, PLAY_SOUNDS):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))
        for at in NOT_PORTED:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stop, None, at, at))
        orig.life.more.append(self._pieces)
        self.reactions = reaction_read.ReactionOps(self)

    def _stop(self, uc, pc, size, user):
        if self.on:
            self.orig._not_ported(uc, pc, size, user)

    def _answer(self, uc, pc, size, user):
        o = self.orig
        if not self.on or pc in (PLAY, PLAY_SOUNDS) and o.reg(0) not in (LINK, SOUNDS):
            return
        if pc == SCALE:
            self.log.append('s%x' % o.reg(1))
            uc.reg_write(o.A.UC_ARM_REG_S0, self.times)
        elif pc in (STARTS, ENDS):
            told = self.reactions._blow_text(o.reg(2)) if self.reactions.on else ''
            self.log.append('%s%x,%x%s' % ('b' if pc == STARTS else 'f', o.reg(1), o.reg(2) == o.u32(self.enemy + 0x510) + 0xEC, told))
        elif pc == POSED:
            self.log.append('p')
        elif pc == TOLD:
            self.log.append('t%x,%s' % (o.u32(o.reg(1) + 0x28), ','.join('%x' % v for v in struct.unpack('<7I', o.o.read(o.reg(1) + 4, 28)))))
            bits, water, lava, *colors = self.tell
            o.put(self.enemy + 0x398, bits)
            o.o.write(self.enemy + 0x38D, bytes([water, lava]))
            o.o.write(self.enemy + 0x392, bytes(colors))
            o.ret(1)
        elif pc in (PLAY, PLAY_SOUNDS):
            self.log.append('%s:%s,%x,%x' % ('e' if pc == PLAY else 'n', o.cstr(o.reg(1)), o.reg(2), o.reg(3)))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def parts(self, at, data, pieces):
        """An enemy's parts, for life_run.py: `data`, its own bytes, is made what ours can say."""
        o = self.orig
        u, read = o.u32, o.o.read
        w = lambda off, v: struct.pack_into('<I', data, off, v)
        if u(at) == TABLE:
            w(0, VTABLE)
        w(0x34C, u(at + 0x34C) != 0)
        for off in (0x4AC, 0x4B0):
            w(off, o.life._profile(u(at + off)))
        for off in range(0x800, 0x824, 4):
            w(off, u(at + off) != 0)
        for off in (0x420, 0x428):
            self._target(u(at + off), pieces)
        for off in (0x424, 0x42C, 0x430, 0x434):
            o.life._shape(u(at + off), pieces)
        for off, size in ((0x438, 0xC), (0x43C, 0x48)):
            if u(at + off):
                pieces.append((u(at + off), bytes(read(u(at + off), size))))
        if u(at + 0x510):   # its reactions, with the states' functions and names
            r = u(at + 0x510)
            own = bytearray(read(r, 0x2C4))
            for i in range(3):   # its effects: whether there is one
                struct.pack_into('<I', own, 0x2A8 + 8 * i, u(r + 0x2A8 + 8 * i) != 0)
            pieces.append((r, bytes(own)))
            pieces += [(p, bytes(read(p, size))) for p, size in ((u(r + 0x18), 0x10 * STATES), (u(r + 0x20), 8 * STATES), (u(r + 0xC) - 8, 8 + 0x24 * STATES))]
        if u(at + 0x41C):
            o.link_made._shadow(u(at + 0x41C), pieces)

    def _target(self, at, pieces):
        if at:
            pieces.append((at, bytes(self.orig.o.read(at, 0x64))))

    def _pieces(self, pieces):
        """What a destroyed one leaves in the lists of what may be touched."""
        for target, shape in self.left:
            self._target(target, pieces)
            self.orig.life._shape(shape, pieces)

    def _model(self):
        o = self.orig
        u = o.u32
        m = u(self.enemy + 0x40C) if self.enemy else 0
        if not m:
            return '-'
        colors, states = u(m + 0x150), u(m + 0x20)
        return '%x,%x,%x,%s,%s' % (u(m + 0x164), o.u8(m + 0x30), u(m + 0x134), '%x.%x' % (o.u8(colors + 1), o.u8(colors + 0x15)) if colors else '-',
                                '.'.join('%x' % (u(u(states) + 0x154 * i) & 0xFFFF) for i in range(u(states + 4) if u(states) else 0)))

    def _after(self, answer):
        log, self.log = self.log, []
        return self.orig.life._state('%s;%s;%s' % (answer, ' '.join(log), self._model()))

    # --- the operation ---
    def _make(self):
        o = self.orig
        at = o.course._in_heap(lambda: self._made())
        return at

    def _made(self):
        o = self.orig
        at = o.call(life_run.NEW, [SIZE], budget=BUDGET)
        return o.call(MAKE, [at, life_run.RECORD, SPEC], budget=BUDGET) if at else 0

    def _unset(self, at, size):
        b = bytes(self.orig.o.read(at, size)) + b'\0'
        out, first = [], None
        for i, v in enumerate(b):
            if v == 0xA5 and first is None:
                first = i
            elif v != 0xA5 and first is not None:
                out.append('%x-%x' % (first, i - 1))
                first = None
        return ' '.join(out)

    def _tell(self):
        """life_run.py told how an enemy is compared, by the first operation: done as the module starts, it would count for every start-up test."""
        self.told = True
        life_run.OWN_PARTS[VTABLE] = life_run.OWN_PARTS[TABLE] = self.parts
        life_run.SIZES[VTABLE] = life_run.SIZES[TABLE] = SIZE
        self.orig.life.more.append(self._pieces)

    def op(self, kind, rest):
        o = self.orig
        if not self.told:
            self._tell()
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        call = lambda at, *args, floats=(): o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))
        nothing, answer, me = ('-', [], False), '-', self.enemy
        target = lambda i: u(me + (0x420, 0x428)[i]) if i < 2 else 0
        reaction = lambda i: u(me + 0x2D0) + 0xE8 + 0x38 * i if i < 4 else 0
        if verb == 'on':
            self.on, self.enemy, self.left, self.log = True, 0, [], []
            self.reactions.on = False
            for at in STATICS:
                o.call(at, [], budget=BUDGET)
            write(CODE, struct.pack('<5I', *[BX_LR] * 5))
            o.uc.ctl_flush_tb()
            write(TABLE, bytes(o.o.read(VTABLE, 0x84)))
            put(TABLE + 0x50, SCALE)
            put(TABLE + 0x60, STARTS)
            put(TABLE + 0x64, ENDS)
            write(POSE, struct.pack('<2I', POSE + 4, POSED))
            write(LISTENER, struct.pack('<2I', LISTENER + 4, TOLD))
            write(LINK, bytes(0xC0))
            o.links.others = LINK, SOUNDS
            write(BLOW, struct.pack('<17f', *range(1, 18)))
            o.world._clear_free(o.course.heap)   # what reading the profiles left in it
            return nothing
        if verb == 'spec':
            text = w[10].encode() if len(w) > 10 else b''
            write(SPEC, struct.pack('<4I5B3x', *(x(i) for i in range(9))) +
                  struct.pack('<3I', 0x006F5BF8, SPEC + 0x24, 0x20) + text.ljust(0x20, b'\0') + struct.pack('<I', x(9)))
            return nothing
        if verb == 'filled':
            node = u(o.course.heap + 0x7C)
            while node != o.course.heap + 0x78:
                write(node + 0x10, b'\xA5' * u(node + 8))
                node = u(node + 4)
            at = self._make()
            return '%s|%s|%s|%s|%s' % (self._unset(at, SIZE), self._unset(u(at + 0x420), 0x64), self._unset(u(at + 0x438), 0xC),
                                    self._unset(u(at + 0x43C), 0x48), self._unset(u(at + 0x510), 0x2C4)), [], False
        if verb == 'left':
            most = lambda: o.call(MOST_FREE, [o.course.heap, 4])
            if most() > x(0):
                o.call(TAKE, [most() - x(0), o.course.heap, 4])
            return '%x' % most(), [], False
        if verb == 'gone':
            if w[0] == 'shape':
                put(target(0) + 0x10, 0)
                return nothing
            put({'world': WORLD, 'pitch': PITCH, 'map': MAP, 'mgr': MGR, 'target': me + 0x420}[w[0]], 0)
            return nothing
        if verb == 'set':
            write(me + x(0), struct.pack('<I', x(2))[:x(1)])
            return nothing
        if verb == 'pitch':
            put(u(PITCH) + 0x20, x(0))
            return nothing
        if verb == 'attack':
            write(target(0) + 0x30, struct.pack('<H', x(0)))
            return nothing
        if verb == 'big':
            write(u(me + 0x40C) + 0x74, struct.pack('<3I', x(0), x(1), x(2)))
            return nothing
        if verb == 'how':
            write(me + 0x5A8 + 0xC * x(0) + 4, bytes([x(1)]))
            return nothing
        if verb == 'count':
            if w[0] == 'u':
                put(me + 0x5A8 + 0x8C, target(0) if x(1) else 0)
            write(me + 0x5A8 + 0xA8 + 'mstu'.index(w[0]), bytes([x(1)]))
            return nothing

        if verb == 'rows':   # its profile's shadows: whether each is there, its kind and its shape
            for i, v in enumerate(w):
                write(u(MEDIUM) + 0x78 + 0x1C * i, struct.pack('<H2B', *(int(k, 16) for k in v.split('.'))))
            return nothing
        if verb == 'goes':   # the list a reaction puts its target in
            write(u(MEDIUM) + 0xE8 + 0x38 * x(0) + 4, struct.pack('<H', x(1)))
            return nothing
        if verb == 'colors':   # the class's two colors of a model
            write(COLORS, bytes.fromhex(w[0] + w[1]))
            return nothing
        if verb == 'states':   # its model with no materials, or one that is not there
            put(u(u(me + 0x40C) + 0x20) + 4, x(0))
            if x(0):
                put(u(u(me + 0x40C) + 0x20), 0)
            return nothing
        if verb == 'there':   # it in the actors' table, with a number
            put(u(o.life.world + 0x3DBC0) + 4, me)
            put(me + 0x2CC, 0x00400001)
            put(target(0) + 0x14, 0x00400001)
            write(me + 0x54, struct.pack('<H', x(0)))
            return nothing
        if verb == 'blast':   # so strong, of nobody (n), its own (m) or another's (o)
            other = AT + 0x800
            put(other + 0x3D0, 0x447A0000)
            table = u(0x00706E20) + 0x3DBC0
            put(table + 8, u(table) + 8)   # up to where 'there' puts it, and first one that is no enemy
            write(other + 0x700, struct.pack('<3I', other + 0x704, 0xE3A00000, BX_LR))   # its table: of no class
            put(other, other + 0x700)
            put(other + 0x2D0, u(stage_read.PROFILES + 4))
            put(u(table), other)
            o.call(0x004CD1D8, [0, {'n': 0, 'm': me, 'o': other}[w[1]], x(0)], budget=BUDGET)
            put(u(table), 0)
            return nothing
        if verb == 'list':   # a list with so many entries, one of them its own and the others none
            at, own = {'m': (0x5A8, 0x40C), 's': (0x5A8 + 0x54, 0x41C), 't': (0x5A8 + 0x70, 0x420), 'b': (0x5A8 + 0x70, 0x428), 'u': (0x5A8 + 0x8C, 0x420)}[w[0]]
            for i in range(7):
                put(me + at + i * (0xC if w[0] == 'm' else 4), u(me + own) if x(2) >> i & 1 else 0)
            write(me + 0x5A8 + 0xA8 + {'m': 0, 's': 1, 't': 2, 'b': 2, 'u': 3}[w[0]], bytes([x(1)]))
            return nothing

        if verb == 'x':
            answer = self.reactions.op(w)
        elif verb == 'make':
            self.enemy = me = self._make()
            if me:
                o.life.made.append(me)
                if w:
                    self.times = x(0)
                    put(me, TABLE)
            answer = '%x' % me
        elif verb == 'setup':
            put(me + 0x804, POSE if w else 0)
            call(u(u(me) + 0x14), me)
        elif verb == 'show':
            call(SHOW, me, x(0))
        elif verb == 'parts':
            call(SHOW_PARTS['mstu'.index(w[0])], me + 0x5A8, x(1))
        elif verb == 'does':
            at, floats = SETS[w[0]]
            v = [x(i) for i in range(1, len(w))]
            if w[0] == 'color':
                put(OUT, v[0])
                v = [OUT]
            call(at, me, *v[floats:], floats=v[:floats])
        elif verb == 'reacts':
            v = [x(i) for i in range(1, len(w))]
            got = o.call(REACTS[w[0]], [u(me + 0x510)] + v, budget=BUDGET)   # they make nothing; s0 is lost where the heap is put back
            answer = '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0) if w[0] == 'share' else '%x' % got if w[0] == 'two' else '-'
        elif verb == 'none':
            r = u(me + 0x510)
            put(me + 0x5A0, x(1))
            write(me + 0x89C, b'\7')
            write(r + 0xEC + 0x25, b'\7')
            call(NONE_STATE['sre'.index(w[0])], r, 5)
        elif verb == 'blow':
            r = u(me + 0x510) + 0xA8
            write(r, b'\7' * 0x2B + b'\0' + b'\7' * 0x18)
            call(CLEAR_BLOW, r)
        elif verb == 'scale':
            call(SCALE_ATTACK, me, target(x(0)))
        elif verb == 'hit':
            call(HIT_AS, me, reaction(x(0)))
        elif verb == 'change':
            call(CHANGE, me, target(x(1)), reaction(x(0)))
        elif verb == 'start':
            answer = '%x' % (self._start(target(0), u(me + 0x424), reaction(x(0)), me + 0x2CC, x(1), me + 0x514) & 0xFF)
        elif verb == 'room':
            write(target(0) + 0x18, struct.pack('<H', x(1)))
            call(ADD, u(MGR), target(0), x(0))
        elif verb == 'out':
            call(OUT_OF, u(MGR), target(0))
        elif verb == 'shapes':
            write(OUT, bytes(x(i) for i in range(5)))
            call(SHAPES, me, OUT)
        elif verb == 'row':
            p = u(me + 0x2D0) + 0x18
            at = call(SHADOW_ROW, p, x(0))
            answer = '%s,%x' % ('%x' % (at - p) if at else '-', call(HAS_SHADOW, p, x(0)) & 0xFF)
        elif verb == 'number':   # the place of a model by its own name where that is, or, with none, in a file with no models
            res = u(u(me + 0x2D0) + 0x1C8)
            count = u(res + 0xC8)
            put(OUT, 0x006F5988)
            put(OUT + 4, u(u(u(u(res + 0xD0) + 4 * x(0)) + 8) + 0x84))
            put(res + 0xC8, 0 if len(w) > 1 else count)
            answer = '%x' % call(MODEL_NUMBER, res, OUT)
            put(res + 0xC8, count)
        elif verb == 'effects':
            answer = '%x' % call(MAKE_MODEL, me, 1, 0, 0, x(0), 0, 0)
        elif verb == 'other':   # its target in a second list too, and out of both
            node = target(0) + 0x50
            write(OUT, struct.pack('<4I', OUT, OUT, 0, 0))
            call(INSERT, OUT, node)
            put(OUT + 8, 1)
            put(node + 0xC, OUT)
            call(OUT_OF, u(MGR), target(0))
            answer = '%x,%d' % (u(OUT + 8), u(OUT) == OUT)
        elif verb == 'model':
            write(OUT, bytes([x(1)]))
            answer = '%x' % (call(ADD_MODEL, me + 0x5A8, u(me + 0x40C) if x(0) else 0, OUT, floats=(x(2),)) & 0xFF)
        elif verb == 'shadow':
            answer = '%x' % (call(ADD_SHADOW, me + 0x5A8, u(me + 0x41C) if x(0) else 0) & 0xFF)
        elif verb == 'ground':
            model = u(me + 0x40C) if x(0) else 0
            if x(0):
                put(model + 0x164, u(model + 0x164) & ~0x4000000 | (x(0) == 2) << 26)
            write(me + 0x397, bytes([x(1)]))
            self.tell = [x(i) for i in range(2, 8)]
            kept = u(me + 0x3EC), u(me + 0x34C)
            put(me + 0x3EC, LISTENER)
            put(me + 0x344, LINK)
            put(me + 0x348, SOUNDS)
            put(LINK + 0x24, 0xFFFFFFFF)
            put(SOUNDS + 0x1C, 0xFFFFFFFF)
            call(GROUND, me, model)
            put(me + 0x3EC, kept[0])
            put(me + 0x344, 0)
            put(me + 0x348, 0)
            answer = '%x,%x' % (u(LINK + 0x24), u(SOUNDS + 0x1C))
        elif verb == 'size':
            call(SPHERE, u(me + 0x40C), OUT, OUT + 0xC)
            answer = ','.join('%x' % v for v in struct.unpack('<4I', o.o.read(OUT, 16)))
        elif verb == 'color':
            answer = bytes(o.o.read(call(COLOR, x(0)), 4)).hex()
        elif verb == 'slot':
            answer = self._slot(x(0), x(1), x(2))
        elif verb == 'drop' and not me:   # no room for it
            pass
        elif verb == 'drop':
            self.left += [(u(me + a), u(me + a + 4)) for a in (0x420, 0x428) if u(me + a)]
            call(u(u(me) + 0xC), me)
            o.life.made.remove(me)
            self.enemy = 0
        else:
            raise ValueError(verb)
        return self._after(answer)

    def _start(self, target, shape, reaction, number, room, listener):
        """0x0014EB8C, which is given where its actor's number is."""
        o = self.orig
        room = room - 0x10000 if room & 0x8000 else room
        return o.course._in_heap(lambda: o.call(START, [target, shape, reaction, number, room, listener, -1 & 0xFFFFFFFF], budget=BUDGET))

    def _slot(self, off, a, b):
        o = self.orig
        call = lambda at, *args: o.call(at, list(args), budget=BUDGET)
        at = o.u32(o.u32(self.enemy) + off)
        s0 = lambda: '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0)
        if off == 0x68:
            o.put(OUT, b)
            call(at, self.enemy, a, BLOW, OUT)
            return '%s,%x' % (s0(), o.u32(OUT))
        got = call(at, self.enemy, a, BLOW)
        if off == 0x58:   # a vector is given back in three registers
            return ','.join('%x' % o.uc.reg_read(r) for r in (o.A.UC_ARM_REG_S0, o.A.UC_ARM_REG_S1, o.A.UC_ARM_REG_S2))
        return '%x' % got if off == 0x5C else s0() if off in (0x50, 0x54) else '-'
