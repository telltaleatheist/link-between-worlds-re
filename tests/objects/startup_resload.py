"""The resource root's load (src/game/app/resource_root.h: 0x001E1EDC, its slot search 0x001E1064 and its device lookup
0x001E2444, over the manager's load 0x0048BA30) and the factory loader (src/game/sead/resource_mgr.h: 0x0049A778, the
four factories' slot +0x1C, the resources' deletes, and the file-device manager's read 0x0048E4B4 with its path
helpers) on the original's side of startup_run.py, after main and the run. The test's own factory, resources and
devices stand in for what is not ported (the devices' own checks and reads): each is a `bx lr` in the test's memory
with a hook that answers and logs, and resload_ops.cpp has the same objects on our side.

  'lres i k name'   test resource i (0 to 7): k 1 is a named resource (the load's type check passes), k 0 another kind
  'lslot s i...'    slot s's resources set to test resources i... ('n' a null entry, 'l' the last resource made)
  'lcnt s n'        slot s's count set to n, its entries left
  'lmax s n'        slot s's room set to n
  'lsh s h'         slot s's heap: 'r' the heap of slot 0 (Res:Root), '0' none
  'lch h'           the root's current heap (+0x1FA8): 'r' the heap of slot 0, '0' none
  'lcur c'          the root's current slot (+0x1FA4) set to c
  'lrec r m'        boot record r (0 to 6): 'n' none; otherwise a record whose archive device answers m: 'x' the file
                    is there, 'a' it is not, 'f' the check fails, 'p' the device allows no access
  'lzdev m'         the same for a device in no record ('z')
  'lany p'          the 'any' device's access byte set to p
  'lload q fac dev h h2 b34 b35 b37 b38 path arch'   0x001E1EDC: the test's factory ('s'; '0' none: the load's own,
                    the factory loader with a named resource) gives test resource q ('n' nothing); the argument's device
                    ('0', 'any', 'z', 'd<r>'), heaps ('r' or '0'), bytes and texts as given, its other words fixed
  'lfill k'         a block taken from slot 0's heap so that k bytes are left for one block (0x0058035C, alignment 4)
  'lhold k', 'lrel' a k-byte block taken from slot 0's heap and kept, then given back (0x0058FA5C); each answers
                    the room left for one block
  'lbuf n'          an n-byte block of zeros from slot 0's heap (0x0010CF28): the bytes the test's devices read give back
  'lread m'         what the test's devices' read (slot +0x28) gives: 'n' nothing; 'u' or 'k' the block (0 when there is
                    none) with 0x40 bytes read, the word 0x60, and the bytes going back with their owner ('u') or not
  'lmount name p'   a test device ('v0', 'v1', ...) mounted in the file-device manager (0x0010D638) under `name`, its
                    access byte p
  'ldefault d'      the file-device manager's default device: 'v<i>', 'main' or '0'
  'fload k path dev h h2 al lal buf'   the factory loader on a factory of kind k ('n' the load's own, 'b' .bch, 'c' .ctpk,
                    'd' the manager's default), its argument's device ('0' none: the file-device manager's, 'any',
                    'z', 'd<r>', 'v<i>', 'a<r>' boot record r's archive), heaps ('r' or '0'), alignment, read alignment and buffer ('b' the block, '0');
                    a ninth word the buffer's size (0x66 without)
  'cfull [0]'       the .ctpk resource's create_ (0x0023480C) on the last resource, with the file 'bfile' took and slot
                    0's heap (none with 0): every block made, and the resource's words written meanwhile
  'ctex i w'        0x0011E4B4 alone on that file's texture i (hex, a negative one as 32 bits), with its place for the
                    levels (w 1), its place for the sizes (2) or the file (4) null: the address it answers, the levels
                    and the first four sizes (aaaaaaaa unwritten)
  'atex k n v...'   0x003FB084 on the last .bch resource's animation k (its record and its model's file) with an array
                    of n words made up here, each 0 or a word already there (v 1): what it answers, then each word: 0,
                    'm' the one there, or the texture found
  'lnew k h al [c]' the slot +0x1C of a factory of kind k, in heap h at alignment al; with c, slot 0's heap made the
                    current heap meanwhile (0x0010983C)
  'ldel'            the last resource made deleted (its slot +0x0C)
  'lfrom path o'    0x0057E2F8 for `path`, with a place for the path without its drive (o 1) or none (o 0)
  'lidx hay needle' 0x006919D8 ('=': the needle is the haystack's own text); 'ldrive path' 0x0049B1BC; 'lnodrive path' 0x0049B2D0, into a string of 32 or 256 bytes
                    filled with 'Q' first: the answer and every byte of the string
  'lfind name s'    0x001E1064 for `name` in slot s
  'minst t m o l f k [res [model]] [s] [k]'   a model instance made (0x002C2D00; docs/bch.md, "A model's instances") with
                    slot 0's heap current, its argument at MARG: type t (+0x1C), mode m (+0x1D), own states o (+0x38),
                    layer l (+0x39), flags f (+0x18), no heaps; k the last .bch resource's model k given (+0x10),
                    'i' the last instance as the source (+0x14), or 'n' neither, so the model is found by the
                    resource's name `res` and the model's `model` ('-' or left out: empty; '=k' the last file's
                    model k's own name, the file's characters themselves); then 's' the last
                    instance's states given (+0x34), 'k' its skeleton (+0x30), 'h' slot 0's heap as +0x28, 'H'
                    slot 1's as +0x2C. The instance's address, then every block made, the
                    model's object, the render singleton's and the render holder's blocks (bytes written meanwhile)
  'mworld k [b]'    the object at 0x00706E20: none (k 0), one whose +0x3DBDC is null (1), or one whose +0x3DBDC
                    names an object of +0x23 b, +0x2C 0.25 and +0x30 0.75 (2); its +0x3DBE0 0x1234
  'mbb18 k n'       the object at 0x0070BB18: none (k 0), one whose +0xF74 is null (1), one whose +0xF74's +0x14 is
                    null (2), or one whose +0xF74's +0x14's word +0x04 is n with 0xABCD in its high half (3)
  'mmode m'         0x0070BB68, the instances' shadow mode for all (-1: each its own), set to m (decimal)
  'mslot n'         0x001300D4 n times for the last instance: the render singleton's pool slot taken; the last answer
  'mclaim n'        0x0023328C n times for the last instance: a shadow slot in each half of the render holder; the last
                    answer
  'mattflag k v'    test attachment k's +0x38 (whether it is attached) set to v (not compared)
  'mflags v'        the last instance's +0x164 set to v (not compared)
  'mfree h i'       the render holder's half h's shadow slot i let go (+0x34 cleared; not compared)
  'mgive h i'       the render holder's half h's first-array entry i given back (+0x6C cleared, +0x6D set; not compared)
  'mbox h m n b..'  in half h, the last instance's culling slot's boxes for mesh m: node n's box set to six float
                    words (hex; not compared)
  'mcull h m b p box.. planes..'   0x005688C0 on mesh m of the last instance's model into that slot's runs, through
                    a view (MVIEW) of a box (six float words, used when b is 1) and p planes (24 float words): the runs
                    written
  'mlayer l a'      the last instance's +0x154 set to the float of bits a (not compared), then its slot +0x10 with
                    layer l: the instance's +0x16A and each draw's +0x7C, +0x87 and +0x88 (type 0)
  'mshow v'         0x004CF478 on the last instance: shown (v 1) or not (0)
  'mattach k i'     0x004CE68C on the last instance: test attachment k (0 or 1, 0x40 bytes each at MATT, zero at first)
                    attached to its mesh i
  'mword i w'       0x00584CA8 on the last instance: the address of word w of material i's state
                    The last three answer as said and compare every block and attachment they wrote in
The file devices over the dump's RomFS (nn::fs answered by startup_romfs.py), on the resource root's 'any' device and
the "ctr" device it holds ('any', 'ctr'; 'main' the file-device manager's main device), with a file handle (HANDLE)
and a read buffer (RBUF, 0x8000 bytes filled with 0xEE first) of the test's own:
  'cex path dev'    0x00489CE0 on dev: what it returns and the byte it answers (0x55 when it writes none)
  'cfind path'      0x0057DE78 on the 'any' device: the device found
  'cavail dev'      0x0057D224 on dev
  'cperm dev p'     dev's access byte (+0x4C) set to p
  'copen path mode' the "ctr" device's slot +0x2C into a fresh handle, which then holds the device it gives and the
                    "ctr" device (+0x10, +0x14, as 0x00489D04 sets them): the device, sead's mode kept (+0x34) and
                    whether a file is open
  'chd dev'         the handle's device (+0x10) set to dev ('0' none)
  'csize'           the "ctr" device's slot +0x48 on the handle: what it returns and the size (aaaaaaaa unwritten)
  'cread n o'       its slot +0x34 for n bytes into RBUF, with a place for the count (o 1) or none (o 0): what it
                    returns, the count and the CRC-32 of RBUF's first n bytes
  'ctry n div f'    0x00489F74 with the handle's piece size div: f '-' or letters, 'o' no place for the count, 'b'
                    no buffer, 'h' no handle; answered as 'cread'
  'cclose'          its slot +0x30 on the handle
  'cdrop'           the handle's destructor (0x0048A218): its two devices after
  'cload path dev buf size h al div'   0x00489F08 on dev with a read's argument: the path, the buffer ('b' the
                    block 'lbuf' made, '0' none) and its size, the heap ('r' slot 0's, '0'), the alignment and the
                    piece size: the bytes ('n' a block it made, 'b', '0'), the words it gives back and the CRC-32 of
                    the bytes read; dev '!<dev>' calls the device's slot +0x28 itself, past 0x00489F08's checks
  'rq tag v...'     answers queued for the RomFS's calls (startup_romfs.py)
  'ldev name i'     0x001E2444 for `name` and record i

Each answers with what was returned and what the stand-ins were asked (the factory: the argument's texts, words and
heaps as labels, the current heap and the root's lock count; a device: its label and the path), then every slot's
count, room and entries. Resources the loader makes are named r0, r1, ... in the order they are first seen, with their
words; every block an operation makes is compared byte for byte (block_compare.py)."""
import binascii
import struct

import arm_original
import block_compare
import startup_anim
import startup_cull
import startup_pose
import startup_sound

OPS = ('lres', 'lslot', 'lcnt', 'lmax', 'lsh', 'lcur', 'lch', 'lrec', 'lzdev', 'lany', 'lload', 'lfind', 'ldev', 'lbuf',
       'lread', 'lmount', 'ldefault', 'fload', 'lnew', 'ldel', 'lidx', 'ldrive', 'lnodrive', 'lfill', 'lhold', 'lrel', 'lfrom',
       'cex', 'cfind', 'cavail', 'cperm', 'copen', 'chd', 'csize', 'cread', 'ctry', 'cclose', 'cdrop', 'cload', 'rq', 'bfile', 'bflag', 'bpoke',
       'bcreate', 'bsetup', 'bfull', 'bmodels', 'brel', 'cfull', 'bmgr', 'bfall', 'bmap', 'minst', 'mshow', 'mattach',
       'mword',
       'mworld', 'mmode', 'mslot', 'mclaim', 'mfree', 'mflags', 'mattflag', 'mlist', 'mdel', 'mtake', 'mnomesh', 'mcount', 'mtwin', 'mbb18',
       'mbox', 'mcull', 'mlayer', 'mgive', 'ctex', 'atex') + startup_cull.OPS + startup_pose.OPS + startup_anim.OPS
ROOT_PTR = 0x00712538
LOAD, FIND, FIND_DEVICE = 0x001E1EDC, 0x001E1064, 0x001E2444
THREAD_MGR = 0x00715430
SAFE_STRING, FIXED_STRING, FIXED_32, FIXED_256 = 0x006F5988, 0x006F5B80, 0x006F5BF8, 0x006F5BD0
LOADER, MOUNT, NEW_IN, ROOM = 0x0049A778, 0x0010D638, 0x0010CF28, 0x0058035C
DELETE = 0x0058FA5C   # sead's delete
FIND_INDEX, GET_DRIVE, REMOVE_DRIVE, FROM_PATH = 0x006919D8, 0x0049B1BC, 0x0049B2D0, 0x0057E2F8
FDM = 0x00714F90
FACTORY_VTS = {'n': 0x006F6E6C, 'b': 0x006F6EBC, 'c': 0x006F6EE4, 'd': 0x006F6F5C}
RES_VTS = {0x006C7C18: 'n', 0x006D3BC8: 'b', 0x006D3C04: 'c', 0x006F57F0: 'd'}
SLOTS, SLOT_SIZE, CURRENT, CURRENT_HEAP, ANY, RECORDS = 0x10, 0x328, 0x1FA4, 0x1FA8, 0x1FD0, 0x1FD4
LOCK_COUNT = 0x1FB4 + 0x10 + 8   # the root's lock: nn::os's critical section's count
L = arm_original.HEAP + 0x180000   # clear of the other operations' areas
LONG_TEXTS = arm_original.HEAP + 0x200000   # two texts longer than a text's cap, 0x80000 bytes apart
STUB_CREATE, STUB_TYPE, STUB_EXIST, STUB_READ = L, L + 0x10, L + 0x20, L + 0x30
FACTORY, FACTORY_VT, RES_VT, DEV_VT = L + 0x100, L + 0x180, L + 0x200, L + 0x280
RES, RES_SIZE, NRES = L + 0x1000, 0x100, 8
REC, REC_SIZE = L + 0x2000, 0x200
DEVICE_AT = 0xE4
ZDEV = L + 0x3000
MDEV, MDEV_SIZE, NMDEV = L + 0x3400, 0x80, 4
FACTORIES = L + 0x3800   # a word each: the factory's vtable
OUT = L + 0x3900         # the helpers' string: its three words, then its characters
ARG, PATH, ARCH, NAME = L + 0x4000, L + 0x4100, L + 0x4200, L + 0x4300
MAP, MAP_SIZE = L + 0x8000, 0x7800
MARG, MNAMES = L + 0x6000, L + 0x6100   # 'minst': the argument (0x40 bytes), then its two names' characters
MATT = L + 0x6200                       # 'mattach': two attachments, 0x40 bytes each
# 'mworld': the object at 0x00706E20 placed so that its +0x3DBDC and +0x3DBE0 (the only words read of it) are at
# MWORLD, and the object its +0x3DBDC names at MWORLD + 0x40
MWORLD, WORLD_PTR, WORLD_E0, SHADOW_MODE = L + 0x6300, 0x00706E20, 0x1234, 0x0070BB68
# 'mbb18': the object at 0x0070BB18 placed so that its +0xF74 (the only word read of it) is at MBB18, the object that
# names at MBB18 + 0x10 and its +0x14's at MBB18 + 0x30
MBB18, BB18_PTR = L + 0x6400, 0x0070BB18
TEX_OUT, TEXTURE_IMAGE, BIND_TEXTURES = L + 0x6600, 0x0011E4B4, 0x003FB084   # 'ctex' and 'atex': their places
MVIEW, CULL_MESH = L + 0x6500, 0x005688C0   # 'mcull': the view (0x80 bytes) and the culling of a mesh
SHOW, ATTACH, STATE_WORD, TAKE_SLOT, CLAIM_SLOT = 0x004CF478, 0x004CE68C, 0x00584CA8, 0x001300D4, 0x0023328C
MAKE_INSTANCE, SINGLETON_PTR, HOLDER_PTR = 0x002C2D00, 0x0070B960, 0x0070B928   # 'bmap': an object at 0x0070C8E0, as far as its +0x7728
RENDER_MGR, MODEL_FALLBACK, MAP_PTR = 0x0070BC28, 0x0070BC24, 0x0070C8E0
SLOT_MODELS = 13                     # the stub that enters create_'s walk of the models (arm_original's stub slots)
# mov r4, r0; mov r5, r1; ldr pc, [pc, #-4]; then the walk's address: the resource's places in r4, the resource in r5,
# as create_ has them there
MODELS_STUB = [0xE1A04000, 0xE1A05001, 0xE51FF004, 0x0023437C]
HANDLE, LARG, WORDS = L + 0x4400, L + 0x4500, L + 0x4600
RBUF, RBUF_SIZE = L + 0x8000, 0x8000
AREA = 0x10000
HANDLE_VT = 0x006F4EA8
IS_EXIST, FIND_SUB, AVAILABLE, TRY_READ, HANDLE_DTOR, TRY_LOAD = (0x00489CE0, 0x0057DE78, 0x0057D224, 0x00489F74,
                                                               0x0048A218, 0x00489F08)
MODES = 'xafp'


class ResLoad:
    def __init__(self, orig, device, device_size, roots, fault):
        self.orig, self.roots, self.fault = orig, roots, fault
        self.instance = 0   # 'minst': the last instance made
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])
        # the model instances' ops: the device memory and the test's attachments
        self.mwatch = block_compare.BlockWatch(orig.uc, [(device, device_size), (MATT, 0x80)])
        self.hooks = []
        self.cull = startup_cull.CullOps(self)
        self.pose = startup_pose.PoseOps(self)
        self.anim = startup_anim.AnimOps(orig)
        self.reset()

    def reset(self):
        self.close()
        self.kinds, self.modes, self.result, self.log = {}, {}, 0, []
        self.made, self.last, self.buf, self.read, self.mounted, self.copied = {}, 0, 0, 'n', 0, set()
        self.bch_file = (0, 0)
        self.held = 0   # 'lhold'

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        A = o.A
        o.o.write(L, bytes(AREA))
        for at in (STUB_CREATE, STUB_TYPE, STUB_EXIST, STUB_READ):
            o.o.write(at, struct.pack('<I', 0xE12FFF1E))   # bx lr
        o.o.write(FACTORY, struct.pack('<I', FACTORY_VT))
        o.o.write(FACTORY_VT + 0x10, struct.pack('<I', STUB_CREATE))
        o.o.write(RES_VT, struct.pack('<I', STUB_TYPE))
        o.o.write(DEV_VT + 0x4C, struct.pack('<I', STUB_EXIST))
        o.o.write(DEV_VT + 0x28, struct.pack('<I', STUB_READ))
        for i, k in enumerate('nbcd'):
            o.put(FACTORIES + 4 * i, FACTORY_VTS[k])
        o.o.write(ZDEV, struct.pack('<I', DEV_VT))

        def create(uc, pc, size, user):
            arg = uc.reg_read(A.UC_ARM_REG_R1)
            w = struct.unpack('<15I', o.o.read(arg, 0x3C))
            root = self._root()
            tls = uc.reg_read(A.UC_ARM_REG_C13_C0_3)
            thread = o.u32(tls + 4 * o.u32(o.u32(THREAD_MGR) + 0x24))
            b = o.o.read(arg + 0x34, 5)
            self.log.append('F:%s|%s|%s|%x|%x|%x|%x|%s|%s|%x|%s|%s|%s|%x' % (
                self._text(w[1]), self._heap(w[2]), self._heap(w[3]), w[4], w[5], w[6], w[7], self._factory(w[8]),
                self._device(w[9]), w[10], self._text(w[12]), b.hex(), self._heap(o.u32(thread + 0x68)),
                o.u32(root + LOCK_COUNT)))
            uc.reg_write(A.UC_ARM_REG_R0, self.result)

        def type_check(uc, pc, size, user):
            uc.reg_write(A.UC_ARM_REG_R0, self.kinds.get(uc.reg_read(A.UC_ARM_REG_R0), 0))

        def exist(uc, pc, size, user):
            dev, answer = uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)
            path = self._text(o.u32(uc.reg_read(A.UC_ARM_REG_R2) + 4))
            mode = self.modes.get(dev, 'a')
            self.log.append('D%s:%s' % (self._device(dev), path))
            o.o.write(answer, bytes([1 if mode == 'x' else 0]))
            uc.reg_write(A.UC_ARM_REG_R0, 0 if mode == 'f' else 1)

        def read(uc, pc, size, user):
            dev, arg = uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)
            w = struct.unpack('<7I', o.o.read(arg, 0x1C))
            self.log.append('R%s:%s|%s|%x|%s|%x|%x' % (self._device(dev), self._text(w[1]), self._buf(w[2]), w[3],
                                                     self._heap(w[4]), w[5], w[6]))
            got = 0
            if self.read != 'n':
                o.o.write(arg + 0x1C, struct.pack('<2IB', 0x40, 0x60, 1 if self.read == 'u' else 0))
                got = self.buf
            uc.reg_write(A.UC_ARM_REG_R0, got)

        for at, fn in ((STUB_CREATE, create), (STUB_TYPE, type_check), (STUB_EXIST, exist), (STUB_READ, read)):
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, fn, None, at, at))
        o.uc.ctl_flush_tb()

    def _root(self):
        return self.orig.u32(ROOT_PTR)

    def _text(self, at):
        out = b''
        while at and len(out) < 300:
            c = self.orig.o.read(at, 1)
            if c == b'\0':
                break
            out += c
            at += 1
        return out.decode('latin-1')

    def _res(self, p):
        if not p:
            return '0'
        if RES <= p < RES + NRES * RES_SIZE and (p - RES) % RES_SIZE == 0:
            return 'q%d' % ((p - RES) // RES_SIZE)
        if p not in self.made:
            self.made[p] = 'r%d' % len(self.made)
        return self.made[p]

    def _buf(self, p):
        return '0' if not p else ('b' if p == self.buf else '%x' % p)

    def first_heap(self):
        return self.orig.u32(self._root() + SLOTS)

    def _words(self, p):
        """A resource the loader made: its kind, bytes, words and (named ones) name and bytes."""
        o = self.orig
        kind = RES_VTS.get(o.u32(p), '?')
        data, size, roundup, flags = struct.unpack('<4I', o.o.read(p + 0x14, 16))
        out = ' M:%s|%s|%x|%x|%x' % (kind, self._buf(data), size, roundup, flags)
        if kind != 'd':
            out += ' N:%s|%02x|%02x' % (self._text(p + 0x30), o.o.read(p + 0xB0, 1)[0], o.o.read(p + 0xB1, 1)[0])
        return out

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}

    def _watched(self, fn):
        """fn() with the original's writes watched: its result, then the blocks it made as block_image.h prints them."""
        before = self._used()
        self.watch.clear()
        self.watch.start()
        self.orig.rom.watch = self.watch
        try:
            got = fn()
        finally:
            self.watch.stop()
            self.orig.rom.watch = None
        self.orig.bl = block_compare.blocks_line(self.orig.o, self.watch, sorted(self._used() - before))
        return got

    def _heap(self, h):
        if not h:
            return '0'
        root = self._root()
        for s in range(7):
            if self.orig.u32(root + SLOTS + s * SLOT_SIZE) == h:
                return 'h%d' % s
        return 'c' if h == self.orig.u32(root + CURRENT_HEAP) else 'x'

    def _factory(self, f):
        if f == FACTORY:
            return 's'
        return 'l' if arm_original.STACK_TOP - arm_original.STACK_SIZE <= f < arm_original.STACK_TOP else '?'

    def _device(self, d):
        if not d:
            return '0'
        if d == self.orig.u32(self._root() + ANY):
            return 'any'
        if d == ZDEV:
            return 'z'
        anyd = self.orig.u32(self._root() + ANY)
        if anyd and self.orig.u32(anyd + 0x50) and d == self.orig.u32(self.orig.u32(anyd + 0x58)):
            return 'ctr'
        if MDEV <= d < MDEV + NMDEV * MDEV_SIZE and (d - MDEV) % MDEV_SIZE == 0:
            return 'v%d' % ((d - MDEV) // MDEV_SIZE)
        if d == self.orig.u32(self.orig.u32(FDM) + 0x20):
            return 'main'
        if REC <= d < REC + 7 * REC_SIZE and (d - REC - DEVICE_AT) % REC_SIZE == 0:
            return 'd%d' % ((d - REC) // REC_SIZE)
        return '?'

    def _slots(self):
        o, root = self.orig, self._root()
        out = []
        for s in range(7):
            at = root + SLOTS + s * SLOT_SIZE + 0xC
            n, room, ptrs = struct.unpack('<iiI', o.o.read(at, 12))
            entries = [self._res(o.u32(ptrs + 4 * i)) for i in range(max(0, min(n, room, 0xC4)))]
            out.append('%x/%x:%s' % (n & 0xFFFFFFFF, room & 0xFFFFFFFF, ','.join(entries)))
        return ' '.join(out)

    def _string(self, at, text, where):
        """A SafeString at `at` over `text`, its characters at `where`; a text longer than 0x1000 apart."""
        if len(text) >= 0x1000:
            where = LONG_TEXTS + (0x80000 if where == NAME else 0)
        self.orig.o.write(where, text.encode('latin-1') + b'\0')
        self.orig.o.write(at, struct.pack('<2I', SAFE_STRING, where))

    def _answer(self, label, got=0):
        o = self.orig
        named = ''
        if got and self.kinds.get(got):
            named = ' N:%s|%02x|%02x' % (self._text(got + 0x30), o.o.read(got + 0xB0, 1)[0], o.o.read(got + 0xB1, 1)[0])
        elif got and got in self.made:
            named = self._words(got)
        line = ' '.join([label] + self.log) + named + ' ' + self._slots()
        self.log = []
        return line

    def op(self, kind, rest):
        o = self.orig
        if not self.hooks:
            self._install()
        words = rest.split()
        if kind in startup_cull.OPS:
            return self.cull.op(kind, words), [], False
        if kind in startup_pose.OPS:
            return self.pose.op(kind, words), [], False
        if kind in startup_anim.OPS:
            return self.anim.op(kind, words), [], False
        root = self._root()
        if kind == 'lres':
            i, k = int(words[0]), int(words[1])
            name = words[2] if len(words) > 2 else ''
            at = RES + i * RES_SIZE
            o.o.write(at, bytes(RES_SIZE))
            o.o.write(at, struct.pack('<I', RES_VT))
            o.o.write(at + 0x0C, struct.pack('<I', at))
            o.o.write(at + 0x24, struct.pack('<3I', FIXED_STRING, at + 0x30, 0x80))
            o.o.write(at + 0x30, name.encode('latin-1') + b'\0')
            o.o.write(at + 0xB0, bytes([7, 0xFF]))
            self.kinds[at] = k
            return '-', [], False
        if kind in ('lslot', 'lcnt', 'lmax', 'lsh'):
            s = int(words[0])
            slot = root + SLOTS + s * SLOT_SIZE
            if kind == 'lslot':
                ptrs = o.u32(slot + 0x14)
                for j, w in enumerate(words[1:]):
                    o.put(ptrs + 4 * j, 0 if w == 'n' else self.last if w == 'l' else RES + int(w) * RES_SIZE)
                o.put(slot + 0xC, len(words) - 1)
            elif kind == 'lcnt':
                o.put(slot + 0xC, int(words[1], 16))
            elif kind == 'lmax':
                o.put(slot + 0x10, int(words[1], 16))
            else:
                o.put(slot, o.u32(root + SLOTS) if words[1] == 'r' else 0)
            return self._slots(), [], False
        if kind == 'lcur':
            o.put(root + CURRENT, int(words[0], 16))
            return '-', [], False
        if kind == 'lch':
            o.put(root + CURRENT_HEAP, o.u32(root + SLOTS) if words[0] == 'r' else 0)
            return '-', [], False
        if kind == 'lrec':
            r, m = int(words[0]), words[1]
            at = REC + r * REC_SIZE
            o.o.write(at, bytes(REC_SIZE))
            if m == 'n':
                o.put(root + RECORDS + 4 * r, 0)
            else:
                dev = at + DEVICE_AT
                o.put(dev, DEV_VT)
                o.o.write(dev + 0x4C, bytes([0 if m == 'p' else 1]))
                self.modes[dev] = m
                o.put(root + RECORDS + 4 * r, at)
            return '-', [], False
        if kind == 'lzdev':
            o.o.write(ZDEV + 0x4C, bytes([0 if words[0] == 'p' else 1]))
            self.modes[ZDEV] = words[0]
            return '-', [], False
        if kind == 'lany':
            o.o.write(o.u32(root + ANY) + 0x4C, bytes([int(words[0], 16)]))
            return '-', [], False
        if kind == 'lfill':
            heap, k = o.u32(root + SLOTS), int(words[0], 16)
            room = o.call(ROOM, [heap, 4])
            if room > k:
                o.call(NEW_IN, [room - k, heap, 4])
            return '%x' % o.call(ROOM, [heap, 4]), [], False
        if kind in ('lhold', 'lrel'):
            heap = o.u32(root + SLOTS)
            if kind == 'lhold':
                self.held = o.call(NEW_IN, [int(words[0], 16), heap, 4])
            else:
                o.call(DELETE, [self.held])
                self.held = 0
            return '%x' % o.call(ROOM, [heap, 4]), [], False
        if kind == 'lbuf':
            self.buf = o.call(NEW_IN, [int(words[0], 16), o.u32(root + SLOTS), 4])
            if self.buf:
                o.o.write(self.buf, bytes(int(words[0], 16)))
            return self._buf(self.buf), [], False
        if kind == 'lread':
            self.read = words[0]
            return '-', [], False
        if kind == 'lmount':
            i = self.mounted
            self.mounted += 1
            dev = MDEV + i * MDEV_SIZE
            o.o.write(dev, bytes(MDEV_SIZE))
            o.o.write(dev, struct.pack('<I', DEV_VT))
            o.put(dev + 0x18, dev)
            o.o.write(dev + 0x20, struct.pack('<3I', FIXED_32, dev + 0x2C, 0x20))
            o.o.write(dev + 0x4C, bytes([int(words[1], 16)]))
            self._string(ARG, words[0] if words[0] != '-' else '', NAME)
            o.call(MOUNT, [o.u32(FDM), dev, ARG])
            return 'v%d' % i, [], False
        if kind == 'ldefault':
            d = words[0]
            mgr = o.u32(FDM)
            o.put(mgr + 0x1C, 0 if d == '0' else (o.u32(mgr + 0x20) if d == 'main' else MDEV + int(d[1:]) * MDEV_SIZE))
            return '-', [], False
        if kind == 'fload':
            k, path, dev, h, h2, al, lal, buf = words[:8]
            devices = {'0': 0, 'any': o.u32(root + ANY), 'z': ZDEV}
            if dev in devices:
                device = devices[dev]
            elif dev[0] == 'v':
                device = MDEV + int(dev[1:]) * MDEV_SIZE
            elif dev[0] == 'a':   # boot record r's archive device (+0xE4), the record made by 'brec'
                rec = o.u32(root + RECORDS + 4 * int(dev[1:]))
                device = rec + 0xE4 if rec else 0
            else:
                device = REC + int(dev[1:]) * REC_SIZE + DEVICE_AT
            heap = {'r': o.u32(root + SLOTS), '0': 0}
            self._string(ARG + 0x2C, 'World', ARCH)   # first: a long path runs on over it
            self._string(ARG, path if path != '-' else '', PATH)
            size = int(words[8], 16) if len(words) > 8 else 0x66
            o.o.write(ARG + 8, struct.pack('<9I', heap[h], heap[h2], int(al, 16), int(lal, 16),
                                           self.buf if buf == 'b' else 0, size, 0, device, 0x77))
            o.o.write(ARG + 0x34, bytes([7, 4, 0, 0, 0]))
            self.log = []
            fac = FACTORIES + 4 * 'nbcd'.index(k)
            got = self._watched(lambda: o.call(LOADER, [fac, ARG]))
            if got:
                self.last = got
            return self._answer(self._res(got), got), [], False
        if kind == 'lnew':
            k, h, al = words[:3]
            fac = FACTORIES + 4 * 'nbcd'.index(k)
            maker = o.u32(FACTORY_VTS[k] + 0x1C)
            heap = o.u32(root + SLOTS) if h == 'r' else 0
            current = len(words) > 3
            if current:
                prev = o.call(0x0010983C, [0, o.u32(root + SLOTS)])   # the heap in r1
            got = self._watched(lambda: o.call(maker, [fac, heap, int(al, 16)]))
            if current:
                o.call(0x0010983C, [0, prev])
            if got:
                self.last = got
            return self._answer(self._res(got), got), [], False
        if kind == 'bfile':   # the last resource's bytes as the file the .bch operations prepare
            self.bch_file = (o.u32(self.last + 0x14), o.u32(self.last + 0x18)) if self.last else (0, 0)
            return '-', [], False
        if kind == 'bpoke':   # a byte of the file changed
            o.o.write(self.bch_file[0] + int(words[0], 16), bytes([int(words[1], 16)]))
            return '-', [], False
        if kind == 'bflag':   # what the last load was given (0x0070BC20, 0x0070BC21)
            o.o.write(0x0070BC20, bytes([int(words[0], 16), int(words[1], 16)]))
            return '-', [], False
        if kind == 'bmgr':   # the render manager's default shader (+0xB0) or LUT file (+0xB4): the last resource
            v = 0 if len(words) > 1 and words[1] == '0' else self.last
            o.o.write(o.u32(RENDER_MGR) + (0xB0 if words[0] == 's' else 0xB4), struct.pack('<I', v))
            return '-', [], False
        if kind == 'bfall':   # the resource at 0x0070BC24
            o.o.write(MODEL_FALLBACK, struct.pack('<I', self.last if int(words[0], 16) else 0))
            return '-', [], False
        if kind == 'bmap':    # the object at 0x0070C8E0: none (0), with no +0x7728 (1), with the last resource (2)
            n = int(words[0], 16)
            o.o.write(MAP, bytes(MAP_SIZE))
            if n == 2:
                o.o.write(MAP + 0x7728, struct.pack('<I', self.last))
            o.o.write(MAP_PTR, struct.pack('<I', MAP if n else 0))
            return '-', [], False
        if kind == 'ctex':
            i, w = (int(v, 16) for v in words)
            o.o.write(TEX_OUT, struct.pack('<5I', *[0xAAAAAAAA] * 5))
            r = o.call(TEXTURE_IMAGE, [0 if w & 1 else TEX_OUT, 0 if w & 2 else TEX_OUT + 4,
                                       0 if w & 4 else self.bch_file[0], i])
            return ','.join('%x' % v for v in (r,) + struct.unpack('<5I', o.o.read(TEX_OUT, 20))), [], False
        if kind == 'atex':
            k, n, there = int(words[0], 16), int(words[1], 16), [int(w) for w in words[2:]]
            anim = o.u32(o.u32(self.last + 0xDC) + 4 * k)
            data = TEX_OUT + 8
            o.o.write(TEX_OUT, struct.pack('<2I', data, n) + b''.join(struct.pack('<I', 0x5A5A5A5A * v) for v in there))
            r = o.call(BIND_TEXTURES, [TEX_OUT, o.u32(anim), o.u32(o.u32(anim + 4) + 4)])
            got = struct.unpack('<%dI' % n, o.o.read(data, 4 * n))
            return ','.join(['%x' % r] + ['m' if v == 0x5A5A5A5A else '%x' % v for v in got]), [], False
        if kind == 'cfull':
            res, (file, size) = self.last, self.bch_file
            heap = 0 if words and words[0] == '0' else o.u32(root + SLOTS)
            before = self._used()
            self.watch.clear()
            self.watch.start()
            self.orig.rom.watch = self.watch
            try:
                o.call(0x0023480C, [res, file, size, heap])
            finally:
                self.watch.stop()
                self.orig.rom.watch = None
            pieces = sorted(b for b in self._used() if b[0] == res or b not in before)
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '-', [], False
        if kind in ('bcreate', 'bsetup', 'bfull', 'bmodels', 'brel'):
            bch, (file, size) = self.last, self.bch_file
            fixed = lambda: {bch, file, o.u32(bch + 0xC4), o.u32(bch + 0xE4 + 0x18), o.u32(bch + 0xE4 + 0x1C),
                             o.u32(bch + 0x108)} - {0}
            before = self._used()
            self.watch.clear()
            self.watch.start()
            self.orig.rom.watch = self.watch
            try:
                if kind == 'bcreate':   # create_, up to its call of 0x003FCCF8
                    heap = 0 if words and words[0] == '0' else o.u32(root + SLOTS)
                    o.call_until(0x00233F4C, 0x003FCCF8, [bch, file, size, heap])
                    answer = '-'
                elif kind == 'bsetup':  # 0x003FCCF8 (the shader set-up 0x003FC8DC with it)
                    answer = '%x' % o.call(0x003FCCF8, [o.u32(bch + 0xC4), file, bch + 0xE4])
                elif kind == 'brel':    # 0x003FD0C8 on the resource's prepared file, as its delete calls it
                    if words:           # 'brel v': as the class's slot +0x20 does, from the resource
                        o.call(o.u32(o.u32(bch) + 0x20), [bch])
                        answer = '-'
                    else:
                        answer = '%x' % o.call(0x003FD0C8, [o.u32(bch + 0xC4)])
                elif kind == 'bfull':   # all of create_
                    heap = 0 if words and words[0] == '0' else o.u32(root + SLOTS)
                    o.call(0x00233F4C, [bch, file, size, heap])
                    answer = '-'
                else:                   # create_'s walk of the models, 0x0023437C up to 0x00234448
                    o.call_until(o.o.stub(MODELS_STUB, slot=SLOT_MODELS), 0x00234448, [bch + 0xE4, bch])
                    answer = '-'
            finally:
                self.watch.stop()
                self.orig.rom.watch = None
            pieces = [b for b in self._used() if b[0] in fixed() or b not in before]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [], False
        if kind == 'mworld':
            k = int(words[0], 16)
            o.o.write(MWORLD, bytes(0x80))
            o.o.write(MWORLD + 0x40 + 0x23, bytes([int(words[1], 16) if len(words) > 1 else 0]))
            o.o.write(MWORLD + 0x40 + 0x2C, struct.pack('<2f', 0.25, 0.75))
            o.o.write(MWORLD, struct.pack('<2I', MWORLD + 0x40 if k == 2 else 0, WORLD_E0))
            o.o.write(WORLD_PTR, struct.pack('<I', MWORLD - 0x3DBDC if k else 0))
            return '-', [], False
        if kind == 'mbb18':
            k, n = int(words[0], 16), int(words[1], 16) if len(words) > 1 else 0
            o.o.write(MBB18, bytes(0x40))
            o.o.write(MBB18 + 0x34, struct.pack('<I', 0xABCD0000 | n))
            o.o.write(MBB18 + 0x10 + 0x14, struct.pack('<I', MBB18 + 0x30 if k >= 3 else 0))
            o.o.write(MBB18, struct.pack('<I', MBB18 + 0x10 if k >= 2 else 0))
            o.o.write(BB18_PTR, struct.pack('<I', MBB18 - 0xF74 if k else 0))
            return '-', [], False
        if kind == 'mmode':
            o.o.write(SHADOW_MODE, struct.pack('<i', int(words[0])))
            return '-', [], False
        if kind == 'minst':
            t, m, own, layer, flags = (int(w, 16) for w in words[:5])
            model = source = 0
            if words[5] == 'i':
                source = self.instance
            elif words[5] != 'n':
                bch = self.last
                model = o.u32(o.u32(bch + 0xD0) + 4 * int(words[5], 16))
            names = [w if w != '-' else '' for w in (words[6:8] + ['-', '-'])[:2]] if words[5] == 'n' else ['', '']
            extras = words[8 if words[5] == 'n' else 6:]
            o.o.write(MARG, bytes(0x40))
            for i, text in enumerate(names):
                if text.startswith('='):   # the last file's model k's own name (its record's +0x84)
                    k = int(text[1:], 16)
                    named = o.u32(o.u32(self.last + 0xD0) + 4 * k)
                    o.o.write(MARG + 8 * i, struct.pack('<2I', SAFE_STRING, o.u32(o.u32(named + 8) + 0x84)))
                else:
                    self._string(MARG + 8 * i, text, MNAMES + 0x80 * i)
            o.o.write(MARG + 0x10, struct.pack('<2I', model, source))
            if 'k' in extras:
                o.o.write(MARG + 0x30, struct.pack('<I', o.u32(self.instance + 0x24)))
            if 'h' in extras:
                o.o.write(MARG + 0x28, struct.pack('<I', o.u32(root + SLOTS)))
            if 'H' in extras:
                o.o.write(MARG + 0x2C, struct.pack('<I', o.u32(root + SLOTS + SLOT_SIZE)))
            if 's' in extras:
                o.o.write(MARG + 0x34, struct.pack('<I', o.u32(self.instance + 0x20)))
            o.o.write(MARG + 0x18, struct.pack('<IBB', flags, t, m))
            o.o.write(MARG + 0x38, bytes([own, layer]))
            fixed = {o.u32(SINGLETON_PTR), o.u32(HOLDER_PTR)} - {0}
            before = self._used()
            self.watch.clear()
            self.watch.start()
            prev = o.call(0x0010983C, [0, o.u32(root + SLOTS)])   # the heap in r1
            try:
                got = o.call(MAKE_INSTANCE, [MARG])
            finally:
                self.watch.stop()
                o.call(0x0010983C, [0, prev])
            fixed.add(o.u32(got + 0x50))   # the model's block, made before (given, the source's or found by name)
            used = self._used()
            if t == 2:   # type 2 also writes in blocks made before: the model's file (its record, +0x08) and its states
                written = self.watch.written
                for p in (o.u32(o.u32(got + 0x50) + 8), o.u32(o.u32(got + 0x20))):
                    holders = [b for b in used if b[0] <= p < b[0] + b[1]]
                    if holders:   # the innermost block (heaps are blocks of their parents too)
                        at, size = min(holders, key=lambda b: b[1])
                        if any(a in written for a in range(at, at + size)):
                            fixed.add(at)
            pieces = [b for b in used if b[0] in fixed or b not in before]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            self.instance = got
            o.o.write(MATT, bytes(0x80))
            return '%x' % got, [], False
        if kind == 'mattflag':   # test attachment k's +0x38 (attached) set to v (not compared)
            o.o.write(MATT + 0x40 * int(words[0], 16) + 0x38, bytes([int(words[1], 16)]))
            return '-', [], False
        if kind == 'mflags':   # the last instance's +0x164 set (not compared)
            o.o.write(self.instance + 0x164, struct.pack('<I', int(words[0], 16)))
            return '-', [], False
        if kind == 'mcount':   # the render holder's half h's count of its array a (1 or 2) set to n (not compared)
            h, a, n = (int(w, 16) for w in words)
            half = o.u32(HOLDER_PTR) + 0x10 + 0x5C1C * h
            o.o.write(half + (0x80 if a == 1 else 0x160C), struct.pack('<I', n))
            return '-', [], False
        if kind == 'mtwin':   # 'mtwin 1' keeps the last instance's meshes (+0x5C); 'mtwin 0 [n]' makes its +0x68 them,
            if words[0] == '1':   # their count n when given (not compared)
                self.twin = bytes(o.o.read(self.instance + 0x5C, 0xC))
            else:
                o.o.write(self.instance + 0x68, self.twin)
                if len(words) > 1:
                    o.o.write(self.instance + 0x68, struct.pack('<I', int(words[1], 16)))
            return '-', [], False
        if kind == 'mnomesh':   # the last instance's count of meshes (+0x5C) made 0 (not compared)
            o.o.write(self.instance + 0x5C, b'\0' * 4)
            return '-', [], False
        if kind == 'mtake':   # the render holder's half h's first-array entry i taken (+0x6C set), and its count (not compared)
            h, i = int(words[0], 16), int(words[1], 16)
            half = o.u32(HOLDER_PTR) + 0x10 + 0x5C1C * h
            o.o.write(half + 0x8C + 0x70 * i + 0x6C, b'\1')
            if o.u32(half + 0x80) <= i:
                o.o.write(half + 0x80, struct.pack('<I', i + 1))
            return '-', [], False
        if kind in ('mbox', 'mcull'):   # the last instance's slot in half h, mesh m (resload_ops.cpp says the words)
            v = [int(w, 16) for w in words]
            half = o.u32(HOLDER_PTR) + 0x10 + 0x5C1C * v[0]
            slot = o.u32(self.instance + 0x13C)
            e = half + 0x8C + 0x70 * (slot if o.u32(half + 0x80) > slot else 0)
            boxes = o.u32(e + 8) + 8 * v[1]
            if kind == 'mbox':   # not compared
                o.o.write(o.u32(boxes) + 0x18 * v[2], struct.pack('<6I', *v[3:9]))
                return '-', [], False
            view = struct.pack('<30I', *v[4:34]) + bytes([v[2], v[3]]) + bytes(6)
            o.o.write(MVIEW, view)
            rec = o.u32(o.u32(self.instance + 0x50) + 8)
            mesh = o.u32(rec + 0x40) + 0x38 * v[1]
            self.mwatch.clear()
            self.mwatch.start()
            try:
                o.call(CULL_MESH, [mesh, o.u32(e) + 12 * v[1], boxes, MVIEW])
            finally:
                self.mwatch.stop()
            written = sorted(self.mwatch.written)
            pieces = [b for b in self._used() if any(b[0] <= a < b[0] + b[1] for a in written)]
            pieces = [b for b in pieces if not any(c != b and b[0] <= c[0] and c[0] + c[1] <= b[0] + b[1]
                                                   for c in pieces)]
            o.bl = block_compare.blocks_line(o.o, self.mwatch, pieces)
            return '-', [], False
        if kind == 'mgive':   # the render holder's half h's first-array entry i given back: +0x6C cleared, +0x6D set
            h, i = int(words[0], 16), int(words[1], 16)
            half = o.u32(HOLDER_PTR) + 0x10 + 0x5C1C * h
            o.o.write(half + 0x8C + 0x70 * i + 0x6C, b'\0\1')
            return '-', [], False
        if kind == 'mfree':   # the render holder's half h's shadow slot i let go (its +0x34 cleared)
            h, i = int(words[0], 16), int(words[1], 16)
            entries = o.u32(o.u32(HOLDER_PTR) + 0x10 + 0x5C1C * h + 0x1614)
            o.o.write(entries + 0x38 * i + 0x34, b'\0')
            return '-', [], False
        if kind == 'mlayer':   # +0x154 set to bits a (not compared), then the layer set to l: slot +0x10's writes
            o.o.write(self.instance + 0x154, struct.pack('<I', int(words[1], 16)))
            kind, words = 'mlayer_', words[:1]
        if kind in ('mshow', 'mattach', 'mword', 'mslot', 'mclaim', 'mlist', 'mdel', 'mlayer_'):
            args = [int(w, 16) for w in words]
            if kind == 'mattach':
                args = [args[1], MATT + 0x40 * args[0]]
            self.mwatch.clear()
            self.mwatch.start()
            try:
                if kind == 'mlist':   # a walk over the draw lists: k on [index]
                    walk = {1: 0x004CE4C8, 2: 0x004CF864, 3: 0x004CF294, 4: 0x004CF118}[args[0]]
                    extra = [args[2] if len(args) > 2 else -1] if args[0] <= 2 else []
                    got = o.call(walk, [self.instance] + [a & 0xFFFFFFFF for a in [args[1]] + extra])
                elif kind == 'mdel':   # the destructor (slot +0x00)
                    got = o.call(0x004D0A60, [self.instance])
                elif kind in ('mslot', 'mclaim'):   # n times: the render singleton's pool slot, the holder's shadow slot
                    fn, owner = (TAKE_SLOT, SINGLETON_PTR) if kind == 'mslot' else (CLAIM_SLOT, HOLDER_PTR)
                    for _ in range(args[0]):
                        got = o.call(fn, [o.u32(owner), self.instance])
                elif kind == 'mlayer_':   # the instance's slot +0x10
                    got = o.call(o.u32(o.u32(self.instance) + 0x10), [self.instance] + args)
                else:
                    fn = {'mshow': SHOW, 'mattach': ATTACH, 'mword': STATE_WORD}[kind]
                    got = o.call(fn, [self.instance] + args)
            finally:
                self.mwatch.stop()
            written = sorted(self.mwatch.written)
            pieces = [b for b in list(self._used()) + [(MATT, 0x40), (MATT + 0x40, 0x40)]
                      if any(b[0] <= a < b[0] + b[1] for a in written)]
            # a heap's memory is a block of its parent's: only the innermost blocks written in are listed
            pieces = [b for b in pieces if not any(c != b and b[0] <= c[0] and c[0] + c[1] <= b[0] + b[1]
                                                   for c in pieces)]
            o.bl = block_compare.blocks_line(o.o, self.mwatch, pieces)
            return ('%x' % got) if kind in ('mword', 'mslot', 'mclaim') else '-', [], False
        if kind == 'ldel':
            p = self.last
            self.last = 0
            if p:
                o.call(o.u32(o.u32(p) + 0xC), [p])
                self.made.pop(p, None)
            return '-', [], False
        if kind in ('lidx', 'ldrive', 'lnodrive', 'lfrom'):
            self._string(ARG, words[0] if words[0] != '-' else '', PATH)
            if kind == 'lidx':
                if words[1] == '=':
                    o.o.write(ARG + 8, struct.pack('<2I', SAFE_STRING, PATH))
                else:
                    self._string(ARG + 8, words[1] if words[1] != '-' else '', NAME)
                return '%x' % o.call(FIND_INDEX, [ARG, ARG + 8], budget=50_000_000), [], False
            if kind == 'lfrom':
                o.o.write(OUT, struct.pack('<3I', FIXED_256, OUT + 0xC, 0x100))
                o.o.write(OUT + 0xC, b'Q' * 0xFF + b'\0')
                got = o.call(FROM_PATH, [o.u32(FDM), ARG, OUT if words[1] == '1' else 0])
                return '%s|%s' % (self._device(got), o.o.read(OUT + 0xC, 0x100).hex()), [], False
            n, vt = (0x20, FIXED_32) if kind == 'ldrive' else (0x100, FIXED_256)
            o.o.write(OUT, struct.pack('<3I', vt, OUT + 0xC, n))
            o.o.write(OUT + 0xC, b'Q' * (n - 1) + b'\0')
            got = o.call(GET_DRIVE if kind == 'ldrive' else REMOVE_DRIVE, [OUT, ARG], budget=50_000_000)
            return '%x|%s' % (got if kind == 'ldrive' else 0, o.o.read(OUT + 0xC, n).hex()), [], False
        if kind == 'rq':
            o.rom.op(words)
            return '-', [], False
        if kind[0] == 'c' and kind in OPS:
            return self._device_op(kind, words)
        if kind == 'lload':
            q, fac, dev, h, h2 = words[:5]
            b34, b35, b37, b38 = (int(w, 16) & 0xFF for w in words[5:9])
            path = words[9] if len(words) > 9 else ''
            arch = words[10] if len(words) > 10 else 'World'
            self.result = 0 if q == 'n' else RES + int(q) * RES_SIZE
            devices = {'0': 0, 'any': o.u32(root + ANY), 'z': ZDEV}
            device = devices[dev] if dev in devices else REC + int(dev[1:]) * REC_SIZE + DEVICE_AT
            heap = {'r': o.u32(root + SLOTS), '0': 0}
            self._string(ARG, path, PATH)
            self._string(ARG + 0x2C, arch, ARCH)
            buf, size = (0, int(words[11], 16)) if len(words) > 11 else (0x55, 0x66)
            o.o.write(ARG + 8, struct.pack('<9I', heap[h], heap[h2], 0x20, 0x80, buf, size,
                                           FACTORY if fac == 's' else 0, device, 0x77))
            o.o.write(ARG + 0x34, bytes([b34, b35, 0xF, b37, b38]))
            self.log = []
            got = self._watched(lambda: o.call(LOAD, [root, ARG], budget=50_000_000))
            return self._answer(self._res(got), got), [], False
        if kind == 'lfind':
            self._string(ARG, words[0], NAME)
            got = o.call(FIND, [root, ARG, int(words[1], 16)])
            return self._answer(self._res(got), got), [], False
        if kind == 'ldev':
            self._string(ARG, words[0], NAME)
            self.log = []
            got = o.call(FIND_DEVICE, [root, ARG, int(words[1], 16)])
            return self._answer(self._device(got)), [], False
        return '-', [], False

    def _dev(self, name):
        o = self.orig
        anyd = o.u32(self._root() + ANY)
        return {'any': anyd, 'ctr': o.u32(o.u32(anyd + 0x58)) if anyd else 0, 'main': o.u32(o.u32(FDM) + 0x20),
                '0': 0}[name]

    def _read_answer(self, got, n):
        o = self.orig
        crc = binascii.crc32(o.o.read(RBUF, n)) if 0 < n <= RBUF_SIZE else 0
        return '%x|%x|%08x' % (got, o.u32(WORDS), crc)

    def _device_op(self, kind, words):
        o = self.orig
        ctr = self._dev('ctr')
        if kind == 'cex':
            self._string(ARG, words[0] if words[0] != '-' else '', PATH)
            o.o.write(WORDS, b'\x55')
            got = o.call(IS_EXIST, [self._dev(words[1]), WORDS, ARG])
            return '%x|%02x' % (got, o.o.read(WORDS, 1)[0]), [], False
        if kind == 'cfind':
            self._string(ARG, words[0] if words[0] != '-' else '', PATH)
            return self._device(o.call(FIND_SUB, [self._dev('any'), ARG])), [], False
        if kind == 'cavail':
            return '%x' % o.call(AVAILABLE, [self._dev(words[0])]), [], False
        if kind == 'cperm':
            o.o.write(self._dev(words[0]) + 0x4C, bytes([int(words[1], 16)]))
            return '-', [], False
        if kind == 'copen':
            self._string(ARG, words[0] if words[0] != '-' else '', PATH)
            o.o.write(HANDLE, bytes(0x40))
            o.put(HANDLE, HANDLE_VT)
            got = o.call(o.u32(o.u32(ctr) + 0x2C), [ctr, HANDLE, ARG, int(words[1], 16)])
            o.put(HANDLE + 0x10, got)
            o.put(HANDLE + 0x14, ctr)
            return '%s|%x|%d' % (self._device(got), o.u8(HANDLE + 0x34), 1 if o.u32(HANDLE + 0x20) else 0), [], False
        if kind == 'chd':
            o.put(HANDLE + 0x10, self._dev(words[0]))
            return '-', [], False
        if kind == 'csize':
            o.put(WORDS, 0xAAAAAAAA)
            got = o.call(o.u32(o.u32(ctr) + 0x48), [ctr, WORDS, HANDLE])
            return '%x|%x' % (got, o.u32(WORDS)), [], False
        if kind in ('cread', 'ctry'):
            n = int(words[0], 16)
            o.o.write(RBUF, b'\xEE' * RBUF_SIZE)
            o.put(WORDS, 0xAAAAAAAA)
            if kind == 'cread':
                got = o.call(o.u32(o.u32(ctr) + 0x34), [ctr, WORDS if words[1] == '1' else 0, HANDLE, RBUF, n])
            else:
                o.put(HANDLE + 0x38, int(words[1], 16))
                f = words[2]
                got = o.call(TRY_READ, [ctr, 0 if 'o' in f else WORDS, 0 if 'h' in f else HANDLE,
                                        0 if 'b' in f else RBUF, n])
            return self._read_answer(got, n), [], False
        if kind == 'cclose':
            return '%x' % o.call(o.u32(o.u32(ctr) + 0x30), [ctr, HANDLE]), [], False
        if kind == 'cdrop':
            o.call(HANDLE_DTOR, [HANDLE])
            return '%s|%s' % (self._device(o.u32(HANDLE + 0x10)), self._device(o.u32(HANDLE + 0x14))), [], False
        if kind == 'cload':
            path, dev, buf, size, h, al, div = words[:7]
            self._string(LARG, path if path != '-' else '', PATH)
            heap = o.u32(self._root() + SLOTS) if h == 'r' else 0
            o.o.write(LARG + 8, struct.pack('<8I', self.buf if buf == 'b' else 0, int(size, 16), heap, int(al, 16),
                                            int(div, 16), 0xAAAAAAAA, 0xAAAAAAAA, 0xBB))
            d = self._dev(dev.lstrip('!'))
            fn = o.u32(o.u32(d) + 0x28) if dev[0] == '!' else TRY_LOAD
            got = self._watched(lambda: o.call(fn, [d, LARG]))
            read, roundup, unload = struct.unpack('<2IB', o.o.read(LARG + 0x1C, 9))
            crc = binascii.crc32(o.o.read(got, read)) if got and read <= 0x400000 else 0
            label = '0' if not got else 'b' if got == self.buf else 'n'
            return '%s|%x|%x|%02x|%08x' % (label, read, roundup, unload, crc), [], False
        return '-', [], False
