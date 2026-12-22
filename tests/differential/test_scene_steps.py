"""The steps around the scene's drawing (docs/startup-world.md, "The lists recorded once") against the original after the whole
start: the views that follow an instance drawn into the frame's list (0x002C30E8), the scene's three layers recorded
(0x0013066C, 0x00130AA0, 0x0013117C) and the light table turned at a frame's end (0x0016B6A4). Most cases leave the
layers' meshes out by bit 0 of 0x0070B968; a few have things made up to draw (test_mesh_draw.py is about those)."""
import startup_run

from check import test
from test_frame_end import START as WHOLE
from test_light_calc import FS, ON, START as LIGHTS, VIEW, color_set, start as begin
from test_startup import NORMAL

ME = ['tests/differential/test_scene_steps.py', 'tests/differential/test_frame_end.py', 'tests/differential/test_light_calc.py',
      'tests/differential/test_lights.py', 'tests/differential/test_startup.py']
START = WHOLE + ['fdblock 0', 'fdfresh']
VIEW_FUNCTIONS = [(0x002C30E8, 436), (0x0026EB74, 132), (0x0054D264, 68)]
LAYER_FUNCTIONS = [(0x00130334, 148), (0x0013066C, 120), (0x00130AA0, 212), (0x0013117C, 200), (0x001309A4, 252), (0x0016B6A4, 80)]

VIEW_DEAD = [
    # the count, just read, is not 0: the first node is a view's
    (0x002C3118, 'failed'), (0x002C311C, 'held'),
    # a cursor just begun (0x003CC124) waits for no length and has no first piece
    (0x002C31B0, 'failed'), *[(a, 'run') for a in range(0x002C31B4, 0x002C31C8, 4)], (0x002C31E0, 'held'),
    (0x002C3230, 'held'),   # the fog alone is 16 bytes
    (0x0054D27C, 'failed'), (0x0054D284, 'failed')]   # the pair's number, just made 0 or 1, is below 2


@test('startup_views_drawn', sources=startup_run.SOURCES + ME)
def views_drawn(c):
    """No view, one and several, each writing nothing, a little or in pieces; the fog on and off, its flags and color; the
    framework's words for each screen, none and all; the holder's own list there and not; and what it reads through null."""
    fog = lambda *v: 'lyfog ' + ' '.join('%x' % x for x in v)
    both = ['lywords 0 5', 'lywords 1 20']
    ops = ['lydraw 0', 'lyput pool 5', 'lydraw 0', 'lyviews 0 0', 'lyput pool 5', 'lydraw 0', 'lyput pool 3', 'lydraw 2'] + both
    for f in ((0, 0, 1, 2, 3, 0), (1, 0, 0xFF, 0x80, 0x7F, 1), (0, 1, 0, 0, 0, 0xFF), (0x80, 0x40, 9, 8, 7, 0)):
        ops += [fog(*f)] + ['lydraw %x' % n for n in (0, 1, 2, 3)]
    ops += ['lyput commands 0', 'lydraw 0', 'lydraw 2', 'lywords 0 0', fog(0, 0, 0, 0, 0, 1), 'lydraw 0']
    cases = [(NORMAL, START + ops, None)]
    for views in ('3 0', '3 1', '0 1 4 0 1 1', '1 0 2 0 3 1 4 1'):
        for extra in ([], ['lyput commands 0']):
            cases.append((NORMAL, START + both + ['lyviews ' + views, fog(1, 1, 1, 2, 3, 1)] + extra + ['lydraw 0', 'lydraw 2', 'fdends 1', 'lydraw 1'], None))
    cases += [(NORMAL, START + list(x), at) for at, x in (
        ('fault@2c30f4', ['lyput holder 0', 'lydraw 0']), ('fault@1329bc', ['lyviews 0 0', 'lyput rs 0', 'lydraw 0']), ('notported@2ff4c0', ['feview', 'lydraw 0']))]
    startup_run.run(c, 'startup_views_drawn', cases, functions=VIEW_FUNCTIONS, dead=VIEW_DEAD, start=START)


@test('startup_layers_recorded', sources=startup_run.SOURCES + ME)
def layers_recorded(c):
    """Each layer with its meshes and without, left out by its bit of +0x2C1E, by either camera, one after another so that each
    recorded list's blocks take turns; the last lights' rows filled for the second and third by their own cameras' eyes, or not
    asked for, or the lights off; the light table turned from each place."""
    eye = lambda s, e, k: 'lyeye %x %x ' % (s, e) + FS(1, 0, 0, -3 - k, 0, .8, .6, 2 + k, 0, -.6, .8, -30 - k)
    eyes = [eye(s, e, 2 * s + e) for s in (0, 1, 2) for e in (0, 1)]
    full = ['lyput pool1 2', 'lyput list 2 3', 'lyput list 3 1']
    ops = ['lylayer %x' % k for k in (0, 1, 2)] + ['lyput skip 1'] + full
    ops += ['lylayer %x' % k for k in (0, 1, 2, 0, 0, 1, 2)]
    for bits in (1, 8, 0x10, 0xE6, 0xFF, 0):
        ops += ['lyput flag 6 %x' % bits] + ['lylayer %x' % k for k in (0, 1, 2)]
    for s in (0, 1, 2):
        ops += ['lyput direct %x 1' % s, 'lylayer 0', 'lylayer 1', 'lylayer 2', 'lyput direct %x 2' % s, 'lylayer %x' % s]
    ops += ['lyput pool1 0', 'lylayer 0', 'lyput list 2 0', 'lylayer 1', 'lyput list 3 0', 'lylayer 2'] + full
    ops += ['lyput flag 1 0'] + ['lymeshes %x' % k for k in (0, 1, 2, 3, 4)] + ['lylayer 0']
    ops += ['lyturn %x' % n for n in (0, 1, 2, 0xFFFFFFFF, 0xFFFFFFFE)] + ['lychoose %x' % k for k in (1, 3, 2, 0xFFFFFFFF, 0)]
    # the top screen's whole draw with nothing left out but what is not ported
    ops += ['fdtask 210 0', 'fdtask 214 2', 'fdtask 218 7', 'fdslot', 'fdslot', 'lyput skip 0', 'lyput pool1 0', 'lyput list 2 0', 'fdslot']
    cases = [(NORMAL, START + ops, None)]
    lit = ['rqfill'] + color_set(0x30, 1) + color_set(0x31, 0) + color_set(0x32, 2, center=(-4.0, 1.0, 9.0)) + eyes + full + ['lyput skip 1']
    for off in (0, 1):
        for flag in (0, 1, 0xFE, 0xFF):
            cases.append((NORMAL, START + lit + ['rcp lfa7 1 %x' % off, 'lyput flag 7 %x' % flag] +
                          sum([['lylayer %x' % k, 'rqseen'] for k in (1, 2, 0, 1)], []), None))
    things = ['mdthings'] + ['mditem %x %x 0 %x 1' % (i, 9 - i, 0x70 if i % 2 else 0xF1) for i in range(6)]
    things += ['mdfill 0 0 1 2', 'mdfill 4 3 4 5', 'mdfill 5 5 0']   # something to draw in each layer (startup_mesh_draw.py)
    cases += [(NORMAL, START + things + ['lylayer %x' % k for k in (0, 1, 2, 0, 1, 2)], None)]
    cases += [(NORMAL, START + ['lyput flag 1 %x' % f, 'lymeshes %x' % k], at and 'fault@' + at) for f in (0, 1) for k, at in (
        (0, '48c430'), (1, '49f444'), (2, None), (3, '49f444'), (4, '49f444'))]
    cases += [(NORMAL, START + ['fdtask 210 0', 'fdtask 214 %x' % a, 'fdtask 218 4', 'fdslot'], None) for a in (0, 3)]   # the scene's interface recorded, played back
    cases += [(NORMAL, START + ['lyput rs 0', 'lylayer %x' % k], 'fault@130344') for k in (0, 1, 2)]
    startup_run.run(c, 'startup_layers_recorded', cases, functions=LAYER_FUNCTIONS, start=START)


@test('startup_last_rows', sources=startup_run.SOURCES + ME)
def last_rows(c):
    """0x0016B990: the last three rows given their lights, and no other: with the file's first and second lists, one made up and
    none, the two lights in them or not, one on and both; twice, from other eyes; the lights off; no lights, no table, no light."""
    ops = LIGHTS + ON
    sets = color_set(0x2F, 1, mark=1) + color_set(0x30, 1, 0, 1) + color_set(0x31, 2, 1, 0, 0, (-4.0, 1.0, 9.0)) + color_set(0x32, 0, mark=1)
    ops += ['rqrows'] + sets + ['rqrows'] + begin(0, 7) + begin(1, 13) + ['rqc 2', 'rqrows'] + color_set(0x32, 1) + color_set(0x30, 0) + ['rqrows']
    ops += [VIEW.replace(FS(-3), FS(8)), 'rqrows', 'rqc 1', 'rqrows', 'rcp lfa7 1 1', 'rqrows', 'rcp lfa7 1 0', 'rqrows']
    cases = [(NORMAL, ops, None)]
    cases += [(NORMAL, LIGHTS + ON + sets + x + ['rqrows'], at) for x, at in (
        (['rcgone 0'], 'fault@16b9a4'), (['rqgone 2'], 'fault@16b9ec'), (['rcgone 4'], 'fault@26fb7c'))]
    startup_run.run(c, 'startup_last_rows', cases, functions=[(0x0016B990, 360)], start=LIGHTS, dead=[
        (0x0016B9D0, 'failed'), (0x0016B9D8, 'failed'),   # the row is 0x30 to 0x32
        (0x0016BA5C, 'failed'), (0x0016BA60, 'held')])   # the light is 0 or 1
