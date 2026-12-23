"""A save archive of the tests' own, answering the nn::fs calls the saves make (src/game/sdk/save_fs.h)
on the original's side; tests/objects/save_fs_script.h answers ours the same way. Each call is logged with its
arguments, so the order and the arguments are compared:

  fm:<name>               the mount (0x003C7BAC)
  fu:<name>               the archive let go of (0x00102130)
  ff:<files>,<dirs>,<dup> the format (0x003C7C84)
  fi:                     the archive's description (0x003C7DEC): 'bfinfo''s files, directories and duplicate data
  fc:<name>               the commit (0x003C7C28)
  fo:<path>,<create>      a stream opened for writing (0x003C7D28)
  fp:<path>,<mode>        a file opened (0x003C8874)
  fn:<path>,<size>        a file made (0x003C89CC)
  fd:<path>               a file deleted (0x003C8A48)
  fr:<handle>,<size>      a read (0x003C9C94)
  fw:<handle>,<size>,<flush>,<byte_sum of the bytes>   a write (0x003C9DCC)
  fs:<handle>,<offset>,<whence>   a seek (0x003C9D1C)
  fl:<handle>             a flush (0x003C8BA4)
  fx:<handle>             a close (0x003C8BD8)
  fy:                     the file system's check (0x003C9BCC)

The StreetPass service's calls (src/game/sdk/cec.h) are answered and logged with them:

  cs:                     the session started (0x003CE8AC)
  cr:                     the service started again (0x003CE91C)
  co:<box>,<key>          the box opened (0x003CFBC0): a result queued for 'O'; on success the box's words written, with
                          'C''s count of messages waiting to be sent
  cd:                     the box deleted whole (0x003D0710): a result queued for 'D'
  cc:                     the box closed (0x003CFDAC)
  ce:                     the session ended (0x003CEC70)

The archive holds files by path, read and written at once (it has no commit of its own). A call first takes the next
result queued for its letter ('bfs'); a failure (bit 31 set) is given back with nothing done. Otherwise the call does
its work: an open of a missing file without its create flag gives 0xC8804478 (not found), a create of a file that is
there 0xC82044BE (already exists), a delete of a missing one not found, and a read, write or seek on a handle that is
not open 0xC8A044F0. Handles are 0x10, 0x20, ... in the order opened; a write without its flush sets the handle's
bit 0 in the file word, and a flush clears it first, whatever it then gives back (as 0x003C8BA4 does). A stream's open sets its file word to 0 first, as 0x003C7D28 does.
A result queued for 'b' is or'd into the next handle an open gives: 1 makes it one with a write not flushed, which no 3DS gives.
"""
import binascii
import struct

FS = {0x003C7BAC: 'm', 0x00102130: 'u', 0x003C7C84: 'f', 0x003C7C28: 'c', 0x003C7DEC: 'i', 0x003C7D28: 'o', 0x003C8874: 'p', 0x003C89CC: 'n',
      0x003C8A48: 'd', 0x003C9C94: 'r', 0x003C9DCC: 'w', 0x003C9D1C: 's', 0x003C8BA4: 'l', 0x003C8BD8: 'x',
      0x003C9BCC: 'y'}
CEC = {0x003CE8AC: 'cs', 0x003CE91C: 'cr', 0x003CFBC0: 'co', 0x003D0710: 'cd', 0x003CFDAC: 'cc', 0x003CEC70: 'ce'}
BOX_ID, BOX_SENT = 0x4, 0x3C0   # the SDK's box object: its open box's id, and its count of messages waiting to be sent
FATAL = 0x0010AC24   # nn::err's fatal error: ours stops with the result
# The C library's mbrlen and mbrtowc (Thumb), with which the states turn a path into UTF-16. They read the locale
# through 0x00111A14, which only the C library's start-up fills in, and the tests do not run it; so they are answered
# here as the "C" locale answers an ASCII byte (the paths are ASCII), as ours converts them (save_fs.h, fsPath16):
# mbrlen gives 0 at the end and 1 otherwise, mbrtowc stores the byte as one unit.
MBRLEN, MBRTOWC = 0x001007A2, 0x001007C0
THUMB_BX_LR = b'\x70\x47'
NOT_FOUND, EXISTS, MEDIA = 0xC8804478, 0xC82044BE, 0xC8A044F0


def byte_sum(data):
    """The 32-bit FNV-1a sum of `data`, by which the tests compare what was written (ScriptFs::byteSum in save_fs_script.h).
    Not a CRC-32: every part of a save ends in its own CRC-32, and the CRC-32 of bytes followed by their CRC-32 is the
    same whatever the bytes are."""
    h = 0x811C9DC5
    for b in data:
        h = (h ^ b) * 0x01000193 & 0xFFFFFFFF
    return h


class ScriptFs:
    def __init__(self):
        self.reset()

    def reset(self):
        self.files, self.queue, self.open, self.next = {}, {}, {}, 0x10
        self.info = [4, 1, 1]

    def take(self, tag):
        q = self.queue.get(tag)
        return q.pop(0) if q else 0

    def op(self, words):
        """'bfs t code...', 'bfinfo files dirs dup', 'bfpoke path off byte...', 'bfcrc path off len', 'bftrunc path size',
        'bfdel path'"""
        kind = words[0]
        if kind == 'bfs':
            self.queue.setdefault(words[1], []).extend(int(w, 16) for w in words[2:])
        elif kind == 'bfinfo':
            self.info = [int(w, 16) for w in words[1:4]]
        elif kind == 'bfpoke':
            f = self.files.setdefault(words[1], bytearray())
            at = int(words[2], 16)
            for i, w in enumerate(words[3:]):
                if at + i >= len(f):
                    f.extend(bytes(at + i + 1 - len(f)))
                f[at + i] = int(w, 16) & 0xFF
        elif kind == 'bfcrc':
            f = self.files.setdefault(words[1], bytearray())
            at, n = int(words[2], 16), int(words[3], 16)
            if at + n + 4 > len(f):
                f.extend(bytes(at + n + 4 - len(f)))
            f[at + n:at + n + 4] = struct.pack('<I', binascii.crc32(bytes(f[at:at + n])))
        elif kind == 'bftrunc':
            f = self.files.setdefault(words[1], bytearray())
            del f[int(words[2], 16):]
        elif kind == 'bfdel':
            self.files.pop(words[1], None)

    def _new(self, path):
        h = self.next
        self.next += 0x10
        self.open[h] = [path, 0]
        return h

    @staticmethod
    def conversion_hook(o):
        def hook(uc, pc, size, user):
            if pc == MBRLEN:
                return o.ret(1 if o.u8(o.reg(0)) else 0)
            b = o.u8(o.reg(1))
            if o.reg(0):
                o.o.write(o.reg(0), struct.pack('<H', b))
            o.ret(1 if b else 0)
        return hook

    def hooks(self, o, written):
        """The hook for the addresses in FS on the original's side `o` (startup_run._Original); `written` gets the bytes
        the archive writes in the game's memory."""
        def wstr(a):
            out = []
            while len(out) < 0x200:
                c = struct.unpack('<H', o.o.read(a + 2 * len(out), 2))[0]
                if not c:
                    break
                out.append(chr(c) if c < 0x80 else '?')
            return ''.join(out)

        def put(a, data):
            o.o.write(a, data)
            written.update(range(a, a + len(data)))

        def box(a, ident, sent):
            put(a + BOX_ID, struct.pack('<I', ident))
            put(a + BOX_SENT, struct.pack('<I', sent))

        def cec(tag, r):
            o.calls.append('co:%x,%x' % (r[1], r[2]) if tag == 'co' else tag + ':')
            if tag == 'co':
                code = self.take('O')
                if code >> 31:
                    box(r[0], 0, 0)
                else:
                    box(r[0], r[1], self.take('C'))
                return o.ret(code)
            if tag == 'cd':
                box(r[0], 0, 0)
                return o.ret(self.take('D'))
            if tag == 'cc':
                box(r[0], 0, 0)
            o.ret(0)

        def hook(uc, pc, size, user):
            if pc in CEC:
                return cec(CEC[pc], [o.reg(i) for i in range(4)])
            tag = FS[pc]
            r = [o.reg(i) for i in range(4)]
            if tag == 'm':
                o.calls.append('fm:' + o.cstr(r[0]))
            elif tag == 'f':
                o.calls.append('ff:%x,%x,%x' % (r[0], r[1], r[2] & 0xFF))
            elif tag == 'i':
                o.calls.append('fi:')
                code = self.take(tag)
                if not code >> 31:
                    put(r[0], struct.pack('<I', self.info[0]))
                    put(r[1], struct.pack('<I', self.info[1]))
                    put(r[2], bytes([self.info[2]]))
                return o.ret(code)
            elif tag == 'c':
                o.calls.append('fc:' + o.cstr(r[0]))
            elif tag == 'o':
                o.calls.append('fo:%s,%x' % (o.cstr(r[1]), r[2] & 0xFF))
                put(r[0] + 4, bytes(4))
            elif tag == 'p':
                o.calls.append('fp:%s,%x' % (wstr(r[1]), r[2]))
            elif tag == 'n':
                o.calls.append('fn:%s,%x' % (wstr(r[0]), r[2] | r[3] << 32))
            elif tag == 'd':
                o.calls.append('fd:' + wstr(r[0]))
            elif tag == 'r':
                o.calls.append('fr:%x,%x' % (o.u32(r[0]) & ~1, r[3]))
            elif tag == 'w':
                data = o.o.read(r[2], r[3]) if r[3] else b''
                o.calls.append('fw:%x,%x,%x,%08x' % (o.u32(r[0]) & ~1, r[3], o.stack(0) & 0xFF,
                                                     byte_sum(data)))
            elif tag == 's':
                o.calls.append('fs:%x,%x,%x' % (o.u32(r[0]) & ~1, r[2] | r[3] << 32, o.stack(0)))
            elif tag == 'l':   # bit 0 cleared first, whatever the flush gives (0x003C8BA4)
                o.calls.append('fl:%x' % (o.u32(r[0]) & ~1))
                put(r[0], struct.pack('<I', o.u32(r[0]) & ~1))
            elif tag == 'x':
                o.calls.append('fx:%x' % r[0])
                self.open.pop(r[0] & ~1, None)
                return o.ret(0)
            elif tag == 'u':
                o.calls.append('fu:' + o.cstr(r[0]))
                return o.ret(0)
            elif tag == 'y':
                o.calls.append('fy:')
                return o.ret(0)
            code = self.take(tag)
            if code >> 31:
                return o.ret(code)
            if tag in 'op':
                path, create = (o.cstr(r[1]), r[2] & 0xFF) if tag == 'o' else (wstr(r[1]), r[2] & 4)
                if path not in self.files:
                    if not create:
                        return o.ret(NOT_FOUND)
                    self.files[path] = bytearray()
                put(r[0] + 4 if tag == 'o' else r[0], struct.pack('<I', self._new(path) | self.take('b')))
            elif tag == 'n':
                path = wstr(r[0])
                if path in self.files:
                    return o.ret(EXISTS)
                self.files[path] = bytearray(r[2] | r[3] << 32)
            elif tag == 'd':
                if self.files.pop(wstr(r[0]), None) is None:
                    return o.ret(NOT_FOUND)
            elif tag in 'rws':
                h = o.u32(r[0])
                f = self.open.get(h & ~1)
                if f is None:
                    return o.ret(MEDIA)
                data = self.files.setdefault(f[0], bytearray())
                if tag == 'r':
                    got = bytes(data[f[1]:f[1] + r[3]])
                    if got:
                        put(r[2], got)
                    f[1] += len(got)
                    o.o.write(r[1], struct.pack('<I', len(got)))
                elif tag == 'w':
                    new = o.o.read(r[2], r[3]) if r[3] else b''
                    if f[1] + len(new) > len(data):
                        data.extend(bytes(f[1] + len(new) - len(data)))
                    data[f[1]:f[1] + len(new)] = new
                    f[1] += len(new)
                    o.o.write(r[1], struct.pack('<I', len(new)))
                    if not o.stack(0) & 0xFF:
                        put(r[0], struct.pack('<I', h | 1))
                else:
                    whence = o.stack(0)
                    offset = r[2] | r[3] << 32
                    f[1] = offset + (0 if whence == 0 else f[1] if whence == 1 else len(data))
            o.ret(code)
        return hook
