"""tools/inventory.py's two-pass labels (ranges, actor-base, the pickup sounds), on made-up functions, strings and vtables.

Not a differential test: nothing here runs the original or reads a game file or the Ghidra exports."""
import collections
import sys

import native
from check import test

sys.path.insert(0, str(native.ROOT / 'tools'))
import inventory  # noqa: E402

SRC = ['tests/differential/test_inventory.py', 'tools/inventory.py']


def labels_with(ranges, starts, strings, vt):
    saved = inventory.RANGE_RULES
    inventory.RANGE_RULES = ranges
    try:
        lab, ev, _ = inventory.label(starts, strings, {}, {}, collections.defaultdict(set), sorted(vt))
    finally:
        inventory.RANGE_RULES = saved
    return lab, ev


@test('inventory_labels', sources=SRC)
def _inventory_labels(c):
    # Sixteen functions, 0x100 to 0x1F0, with Link's strings near both ends: the first pass calls the run between player.
    lab, ev = labels_with([(0x140, 0x150, 'npcs', 'a made-up run')], list(range(0x100, 0x200, 0x10)),
                          {0x100: ['SE_PL_JUMP'], 0x1F0: ['Link_Run'], 0x1C0: ['SE_PL_HEART_GET']},
                          [(0x1000, 0x180), (0x1004, 0x100),     # 0x180 in three classes' tables: base-class code
                           (0x2000, 0x180), (0x2004, 0x1F0),
                           (0x3000, 0x1A0), (0x3004, 0x100),     # 0x1A0 in one: that class's own method
                           (0x4000, 0x1D0), (0x4004, 0x180),     # 0x1D0's only labelled table-mate is the base code
                           (0x5000, 0x1B0), (0x5004, 0x140)])    # 0x1B0's table-mate is in the NPC run
    c.check(lab.get(0x140) == 'npcs' and ev[0x140].startswith('range: a made-up run'), 'a range relabels what the first pass called player: %s' % ev.get(0x140))
    c.check(lab.get(0x180) == 'actor-base' and ev[0x180].startswith('actor-base: in 3'), 'player by propagation, in three classes\' vtables: actor-base: %s' % ev.get(0x180))
    c.check(lab.get(0x1A0) == 'player', 'a method in one class\'s vtable stays player: %s' % ev.get(0x1A0))
    c.check(lab.get(0x1C0) == 'objects' and ev[0x1C0].startswith('string: SE_PL_HEART_GET'), 'a pickup\'s get sound says objects: %s' % ev.get(0x1C0))
    c.check(not ev.get(0x1D0, '').startswith('vtable'), 'actor-base casts no vote in a vtable: %s' % ev.get(0x1D0))
    c.check(lab.get(0x110) != 'player' and lab.get(0x170) != 'player', 'no sandwich carries player across the new labels: %s %s'
            % (ev.get(0x110), ev.get(0x170)))
    c.check(lab.get(0x1B0) == 'npcs' and ev[0x1B0].endswith('; npcs by vtable-mates, beyond the NPC range')
            and 'beyond' not in ev[0x140], 'npcs reached from the NPC range say so on the row, and the range\'s own rows do not: %s' % ev.get(0x1B0))
    # An enemy's own string inside a run: the range relabels its player neighbor but not it.
    lab, ev = labels_with([(0x110, 0x120, 'npcs', 'a made-up run')], list(range(0x100, 0x140, 0x10)),
                          {0x100: ['SE_PL_JUMP'], 0x130: ['Link_Run'], 0x110: ['Link_Fall'], 0x120: ['SE_EN_BITE']}, [])
    c.check(lab.get(0x120) == 'enemies' and lab.get(0x110) == 'npcs', 'a range keeps a function\'s own evidence for another subsystem: %s' % lab)
