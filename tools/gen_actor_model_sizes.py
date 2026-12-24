#!/usr/bin/env python3
"""Print the rows of kActorModelSizes in src/game/common/game_tables.cpp: the kinds of actors whose model has a size of its own
(docs/actors.md, "The profiles").

    python3 tools/gen_actor_model_sizes.py

It runs the static initializers over the player's own code.bin (tools/actor_map.py) and reads each profile's +0x14, which points at a
float. The rows hold the floats' 3DS addresses only, never the numbers: the program reads those from the player's code.bin when it
starts (albw::loadGameTables). A float that code.bin doesn't hold as the initializers leave it stops the run.
"""
import struct
import sys

import actor_map

KINDS, PROFILES, USUAL, BASE = 0x280, 0x00727C28, 0x0069305C, 0x00100000


def main():
    program = actor_map.load().prog
    rows = []
    for kind in range(KINDS):
        at = program.u32(program.u32(PROFILES + 4 * kind) + 0x14)
        if (program.u32(at),) != struct.unpack_from('<I', program.code, at - BASE):
            sys.exit('0x%08X is not in code.bin as kind %d has it' % (at, kind))
        if at != USUAL:
            rows.append('{%d, 0x%08X},' % (kind, at))
    for i in range(0, len(rows), 7):
        print('    ' + ' '.join(rows[i:i + 7]))


if __name__ == '__main__':
    main()
