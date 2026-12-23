"""The boot records' archives (src/game/sead/archive_res.h, docs/file-devices.md "The boot archives") on the original's
side of startup_run.py: a record made by 'brec' (startup_boot.py) is read back field by field, its archive's lookups
and its "arc" device's slots are called alone, and the SZS decompressor's stream decoder (0x004929F0) and the SARC
reader (0x00493408) are run on bytes the case gives. archive_ops.cpp runs the same on ours.

  'arinfo i [n]'    boot record i's words: whether the archive was read (+0x24), the bytes' size, room and flags, the
                    archive's tables as offsets into its bytes, the count and byte order, the root's two bytes, the
                    name, the device's access, drive and archive, and the CRC-32 of the bytes (of the first n:
                    the rest of a stream cut short is what the heap had there)
  'arid i path'     0x004935EC on record i's archive: the entry
  'arfile i id o'   0x00493584: the bytes (an offset into the archive's, 'z' none) and, with o 1, the place it gives
                    (aaaaaaaa where it writes nothing)
  'arget i path o'  0x004933C4, answered as 'arfile'
  'arex i path'     the device's slot +0x4C (0x00494310): what it returns and the byte (55 when it writes none)
  'aropen i path'   the device's slot +0x2C (0x004943FC) into a fresh handle (HANDLE): the device it gives, then the
                    handle's bytes (an offset), place and position
  'arread n o'      the slot +0x34 (0x0049448C) of the device last opened, n bytes into RBUF, with a place for the count
                    (o 1) or none: what it returns, the count, the CRC-32 of RBUF's first n bytes and the position
  'arsize [h]'      the slot +0x48 (0x004942DC) on the handle (h 0: none): what it returns and the size
  'arload i path b h'  the slot +0x28 (0x00494374) with a read's argument: b 1 RBUF as its buffer, h 1 the root heap
                    as its heap: the bytes (an offset 'a' into the archive's, 'r' RBUF, 'n' a block it made, with the
                    CRC-32 of the bytes read) and the words it gives back
  'arnull i'        record i's device given no archive (+0x50 cleared)
  'aravail d'       0x0057D224 on device d (main, ctr, arc<i>)
  'arnew i'         a record made by the archive factory's slot +0x1C (0x006894D0) in the root heap at 0x80, its
                    number byte (+0xE1) set to i; 'arxdel' its destructor (0x0025C204): the root's table after
  'ardel i'         the record's destructor (0x0025C204): the root's table after
  'armount i d'     record i's device mounted in the file-device manager (0x0010D638) under "arc"; d 1 also made the
                    manager's default device
  'armopen path'    the file-device manager's open (0x0048E59C) into a fresh handle: the device it gives (a label: main,
                    ctr, arc<i>, 0) and the handle's two devices
  'armread n'       the handle's read (0x0048A1AC) of n bytes into RBUF: the count and the CRC-32
  'armopen0 path'   the same with no handle
  'armhd d'         the handle's device (+0x10) set to d; 'armperm d p' device d's access byte (+0x4C) set to p
  'armex path d'    0x00489CE0 on device d: what it returns and the byte (55 when it writes none)
  'armsize d h s'   0x00489CB0 on device d with the handle (h 0: none) and a place for the size (s 0: none): what it
                    returns and the size; 'armclose d [h]' 0x0048A08C on device d (h 0: no handle): what it returns and
                    the handle's two devices after
A path '@null' is a SafeString whose text pointer is null.
  'arsarc hex'      0x00493408 on a SARC reader of the test's own (zero but its byte order, 1) given the bytes hex at
                    SARC ('0': none): what it returns and the reader's words (offsets into the bytes)
  'arsid path', 'arsfile id o'  0x004935EC and 0x00493584 on that reader
  'arszs force sizes hex'  0x004929F0 on a fresh context (the output at DEST, 0x1000 zero bytes before it, its unpacked
                    size forced to `force`), fed the bytes hex in pieces of the sizes given (comma-separated, '*' the
                    rest) until one answers 0 or less: each answer, then the context's words and the bytes made
"""
import binascii
import struct

import arm_original

OPS = ('arinfo', 'arid', 'arfile', 'arget', 'arex', 'aropen', 'arread', 'arsize', 'arload', 'arnull', 'ardel',
       'aravail', 'arnew', 'arxdel', 'armount', 'armopen', 'armopen0', 'armhd', 'armperm', 'armex', 'armread',
       'armsize', 'armclose', 'arsarc', 'arsid', 'arsfile', 'arszs')
ROOT_PTR, FILE_MGR = 0x00712538, 0x00714F90
SAFE_STRING = 0x006F5988
ENTRY_ID, FILE_FAST, FILE_IMPL, PREPARE, STREAM = 0x004935EC, 0x00493584, 0x004933C4, 0x00493408, 0x004929F0
EXISTS, OPEN, READ, SIZE, LOAD = 0x00494310, 0x004943FC, 0x0049448C, 0x004942DC, 0x00494374
RECORD_DTOR, MOUNT, FACTORY, AVAILABLE, IS_EXIST = 0x0025C204, 0x0010D638, 0x006894D0, 0x0057D224, 0x00489CE0
MGR_OPEN, HANDLE_READ, TRY_SIZE, TRY_CLOSE = 0x0048E59C, 0x0048A1AC, 0x00489CB0, 0x0048A08C
AT = arm_original.HEAP + 0x380000   # apart from the other modules' areas
PATH, NAME, HANDLE, ARG, OUT, OBJ, CTX = AT, AT + 0x200, AT + 0x240, AT + 0x280, AT + 0x2C0, AT + 0x300, AT + 0x380
RBUF, RBUF_SIZE = AT + 0x1000, 0x8000
SARC, SARC_SIZE = AT + 0x9000, 0x10000
DEST, DEST_SIZE = AT + 0x1A000, 0x40000   # with 0x1000 bytes before it zero
SRC = AT + 0x5B000                      # up to 0x10000 bytes
LONG_SARC, LONG_PATH = arm_original.HEAP + 0x200000, arm_original.HEAP + 0x280000   # up to 0x80000 bytes each
UNWRITTEN = 0xAAAAAAAA


class Archive:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.reset()

    def reset(self):
        self.device = 0   # the device 'aropen' last opened with
        self.new = 0      # the record 'arnew' made

    def _record(self, i):
        o = self.orig
        root = o.u32(ROOT_PTR)
        return o.u32(root + 0x1FD4 + 4 * i) if root and 0 <= i < 7 else 0

    def _string(self, at, text):
        """A SafeString at `at` over `text`, its characters at at + 8 ('@null': a null pointer)."""
        o = self.orig
        o.o.write(at + 8, text.encode() + b'\0')
        o.o.write(at, struct.pack('<II', SAFE_STRING, 0 if text == '@null' else at + 8))
        return at

    def _label(self, d):
        o = self.orig
        if not d:
            return '0'
        mgr = o.u32(FILE_MGR)
        main = o.u32(mgr + 0x20) if mgr else 0
        if d == main:
            return 'main'
        if main and d == o.u32(main + 0x50):
            return 'ctr'
        for i in range(7):
            r = self._record(i)
            if r and d == r + 0xE4:
                return 'arc%d' % i
        return 'x'

    def _device(self, label):
        o = self.orig
        mgr = o.u32(FILE_MGR)
        main = o.u32(mgr + 0x20) if mgr else 0
        if label == 'main':
            return main
        if label == 'ctr':
            return o.u32(main + 0x50)
        if label.startswith('arc'):
            r = self._record(int(label[3:]))
            return r + 0xE4 if r else 0
        return 0

    def _fresh_handle(self):
        self.orig.o.write(HANDLE, bytes(0x40))

    def _offset(self, p, base):
        return 'z' if not p else '%x' % ((p - base) & 0xFFFFFFFF)

    def _file(self, at, base, fn, args, with_info):
        o = self.orig
        o.o.write(OUT, struct.pack('<II', UNWRITTEN, UNWRITTEN))
        got = o.call(fn, [at] + args + [OUT if with_info else 0])
        start, length = struct.unpack('<II', o.o.read(OUT, 8))
        return '%s,%x,%x' % (self._offset(got, base), start, length)

    def _tables(self, at, base):
        o = self.orig
        w = struct.unpack('<6I', o.o.read(at + 0x28, 24))
        return 'e%x,h%s,t%s,n%s,c%x,y%s,b%s,o%x' % (o.u8(at + 0x24), self._offset(w[0], base), self._offset(w[1], base),
                                                    self._offset(w[2], base), w[3], self._offset(w[4], base),
                                                    self._offset(w[5], base), o.u8(at + 0x40))

    def op(self, kind, rest):
        o = self.orig
        words = rest.split()
        heaps = [o.root()]
        if kind in ('arsarc', 'arsid', 'arsfile', 'arszs'):
            return self._own(kind, rest, words), heaps, False
        if kind.startswith('arm'):
            return self._mgr(kind, words), heaps, False
        if kind in ('arread', 'arsize'):
            return self._handle(kind, words), heaps, False
        if kind == 'aravail':
            return '%x' % o.call(AVAILABLE, [self._device(words[0])]), heaps, False
        if kind == 'arnew':
            res = o.call(FACTORY, [0, o.root(), 0x80])
            self.new = res - 0x10 if res else 0
            if self.new:
                o.o.write(self.new + 0xE1, bytes([int(words[0], 16)]))
            return '%x' % int(res != 0), heaps, False
        if kind == 'arxdel':
            o.call(RECORD_DTOR, [self.new])
            root = o.u32(ROOT_PTR)
            return ','.join('%x' % int(o.u32(root + 0x1FD4 + 4 * k) != 0) for k in range(7)), heaps, False
        i = int(words[0])
        r = self._record(i)
        if not r:
            return 'none', heaps, False
        res, dev = r + 0x10, r + 0xE4
        data = o.u32(res + 0x14)
        if kind == 'arinfo':
            size, room, flags = struct.unpack('<III', o.o.read(res + 0x18, 12))
            name = o.cstr(r + 0x60)
            n = min(size, int(words[1], 16)) if len(words) > 1 else size
            crc = binascii.crc32(o.o.read(data, n)) if data and size <= 0x4000000 else 0
            return ('%s,d%x,r%x,f%x,s%x,x%x,m%s,p%x,a%x,g%s,crc%08x'
                    % (self._tables(res, data), size, room, flags, o.u8(r + 0xE0), o.u8(r + 0xE1), name,
                       o.u8(dev + 0x4C), int(o.u32(dev + 0x50) == res), o.cstr(dev + 0x2C), crc)), heaps, False
        if kind == 'arid':
            return '%x' % o.call(ENTRY_ID, [res, self._string(PATH, ' '.join(words[1:]))]), heaps, False
        if kind == 'arfile':
            return self._file(res, data, FILE_FAST, [int(words[1], 16)], words[2] == '1'), heaps, False
        if kind == 'arget':
            return self._file(res, data, FILE_IMPL, [self._string(PATH, words[1])], words[2] == '1'), heaps, False
        if kind == 'arex':
            o.o.write(OUT, b'\x55')
            got = o.call(EXISTS, [dev, OUT, self._string(PATH, words[1])])
            return '%x,%x' % (got, o.u8(OUT)), heaps, False
        if kind == 'aropen':
            self._fresh_handle()
            self.device = dev
            path, handle = words[1], HANDLE if len(words) < 3 or words[2] != '0' else 0
            got = o.call(OPEN, [dev, handle, self._string(PATH, path), 0])
            p, start, length, pos = struct.unpack('<4I', o.o.read(HANDLE + 0x18, 16))
            return '%s,%s,%x,%x,%x' % (self._label(got), self._offset(p, data), start, length, pos), heaps, False
        if kind == 'arload':
            o.o.write(RBUF, b'\xEE' * RBUF_SIZE)
            buf = RBUF if words[2] == '1' else 0
            heap = o.root() if words[3] == '1' else 0
            self._string(PATH, words[1])
            o.o.write(ARG, struct.pack('<2I7I', SAFE_STRING, PATH + 8, buf, RBUF_SIZE if buf else 0, heap, 0, 0,
                                       UNWRITTEN, UNWRITTEN) + b'\x55\0\0\0')
            got = o.call(LOAD, [dev, ARG])
            read, room = struct.unpack('<II', o.o.read(ARG + 0x1C, 8))
            unload = o.u8(ARG + 0x24)
            if not got:
                where = 'z'
            elif got == RBUF:
                where = 'r'
            elif data <= got < data + o.u32(res + 0x18):
                where = 'a%x' % (got - data)
            else:
                where = 'n'
            crc = binascii.crc32(o.o.read(got, read)) if got and read <= 0x400000 else 0
            return '%s,%x,%x,%x,%08x' % (where, read, room, unload, crc), heaps, False
        if kind == 'arnull':
            o.put(dev + 0x50, 0)
            return '-', heaps, False
        if kind == 'ardel':
            o.call(RECORD_DTOR, [r])
            root = o.u32(ROOT_PTR)
            return ','.join('%x' % int(o.u32(root + 0x1FD4 + 4 * k) != 0) for k in range(7)), heaps, False
        raise self.fault('unknown op ' + kind)

    def _handle(self, kind, words):
        o = self.orig
        if kind == 'arread':
            n, with_count = int(words[0], 16), words[1] == '1'
            o.o.write(RBUF, b'\xEE' * RBUF_SIZE)
            o.put(OUT, UNWRITTEN)
            got = o.call(READ, [self.device, OUT if with_count else 0, HANDLE, RBUF, n])
            return '%x,%x,%08x,%x' % (got, o.u32(OUT), binascii.crc32(o.o.read(RBUF, min(n, RBUF_SIZE))),
                                      o.u32(HANDLE + 0x24))
        o.put(OUT, UNWRITTEN)
        got = o.call(SIZE, [self.device, OUT, 0 if words and words[0] == '0' else HANDLE])
        return '%x,%x' % (got, o.u32(OUT))

    def _mgr(self, kind, words):
        o = self.orig
        mgr = o.u32(FILE_MGR)
        if kind == 'armount':
            dev = self._device('arc' + words[0])
            o.call(MOUNT, [mgr, dev, self._string(NAME, 'arc')])
            if words[1] == '1':
                o.put(mgr + 0x1C, dev)
            return '-'
        if kind in ('armopen', 'armopen0'):
            self._fresh_handle()
            got = o.call(MGR_OPEN, [mgr, HANDLE if kind == 'armopen' else 0, self._string(PATH, words[0]), 0, 0])
            return '%s,%s,%s' % (self._label(got), self._label(o.u32(HANDLE + 0x10)), self._label(o.u32(HANDLE + 0x14)))
        if kind == 'armhd':
            o.put(HANDLE + 0x10, self._device(words[0]))
            return '-'
        if kind == 'armperm':
            o.o.write(self._device(words[0]) + 0x4C, bytes([int(words[1], 16)]))
            return '-'
        if kind == 'armex':
            o.o.write(OUT, b'\x55')
            got = o.call(IS_EXIST, [self._device(words[1]), OUT, self._string(PATH, words[0])])
            return '%x,%x' % (got, o.u8(OUT))
        if kind == 'armread':
            n = int(words[0], 16)
            o.o.write(RBUF, b'\xEE' * RBUF_SIZE)
            got = o.call(HANDLE_READ, [HANDLE, RBUF, n])
            return '%x,%08x' % (got, binascii.crc32(o.o.read(RBUF, min(n, RBUF_SIZE))))
        dev = self._device(words[0])
        if kind == 'armsize':
            o.put(OUT, UNWRITTEN)
            got = o.call(TRY_SIZE, [dev, 0 if words[2] == '0' else OUT, 0 if words[1] == '0' else HANDLE])
            return '%x,%x' % (got, o.u32(OUT))
        got = o.call(TRY_CLOSE, [dev, 0 if len(words) > 1 and words[1] == '0' else HANDLE])
        return '%x,%s,%s' % (got, self._label(o.u32(HANDLE + 0x10)), self._label(o.u32(HANDLE + 0x14)))

    def _own(self, kind, rest, words):
        o = self.orig
        if kind == 'arsarc':
            o.o.write(OBJ, bytes(0x44))
            o.o.write(OBJ + 0x40, b'\x01')
            data = 0
            if words[0] != '0':
                blob = bytes.fromhex(words[0])
                data = SARC
                if len(blob) > SARC_SIZE:   # one too long for the room there
                    data = LONG_SARC
                    o.o.write(data, blob)
                else:
                    o.o.write(SARC, blob + bytes(SARC_SIZE - len(blob)))
            self.sarc = data or SARC
            got = o.call(PREPARE, [OBJ, data])
            return '%x,%s' % (got, self._tables(OBJ, self.sarc))
        if kind == 'arsid':
            path = rest
            if rest.startswith('@at '):   # the text is the archive's own bytes from that offset on
                o.o.write(PATH, struct.pack('<II', SAFE_STRING, self.sarc + int(words[1], 16)))
                at = PATH
            elif len(rest) >= 0x100:
                at = self._string(LONG_PATH, path)
            else:
                at = self._string(PATH, path)
            return '%x' % o.call(ENTRY_ID, [OBJ, at], budget=50_000_000)
        if kind == 'arsfile':
            return self._file(OBJ, SARC, FILE_FAST, [int(words[0], 16)], words[1] == '1')
        force, sizes, blob = int(words[0], 16), words[1].split(','), bytes.fromhex(words[2])
        o.o.write(DEST - 0x1000, bytes(0x1000) + b'\xCC' * DEST_SIZE)
        o.o.write(SRC, blob)
        o.o.write(CTX, struct.pack('<IiIBBBBHH', DEST, 0, force, 0, 0, 0, 0, 0, 0x10))
        answers, at = [], 0
        for s in sizes:
            n = len(blob) - at if s == '*' else int(s, 16)
            got = o.call(STREAM, [CTX, SRC + at, n])
            got = got - (1 << 32) if got & 0x80000000 else got
            answers.append('%d' % got)
            at += n
            if got <= 0:
                break
        dest, count, f, mask, flags, high, step, dist, header = struct.unpack('<IiiBBBBHH', o.o.read(CTX, 20))
        made = dest - DEST
        return '%s|%x,%d,%d,%x,%x,%x,%x,%x,%x|%s' % (' '.join(answers), made, count, f, mask, flags, high, step, dist,
                                                    header, o.o.read(DEST, min(made, 0x200)).hex()
                                                    if made <= 0x200 else '%08x' % binascii.crc32(o.o.read(DEST, made)))
