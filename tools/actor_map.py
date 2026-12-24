#!/usr/bin/env python3
"""The map of the game's actors (docs/enemies.md): which code belongs to which kind, what kinds share, and the stories.

    python3 tools/actor_map.py --write                 # fill docs/enemies.md's tables again
    python3 tools/actor_map.py --kind EnemyKeese       # one kind: its classes, its states, its functions, what it needs
    python3 tools/actor_map.py --story E4              # a story's functions
    python3 tools/actor_map.py --function 004F70A8     # whose a function is, and why

It reads the player's code.bin (ALBW_CODE_BIN, else code.bin in the repository's root), docs/port-inventory.tsv and, for the
rooms and the kinds' places, the player's dump (ALBW_DUMP). It needs Unicorn. Nothing of either file is kept: what it writes
is addresses, sizes, counts and the kinds' names. How each function is given to a kind is in docs/enemies.md, "How it was
measured".
"""
import argparse
import bisect
import collections
import csv
import os
import re
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

BASE = 0x00100000
MAPPED = 0x00900000                              # code.bin and what the initializers fill after it
RODATA, DATA, BSS = 0x00693000, 0x006FF000, 0x00729000
INITS = (0x006FD2C0, 0x006FE5F8)                 # the static initializers' relative offsets
ENTRY, PROFILE_CTOR, KINDS = 0x00100000, 0x0019B51C, 0x280
NEW = (0x0010BAB4, 0x0010BA78, 0x0010CEE0)       # operator new and new[] in the current heap, new[] in a given one
SET_STATE_NAME = 0x0010BEC4
ACTOR, PLACED, ENEMY, SOLID = 0x006ED844, 0x006C7D70, 0x006EDB00, 0x006E0B24
REACTIONS_CTOR = 0x002B2590
THIS, HEAP, RECORD, STACK, RETURN = 0x20100000, 0x20200000, 0x20800000, 0x20F00000, 0x20000000

# Runs of addresses that are one class's own functions. The linker keeps a class's functions together in the order of
# their names, so the run begins and ends where its neighbors are one other class's.
RUNS = [
    ("placed actor", 0x0014D9D8, 0x00151788),
    ("reactions", 0x002AAD94, 0x002B35AC),
    ("actor", 0x004ECDE8, 0x004ED214),
    ("enemy", 0x004F48F0, 0x004FDDCC),
]
SHARED_BASE = ("reactions", "enemy")

# The groups of the other kinds: the first that fits, by a class they are built on (its table) or by the name.
GROUPS = [
    ("Link", None, r"PlayerObject$"),
    ("People", None, r"Npc"),
    ("Doors", 0x006D1E2C, r"MojDoor"),
    ("Pots, grass, rocks and trees laid out by the block", None, r"Mass"),
    ("Things Link picks up (rupees, hearts, fairies, parts)", 0x006E5CDC, r"MojHeart|ObjKeySmall|ObjPendant"),
    ("Things Link lifts or pushes", 0x006D1EEC, r"ObjCreepee|MojMokuzou|MojPushPull|MojWaterMove|MojTomb"),
    ("Pictures on walls", None, r"ObjPicture|Moj\w*Paint"),
    ("Shots, blasts and Link's tools", None,
     r"Obj(Arrow|HookShot|Fire|Ice|Shock|Tornade|Sand|Sword|Boomerang|Javelin|Volcanic|Wirt|Medium|Salamander|Zora|Octorok|Slarok|Enemy"
     r"|Lynel|Medusa|Wiz|Demon|JewelRockB|FlatLight|BlackSh|Goro|StopGoro|MeganeLava)"),
    ("Switches and candles", None, r"Moj(Switch|Candle|Beamos|EyeStand|JewelRock)|ObjCrystal$"),
    ("Floors and walls that move or break", None,
     r"Map(Float|Surface|Parts)|Moj(Floor|Wall|Lift|Pillar|Seesaw|Cube|Board|Trap|Lava|Raft|LargeRaft|GuruGuru|Needle|Block|Cross|Belt)"),
    ("Fields, houses and dungeons themselves", None, r"Map"),
    ("Places that ask or tell (exits, talks, checks)", None, r"Area"),
    ("Marks no one sees (cameras, events, sounds)", None, r"Tag"),
    ("Minigames", None, r"MiniGame"),
    ("Other things that stand in a room", None, r"Moj"),
    ("Other things", None, r"Obj"),
]

# The way from Link's house to the end of the first dungeon: the stages, in the order the story leads through them.
WAY = [
    ("IndoorLight1", "Link's house"), ("FieldLight27", "before his house"), ("FieldLight21", "before the smithy"),
    ("IndoorLight19", "the smithy"), ("FieldLight18", "round the castle"), ("FieldLight11", "before the Sanctuary"),
    ("IndoorLight11", "the Sanctuary"), ("CaveLight18", "under the Sanctuary"), ("FieldLight16", "Kakariko"),
    ("FieldLight28", "the bridge east of his house"), ("FieldLight20", "before the Eastern Palace"),
    ("DungeonEast1", "Eastern Palace, first floor"), ("DungeonEast2", "second floor"), ("DungeonEast3", "its boss"),
]


Story = collections.namedtuple("Story", "key title functions states rest kinds needs who files waits tests")


def story(key, title, functions="", states=(), rest=(), kinds=(), needs=True, who="Opus", files="", waits="", tests=""):
    return Story(key, title, functions, states, rest, kinds, needs, who, files, waits, tests)


BLOWS = ("cRT_ZeroKnockBack cRT_SmallKnockBack cRT_KnockBack cRT_BigKnockBack cRT_IceKnockBack cRT_AttackBack cRT_Boyoyon "
         "cRT_SpecialDieKnockBack").split()
HELD = ("cRT_IceFreeze cRT_HammerShockFreeze cRT_TornadoFreeze cRT_BoomerangHookshotFreeze cRT_SandRodFaint "
        "cRT_ShadowLinkFaint cRT_DalianFaint cRT_DrinkPurple cRT_IceBreak cRT_HammerBreak cRT_HammerFlatDie").split()
FALLS = "cRT_Fall cRT_FallNoStruggle cRT_SinkingSand".split()
THROWN = "cRT_Launch cRT_LaunchLava cRT_SandPillarLiftUp cRT_Comeback".split()
RUN = {n: (a, b) for n, a, b in RUNS}
EACH = "each function against the original's on made-up enemies"
KIND = "its states one by one, then a whole life in a room"

# In the order they are best done. A story has the functions named, those of the states named, what is left of a run, or
# all that only its kinds lead to; and, unless an earlier one has it, what those call that is not ported.
STORIES = [
    story("B1", "An enemy is made and set up", "004FD464 004F9A2C 004F93D8 004FC798 004F88A0 004F500C 004F5174 004FDDB4 004FD414 "
          "004FC988 004F7DFC 004FA000", files="enemy.h, enemy.cpp", tests="made and set up: every byte of the 0x8BC"),
    story("B2", "Its sounds, asked for by name", "00150A84 0014F0F8 0014E670", who="Sonnet",
          files="actor/placed_sound.cpp", tests="which sound, where and how loud, on a sound system that notes it"),
    story("B3", "It moves, stands on ground and against walls", "004F48F0 004F5588 004F7D3C", waits="B1",
          files="enemy_move.cpp, actor/placed_move.cpp", tests="steps over real collision files"),
    story("B4", "It is drawn, and its frame ends", "004F5BD8 004F68AC 004F95A0", waits="B1",
          files="enemy_draw.cpp", tests="colors, shaking and sizes of the model, frame by frame"),
    story("B5", "What may hit it, and what is noted of a hit", "004F4A68 004F7E8C 004F8254 004F7784", waits="B1, B2",
          files="enemy_hit.cpp", tests="every weapon against every resistance"),
    story("B6", "It sees Link", "004F7A60 004F7BB8 004FA8A0", waits="B1", files="enemy_sight.cpp",
          tests="Link in and out of its sight, with and without a wall"),
    story("B7", "Its frame begins: hit, held or dead", "004F70A8 004F6B28 004F8998 004F8DF4 004F8EA8 004F5390 004F5494 004FBD44",
          waits="B5", files="enemy_frame.cpp", tests="life, timers and flags after each kind of hit"),
    story("B8", "Which reaction a hit gives, and which way", "004FB4FC 004FA174 004FC244 004FBA3C 004F9880 004FBF58",
          waits="B1", files="enemy_react.cpp", tests="every weapon and way of being hit"),
    story("B9", "It dies and leaves something", "004F499C 004F8660 004F9728 004FD0B4 004FD130 004FD348 004FD268", waits="B2",
          who="Sonnet", files="enemy_die.cpp", tests="what it leaves for each table and each random number"),
    story("B10", "The object of the reactions is made", "002B2590 002AC790 004F5520", waits="B1",
          files="reactions.h, reactions.cpp", tests="its bytes and its 33 states' names and functions"),
    story("B11", "Knocked back", "002AFEF0 002B0754 002AFA70", states=BLOWS, waits="B10",
          files="reactions_blow.cpp", tests=EACH),
    story("B12", "Frozen, stunned, flattened and broken", states=HELD, waits="B10", who="Sonnet",
          files="reactions_held.cpp", tests=EACH),
    story("B13", "Falling and sinking", "002AD0E4", states=FALLS, waits="B10", files="reactions_fall.cpp",
          tests="holes, water, lava and sand from real rooms"),
    story("B14", "Thrown up and coming back", "002B0D7C 002B193C", states=THROWN, waits="B10",
          files="reactions_thrown.cpp", tests=EACH),
    story("B15", "What the kinds ask of the base", rest=[RUN["enemy"]], waits="B1", who="Sonnet",
          files="enemy_ask.cpp", tests=EACH),
    story("B16", "What the reactions share", rest=[RUN["reactions"]], waits="B10", who="Sonnet",
          files="reactions_shared.cpp", tests=EACH),
    story("K1", "The snakes under the Sanctuary", kinds=("EnemyRope", "EnemyBubbleRope"), waits="B1, B3, B4, B7",
          files="rope", tests=KIND),
    story("K2", "The slimes under the Sanctuary", kinds=("EnemyGooze", "EnemyGeeze"), waits="as K1", files="gooze", tests=KIND),
    story("K3", "The ghosts under the Sanctuary, with the other four (two stories)", kinds=("EnemyGraveyardPoe", "EnemyGhini", "EnemyForestPoe",
          "EnemyLightGhini", "EnemyHyu"), waits="as K1", files="poe", tests=KIND),
    story("K4", "Buzz Blob", kinds=("EnemyBuzzBlob",), waits="as K1, B8", files="buzz_blob", tests=KIND),
    story("K5", "Crows", kinds=("EnemyCrowly",), waits="as K1", who="Sonnet", files="crow", tests=KIND),
    story("K6", "Soldiers, their shooters and the javelin (six stories)", kinds=("EnemySoldierGreen", "EnemyShooterArrow", "ObjJavelin"),
          waits="as K1, B6", files="soldier, soldier_*, shooter, javelin", tests=KIND),
    story("K7", "Soldiers with bombs", kinds=("EnemySoldierBomb",), waits="as K1, B6", files="soldier_bomb", tests=KIND),
    story("K8", "Octoroks", kinds=("EnemyOctorok",), waits="as K1", who="Sonnet", files="octorok", tests=KIND),
    story("K9", "Zoras and Ku", kinds=("EnemyZora", "EnemyKu"), waits="as K1", files="zora", tests=KIND),
    story("K10", "Armos statues (two stories)", kinds=("EnemyAmos",), waits="as K1", files="armos", tests=KIND),
    story("K11", "Tektites", kinds=("EnemyTektight",), waits="as K1", who="Sonnet", files="tektite", tests=KIND),
    story("K12", "Popos", kinds=("EnemyPopo",), waits="as K1", who="Sonnet", files="popo", tests=KIND),
    story("K13", "Iron balls", kinds=("EnemyIronBall",), waits="B1, B3, B4", who="Sonnet", files="iron_ball", tests=KIND),
    story("K14", "Stalfos and its bone (two stories)", kinds=("EnemyStalfos", "EnemyStalfosBone"), waits="as K1", files="stalfos", tests=KIND),
    story("K15", "The first dungeon's boss (six stories)", kinds=("EnemyMedium",), waits="all of B", files="medium", tests=KIND),
    story("K16", "Keese", kinds=("EnemyKeese",), waits="as K1", who="Sonnet", files="keese", tests=KIND),
]


def tsv(path):
    with open(path, encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t"))


# ---- the machine code ----

def branches_and_literals(word_at, start, end):
    """(branch targets outside start..end, words loaded from literal pools, addresses worked out from pc) of ARM code."""
    calls, words, near, pool = set(), set(), set(), set()
    for a in range(start, end - 3, 4):
        if a in pool:
            continue
        x = word_at(a)
        if x >> 28 == 15:
            continue
        if x & 0x0E000000 == 0x0A000000:                                   # b, bl
            off = x & 0xFFFFFF
            to = a + 8 + 4 * (off - ((off & 0x800000) << 1))
            if not start <= to < end:
                calls.add(to)
        elif x & 0x0F7F0000 == 0x051F0000:                                 # ldr rX, [pc, #n]
            at = a + 8 + (x & 0xFFF if x & 0x800000 else -(x & 0xFFF))
            pool.add(at)
            words.add(word_at(at))
        elif x & 0x0F3F0E00 == 0x0D1F0A00:                                 # vldr s or d, [pc, #n]
            at = a + 8 + ((x & 0xFF) * 4 if x & 0x800000 else -(x & 0xFF) * 4)
            pool.update((at, at + 4) if x & 0x100 else (at,))
        elif x & 0x0FFF0000 in (0x028F0000, 0x024F0000):                   # add or sub rX, pc, #n
            r, v = (x >> 8 & 15) * 2, x & 255
            v = (v >> r | v << (32 - r)) & 0xFFFFFFFF if r else v
            near.add(a + 8 + (v if x & 0x800000 else -v))
    return calls, words, near


class Program:
    """code.bin with its static initializers run, and what each function of the inventory leads to."""

    def __init__(self, code, rows):
        self.size = {int(r["address"], 16): int(r["size"]) for r in rows}
        self.row = {int(r["address"], 16): r for r in rows}
        self.starts = sorted(self.size)
        self.code = code
        self.makers, self.inits, self.failed = {}, set(), []               # kind -> maker
        self.kind_inits = set()
        self.memory = self._run_initializers()
        self.text_end = max(a + n for a, n in self.size.items())
        self._references()

    def u32(self, a):
        return struct.unpack_from("<I", self.memory, a - BASE)[0] if BASE <= a <= BASE + MAPPED - 4 else 0

    def text(self, a):
        end = self.memory.index(b"\0", a - BASE)
        return self.memory[a - BASE:end].decode("ascii", "replace")

    def function(self, a):
        i = bisect.bisect_right(self.starts, a) - 1
        return self.starts[i] if i >= 0 and a < self.starts[i] + self.size[self.starts[i]] else None

    def _run_initializers(self):
        """Each static initializer run by itself; the calls of the profiles' constructor say which kind has which maker."""
        import unicorn as U
        from unicorn import arm_const as A
        uc = emulator(self.code)
        now = [0]

        def profile(uc, address, size, user):
            kind = uc.reg_read(A.UC_ARM_REG_R2) & 0xFFFF
            self.makers[kind] = uc.reg_read(A.UC_ARM_REG_R1)
            self.kind_inits.add(now[0])

        uc.hook_add(U.UC_HOOK_CODE, profile, begin=PROFILE_CTOR, end=PROFILE_CTOR)
        for at in range(INITS[0], INITS[1], 4):
            now[0] = (at + struct.unpack_from("<i", self.code, at - BASE)[0]) & 0xFFFFFFFF
            self.inits.add(now[0])
            uc.reg_write(A.UC_ARM_REG_SP, STACK)
            uc.reg_write(A.UC_ARM_REG_LR, RETURN)
            try:
                uc.emu_start(now[0], RETURN, count=5000000)
            except U.UcError:
                self.failed.append(now[0])
        if sorted(self.makers) != list(range(KINDS)):
            sys.exit("the initializers gave %d kinds, not %d" % (len(self.makers), KINDS))
        return bytes(uc.mem_read(BASE, MAPPED))

    def _references(self):
        calls, words = {}, {}
        for f in self.starts:
            c, w, near = branches_and_literals(self.u32, f, f + self.size[f])
            calls[f] = {t for t in map(self.function, c) if t is not None}
            words[f] = w | {t for t in near if t in self.size}
        # A table lies at an address some function's literal names and reaches to the next such address. What only the
        # initializers name does not end one: they copy single entries out of the middle.
        anchors = sorted({v for f in words if f not in self.inits for v in words[f] if self.text_end <= v < BSS and not v & 3})
        memo = {}

        def leads_to(v, depth=0):
            if v in memo:
                return memo[v]
            memo[v] = found = set()
            if v & 3:
                return found
            if self.text_end <= v < BSS:
                i = bisect.bisect_right(anchors, v)
                for a in range(v, min(anchors[i] if i < len(anchors) else BSS, v + 0x2000), 4):
                    x = self.u32(a)
                    if x in self.size:
                        found.add(x)
                    elif self.text_end <= x < INITS[0] and depth < 3:
                        found |= leads_to(x, depth + 1)
            elif BSS <= v < BASE + MAPPED and self.text_end <= self.u32(v) < INITS[0]:   # an object with a class table
                found |= leads_to(self.u32(v), depth + 1)
            return found

        falls = {a: int(r["falls_into"], 16) for a, r in self.row.items() if r.get("falls_into")}
        self.calls, self.named, self.leads = calls, {}, {}
        for f in self.starts:
            self.named[f] = {v for v in words[f] if v in self.size}
            to = calls[f] | self.named[f]
            for v in words[f] - self.named[f]:
                to |= leads_to(v)
            if f in falls:
                to.add(falls[f])
                self.calls[f] = calls[f] | {falls[f]}
            self.leads[f] = to - self.inits
        self.words = words

    def reach(self, start, stop):
        seen, todo = {start}, [start]
        while todo:
            for t in self.leads[todo.pop()]:
                if t not in seen and t not in stop:
                    seen.add(t)
                    todo.append(t)
        return seen


def emulator(memory):
    """Unicorn with `memory` at 0x100000, a stack and a heap; what else is touched reads as zeros."""
    sys.path.insert(0, os.path.join(ROOT, "tests", "differential"))
    import arm_original
    import unicorn as U
    from unicorn import arm_const as A
    uc = arm_original.Emulator()
    uc.mem_map(BASE, MAPPED)
    uc.mem_write(BASE, memory)
    uc.mem_map(RETURN, 0x01000000)
    uc.reg_write(A.UC_ARM_REG_C1_C0_2, uc.reg_read(A.UC_ARM_REG_C1_C0_2) | (0xF << 20))
    uc.reg_write(A.UC_ARM_REG_FPEXC, 0x40000000)

    def unmapped(uc, access, a, size, value, user):
        try:
            uc.mem_map(a & ~0xFFF, 0x1000)
            return True
        except U.UcError:
            return False

    uc.hook_add(U.UC_HOOK_MEM_UNMAPPED, unmapped)
    return uc


class Made:
    """What a maker made: the object's bytes, the class tables written to its first word in order, its states."""

    def __init__(self):
        self.size, self.tables, self.states, self.error = None, [], [], ""


def run_makers(prog, makers):
    """maker -> Made. Only the constructors run: a call is stepped into when it has the new object for its first argument
    and names a class table; any other gives back its first argument."""
    import unicorn as U
    from unicorn import arm_const as A

    def is_table(v):
        return RODATA <= v < INITS[0] and not v & 3 and sum(prog.u32(v + 4 * i) in prog.size for i in range(3)) >= 2

    constructors = {f for f in prog.starts if any(map(is_table, prog.words[f]))}
    uc = emulator(prog.memory)
    now = {}

    def code(uc, a, size, user):
        if a not in prog.size:
            return
        r0, made = uc.reg_read(A.UC_ARM_REG_R0), now["made"]
        if a in NEW:
            if made.size is None:
                made.size, answer = r0, THIS
            else:
                answer = now["heap"]
                now["heap"] += r0 + 15 & ~7 if r0 < 0x8000 else 0x8000
        elif a == now["maker"] or made.size is None or a == 0x0010A794 or (r0 == THIS and a in constructors):
            return
        else:
            if a == SET_STATE_NAME:
                made.states.append((r0, uc.reg_read(A.UC_ARM_REG_R1),
                                    struct.unpack("<I", uc.mem_read(uc.reg_read(A.UC_ARM_REG_R2) + 4, 4))[0]))
            answer = r0
        uc.reg_write(A.UC_ARM_REG_R0, answer)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR) & ~1)

    def write(uc, access, a, size, value, user):
        if a == THIS and size == 4:
            now["made"].tables.append(value & 0xFFFFFFFF)

    uc.hook_add(U.UC_HOOK_CODE, code)
    uc.hook_add(U.UC_HOOK_MEM_WRITE, write)
    out = {}
    for maker in sorted(makers):
        made = Made()
        now.update(made=made, maker=maker, heap=HEAP)
        uc.mem_write(THIS, bytes(0x100000 + 0x100000))
        uc.mem_write(DATA, prog.memory[DATA - BASE:])
        for reg, v in ((A.UC_ARM_REG_R0, RECORD), (A.UC_ARM_REG_SP, STACK), (A.UC_ARM_REG_LR, RETURN)):
            uc.reg_write(reg, v)
        try:
            uc.emu_start(maker, RETURN, count=300000)
            if uc.reg_read(A.UC_ARM_REG_PC) != RETURN:
                made.error = "did not end"
        except U.UcError as e:
            made.error = str(e)

        def word(a):
            try:
                return struct.unpack("<I", uc.mem_read(a, 4))[0]
            except U.UcError:
                return 0
        states = []
        for mgr, i, text in made.states:      # +0x18, +0x1C, +0x20: the tables of what starts, runs and ends a state
            try:
                name = prog.text(text) if BASE <= text < BASE + MAPPED else "?"
            except ValueError:
                name = "?"
            states.append((mgr - THIS, i, name, [word(word(mgr + o) + 8 * i) for o in (0x18, 0x1C, 0x20)]))
        made.states = states
        out[maker] = made
    return out


# ---- whose a function is ----

def homes(functions, reached, entry, runs=()):
    """function -> (home, how). `reached`: maker -> what it leads to; `entry`: what the program leads to with no maker.
    A home is a run's name, ("kind", maker), ("kinds", makers), "game" or "none"."""
    by = collections.defaultdict(set)
    for m, fs in reached.items():
        for f in fs:
            by[f].add(m)
    out = {}
    for f in functions:
        makers = frozenset(by.get(f, ()))
        run = next((n for n, a, b in runs if a <= f < b), None)
        if run and not (len(makers) == 1 and f not in entry):
            out[f] = (run, "its class's run of addresses")
        elif f in entry:
            out[f] = ("game", "the program leads to it without any actor")
        elif len(makers) == 1:
            out[f] = (("kind", next(iter(makers))), "only this maker leads to it")
        elif makers:
            out[f] = (("kinds", makers), "%d makers lead to it" % len(makers))
        else:
            out[f] = ("none", "nothing found leads to it")
    return out


def families(sets, least, most=5):
    """Makers joined when they share `least` bytes or more that `most` makers at most use. sets: {frozenset(makers): bytes}."""
    parent = {}

    def top(m):
        parent.setdefault(m, m)
        while parent[m] != m:
            m = parent[m]
        return m

    for makers, n in sets.items():
        if n >= least and len(makers) <= most:
            first, *others = sorted(makers)
            for m in others:
                parent[top(m)] = top(first)
    out = collections.defaultdict(set)
    for m in list(parent):
        out[top(m)].add(m)
    return {m: frozenset(s) for s in out.values() for m in s}


class Map:
    def __init__(self, prog):
        self.prog = prog
        names = os.path.join(ROOT, "src", "game", "actor", "actor_names_0x005D0FF8.inc")
        self.name = {int(m[1]): prog.text(int(m[2], 16))
                     for m in re.finditer(r"ACTOR_NAME\((\d+), 0x(\w+)\)", open(names, encoding="utf-8").read())}
        self.kinds = collections.defaultdict(list)                          # maker -> its kinds
        for k, m in sorted(prog.makers.items()):
            self.kinds[m].append(k)
        makers = set(self.kinds)
        self.reached = {m: prog.reach(m, makers - {m}) for m in makers}
        self.entry = prog.reach(ENTRY, makers)
        self.made = run_makers(prog, makers)
        self.home = homes([f for f in prog.starts if f not in prog.inits], self.reached, self.entry, RUNS)
        self.enemies = {m for m in makers if ENEMY in self.made[m].tables}
        shared = collections.Counter()
        for f, (h, _) in self.home.items():
            if h[0] == "kinds" and h[1] & self.enemies:
                shared[h[1]] += prog.size[f]
        self.family = families(shared, 2000)
        self.group = {m: self._group(m) for m in makers}
        self._stories()

    # -- counting --
    def title(self, m):
        return ", ".join(self.name[k] for k in self.kinds[m])

    def ported(self, f):
        return bool(self.prog.row[f]["ported_where"])

    def matched(self, f):
        return self.prog.row[f]["upstream_status"] != "unmatched"

    def total(self, fs):
        """(functions, bytes, bytes upstream has source for, bytes ported)"""
        size = self.prog.size
        return (len(fs), sum(size[f] for f in fs), sum(size[f] for f in fs if self.matched(f)),
                sum(size[f] for f in fs if self.ported(f)))

    def own(self, m):
        return {f for f, (h, _) in self.home.items() if h == ("kind", m)}

    def _group(self, m):
        if m in self.enemies:
            return "Enemies"
        for name, table, pattern in GROUPS:
            if table in self.made[m].tables or any(re.match(pattern, self.name[k]) for k in self.kinds[m]):
                return name
        return "Enemies by name, on another class"

    def within(self, makers):
        """What only these makers lead to: their own and what they share with each other alone."""
        return {f for f, (h, _) in self.home.items()
                if h[0] == "kind" and h[1] in makers or h[0] == "kinds" and h[1] <= makers}

    def needs(self, fs, have=()):
        """What `fs` call or name that is neither ported nor theirs, no kind's own and no part of the shared base; and so on
        from there."""
        out, todo = set(), list(fs)
        while todo:
            f = todo.pop()
            for t in self.prog.calls[f] | self.prog.named[f]:
                if t in out or t in fs or t in have or t in self.prog.inits or self.ported(t):
                    continue
                h = self.home[t][0]
                if h[0] == "kind" or h in SHARED_BASE or t in self.kinds:
                    continue
                out.add(t)
                todo.append(t)
        return out

    # -- the stories --
    def _stories(self):
        self.story, taken = collections.OrderedDict(), set()
        react = {}
        for mgr, i, name, fs in reaction_states(self.prog):
            for f in fs:
                react.setdefault(f, name)
        base = {f for f, (h, _) in self.home.items() if h in SHARED_BASE}
        self.react = react
        for s in STORIES:
            if s.kinds:
                makers = {m for m in self.kinds if any(self.name[k] in s.kinds for k in self.kinds[m])}
                fs = self.within(makers)
            else:
                fs = {f for f in map(lambda x: int(x, 16), s.functions.split())}
                fs |= {f for f, n in react.items() if n in s.states}
                fs |= {f for f in base - taken if any(a <= f < b for a, b in s.rest)} if s.rest else set()
            fs = {f for f in fs if f not in taken}
            extra = self.needs(fs, taken) if s.needs else set()
            self.story[s.key] = (s, fs, extra)
            taken |= fs | extra
        self.unplaced = {f for f in base - taken if not self.ported(f)}


def reaction_states(prog):
    """The states of the enemies' reactions, from the constructor of the object that has them."""
    import unicorn as U
    from unicorn import arm_const as A
    uc = emulator(prog.memory)
    heap, names = [HEAP], {}

    def code(uc, a, size, user):
        if a in NEW:
            n = uc.reg_read(A.UC_ARM_REG_R0)
            answer = heap[0]
            heap[0] += n + 15 & ~7
        elif a == SET_STATE_NAME:
            text = struct.unpack("<I", uc.mem_read(uc.reg_read(A.UC_ARM_REG_R2) + 4, 4))[0]
            names[uc.reg_read(A.UC_ARM_REG_R1)] = prog.text(text)
            answer = 0
        else:
            return
        uc.reg_write(A.UC_ARM_REG_R0, answer)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR) & ~1)

    uc.hook_add(U.UC_HOOK_CODE, code)
    for reg, v in ((A.UC_ARM_REG_R0, THIS), (A.UC_ARM_REG_R1, THIS + 0x10000), (A.UC_ARM_REG_SP, STACK), (A.UC_ARM_REG_LR, RETURN)):
        uc.reg_write(reg, v)
    try:
        uc.emu_start(REACTIONS_CTOR, RETURN, count=1000000)
    except U.UcError:
        pass                                                                # it ends in a register call the names come before

    def word(a):
        return struct.unpack("<I", uc.mem_read(a, 4))[0]
    out = [(0, i, n, [word(word(THIS + o) + 8 * i) for o in (0x18, 0x1C, 0x20)]) for i, n in sorted(names.items())]
    if len(out) != 33 or any(f not in prog.size for *_, fs in out for f in fs):
        sys.exit("the reactions' states could not be read")
    return out


# ---- the player's rooms ----

def rooms(mem):
    """stage -> (kinds placed, how many of each wait on a flag), and what its System list holds, from the player's stage files."""
    import byaml
    import szs_reader
    u32 = lambda a: struct.unpack_from("<I", mem, a - BASE)[0]
    ids = struct.unpack_from("<570H", mem, 0x0069E248 - BASE)                # the files' numbers, in the order of the table
    kind = {}
    for first, last, pool in ((0, 329, 0x003C65B0), (330, 336, 0x003C760C), (338, 420, 0x003C7628), (422, 568, 0x003C7774)):
        for i in range(first, last + 1):
            kind[ids[i]] = u32(u32(pool + 4 * (i - first)))
    dump = szs_reader.open_dump(os.environ["ALBW_DUMP"])
    out = {}
    for path in sorted(p for p in dump.files if p.endswith("_stage.byaml")):
        stage = byaml.parse(dump.read(path))
        placed, waits = collections.Counter(), collections.Counter()
        for e in stage.get("Objs") or []:
            if "ID" not in e:                                              # the list ends there, for the game too
                break
            if e["ID"] in kind:
                placed[kind[e["ID"]]] += 1
                waits[kind[e["ID"]]] += bool((e.get("FLG") or [0] * 4)[2])
        system = collections.Counter(kind[e["ID"]] for e in stage.get("System") or [] if e.get("ID") in kind and e["ID"] not in (7, 0x1B))
        out[path.split("/")[-1][:-len("_stage.byaml")]] = (placed, waits, system)
    return out


# ---- the document's tables ----

def table(head, rows):
    numbers = [i > 0 and all(re.fullmatch(r"[\d,]*", str(r[i])) for r in rows) for i in range(len(head))]
    out = ["| " + " | ".join(head) + " |", "|" + "|".join("---:" if x else "---" for x in numbers) + "|"]
    return "\n".join(out + ["| " + " | ".join(str(c) for c in r) + " |" for r in rows])


def n(x):
    return format(x, ",") if isinstance(x, int) else x


def tables(M, stages):
    prog, out = M.prog, {}
    size = prog.size
    where = collections.Counter()                                           # maker -> rooms it is placed in
    for placed, _, system in stages.values():
        for m in {prog.makers[k] for k in list(placed) + list(system)}:
            where[m] += 1
    story_of = {m: key for key, (s, _, _) in M.story.items() for m in M.kinds if any(M.name[k] in s.kinds for k in M.kinds[m])}

    # the whole program
    parts = collections.OrderedDict((k, set()) for k in ("enemy", "reactions", "actor", "placed actor", "kind", "kinds", "game",
                                                         "kind inits", "inits", "none"))
    for f, (h, _) in M.home.items():
        parts[h if isinstance(h, str) else h[0]].add(f)
    parts["kind inits"], parts["inits"] = prog.kind_inits, prog.inits - prog.kind_inits
    says = {"enemy": "The enemies' base class", "reactions": "The enemies' reactions to being hit", "actor": "The class of every actor",
            "placed actor": "The class of everything placed in a room", "kind": "One maker's own", "kinds": "Shared by two makers or more",
            "game": "The game's: used without any actor too", "kind inits": "Static initializers of the kinds' files",
            "inits": "The other static initializers", "none": "Reached by nothing found: unknown"}

    def label(fs, name):
        return sum(size[f] for f in fs if prog.row[f]["subsystem"] == name)
    out["whole"] = table(["Whose", "Functions", "Bytes", "Matched upstream", "Ported", "Of it labeled enemies", "Labeled unknown"],
                         [[says[k]] + list(map(n, M.total(fs))) + [n(label(fs, "enemies")), n(label(fs, "unknown"))]
                          for k, fs in parts.items()] +
                         [["**All**"] + [n(x) for x in M.total(prog.starts)] + [n(label(prog.starts, "enemies")), n(label(prog.starts, "unknown"))]])

    # how much of what is left is the enemies'
    foes = M.within(M.enemies)
    rows = []
    for what, fs in (("The base (stories B1 to B16)", None), ("Shared by some enemies only", {f for f in foes if M.home[f][0][0] == "kinds"}),
                     ("One enemy maker's own", {f for f in foes if M.home[f][0][0] == "kind"})):
        if fs is None:
            fs = set().union(*[a | b for s, a, b in M.story.values() if not s.kinds])
            base = fs
        else:
            fs = fs - base
        t = M.total(fs)
        rows.append([what, *map(n, t), n(t[1] - t[3]), n(label(fs, "unknown"))])
    out["enemies"] = table(["Of the enemies", "Functions", "Bytes", "Matched upstream", "Ported", "Left", "Labeled unknown"], rows)

    # what enemies share
    own_calls = {m: {t for f in M.within(M.family.get(m, {m})) for t in prog.calls[f] | prog.named[f]} for m in M.enemies}
    rows = []
    for key, (s, fs, extra) in M.story.items():
        if s.kinds:
            continue
        every = fs | extra
        users = sum(1 for m in M.enemies if own_calls[m] & every)
        rows.append([key, s.title, *map(n, M.total(every)), users])
    done = set().union(*[fs | ex for s, fs, ex in M.story.values() if not s.kinds])
    rows.append(["", "**Together**", *map(n, M.total(done)), len(M.enemies)])
    out["shared"] = table(["Story", "What", "Functions", "Bytes", "Matched upstream", "Ported", "Makers whose own code calls it"], rows)

    out["reactions"] = table(["State", "Bytes of its own three", "Starts, runs, ends"],
                             [[name[4:], n(sum(size[f] for f in set(fs))), ", ".join("`%08X`" % f for f in fs)]
                              for _, _, name, fs in reaction_states(prog)])

    fams = sorted({s for s in M.family.values()}, key=lambda s: -sum(size[f] for f in shared_in(M, s)))
    out["families"] = table(["Family", "Makers", "Functions shared", "Bytes shared", "Matched upstream", "Ported", "Bytes with their own"],
                            [[", ".join(sorted(short(M, m) for m in s)), len(s), *map(n, M.total(shared_in(M, s))), n(M.total(M.within(s))[1])]
                             for s in fams])

    rows = []
    order = sorted((m for m in M.kinds if M.group[m].startswith("Enemies")), key=lambda m: M.title(m))
    for m in order:
        own, fam = M.own(m), M.family.get(m)
        made, first = M.made[m], set()
        mine = M.within(fam or {m})
        for f in mine:
            first |= {t for t in prog.calls[f] if t not in mine and t not in done and t not in prog.inits and not M.ported(t)
                      and t not in M.kinds and M.home[t][0][0] != "kind"}
        t = M.total(own)
        rows.append([M.title(m).replace("Enemy", ""), "`%08X`" % m, "0x%X" % (made.size or 0), len(made.states) or "", *map(n, t),
                     n(M.total(shared_in(M, fam))[1]) if fam else "", n(sum(size[f] for f in first)), where[m] or "", story_of.get(m, "")])
    out["kinds"] = table(["Kinds (Enemy...)", "Maker", "Object", "States", "Functions", "Bytes", "Matched", "Ported", "Shared in its family",
                          "Else it calls, not ported", "Rooms", "Story"], rows)

    rows = []
    for name in [g for g, _, _ in GROUPS] + ["Enemies"]:
        ms = {m for m in M.kinds if M.group[m] == name}
        own = set().union(*[M.own(m) for m in ms])
        inside = {f for f in M.within(ms)} - own
        t = M.total(own)
        rows.append([name, sum(len(M.kinds[m]) for m in ms), len(ms), *map(n, t), n(sum(size[f] for f in inside)), sum(1 for m in ms if not where[m])])
    out["others"] = table(["Group", "Kinds", "Makers", "Own functions", "Own bytes", "Matched upstream", "Ported", "Shared only inside the group",
                           "Makers in no stage file"], rows)

    rows, met = [], set()
    for stage, name in WAY:
        placed, waits, system = stages[stage]
        makers = {prog.makers[k] for k in placed} | {prog.makers[k] for k in system}
        new = makers - met
        met |= makers
        foes = [(M.name[k].replace("Enemy", ""), c, waits[k]) for k, c in sorted(placed.items()) if M.group[prog.makers[k]].startswith("Enemies")]
        text = ", ".join("%s %d%s" % (a, c, " (%s on a flag)" % ("all" if w == c else w) if w else "") for a, c, w in foes)
        left = [m for m in new if not M.ported(m)]
        rows.append([name, stage, text or "none", len(placed.keys() | system.keys()), len(new), n(sum(size[f] for m in left for f in M.own(m)))])
    out["rooms"] = table(["Where", "Stage file", "Enemies placed", "Kinds", "Makers first met here", "Own bytes of those not ported"], rows)
    rows = []
    met = set()
    for stage, name in WAY[:8]:
        placed, _, system = stages[stage]
        kinds = sorted(k for k in placed.keys() | system.keys() if prog.makers[k] not in met)
        met |= {prog.makers[k] for k in kinds}
        rows.append([name, ", ".join("%s %s" % (M.name[k], n(M.total(M.own(prog.makers[k]))[1])) for k in kinds)])
    out["firstkinds"] = table(["Where", "Kinds first met there, with their makers' own bytes"], rows)

    rows = []
    for key, (s, fs, extra) in M.story.items():
        todo = {f for f in fs | extra if not M.ported(f)}
        t = M.total(todo)
        rows.append([key, s.title, n(t[1]), len(todo), n(t[2]), s.files, s.tests, s.waits, s.who] if not s.kinds else
                    [key, s.title, n(M.total({f for f in fs if not M.ported(f)})[1]), sum(1 for f in fs if not M.ported(f)),
                     n(M.total({f for f in fs if not M.ported(f)})[2]), s.files, s.tests, s.waits, s.who])
    out["stories"] = table(["Story", "What", "Bytes left", "Functions", "Matched upstream", "Its files", "Tests", "Waits for", "For"], rows)
    return out


def short(M, m):
    names = [M.name[k].replace("Enemy", "") for k in M.kinds[m]]
    return names[0] + (" and %d more" % (len(names) - 1) if len(names) > 1 else "")


def shared_in(M, makers):
    return {f for f, (h, _) in M.home.items() if h[0] == "kinds" and h[1] <= makers}


def fill(text, blocks):
    """`text` with what lies between <!-- actor_map: NAME --> and <!-- end --> replaced by blocks[NAME]; every block once."""
    left = dict(blocks)

    def put(m):
        if m[1] not in left:
            raise ValueError("the document has a place for %s, which is not made or is there twice" % m[1])
        return "<!-- actor_map: %s -->\n%s\n<!-- end -->" % (m[1], left.pop(m[1]))
    text = re.sub(r"<!-- actor_map: (\w+) -->\n.*?<!-- end -->", put, text, flags=re.S)
    if left:
        raise ValueError("the document has no place for " + ", ".join(sorted(left)))
    return text


def load():
    path = os.environ.get("ALBW_CODE_BIN") or os.path.join(ROOT, "code.bin")
    with open(path, "rb") as f:
        code = f.read()
    return Map(Program(code, tsv(os.path.join(ROOT, "docs", "port-inventory.tsv"))))


def functions(M, fs):
    for f in sorted(fs):
        r = M.prog.row[f]
        print("%08X %6d  %-8s %-9s %s" % (f, M.prog.size[f], "ported" if M.ported(f) else "", "" if r["upstream_status"] == "unmatched" else "matched",
                                          M.react.get(f, "")))


def main():
    ap = argparse.ArgumentParser(description="the map of the game's actors (docs/enemies.md)")
    ap.add_argument("--write", action="store_true", help="fill the tables of docs/enemies.md (needs ALBW_DUMP)")
    ap.add_argument("--kind", help="one kind by its name")
    ap.add_argument("--story", help="one story by its number")
    ap.add_argument("--function", help="one function by its address")
    a = ap.parse_args()
    if not (a.write or a.kind or a.story or a.function):
        ap.error("say what to do")
    if a.write and not os.environ.get("ALBW_DUMP"):
        ap.error("--write reads the player's stage files: name the dump in ALBW_DUMP")
    M = load()
    if a.kind:
        makers = [m for m in M.kinds if any(M.name[k] == a.kind for k in M.kinds[m])]
        if not makers:
            sys.exit("no kind is called " + a.kind)
        m, made = makers[0], M.made[makers[0]]
        print("%s: maker %08X, %s bytes%s" % (M.title(m), m, "0x%X" % made.size if made.size else "unknown",
                                              ", constructor stopped early: " + made.error if made.error else ""))
        print("classes:", " -> ".join("%08X" % t for t in made.tables))
        for mgr, i, name, fs in made.states:
            print("state +%X %2d %-32s %s" % (mgr, i, name, " ".join("%08X" % f for f in fs)))
        print("its own:")
        functions(M, M.own(m))
        if m in M.family:
            print("shared with %s:" % ", ".join(short(M, o) for o in M.family[m] if o != m))
            functions(M, shared_in(M, M.family[m]))
        base = set().union(*[fs | ex for s, fs, ex in M.story.values() if not s.kinds])
        print("else it needs, not ported:")
        functions(M, M.needs(M.within(M.family.get(m, {m})), base))
    if a.story:
        if a.story not in M.story:
            sys.exit("the stories are " + ", ".join(M.story))
        s, fs, extra = M.story[a.story]
        print(s.title)
        functions(M, fs)
        print("needed from elsewhere, not ported:")
        functions(M, extra)
    if a.function:
        f = M.prog.function(int(a.function, 16))
        if f not in M.home:
            sys.exit("not a function of the inventory, or a static initializer")
        h, how = M.home[f]
        text = h if isinstance(h, str) else short(M, h[1]) if h[0] == "kind" else ", ".join(sorted(short(M, m) for m in h[1]))
        print("%08X: %s (%s)" % (f, text, how))
    if a.write:
        if M.unplaced:
            sys.exit("in no story: " + " ".join("%08X" % f for f in sorted(M.unplaced)))
        path = os.path.join(ROOT, "docs", "enemies.md")
        with open(path, encoding="utf-8") as f:
            text = f.read()
        text = fill(text, tables(M, rooms(M.prog.memory)))
        with open(path, "w", encoding="utf-8") as f:
            f.write(text)


if __name__ == "__main__":
    main()
