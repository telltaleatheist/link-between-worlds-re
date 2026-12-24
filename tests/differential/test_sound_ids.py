"""The ids the game's name lookup gives in the player's own sound archive (ALBW_DUMP, read only; nothing from it is kept):
nw::snd's lookup (USA 0x0056D3E4, falling into 0x0056D3EC, then the string tree's search 0x0056B544) run as the original code
in Unicorn on the archive's string block, against src/platform/audio/csar.h's reader, which the sound library's stand-in uses
for SoundLibrary::itemId (docs/sound.md, "The library's side"). Every string in the archive is asked, GROUP_STATIC (the one
name the root task's prepare looks up) among them, and names that are not there: near misses of each kind the tree tells
apart (a character changed, one dropped or added, another case), the empty name. Fails without a dump."""
import os
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT
LOOKUP = 0x0056D3E4
KIT = ['extern/re-setup-kit/include/rekit/ds_dump.h', 'extern/re-setup-kit/src/ds_dump.cpp',
       'extern/re-setup-kit/include/rekit/hash.h', 'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
SRC = ['tests/audio/csar_ids_cli.cpp', 'src/platform/audio/csar.h', 'src/platform/audio/csar.cpp',
       'src/platform/audio/ctr_wave.h', 'src/platform/audio/ctr_wave.cpp', 'src/platform/audio/mixer/adpcm.h',
       'src/platform/audio/mixer/adpcm.cpp', 'src/platform/fs/romfs.h',
       'src/platform/fs/romfs.cpp', 'tests/native/quiet_faults.h', 'tests/differential/test_sound_ids.py'] + KIT
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('csar_ids_cli.exe' if sys.platform == 'win32' else 'csar_ids_cli')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'include'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'third_party')] + \
              [str(ROOT / s) for s in SRC if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('csar_ids_cli did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def strings(body):
    """The string block's names, in id order: its first reference (+0x04) is the string table, {count, then
    {type u16, pad, offset u32, size u32} each}, offsets from the table."""
    table = struct.unpack_from('<I', body, 4)[0]
    count = struct.unpack_from('<I', body, table)[0]
    out = []
    for i in range(count):
        offset, size = struct.unpack_from('<II', body, table + 4 + 0xC * i + 4)
        out.append(body[table + offset:table + offset + size].split(b'\0')[0])
    return out


def near_misses(names):
    out = [b'', b'group_static', b'GROUP_STATI', b'GROUP_STATIC_', b'GROUP_STATIC\xff']
    for i, n in enumerate(names):
        if i % 7 or not n:
            continue
        out += [n[:-1], n + b'A', n[:-1] + bytes([n[-1] ^ 1]), bytes([n[0] ^ 0x20]) + n[1:]]
    have = set(names)
    return [m for m in dict.fromkeys(out) if m not in have]


@test('sound_archive_ids', sources=SRC)
def archive_ids(c):
    dump = os.environ.get('ALBW_DUMP')
    if not dump:
        c.check(False, 'ALBW_DUMP is not set: the player\'s dump is needed')
        return
    env = dict(os.environ, ALBW_DUMP=dump)
    r = subprocess.run([str(exe()), 'strg'], capture_output=True, text=True, env=env, timeout=600)
    if r.returncode:
        c.check(False, 'the string block: exit %d, %s' % (r.returncode, r.stderr.strip()[-300:]))
        return
    body = bytes.fromhex(r.stdout.strip())
    names = strings(body)
    asked = names + near_misses(names)
    c.check(b'GROUP_STATIC' in names, 'GROUP_STATIC is one of the archive\'s %d names' % len(names))
    c.check(all(b'\n' not in n for n in asked), 'no name holds a line break')
    r = subprocess.run([str(exe()), 'ids'], input=b''.join(n + b'\n' for n in asked), capture_output=True, env=env,
                       timeout=600)
    if r.returncode:
        c.check(False, 'our ids: exit %d, %s' % (r.returncode, r.stderr.decode(errors='replace').strip()[-300:]))
        return
    ours = [int(x, 16) for x in r.stdout.split()]
    c.check(len(ours) == len(asked), 'ours answered %d of %d names' % (len(ours), len(asked)))

    o = arm_original.original()
    heap = arm_original.HEAP
    strg, reader, archive, name_at = heap + 0x1000, heap + 0x100, heap + 0x200, heap + 0x300
    c.check(0x1000 + len(body) < arm_original.HEAP_SIZE - 0x2000, 'the string block (%d bytes) fits' % len(body))
    o.write(strg, body)
    o.write(reader + 0x38, struct.pack('<I', strg))   # the archive's file reader: its string block at +0x38
    o.write(archive + 4, struct.pack('<I', reader))
    wrong = []
    for n, mine in zip(asked, ours):
        o.write(name_at, n + b'\0')
        theirs = o.call(LOOKUP, [archive, name_at])[0]
        if theirs != mine:
            wrong.append('%r: original %08x, ours %08x' % (n, theirs, mine))
    c.check(not wrong, '%d of %d names differ: %s' % (len(wrong), len(asked), '; '.join(wrong[:12])))
    present = sum(1 for n, mine in zip(asked, ours) if mine != 0xFFFFFFFF)
    c.check(present == len(names), '%d names found, %d of them the archive\'s' % (present, len(names)))
