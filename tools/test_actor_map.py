"""Made-up tests for tools/actor_map.py: a few words of code, small sets of calls and a small document, no game bytes.

    python3 tools/test_actor_map.py
"""
import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import actor_map  # noqa: E402


class ActorMapTests(unittest.TestCase):
    def test_calls_and_literals(self):
        code = {0x1000: 0xEB0003FE,                  # bl 0x2000
                0x1004: 0xE59F0010,                  # ldr r0, [pc, #16]: the word at 0x101C
                0x1008: 0x0A000001,                  # beq 0x1014, inside
                0x100C: 0xE28F1F40,                  # add r1, pc, #0x100
                0x1010: 0xED9F0A02,                  # vldr s0, [pc, #8]: the word at 0x1020
                0x1014: 0xEAFFFBF9,                  # b 0x0
                0x1018: 0xE12FFF1E,                  # bx lr
                0x101C: 0xEB000000,                  # a word, not a call
                0x1020: 0xEB000000}
        calls, words, near = actor_map.branches_and_literals(code.__getitem__, 0x1000, 0x1024)
        self.assertEqual(calls, {0x2000, 0x0})
        self.assertEqual(words, {0xEB000000})
        self.assertEqual(near, {0x1114})

    def test_whose_a_function_is(self):
        reached = {1: {10, 11, 12, 20, 21, 22}, 2: {11, 12, 21}}
        home = actor_map.homes([10, 11, 12, 13, 20, 21, 22, 23], reached, {12, 22}, [("base", 20, 30)])
        self.assertEqual({f: h for f, (h, _) in home.items()}, {
            10: ("kind", 1), 11: ("kinds", frozenset((1, 2))), 12: "game", 13: "none",
            20: ("kind", 1), 21: "base", 22: "base", 23: "base"})

    def test_families(self):
        sets = {frozenset((1, 2)): 3000, frozenset((2, 3)): 2000, frozenset((3, 4)): 1999, frozenset(range(10, 16)): 9000}
        found = actor_map.families(sets, 2000)
        self.assertEqual(found, dict.fromkeys((1, 2, 3), frozenset((1, 2, 3))))

    def test_tables_and_their_places(self):
        made = actor_map.table(["A", "B", "C"], [["x", "1,234", "y"], ["z", "", "2"]])
        self.assertEqual(made, "| A | B | C |\n|---|---:|---|\n| x | 1,234 | y |\n| z |  | 2 |")
        text = "a\n<!-- actor_map: one -->\nold\n<!-- end -->\nb\n<!-- actor_map: two -->\n<!-- end -->\n"
        full = actor_map.fill(text, {"one": "1", "two": "2"})
        self.assertEqual(full, "a\n<!-- actor_map: one -->\n1\n<!-- end -->\nb\n<!-- actor_map: two -->\n2\n<!-- end -->\n")
        self.assertEqual(actor_map.fill(full, {"one": "1", "two": "2"}), full)
        for blocks in ({"one": "1"}, {"one": "1", "two": "2", "three": "3"}):
            with self.assertRaises(ValueError):
                actor_map.fill(text, blocks)


if __name__ == "__main__":
    unittest.main()
