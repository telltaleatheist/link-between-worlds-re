"""nn::fs for the RomFS on the original's side of startup_run.py: the seven SDK calls sead's "ctr" file device makes
(src/game/sdk/rom_fs.h), answered from the player's dump (ALBW_DUMP) through tests/objects/romfs_reader.py, by the
rules src/platform/fs/rom_host.h gives ours. startup_cli.cpp answers ours through rom_host.cpp over the same dump and
logs the same lines, so the calls, their order, their paths and their answers are compared:

  Rd:<path>=<result>               a folder opened (0x003C8AF8)
  Rc:<0|1>                         a folder closed (0x003C8AB4): whether it was given a handle
  Ro:<path>,<mode>=<result>        a file opened (0x003C8874)
  Rr:<size>@<position>=<result>,<count>   a read (0x003C9C94), at the file's position before it
  Rs:=<result>,<size>              the file's size (0x003C8ACC); '-' for the size when the call fails
  Rf:=<result>                     a flush (0x003C8BA4)
  Rx:                              a file closed (0x003C8BD8)

The paths reach the SDK as UTF-16 made by the C library's wide formatting (0x004994FC over 0x001006FC), whose "%s" turns
each byte into a unit through the locale's conversion (0x00301084, Thumb). That reads the locale through 0x00111A14,
which only the C library's start-up fills in, and the tests do not run it; so it is answered here as the "C" locale
answers a byte of an ASCII path, as ours converts them (file_device.cpp, romPath): the byte stored as one unit, 1
given back. (The paths are ASCII; what the console's C locale does with a byte above 0x7F is not checked.)

Paths print their units below 0x80 as characters, the rest as \\uXXXX. A call first takes the next answer queued for
its letter by 'rq' (startup_resload.py): 'd' or 'o' a result the open gives with nothing opened, 'R' or 'S' a result
the read or the size gives with nothing done (0: that call as usual), 'r' the most bytes the next read gives, 's' the
size the next size call gives, 'b' a word or'd into the next file handle (1: one with a write not flushed, which the RomFS
never gives). Without ALBW_DUMP each call stops as not ported, as ours does with no file system set.
"""
import os
import struct

import romfs_reader

OPEN_DIR, CLOSE_DIR, OPEN_FILE, READ, SIZE, FLUSH, CLOSE = (0x003C8AF8, 0x003C8AB4, 0x003C8874, 0x003C9C94, 0x003C8ACC,
                                                            0x003C8BA4, 0x003C8BD8)
CALLS = (OPEN_DIR, CLOSE_DIR, OPEN_FILE, READ, SIZE, FLUSH, CLOSE)
NOT_FOUND, WRONG_KIND, READ_ONLY, NO_FILE, NO_ARCHIVE = 0xC8804478, 0xC92044FA, 0xE0C046F0, 0xE0E046BC, 0xC8804465
FIRST_HANDLE, HANDLE_STEP = 0x7F000000, 0x10   # handles of its own (ours number theirs as rom_host.cpp does)
BX_LR = 0xE12FFF1E
TO_UNIT = 0x00301084   # the locale's byte-to-unit conversion (Thumb): (unit out, byte, state)
THUMB_BX_LR = b'\x70\x47'
_romfs = []


def romfs():
    if not _romfs:
        dump = os.environ.get('ALBW_DUMP')
        _romfs.append(romfs_reader.RomFs(dump) if dump else None)
    return _romfs[0]


def path_text(units):
    return ''.join(chr(u) if u < 0x80 else '\\u%04x' % u for u in units)


class RomHooks:
    def __init__(self, orig, fault):
        from unicorn import UC_HOOK_CODE
        self.orig, self.fault = orig, fault
        self.watch = None   # a block_compare.BlockWatch the bytes read are marked in, while one is set
        self.patched = {a: orig.o.read(a, 4) for a in CALLS + (TO_UNIT,)}
        for a in CALLS:
            orig.o.write(a, struct.pack('<I', BX_LR))
        orig.o.write(TO_UNIT, THUMB_BX_LR)
        self.hooks = [orig.uc.hook_add(UC_HOOK_CODE, self._hook, None, a, a) for a in CALLS]
        self.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._to_unit, None, TO_UNIT, TO_UNIT))
        self.reset()

    def _to_unit(self, uc, pc, size, user):
        o = self.orig
        if o.reg(0):
            o.o.write(o.reg(0), struct.pack('<H', o.reg(1) & 0xFF))
        o.ret(1)

    def reset(self):
        self.files, self.dirs, self.next, self.queue = {}, set(), FIRST_HANDLE, {}
        # Off while the save tests answer the same SDK addresses for the save data (startup_boot.py, _fs_hooks): then a call is told apart
        # by its path or its handle, for ours has two file systems.
        self.active = True
        self.asked = 0   # how often the call at work is still to be asked about: here, then by the save's hook at the same address

    def mine(self):
        """Whether the call at work at one of these addresses is for the game's files."""
        if self.asked:
            self.asked -= 1
            return True
        return self.active

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        self.hooks = []

    def take(self, tag):
        q = self.queue.get(tag)
        return q.pop(0) if q else None

    def _units(self, at):
        out = []
        while len(out) < 0x200:
            u = struct.unpack('<H', self.orig.o.read(at + 2 * len(out), 2))[0]
            if not u:
                break
            out.append(u)
        return out

    def _path(self, at):
        """The archive's path (None when the name before the ':' is not "rom") and the text logged."""
        units = self._units(at)
        text = path_text(units)
        if 0x3A not in units or units[:units.index(0x3A)] != [ord(c) for c in 'rom']:
            return None, text
        rest = units[units.index(0x3A) + 1:]
        return bytes(struct.pack('<%dH' % len(rest), *rest)).decode('utf-16-le', 'replace'), text

    def _new(self):
        h = self.next
        self.next += HANDLE_STEP
        return h

    def _of_the_game(self, pc):
        o = self.orig
        if pc in (OPEN_FILE, OPEN_DIR):
            return self._path(o.reg(1))[0] is not None
        if pc == CLOSE_DIR:
            return o.reg(0) in self.dirs or not o.reg(0)   # 0: a folder that did not open, closed
        return (o.reg(1) if pc == SIZE else o.reg(0) if pc == CLOSE else o.u32(o.reg(0)) & ~1) in self.files

    def _hook(self, uc, pc, size, user):
        self.asked = 2 if not self.active and self._of_the_game(pc) else 0   # before the first answer changes the registers
        if not self.mine():
            return
        o = self.orig
        fs = romfs()
        if fs is None:
            raise self.fault('notported@%x' % pc)
        r = [o.reg(i) for i in range(4)]
        if pc == OPEN_DIR:
            path, text = self._path(r[1])
            got = self.take('d')
            if got is None:
                entry = fs.find(path) if path is not None else None
                if path is None:
                    got = NO_ARCHIVE
                elif entry and entry[0] == 'd':
                    got = 0
                    h = self._new()
                    self.dirs.add(h)
                    o.put(r[0], h)
                else:
                    got = WRONG_KIND if entry else NOT_FOUND
            o.calls.append('Rd:%s=%x' % (text, got))
            o.ret(got)
        elif pc == CLOSE_DIR:
            o.calls.append('Rc:%d' % (1 if r[0] else 0))
            self.dirs.discard(r[0])
        elif pc == OPEN_FILE:
            path, text = self._path(r[1])
            got = self.take('o')
            if got is None:
                entry = fs.find(path) if path is not None else None
                if path is None:
                    got = NO_ARCHIVE
                elif r[2] & ~1:
                    got = READ_ONLY
                elif entry and entry[0] == 'f':
                    got = 0
                    h = self._new()
                    self.files[h] = entry
                    o.put(r[0], h | (self.take('b') or 0))
                else:
                    got = WRONG_KIND if entry else NOT_FOUND
            o.calls.append('Ro:%s,%x=%x' % (text, r[2], got))
            o.ret(got)
        elif pc == READ:
            file, done, data, n = r
            handle = o.u32(file) & ~1
            position = struct.unpack('<q', o.o.read(file + 4, 8))[0]
            got, count = self.take('R'), 0
            cap = self.take('r')
            if not got:
                if n == 0:
                    got = 0
                elif handle not in self.files or not data:
                    got = NO_FILE
                else:
                    got = 0
                    want = n if cap is None else min(n, cap)
                    data_read = fs.read(self.files[handle], position, want) if position >= 0 else b''
                    count = len(data_read)
                    if count:
                        o.o.write(data, data_read)
                        if self.watch is not None:
                            self.watch.written.update(range(data, data + count))
                    o.o.write(file + 4, struct.pack('<q', position + count))
            if not (got & 0x80000000):
                o.put(done, count)
            o.calls.append('Rr:%x@%x=%x,%x' % (n, position & 0xFFFFFFFFFFFFFFFF, got, count))
            o.ret(got)
        elif pc == SIZE:
            out, handle = r[0], r[1]
            got, value = self.take('S'), None
            forced = self.take('s')
            if not got:
                if not out or handle not in self.files:
                    got = NO_FILE
                else:
                    got, value = 0, self.files[handle][2] if forced is None else forced
                    o.o.write(out, struct.pack('<Q', value & 0xFFFFFFFFFFFFFFFF))
            o.calls.append('Rs:=%x,%s' % (got, '-' if value is None else '%x' % value))
            o.ret(got)
        elif pc == FLUSH:
            o.put(r[0], o.u32(r[0]) & ~1)
            got = 0 if (o.u32(r[0]) in self.files) else NO_FILE
            o.calls.append('Rf:=%x' % got)
            o.ret(got)
        elif pc == CLOSE:
            o.calls.append('Rx:')
            self.files.pop(r[0], None)

    def op(self, words):
        """'rq <tag> <value>...': answers queued for the calls."""
        self.queue.setdefault(words[0], []).extend(int(w, 16) for w in words[1:])
