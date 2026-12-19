"""The RomFS of the player's decrypted cartridge dump (ALBW_DUMP), read on its own for the original's side of the tests:
the NCSD's first partition (the game's NCCH), its RomFS, the IVFC's level 3 and its folder and file tables (docs/romfs.md
has the layout). Paths follow src/platform/fs/romfs.h: exact case, '/' between parts, empty parts skipped, "." and ".."
never found, and a folder is seen only when a file lies under it (the root always). Nothing is copied out of the dump.
"""
import struct

MEDIA = 0x200
NONE = 0xFFFFFFFF


class RomFs:
    def __init__(self, path):
        self.f = open(path, 'rb')
        head = self._read(0, 0x200)
        if head[0x100:0x104] != b'NCSD':
            raise ValueError('not a cartridge image (no NCSD)')
        part = struct.unpack_from('<I', head, 0x120)[0] * MEDIA
        ncch = self._read(part, 0x200)
        if ncch[0x100:0x104] != b'NCCH':
            raise ValueError('the first partition is not an NCCH')
        romfs = part + struct.unpack_from('<I', ncch, 0x1B0)[0] * MEDIA
        ivfc = self._read(romfs, 0x60)
        if ivfc[:4] != b'IVFC':
            raise ValueError('no IVFC at the RomFS')
        master = struct.unpack_from('<I', ivfc, 0x8)[0]
        block = 1 << struct.unpack_from('<I', ivfc, 0x4C)[0]
        level3 = romfs + (0x60 + master + block - 1) // block * block
        h = struct.unpack('<10I', self._read(level3, 0x28))
        self.dirs = self._read(level3 + h[3], h[4])
        self.files = self._read(level3 + h[7], h[8])
        self.data = level3 + h[9]
        self.paths = {'': ('d', 0, 0)}   # path -> ('d', 0, 0) or ('f', offset in the dump, size)
        self._walk(0, '')

    def _read(self, at, n):
        self.f.seek(at)
        return self.f.read(n)

    def _walk(self, d, prefix):
        """Folder entry `d`; true when a file lies under it."""
        _, _, child, first = struct.unpack_from('<4I', self.dirs, d)
        any_file = False
        f = first
        while f != NONE:
            _, sibling, off, size, _, n = struct.unpack_from('<IIQQII', self.files, f)
            name = self.files[f + 0x20:f + 0x20 + n].decode('utf-16-le')
            self.paths[prefix + '/' + name] = ('f', self.data + off, size)
            any_file = True
            f = sibling
        c = child
        while c != NONE:
            sibling, n = struct.unpack_from('<I', self.dirs, c + 4)[0], struct.unpack_from('<I', self.dirs, c + 0x14)[0]
            name = self.dirs[c + 0x18:c + 0x18 + n].decode('utf-16-le')
            if self._walk(c, prefix + '/' + name):
                self.paths[prefix + '/' + name] = ('d', 0, 0)
                any_file = True
            c = sibling
        return any_file

    @staticmethod
    def normalize(path):
        parts = []
        for p in path.split('/'):
            if p in ('.', '..'):
                return None
            if p:
                parts.append(p)
        return ''.join('/' + p for p in parts)

    def find(self, path):
        n = self.normalize(path)
        return None if n is None else self.paths.get(n)

    def read(self, entry, offset, n):
        _, at, size = entry
        if offset >= size:
            return b''
        return self._read(at + offset, min(n, size - offset))
