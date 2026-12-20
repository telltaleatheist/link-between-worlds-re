"""The primitive renderer (src/game/graphics/primitive_renderer.cpp, docs/render-task.md): the singleton's creation
(0x00494F60) and its disposers (0x00495030, 0x004952D0), its prepare (0x004950E8) and its implementation's
(0x00496958, 0x004970E8) with its meshes (0x00496C18, 0x00496DE4, 0x00496CCC, 0x00496FEC; their tables are
test_primitive_util.py's), the implementation's constructor (0x00497E80) with its meshes' (0x0049790C), unit sets'
(0x003CD3DC) and combiners' (0x003CD588, 0x003CD524), and the combiner stages' settings (0x003CD45C, 0x003CD4B4),
against the original in Unicorn after main and the run (tests/objects/startup_prim.py's operations). The shader is the
game's own .bsm, read from the player's dump on both sides; the two command lists are compared word for word in their
blocks as cut to size, every mesh's arrays and index lists in theirs, the two tables made once, and the heaps' trees
after the shader object is freed."""
import startup_run
from check import test

ME = ['tests/differential/test_primitive_renderer.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x00494F60, 156), (0x00495030, 80), (0x004952D0, 40), (0x004950E8, 72), (0x00496958, 208),
             (0x004970E8, 2084), (0x00497E80, 688), (0x0049790C, 192), (0x003CD3DC, 128), (0x003CD45C, 88),
             (0x003CD4B4, 112), (0x003CD524, 100), (0x003CD588, 456), (0x00496C18, 164), (0x00496CCC, 280),
             (0x00496DE4, 328), (0x00496FEC, 252)]

BASE = ['run', 'primheap 40000']
CASES = [
    (BASE + ['primsing 1', 'primprep 1 b', 'primdel'], None),
    (BASE + ['primsing 0', 'primsing 1', 'primprep 0 b', 'primdel'], None),
    (BASE + ['primsing 1', 'primdel'], None),
    # a file the dump does not have: the shader is read from null
    (BASE + ['primsing 1', 'primprep 1 m'], 'fault@3cc53c'),
    # no room for the implementation, for the file (then none for the shader object either), or for the shader object
    (BASE + ['primsing 1', 'primfill 4000', 'primprep 1 b'], 'fault@495114'),
    (BASE + ['primsing 1', 'primfill 4a00', 'primprep 1 b'], 'fault@3cc53c'),
    (BASE + ['primsing 1', 'primfill 5800', 'primprep 1 b'], 'fault@3cc54c'),
    # no room for the renderer: its singleton disposer is made at 0x10
    (BASE + ['primfill 40', 'primsing 1'], 'fault@10da88'),
    # room for the shader and its command lists, but not for every mesh: a mesh's positions, its texture coordinates,
    # its color rates, or the larger circle's outline the heap has no room for, written through null
    (BASE + ['primsing 1', 'primfill 19400', 'primprep 1 b'], 'fault@496e2c'),
    (BASE + ['primsing 1', 'primfill 19700', 'primprep 1 b'], 'fault@496e48'),
    (BASE + ['primsing 1', 'primfill 19b00', 'primprep 1 b'], 'fault@496e68'),
    (BASE + ['primsing 1', 'primfill 1a300', 'primprep 1 b'], 'fault@4977ac'),
]
POOL = 'the words are a literal pool after the function\'s return, not code'
HELD = ('0x00494F60 goes on to make the renderer\'s disposers in its block whatever the heap gave: its checks of the '
        'block (0x00494F90 its address plus 0x10, 0x00494FB0 and 0x00494FB4 the block itself) hold only for a block '
        'at 0xFFFFFFF0 or none, and with none the singleton disposer is made at 0x10 (case "primfill 40")')
OWN = ('the singleton disposer\'s destructor (0x00495030) finds itself the class\'s own (0x0049504C): the renderer is '
       'made once, with one singleton disposer')
STAGES = ('the combiner\'s constructor (0x003CD588) picks each stage\'s register from a jump table by the stage\'s number '
          '(0x003CD6A4), always one of its six: the way past the table (0x003CD6A8) is never taken, and the table\'s '
          'entries are data')
NAMES = ('the prepare\'s symbol names and the words after them (0x004974C4 to 0x00497520) are data inside the function, '
         'branched over (0x004974BC)')
COUNTS = ('the mesh filler (0x00496DE4) is given a count of vertices that is never 0 (4 to 0x82, the constants at its six '
          'calls): its loop is always entered (0x00496E10)')
WAIVE = ([(a, 'run') for a in range(0x004974C4, 0x00497524, 4)] +                                   # NAMES
         [(0x00496E10, 'held')] +                                                                   # COUNTS
         [(0x00494F90, 'held'), (0x00494FB0, 'held'), (0x00494FB4, 'held')] +                       # HELD
         [(0x0049504C, 'held')] +                                                                   # OWN
         [(0x003CD6A4, 'failed'), (0x003CD6A8, 'run')] + [(a, 'run') for a in range(0x003CD6AC, 0x003CD6C4, 4)])  # STAGES


@test('startup_primitive_renderer', sources=startup_run.SOURCES + ME)
def primitive_renderer(c):
    """The primitive renderer made, prepared from the game's shader and let go, against the original."""
    startup_run.run(c, 'startup_primitive_renderer', [(NORMAL, ops, stop) for ops, stop in CASES], waive=WAIVE,
                    functions=FUNCTIONS)
