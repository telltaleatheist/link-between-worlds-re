"""The boot records' archives (docs/file-devices.md, "The boot archives") against the original in Unicorn, after main:
the factory loader into a given resource (0x0049A690), the SZS decompressor (0x00492D98) and its stream decoder
(0x004929F0), the record's factory (0x006894D0), constructor and destructor, the SARC reader (0x00493408) and its
lookups (0x004933C4, 0x00493584, 0x004935EC), the "arc" device's slots, the file devices' open, close, read and size
helpers and the file-device manager's open and unmount (tests/objects/startup_archive.py's operations). Records are made
by the root's 0x001E06D0 ('brec', startup_boot.py) from archives in the player's dump; the SARC reader and the stream
decoder are also given bytes made here, which hold no game data."""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers
import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_boot_archive.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x0049A690, 232), (0x00492D98, 1208), (0x004929F0, 816), (0x004933C4, 68), (0x00493408, 380),
             (0x00493584, 104), (0x004935EC, 452), (0x00489A6C, 32), (0x006894D0, 44), (0x0025C060, 420),
             (0x0025C204, 124), (0x00494310, 100), (0x00494374, 136), (0x004943FC, 144), (0x0049448C, 92),
             (0x004942DC, 52), (0x004944E8, 8), (0x0057EF6C, 8), (0x0057D20C, 8), (0x00489F28, 76),
             (0x0048A08C, 104), (0x00489CB0, 40), (0x0048A1AC, 64), (0x0048E59C, 132), (0x0048E620, 72),
             (0x0048A134, 56), (0x00490400, 8), (0x00490408, 24), (0x00490420, 24), (0x00490438, 8),
             (0x0057E9E4, 16), (0x0057D21C, 8), (0x00489CD8, 8)]
KEY = 0x65


def name_hash(text, key=KEY):
    h = 0
    for ch in text.encode():
        h = (h * key + (ch - 256 if ch > 127 else ch)) & 0xFFFFFFFF
    return h


def sarc(files, key=KEY, bom=b'\xff\xfe', version=0x100, header_size=0x14, fat_size=0xC, fnt_size=8,
         fat=b'SFAT', fnt=b'SFNT', magic=b'SARC', data_offset=None, entries=None):
    """A little SARC: files [(name or None, bytes)], sorted by hash as the game's are. `entries` replaces the made
    entries' (hash, attributes, start, end) words."""
    rows, names, blobs = [], b'', b''
    for name, blob in files:
        attr = 0
        if name is not None:
            attr = 0x01000000 | (len(names) // 4)
            names += name.encode() + b'\0'
            names += bytes(-len(names) % 4)
        rows.append([name_hash(name, key) if name is not None else name_hash(str(len(rows)), key), attr,
                     len(blobs), len(blobs) + len(blob)])
        blobs += blob + bytes(-len(blob) % 8)
    rows.sort(key=lambda r: r[0])
    if entries is not None:
        rows = entries
    table = b''.join(struct.pack('<4I', *r) for r in rows)
    head_len = 0x14 + 0xC + len(table) + 8 + len(names)
    start = (head_len + 0x1F) & ~0x1F if data_offset is None else data_offset
    out = (magic + struct.pack('<H', header_size) + bom + struct.pack('<IIHH', 0, start, version, 0) +
           fat + struct.pack('<HHI', fat_size, len(rows), key) + table + fnt + struct.pack('<HH', fnt_size, 0) + names)
    out += bytes(max(0, start - len(out)))
    return (out + blobs).hex()


def name_words(names):
    """The word offset of each name in a names' table built from `names` in order (each padded to four bytes)."""
    out, at = [], 0
    for n in names:
        out.append(at // 4)
        at += (len(n) + 1 + 3) & ~3
    return out


def yaz0(size, tokens, tail=b''):
    """A Yaz0 stream of `size` unpacked bytes: tokens are a byte (a literal) or (distance, count), packed in groups of
    eight under their flag byte."""
    out = bytearray(b'Yaz0' + struct.pack('>I', size) + bytes(8))
    for g in range(0, len(tokens), 8):
        group = tokens[g:g + 8]
        flags = 0
        body = bytearray()
        for k, t in enumerate(group):
            if isinstance(t, int):
                flags |= 0x80 >> k
                body.append(t)
            else:
                dist, count = t
                d = dist - 1
                if count >= 0x12:
                    body += bytes([d >> 8, d & 0xFF, count - 0x12])
                else:
                    body += bytes([((count - 2) << 4) | (d >> 8), d & 0xFF])
        out.append(flags)
        out += body
    return (bytes(out) + tail).hex()


def find_path(target, key=KEY, seed=0):
    """A path of printable characters whose hash is `target`: a prefix, then five characters that make up the rest
    (each a digit in base `key`, 33 to 126)."""
    rnd = random.Random(seed)
    for _ in range(100000):
        prefix = ''.join(rnd.choice('abcdefghijklmnopqrstuvwxyz') for _ in range(4))
        base = name_hash(prefix, key)
        for m in range(4):
            t = (target - base * key ** 5) % (1 << 32) + m * (1 << 32)
            digits = []
            for _ in range(5):
                d = t % key
                while d < 33:
                    d += key
                if d > 126:
                    break
                digits.append(d)
                t = (t - d) // key
            if len(digits) == 5 and t == 0:
                path = prefix + ''.join(chr(d) for d in reversed(digits))
                if ' ' not in path and name_hash(path, key) == target:
                    return path
    raise AssertionError('no path for %08x' % target)


# The two archives' entries' hashes in the player's dump are read by the test (their names are not in the archives).
def _archive_hashes(path):
    import romfs_reader
    fs = romfs_reader.RomFs(os.environ['ALBW_DUMP'])
    e = fs.find(path)
    d = _unyaz0(fs.read(e, 0, e[2]))
    n = struct.unpack('<H', d[0x1A:0x1C])[0]
    return [struct.unpack('<I', d[0x20 + 16 * k:0x24 + 16 * k])[0] for k in range(n)]


def _unyaz0(d):
    n = struct.unpack('>I', d[4:8])[0]
    o, i = bytearray(), 16
    while len(o) < n:
        c = d[i]
        i += 1
        for b in range(8):
            if len(o) >= n:
                break
            if c & (0x80 >> b):
                o.append(d[i])
                i += 1
            else:
                x = d[i] << 8 | d[i + 1]
                i += 2
                dist, count = (x & 0xFFF) + 1, x >> 12
                if count == 0:
                    count = d[i] + 0x12
                    i += 1
                else:
                    count += 2
                for _ in range(count):
                    o.append(o[-dist])
    return bytes(o)


def stream_cases():
    lit = list(b'ABCDEFGHIJ')
    short = yaz0(14, lit[:4] + [(4, 4), (1, 3), 0x5A, 0x5B, 0x5C])               # 4 + 4 + 3 + 3
    long_ = yaz0(0x40, lit[:2] + [(2, 0x30), (1, 0x0E)])                          # a three-byte copy
    before = yaz0(8, [0x41, (3, 4), 0x42, 0x43, 0x44])                             # a copy from before the start
    many = yaz0(40, [0x30 + k for k in range(24)] + [(24, 16)])                    # three flag bytes
    cases = []
    for force in ('0', '100', '80000000'):
        for blob in (short, long_, before, many):
            cases.append('arszs %s * %s' % (force, blob))
        cases.append('arszs %s %s %s' % (force, ','.join(['1'] * (len(long_) // 2)), long_))
        cases.append('arszs %s %s %s' % (force, ','.join(['1'] * (len(many) // 2)), many))
        cases.append('arszs %s %s %s' % (force, ','.join(['2'] * (len(short) // 4) + ['*']), short))
    cases += [
        'arszs 0 * ' + yaz0(0, []),                                     # nothing to unpack
        'arszs 0 * ' + yaz0(4, lit[:4]),                                # the last flag bits unused
        'arszs 0 10 ' + yaz0(4, lit[:4]),                               # the header alone first
        'arszs 0 a ' + yaz0(4, lit[:4]),                                # a header cut short
        'arszs 0 11 ' + yaz0(4, lit[:4]),                               # the flag byte the piece's last
        'arszs 0 * ' + yaz0(4, lit[:4], tail=bytes(0x20)),              # 0x20 bytes left over
        'arszs 0 * ' + yaz0(4, lit[:4], tail=bytes(0x21)),              # 0x21 left over: an error
        'arszs 3 * ' + yaz0(4, lit[:4], tail=bytes(0x21)),              # forced: none
        'arszs 3 * ' + yaz0(8, lit[:8]),                                # the size forced down
        'arszs 0 * ' + yaz0(5, lit[:2] + [(2, 4)]),                     # a short copy past the end: -2
        'arszs 5 * ' + yaz0(5, lit[:2] + [(2, 4)]),                     # forced: cut
        'arszs 0 * ' + yaz0(0x14, lit[:2] + [(2, 0x13)]),               # a long copy past the end: -2
        'arszs 14 * ' + yaz0(0x14, lit[:2] + [(2, 0x13)]),              # forced: cut
        'arszs 0 * ' + yaz0(0x15, lit[:2] + [(2, 0x13)]),               # a long copy ending at the end
        'arszs 2 * ' + yaz0(2, [0x41, (1, 0x12)]),                      # a long copy cut to one byte
        'arszs 2 * ' + yaz0(2, [0x41, (1, 4)]),                         # a short copy cut to one byte
        'arszs 0 * ' + yaz0(0, [], tail=b'\0'),                          # nothing to unpack, a byte after
        'arszs 0 * ' + yaz0(0, [], tail=bytes(0x21)),                   # and 0x21 bytes after: an error
        'arszs 0 10,* ' + yaz0(0, [], tail=b'\0'),                       # the byte in a piece of its own
    ]
    good = bytes.fromhex(yaz0(4, lit[:4]))
    for k, ch in enumerate(b'Yaz0'):
        bad = bytearray(good)
        bad[k] = ch ^ 1
        cases.append('arszs 0 * ' + bad.hex())
        cases.append('arszs 0 1,1,1,1,* ' + bad.hex())
    return [['main', c] for c in cases]


def sarc_cases():
    three = [('a/b.txt', b'one'), ('c.bin', b'second file'), ('Z', b'3')]
    good = sarc(three)
    no_names = sarc([(None, b'xx'), (None, b'yyyy')])
    h = name_hash('same')
    four = [('x1', b'1'), ('same', b'2'), ('x3', b'3'), ('y4', b'4')]
    w = name_words([n for n, _ in four])
    # Three names sharing one hash (numbered 1, 2, 3 in their top byte), then a different hash.
    run = [[h, 0x01000000 | w[0], 0, 1], [h, 0x02000000 | w[1], 8, 9], [h, 0x03000000 | w[2], 16, 17],
           [h + 1, 0x01000000 | w[3], 24, 25]]
    shared = sarc(four, entries=run)
    # The run last in the table: a path of that hash whose name is none of them runs past the last entry.
    tail_run = sarc(four, entries=[[h - 1, 0x01000000 | w[3], 24, 25], [h, 0x01000000 | w[0], 0, 1],
                                   [h, 0x02000000 | w[2], 16, 17]])
    # A name offset past the files' bytes (unscaled, as the original compares it) ends the search.
    far = sarc(four, entries=[[h, 0x01000000 | 0x100, 0, 1]])
    # An entry with a name offset but no number (top byte 0): its run starts past it.
    unnumbered = sarc(four, entries=[[h - 1, 0, 0, 1], [h, w[1], 8, 9]])
    # A name offset (unscaled) that reaches exactly the files' bytes: the original still reads the name (here past
    # the archive's end, zeros: no match, the run ends at the count).
    names_start = 0x20 + 16 + 8
    files_start = (names_start + sum((len(n) + 4) & ~3 for n, _ in four) + 0x1F) & ~0x1F
    edge = sarc(four, entries=[[h, 0x01000000 | (files_start - names_start), 0, 1]])
    # A run said to start one entry early, where the hash differs.
    early = sarc(four, entries=[[h - 1, 0, 0, 1], [h, 0x02000000 | w[1], 8, 9]])
    past = sarc([('a', b'1')], entries=[[name_hash('a'), 0x01000000, 8, 4]])           # start past end
    cases = [
        ['arsarc ' + good, 'arsid a/b.txt', 'arsid c.bin', 'arsid Z', 'arsid none', 'arsid ', 'arsid zz',
         'arsfile 0 1', 'arsfile 1 0', 'arsfile 2 1', 'arsfile 3 1', 'arsfile ffffffff 1'],
        ['arsarc ' + no_names, 'arsid 0', 'arsid 1', 'arsid 2', 'arsfile 1 1'],
        ['arsarc ' + shared, 'arsid same', 'arsid x1', 'arsid x3', 'arsid y4', 'arsid q'],
        ['arsarc ' + tail_run, 'arsid same', 'arsid y4'],
        ['arsarc ' + far, 'arsid same'],
        # made up: the path is the name where it lies in the archive; a name and a path of one text longer than a
        # text's cap
        ['arsarc ' + sarc([('same', b'1')]), 'arsid @at 38'],
        ['arsarc ' + sarc([('L' * 0x40001, b'1')]), 'arsid ' + 'L' * 0x40001],
        ['arsarc ' + unnumbered, 'arsid same'],
        ['arsarc ' + early, 'arsid same'],
        ['arsarc ' + edge, 'arsid same'],
        ['arsarc ' + past, 'arsfile 0 1', 'arsfile 0 0'],
        ['arsarc 0'],
        ['arsarc ' + sarc(three, magic=b'SARD')],
        ['arsarc ' + sarc(three, bom=b'\xfe\xff')],
        ['arsarc ' + sarc(three, bom=b'\xfe\xfe')],
        ['arsarc ' + sarc(three, bom=b'\xff\xff')],
        ['arsarc ' + sarc(three, bom=b'\x00\xff')],
        ['arsarc ' + sarc(three, version=0x101)],
        ['arsarc ' + sarc(three, header_size=0x10)],
        ['arsarc ' + sarc(three, fat=b'SFAX')],
        ['arsarc ' + sarc(three, fat_size=0x10)],
        ['arsarc ' + sarc(three, fnt=b'SFNX')],
        ['arsarc ' + sarc(three, fnt_size=0xC)],
        ['arsarc ' + sarc(three, data_offset=0x20)],
        ['arsarc ' + sarc([])],
        ['arsarc ' + sarc(three)[:0x1A * 2] + struct.pack('<H', 0x4000).hex() + sarc(three)[0x1C * 2:]],
        ['arsarc ' + sarc(three)[:0x1A * 2] + struct.pack('<H', 0x3FFF).hex() + sarc(three)[0x1C * 2:]],
    ]
    return [['main'] + c for c in cases]


def record_cases():
    demo = _archive_hashes('/Archive/Demo10.szs')
    cave = _archive_hashes('/Archive/CaveDark4.szs')
    d0 = find_path(demo[0])
    c0, c1 = find_path(cave[0]), find_path(cave[1])
    rec = ['bsing 20000', 'brec 2 Demo10.szs']
    return [
        rec + ['arinfo 2', 'arid 2 ' + d0, 'arid 2 nothing', 'arfile 2 0 1', 'arfile 2 0 0', 'arfile 2 1 1',
               'arfile 2 ffffffff 1', 'arget 2 %s 1' % d0, 'arget 2 nothing 1', 'arex 2 ' + d0, 'arex 2 nothing',
               'aropen 2 nothing', 'aropen 2 ' + d0, 'arsize', 'arread 100 1', 'arread 800 0', 'arread 100 1',
               'arload 2 %s 0 0' % d0, 'arload 2 %s 1 0' % d0, 'arload 2 %s 0 1' % d0, 'arload 2 nothing 0 0',
               'arinfo 1', 'arinfo 9'],
        rec + ['armount 2 0', 'armopen arc:' + d0, 'armread 40', 'armread 1000', 'armsize arc2 1 1', 'armsize main 1 1',
               'armclose main', 'armclose arc2', 'armclose arc2', 'armopen arc:nothing', 'armopen zz:x',
               'armopen Archive/Demo10.szs', 'armsize main 1 1', 'armread 10', 'armclose main', 'ardel 2'],
        rec + ['armount 2 1', 'armopen ' + d0, 'armclose arc2', 'ardel 2'],
        rec + ['ardel 2'],
        rec + ['arnull 2', 'arex 2 x', 'aropen 2 x', 'arsize', 'arload 2 x 0 0', 'arget 2 x 0'],
        rec + ['arex 2 @null', 'aropen 2 @null', 'aropen 2 %s 0' % d0, 'aropen 2 ' + d0, 'arsize 0', 'arsize',
               'aravail arc2', 'aravail main', 'aravail ctr', 'armperm arc2 0', 'aravail arc2'],
        # the record's destructor: one in the table, one with no number, one whose number's entry is another
        rec + ['arnew ff', 'arxdel'],
        rec + ['arnew 2', 'arxdel', 'arinfo 2'],
        # the file devices' helpers: no access, no handle, no place for the size, a device not the handle's
        rec + ['armount 2 0', 'armopen arc:' + d0, 'armperm arc2 0', 'armsize arc2 1 1', 'armclose arc2',
               'armopen arc:' + d0, 'armperm arc2 1', 'armsize arc2 0 1', 'armsize arc2 1 0', 'armclose arc2 0',
               'armopen0 arc:' + d0, 'armex Archive/Demo10.szs main', 'armex nothing main',
               'armopen Archive/Demo10.szs', 'armhd main', 'armread 20', 'armhd ctr', 'armperm ctr 0',
               'armclose main', 'armperm ctr 1', 'armclose main'],
        ['bsing 20000', 'brec 2 CaveDark4.szs', 'arinfo 2', 'arid 2 ' + c0, 'arid 2 ' + c1, 'arfile 2 1 1',
         'aropen 2 ' + c1, 'arread 1000 1', 'arread 1000 1'],
        ['bsing 20000', 'brec 2 IndoorDark15.szs', 'arinfo 2'],
        # the decompressor's ways out: no file, a file shorter than its header, a size no heap has, a stream cut
        # short (the second read gives nothing: 0x8C876 bytes are unpacked)
        ['bsing 20000', 'rq o 0 c8804478', 'brec 2 Demo10.szs'],
        ['bsing 20000', 'rq r 8', 'brec 2 Demo10.szs'],
        ['bsing 20000', 'brec 2 Lyt_Boot.arc'],
        ['bsing 20000', 'brec 2 Lyt_Field.arc'],
        ['bsing 20000', 'rq r 50000 0', 'brec 2 IndoorDark15.szs', 'arinfo 2 8c876'],
        # two records in one run (the type check's guard set by the first); a file that is no Yaz0 stream; no heap
        ['bsing 20000', 'brec 2 Demo10.szs', 'brec 2 CaveDark4.szs', 'arinfo 2'],
        ['bsing 20000', 'bcfg 1 1 31 1 0 0', 'brec 1 Layout/TheEnd_00.bflim'],
        ['bsing 20000', 'bcur 0', 'brec 2 Demo10.szs'],
    ] + [['bsing 20000', 'bcur %x' % n, 'brec 2 Demo10.szs'] for n in range(0x50000, 0x50600, 0x20)]


@test('startup_archive', sources=startup_run.SOURCES + ME)
def boot_archive(c):
    cases = record_cases() + sarc_cases() + stream_cases()
    startup_run.run(c, 'startup_archive', [(NORMAL, [op for op in ops if op != 'main']) for ops in cases],
                    waive=WAIVE, functions=FUNCTIONS)


def _runs(a, b):
    return [(pc, 'run') for pc in range(a, b + 4, 4)]


def _w(reason, *items):   # the reason is for the reader: the runner takes the branches alone
    return list(items)


# What no case reaches, and why. Callers counted by a scan of code.bin for branches and words naming each function:
# 0x0049A690 is the slot +0x14 of the factories' vtables, called only by 0x0048BB48 (from 0x001E13F0, the root's
# 0x001E1228); 0x00492D98 is the SZS decompressor's slot +8, called only by 0x0049A690; 0x004929F0 only by 0x00492D98.
FRESH = 'the archive factory\'s record is new: its bytes (+0x14) are always unset'
OWN_OUTPUT = ('the decompressor always makes the output itself (the records\' argument gives no load buffer), so the '
              'bytes always go back with the record')
NO_HEAP2 = ('TEST GAP: the second heap is the record heap; with none (\'bcur 0\') the record\'s own allocation from the '
            'current heap fails first in the test\'s run, so the decompressor is not reached')
NO_DEVICE = 'the records\' argument (0x001E06D0) names no device (+0x24): the file-device manager opens the file'
NOT_OPENED = 'a failed open leaves the handle\'s opener unset (0x00489F28 sets +0x14 only when it opens)'
OPENED = 'a file that was opened has its opener in the handle (+0x14)'
OWN_WORK = ('the decompressor\'s own work buffer is asked for only when the root\'s buffer of the same 0x50000 bytes '
            'could not be had from the same heap (0x001E1228), and the record has taken 0x138 bytes from it since: it is '
            'never had (the two alignments differ by at most 0x60 bytes)')
ARGUMENT = ('the records\' argument (0x001E06D0) gives no load buffer, buffer size or read alignment, and its alignment '
            'is 0x20')
TOTAL = 'the unpacking\'s total is the stated size, which a heap gave room for: never negative as a signed number'
GUARD = 'the guard of a run-time static: it answers 0 only when another thread finished the set-up (one thread)'
RESOURCE = 'createInto_ (the only caller) always passes the record it made, which is a DirectResource'
STREAM_FAIL = ('no file the records\' paths reach makes the stream decoder fail: the files of 0x50000 bytes or more are '
               'Yaz0 streams, or ask for more than any heap has (US/Manual\'s two); the decoder\'s failures are tested '
               'alone (arszs)')
OUT_ARGS = 'createInto_ (the only caller) always gives the three places'
HEADER_COUNT = 'the count of header bytes read is never negative (a wrong letter returns -1 at once)'
HUGE_COPY = 'the compiler\'s byte loop for a copy of 2^31 bytes or more: copies are at most 0x111 bytes'
LITERAL = 'words of a literal pool, not code'
NONZERO = 'the entries\' address (the archive plus 0x20) is never 0'
MIDDLE = 'the middle of 0 and the count is never -1'
CTOR = 'the constructor returns the record it was given'
ARC = 'the drive name is the literal "arc": three characters, below the cap and the string\'s room'
UNMOUNT = 'its one caller, the device\'s destructor, passes itself'
MANAGER = 'the file-device manager exists for the whole run'
MAIN_READ = ('a handle whose device is the main device fails the read\'s match (0x00489F74 asks 0x0057E9E4, which asks the '
             '"ctr" device whether the handle is its own): the main device\'s read is never called')
WAIVE = (
    _w(FRESH, (0x0049A718, 'failed'), (0x0049A71C, 'run')) +
    _w(OWN_OUTPUT, (0x0049A750, 'failed'), (0x0049A754, 'held')) +
    _w(NO_HEAP2, (0x00492DB4, 'failed'), *_runs(0x00492DB8, 0x00492DC4)) +
    _w(NO_DEVICE, (0x00492DF0, 'failed'), *_runs(0x00492DF4, 0x00492E14)) +
    _w(NOT_OPENED, (0x00492E60, 'failed')) +
    _w(OWN_WORK, (0x00492E90, 'failed'), (0x00492EB8, 'held'), (0x00492EBC, 'held'), (0x004930F0, 'held'),
       (0x004930F4, 'held'), (0x004931C4, 'held'), (0x004931C8, 'held'), (0x00492FD0, 'held'), (0x00492FD4, 'held')) +
    _w(OPENED, (0x00492ED0, 'held'), (0x00492EE8, 'held'), (0x00492FE8, 'held'), (0x00493108, 'held'),
       (0x0049320C, 'failed'), (0x00493210, 'failed')) +
    _w(ARGUMENT, (0x00492F40, 'held'), (0x00492F5C, 'failed'), (0x00492FA0, 'held'), (0x00492FC0, 'failed'),
       (0x00492FC4, 'failed'), (0x00493064, 'failed'), *_runs(0x00493068, 0x00493070), (0x00493090, 'failed'),
       (0x00493094, 'held')) +
    _w(TOTAL, (0x00492FB8, 'failed')) +
    _w(GUARD, (0x00493014, 'held')) +
    _w(RESOURCE, (0x00493034, 'held'), (0x0049304C, 'failed'), (0x00493050, 'run'), (0x00493058, 'held'),
       *_runs(0x004930B8, 0x004930CC)) +
    _w(STREAM_FAIL, (0x00493158, 'failed'), *_runs(0x0049315C, 0x00493188)) +
    _w(OUT_ARGS, (0x004931D4, 'failed'), (0x004931E0, 'held'), (0x004931FC, 'failed')) +
    _w(HEADER_COUNT, (0x00492A90, 'failed')) +
    _w(HUGE_COPY, (0x00492B80, 'failed'), *_runs(0x00492B84, 0x00492B98), (0x00492C2C, 'failed'),
       *_runs(0x00492C30, 0x00492C44)) +
    _w(NONZERO, (0x004934E8, 'failed'), (0x004934EC, 'failed')) +
    _w(LITERAL, *_runs(0x00493568, 0x0049356C), *_runs(0x00493574, 0x00493580)) +
    _w(MIDDLE, (0x00493670, 'held')) +
    _w(CTOR, (0x006894EC, 'failed'), (0x006894F0, 'failed')) +
    _w(ARC, (0x0025C17C, 'failed'), (0x0025C180, 'run'), (0x0025C188, 'failed'), (0x0025C18C, 'run'),
       (0x0025C1A0, 'held')) +
    _w(UNMOUNT, (0x0048E62C, 'failed'), (0x0048E630, 'held')) +
    _w(MANAGER, (0x0048A150, 'failed'), (0x0048A154, 'failed')) +
    _w(MAIN_READ, *_runs(0x00490420, 0x00490434)))
