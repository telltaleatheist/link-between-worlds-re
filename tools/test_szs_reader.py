"""Made-up tests for tools/szs_reader.py: Yaz0 streams and SARC archives built here, no game bytes.

    python3 tools/test_szs_reader.py

The last test reads the player's own dump when one is there (the file named by ALBW_DUMP) and is skipped
when there is none.
"""
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import szs_reader  # noqa: E402


def yaz0_literals(data):
    """A Yaz0 stream that only holds literals (a code byte of 0xFF per eight bytes)."""
    out = bytearray(b"Yaz0" + struct.pack(">I", len(data)) + bytes(8))
    for i in range(0, len(data), 8):
        chunk = data[i:i + 8]
        out.append(((1 << len(chunk)) - 1) << (8 - len(chunk)) & 0xFF)
        out += chunk
    return bytes(out)


def yaz0_stream(size, groups):
    """groups: lists of ('L', byte) | ('R', dist, count) items, up to eight per code byte."""
    out = bytearray(b"Yaz0" + struct.pack(">I", size) + bytes(8))
    for g in groups:
        code = 0
        body = bytearray()
        for i, it in enumerate(g):
            if it[0] == "L":
                code |= 0x80 >> i
                body.append(it[1])
            else:
                _, dist, cnt = it
                d = dist - 1
                if cnt <= 17:
                    body += bytes([(cnt - 2) << 4 | d >> 8, d & 0xFF])
                else:
                    body += bytes([d >> 8, d & 0xFF, cnt - 18])
        out.append(code)
        out += body
    return bytes(out)


def make_sarc(files, big=False, with_names=True):
    """files: [(name, bytes)]. Nodes are sorted by name hash, as the format keeps them."""
    e = ">" if big else "<"
    nodes = sorted(((szs_reader.sarc_hash(n), n, d) for n, d in files))
    names = bytearray()
    data = bytearray()
    node_bytes = bytearray()
    for h, n, d in nodes:
        while len(data) % 4:
            data.append(0)
        attr = 0
        if with_names:
            attr = 0x01000000 | len(names) // 4
            names += n.encode() + b"\0"
            while len(names) % 4:
                names.append(0)
        node_bytes += struct.pack(e + "IIII", h, attr, len(data), len(data) + len(d))
        data += d
    sfat = b"SFAT" + struct.pack(e + "HHI", 0xC, len(nodes), 0x65) + bytes(node_bytes)
    sfnt = b"SFNT" + struct.pack(e + "HH", 8, 0) + bytes(names)
    data_off = (0x14 + len(sfat) + len(sfnt) + 0x7F) // 0x80 * 0x80
    body = bytearray(sfat + sfnt)
    body += bytes(data_off - 0x14 - len(body))
    total = data_off + len(data)
    head = b"SARC" + struct.pack(e + "H", 0x14) + (b"\xfe\xff" if big else b"\xff\xfe") + \
        struct.pack(e + "IIHH", total, data_off, 0x100, 0)
    return head + body + data


class Yaz0Tests(unittest.TestCase):
    def test_literals(self):
        data = bytes(range(1, 21))
        self.assertEqual(szs_reader.yaz0_decompress(yaz0_literals(data)), data)

    def test_back_references(self):
        # 'ab', a short-form run of 3 from distance 2 ('aba'), then the long form (a count byte): 20 bytes from distance 1
        s = yaz0_stream(25, [[("L", 0x61), ("L", 0x62), ("R", 2, 3), ("R", 1, 20)]])
        self.assertEqual(szs_reader.yaz0_decompress(s), b"ab" + b"aba" + b"a" * 20)

    def test_overlapping_run_repeats(self):
        s = yaz0_stream(7, [[("L", 0x41), ("L", 0x42), ("R", 2, 5)]])
        self.assertEqual(szs_reader.yaz0_decompress(s), b"ABABABA")

    def test_bad_streams(self):
        for bad in (b"Yaz1" + bytes(12),
                    yaz0_literals(b"abcdefgh")[:12],                              # cut inside the header
                    yaz0_literals(b"abcdefgh")[:20],                              # cut inside the data
                    yaz0_stream(4, [[("L", 1), ("R", 5, 3)]])):                   # reference before the start
            with self.assertRaises(szs_reader.FormatError):
                szs_reader.yaz0_decompress(bad)

    def test_size_is_exact(self):
        s = yaz0_literals(b"12345678")
        self.assertEqual(len(szs_reader.yaz0_decompress(s)), 8)
        with self.assertRaisesRegex(szs_reader.FormatError, "believable"):   # refused by the size alone, nothing allocated
            szs_reader.yaz0_decompress(s[:4] + struct.pack(">I", 0x20000000) + s[8:])


class SarcTests(unittest.TestCase):
    FILES = [("a/one.bin", b"first file"), ("b.txt", b"x" * 5), ("zz", b"")]

    def test_names_and_contents(self):
        for big in (False, True):
            sarc = szs_reader.Sarc(make_sarc(self.FILES, big=big))
            self.assertEqual(len(sarc.entries), 3)
            for name, data in self.FILES:
                en = sarc.find(name)
                self.assertIsNotNone(en, name)
                self.assertEqual(en.name, name)
                self.assertEqual(sarc.read(en), data)
            self.assertIsNone(sarc.find("missing"))

    def test_nameless_files_are_found_by_hash(self):
        sarc = szs_reader.Sarc(make_sarc(self.FILES, with_names=False))
        en = sarc.find("b.txt")
        self.assertIsNone(en.name)
        self.assertIn("no name", en.label())
        self.assertEqual(sarc.read(en), b"x" * 5)

    def test_hash(self):
        self.assertEqual(szs_reader.sarc_hash(""), 0)
        self.assertEqual(szs_reader.sarc_hash("a"), 0x61)
        self.assertEqual(szs_reader.sarc_hash("ab"), 0x61 * 0x65 + 0x62)
        # a byte of 0x80 or more counts as negative (the signed char of the game's hash)
        self.assertEqual(szs_reader.sarc_hash("é"), 0xFFFFFFC3 * 0x65 - 87 & 0xFFFFFFFF)

    def test_bad_archives(self):
        good = make_sarc(self.FILES)
        bad_end = bytearray(good)
        struct.pack_into("<I", bad_end, 0x20 + 12, 0x7FFFFFF)   # the first file's end, far past the archive
        for bad in (b"SARX" + good[4:], good[:0x18], bytes(bad_end), good[:-3]):
            with self.assertRaises(szs_reader.FormatError):
                szs_reader.Sarc(bad)


def _dump_path():
    p = os.environ.get("ALBW_DUMP")
    return p if p and os.path.exists(p) else None


class PlayersDump(unittest.TestCase):
    def test_every_szs_decompresses(self):
        path = _dump_path()
        if not path:
            self.skipTest("no dump here")
        romfs = szs_reader.open_dump(path)
        files, total, problems = szs_reader.check_all(romfs, out=lambda s: None)
        self.assertEqual(problems, [])
        self.assertGreater(files, 0)
        self.assertEqual(files, sum(1 for p in romfs.files if p.endswith(".szs")))
        self.assertGreater(total, 0)


if __name__ == "__main__":
    unittest.main()
