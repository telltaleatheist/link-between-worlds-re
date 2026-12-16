"""Made-up tests for tools/dump_check.py: tiny NCCH images built in memory, no game bytes.

    python3 tools/test_dump_check.py
"""
import hashlib
import io
import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dump_check  # noqa: E402


def make_ncch(flag7=0, exheader_ok=True, exefs_size_units=0, exefs_hash_ok=True):
    """An NCCH with an exheader (and optionally an ExeFS superblock) of made-up bytes."""
    exh = bytes((i * 7) & 0xFF for i in range(0x400))
    n = bytearray(0x200)
    n[0x100:0x104] = b"NCCH"
    n[0x150:0x160] = b"TEST-PRODUCT".ljust(16, b"\0")
    n[0x188 + 7] = flag7
    n[0x180:0x184] = struct.pack("<I", 0x400)
    n[0x160:0x180] = hashlib.sha256(exh).digest() if exheader_ok else bytes(32)
    body = bytearray(exh)
    if exefs_size_units:
        # ExeFS starts after the header (0x200) and exheader (0x400) -> unit 3 (0x600 / 0x200)
        n[0x1A0:0x1A4] = struct.pack("<I", 3)
        n[0x1A4:0x1A8] = struct.pack("<I", exefs_size_units)
        n[0x1A8:0x1AC] = struct.pack("<I", 1)  # hashed region: 0x200 bytes
        efs = bytes(0x200)
        n[0x1C0:0x1E0] = hashlib.sha256(efs).digest() if exefs_hash_ok else bytes(32)
        body += efs
    return io.BytesIO(bytes(n) + bytes(body))


def run(img):
    dump = dump_check.Dump.from_fileobj(img)
    results, info = [], {}
    dump_check.check_ncch(dump, 0, "p0", results, info)
    return dict(results)


class IdentifyGame(unittest.TestCase):
    """Made-up product codes and program ids: which release of the game a copy is, whichever region."""

    def test_us_by_product_and_by_title(self):
        self.assertEqual(dump_check.identify_game("CTR-P-BZLE", 0x00040000000EC300), ("USA", []))
        self.assertEqual(dump_check.identify_game("CTR-P-BZLE", 0)[0], "USA")
        self.assertEqual(dump_check.identify_game("TEST", 0x00040000000EC300)[0], "USA")

    def test_eu_by_product_and_by_title(self):
        self.assertEqual(dump_check.identify_game("CTR-P-BZLP", 0x00040000000EC400), ("Europe", []))
        self.assertEqual(dump_check.identify_game("CTR-P-BZLP", 0)[0], "Europe")
        self.assertEqual(dump_check.identify_game("TEST", 0x00040000000EC400)[0], "Europe")

    def test_japan_by_product_only(self):
        self.assertEqual(dump_check.identify_game("CTR-P-BZLJ", 0x0004000000012345), ("Japan", []))

    def test_disagreement_is_noted_not_refused(self):
        region, notes = dump_check.identify_game("CTR-P-BZLP", 0x00040000000EC300)
        self.assertEqual(region, "Europe")
        self.assertEqual(len(notes), 1)
        self.assertIn("program id", notes[0])

    def test_unknown_release_of_the_game_and_other_games(self):
        region, notes = dump_check.identify_game("CTR-P-BZLK", 0)
        self.assertIsNone(region)
        self.assertEqual(len(notes), 1)
        self.assertEqual(dump_check.identify_game("CTR-P-AABB", 0x0004000000ABCDEF), (None, []))


class DumpCheck(unittest.TestCase):
    def test_clear_flag_but_plaintext_is_accepted(self):
        # Some tools leave the NoCrypto flag clear on a plaintext dump: the hash decides.
        self.assertEqual(run(make_ncch(flag7=0)), {"p0 exheader": True})

    def test_set_flag_changes_nothing(self):
        self.assertEqual(run(make_ncch(flag7=4)), {"p0 exheader": True})

    def test_every_section_failing_is_refused_as_encrypted(self):
        with self.assertRaises(dump_check.Refused) as c:
            run(make_ncch(flag7=4, exheader_ok=False))  # flag claims plaintext, hashes disagree
        self.assertIn("encrypted", str(c.exception))

    def test_some_sections_matching_is_damage_not_encryption(self):
        r = run(make_ncch(exefs_size_units=1, exefs_hash_ok=False))
        self.assertEqual(r, {"p0 exheader": True, "p0 ExeFS superblock": False})

    def test_no_ncch_magic_is_not_called_encrypted(self):
        with self.assertRaises(dump_check.Refused) as c:
            run(io.BytesIO(bytes(0x400)))
        self.assertNotIn("is scrambled", str(c.exception))
        self.assertIn("never encrypted", str(c.exception))


if __name__ == "__main__":
    unittest.main()
