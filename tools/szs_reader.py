#!/usr/bin/env python3
"""Reads the player's own game archives in memory, for tests: a cartridge image (or a bare NCCH) -> RomFS file ->
Yaz0 -> SARC -> inner file. Nothing is written to disk; the bytes go to the caller and no further.

    python3 tools/szs_reader.py DUMP                 # every .szs decompresses, to the size its header states
    python3 tools/szs_reader.py DUMP --find 4D415443 # which inner files hold these bytes (name or hash, size, count)

The formats are read from docs/assets.md (the Yaz0 stream and the SARC tables) and docs/romfs.md, not from any game code.
Everything stated by a header is range-checked before use: a bad number raises FormatError, never a wrong answer.
This is test infrastructure: it never replaces the game's own code or src/platform/fs.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dump_check  # noqa: E402

MU = 0x200                    # media unit
SARC_KEY = 0x65               # the name hash's multiplier (docs/assets.md)
MAX_YAZ0 = 0x10000000         # a larger stated size is refused (a corrupt header, not a game file)


class FormatError(Exception):
    pass


def yaz0_decompress(data):
    """The bytes a Yaz0 stream holds. The header (magic, big-endian size, 8 more bytes) is checked; a stream that ends early or
    refers before its own start raises FormatError."""
    if data[:4] != b"Yaz0" or len(data) < 16:
        raise FormatError("not a Yaz0 stream")
    n = struct.unpack(">I", data[4:8])[0]
    if n > MAX_YAZ0:
        raise FormatError("a Yaz0 size of %d is not believable" % n)
    out = bytearray(n)
    s, o, end = 16, 0, len(data)
    try:
        while o < n:
            code = data[s]
            s += 1
            for _ in range(8):
                if o >= n:
                    break
                if code & 0x80:
                    out[o] = data[s]
                    s += 1
                    o += 1
                else:
                    b1, b2 = data[s], data[s + 1]
                    s += 2
                    dist = ((b1 & 15) << 8 | b2) + 1
                    cnt = b1 >> 4
                    if cnt == 0:
                        cnt = data[s] + 18
                        s += 1
                    else:
                        cnt += 2
                    src = o - dist
                    if src < 0:
                        raise FormatError("a Yaz0 back reference before the start of the output")
                    cnt = min(cnt, n - o)   # a run past the stated size is cut at it
                    if dist >= cnt:
                        out[o:o + cnt] = out[src:src + cnt]
                    else:
                        for k in range(cnt):   # overlapping: byte by byte, as the run repeats itself
                            out[o + k] = out[src + k]
                    o += cnt
                code <<= 1
    except IndexError:
        raise FormatError("the Yaz0 stream ends before its stated size (%d of %d bytes made, %d read of %d)" % (o, n, s, end))
    return bytes(out)


def sarc_hash(name):
    """The name hash of a SARC node: h = h * 0x65 + signed byte, as a u32 (docs/assets.md)."""
    h = 0
    for b in name.encode("utf-8"):
        h = (h * SARC_KEY + (b - 256 if b >= 128 else b)) & 0xFFFFFFFF
    return h


class SarcEntry:
    def __init__(self, index, hash_, name, start, end):
        self.index, self.hash, self.name, self.start, self.end = index, hash_, name, start, end

    @property
    def size(self):
        return self.end - self.start

    def label(self):
        return self.name if self.name is not None else "#%d (hash %08X, no name)" % (self.index, self.hash)


class Sarc:
    """A SARC archive held in memory. Entries are in the archive's order (sorted by hash)."""

    def __init__(self, data):
        if data[:4] != b"SARC" or len(data) < 0x14:
            raise FormatError("not a SARC archive")
        bom = data[6:8]
        if bom not in (b"\xff\xfe", b"\xfe\xff"):
            raise FormatError("bad SARC byte order mark")
        e = "<" if bom == b"\xff\xfe" else ">"
        self.data = data
        hdr, = struct.unpack(e + "H", data[4:6])
        total, data_off = struct.unpack(e + "II", data[8:16])
        if hdr != 0x14 or total > len(data) or data_off > total:
            raise FormatError("a SARC header out of range")
        if data[0x14:0x18] != b"SFAT" or len(data) < 0x20:
            raise FormatError("no SFAT table")
        count = struct.unpack(e + "H", data[0x1A:0x1C])[0]
        key = struct.unpack(e + "I", data[0x1C:0x20])[0]
        if count > 0x3FFF:
            raise FormatError("more files than a SARC may hold")
        self.key = key
        nodes_end = 0x20 + count * 16
        if nodes_end + 8 > total:
            raise FormatError("the SARC's file nodes run past the archive")
        if data[nodes_end:nodes_end + 4] != b"SFNT":
            raise FormatError("no SFNT table")
        names = nodes_end + 8
        self.entries = []
        for i in range(count):
            h, attr, b, f = struct.unpack(e + "IIII", data[0x20 + i * 16:0x30 + i * 16])
            if b > f or data_off + f > total:
                raise FormatError("file %d runs past the archive" % i)
            name = None
            if attr >> 24:
                p = names + (attr & 0xFFFFFF) * 4
                q = data.find(b"\0", p, total)
                if p >= total or q < 0:
                    raise FormatError("file %d's name runs past the archive" % i)
                name = data[p:q].decode("utf-8", errors="replace")
            self.entries.append(SarcEntry(i, h, name, data_off + b, data_off + f))

    def read(self, entry):
        return self.data[entry.start:entry.end]

    def find(self, name):
        """The entry for `name` (found by its hash, as the game finds it), or None."""
        h = sarc_hash(name)
        for en in self.entries:
            if en.hash == h:
                return en
        return None


def _ncch_base(dump):
    """File offset of the NCCH that holds the RomFS: partition 0 of a cartridge image, or the file itself if a bare NCCH."""
    head = dump.read(0, 0x200)
    if head[0x100:0x104] == b"NCSD":
        return struct.unpack("<I", head[0x120:0x124])[0] * MU
    if head[0x100:0x104] == b"NCCH":
        return 0
    raise FormatError("neither a cartridge image nor an NCCH")


class RomFs:
    """The files of a dump's RomFS, by path ('Archive/ActorCommon.szs'), read straight from the dump."""

    def __init__(self, dump):
        self.dump = dump
        base = _ncch_base(dump)
        n = dump.read(base, 0x200)
        if n[0x100:0x104] != b"NCCH":
            raise FormatError("no NCCH where the RomFS should be")
        rfs = base + struct.unpack("<I", n[0x1B0:0x1B4])[0] * MU
        iv = dump.read(rfs, 0x60)
        if iv[:4] != b"IVFC":
            raise FormatError("no RomFS (no IVFC header)")
        master = struct.unpack("<I", iv[8:12])[0]
        lv3_bs = 1 << struct.unpack("<I", iv[0x0C + 2 * 0x18 + 16:0x0C + 2 * 0x18 + 20])[0]
        l3 = rfs + dump_check.align(0x60 + master, lv3_bs)
        hd = struct.unpack("<10I", dump.read(l3, 40))
        dmeta, fmeta = dump.read(l3 + hd[3], hd[4]), dump.read(l3 + hd[7], hd[8])

        def dname(o):
            ln = struct.unpack("<I", dmeta[o + 20:o + 24])[0]
            return dmeta[o + 24:o + 24 + ln].decode("utf-16le")

        def dpath(o):
            parts = []
            while o != 0:
                parts.append(dname(o))
                o = struct.unpack("<I", dmeta[o:o + 4])[0]
            return "/".join(reversed(parts))

        self.files = {}   # path -> (absolute offset in the dump, size)
        o = 0
        while o < len(fmeta):
            par, _sib, doff, dsz, _nh, nl = struct.unpack("<IIQQII", fmeta[o:o + 32])
            name = fmeta[o + 32:o + 32 + nl].decode("utf-16le")
            parent = dpath(par)
            self.files[(parent + "/" + name) if parent else name] = (l3 + hd[9] + doff, dsz)
            o += dump_check.align(32 + nl, 4)

    def read(self, path):
        off, size = self.files[path]
        return self.dump.read(off, size)

    def open_szs(self, path):
        """(Sarc) of a .szs file: read, Yaz0 undone, in memory."""
        return Sarc(yaz0_decompress(self.read(path)))


def open_dump(path):
    return RomFs(dump_check.Dump(path))


def check_all(romfs, out=print):
    """Decompress every .szs and list its entries; returns (files, bytes, problems)."""
    files = total = 0
    problems = []
    for path in sorted(p for p in romfs.files if p.endswith(".szs")):
        try:
            raw = romfs.read(path)
            data = yaz0_decompress(raw)
            if len(data) != struct.unpack(">I", raw[4:8])[0]:
                raise FormatError("size differs from the header's")
            sarc = Sarc(data)
        except FormatError as ex:
            problems.append((path, str(ex)))
            continue
        files += 1
        total += len(data)
        out("%s: %d bytes, %d entries" % (path, len(data), len(sarc.entries)))
    return files, total, problems


def find_bytes(romfs, needle, out=print):
    """Every inner file of every .szs that holds `needle`: (path, entry label, size, count)."""
    hits = []
    for path in sorted(p for p in romfs.files if p.endswith(".szs")):
        sarc = romfs.open_szs(path)
        for en in sarc.entries:
            c = sarc.read(en).count(needle)
            if c:
                hits.append((path, en.label(), en.size, c))
                out("%s  %s  %d bytes  %d x" % (path, en.label(), en.size, c))
    return hits


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    romfs = open_dump(argv[1])
    if "--find" in argv:
        find_bytes(romfs, bytes.fromhex(argv[argv.index("--find") + 1]))
        return 0
    files, total, problems = check_all(romfs)
    print("%d .szs decompressed, %d bytes; %d problems" % (files, total, len(problems)))
    for p in problems:
        print("PROBLEM", p)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
