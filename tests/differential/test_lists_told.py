"""What our renderer is told of the lists of commands the game makes once and calls later (docs/draw-record.md, "Lists"): the start-up's own, the
interface's, every one in the player's model and texture files, and the two places that hand a screen or a state to the GPU themselves. Ours alone: each
list is called by itself and what it tells is compared with its own words (tests/objects/told_ops.h), which other tests compare with the original's."""
import re

import arm_original
import test_layout_anim   # noqa: F401  (it adds the helpers' folder)
import startup_run  # noqa: E402
import test_bch_file
import test_ctpk
import test_eye_views as eye_views
import test_frame_draw
import test_layout_told
import test_lights
import test_model_instance_two as instances
import test_neighbor as neighbor
import test_scene_steps as scene_steps
import test_startup
from check import test

ME = ['tests/differential/test_lists_told.py', 'tests/differential/test_frame_draw.py', 'tests/differential/test_startup.py',
      'tests/differential/test_bch_file.py', 'tests/differential/test_ctpk.py', 'tests/differential/test_layout_anim.py',
      'tests/differential/test_game_ui_setup.py', 'tests/differential/test_lights.py', 'tests/differential/test_resource_load.py',
      'tests/differential/test_layout_told.py', 'tests/differential/test_scene_steps.py'] + instances.ME + scene_steps.ME + neighbor.ME + eye_views.ME
NORMAL = test_frame_draw.NORMAL
# The interface and the drawing around it, made without a scene.
UI = test_frame_draw.RENDER_TASK + ['fset 1', 'rgx 1', 'rcfg 40', 'rsing 0'] + test_frame_draw.DRAW + [
    'fdclean', test_frame_draw.view(test_frame_draw.TOP), 'fdtask 1bc 1']
# The first scene, as the game makes it.
FIRST = test_startup.WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill', 'rzframe', 'ftake 0']
ONCE = ('render-fixed render-state render-depth render-mask shaders-fixed shader shader shader views-fixed viewport viewport screen screen '
        'interface interface interface')


NOTHING = '- - - - calls 0.0 settings 0'

# rltoldfiles's: how many lists of each kind are told of, and how many aren't
KINDS = 'surfaces %s textures %s openings %s ends %s groups %s tables %s units %s'


def answers(ops, what):
    """The answers of our own ops ('rltold...') among these, in order; what went wrong instead."""
    ops = ([] if 'main' in ops else ['main']) + list(ops)
    r = startup_run.ours(str(startup_run.build_cli()), startup_run.header(NORMAL), ops, what)
    lines = r.stdout.splitlines()
    if len(lines) != len(ops):
        return ['exit %d after %d ops: %s' % (r.returncode, len(lines), r.stderr[-300:])]
    return [l.split(' | ')[0].strip()[:600] for o, l in zip(ops, lines) if o.startswith('rltold')]


@test('startup_lists_told', sources=startup_run.SOURCES + ME)
def lists_told(c):
    startup_run.LITS[0] = startup_run.literals_line(arm_original.code_bin_path().read_bytes())

    got, files = answers(FIRST + ['rltoldlists', 'rltoldfiles'], 'the first scene')[-2:]
    m = re.fullmatch(r'(\d+) lists, 0 with no words of ours, 0 empty (.*)', got)
    c.check(m and int(m[1]) > 180 and m[2] == ONCE, 'the first scene\'s lists: %s' % got)

    m = re.fullmatch(r"(\d+) files, (\d+) in the GPU's memory: " + KINDS % ((r'(\d+)',) * 7), files)   # and none that isn't told
    c.check(m and int(m[2]) > 50 and all(int(n) > 20 for n in m.groups()[2:]), 'the first scene\'s files: %s' % files)

    # files: every program of the shaders' file, a file's textures, and the materials' textures of models
    screens = 2   # the framework's
    for what, ops, count in (
            ('the shaders\' file, 60 programs with three lists each', test_bch_file._shader_cases()[0], 3 * 60),
            ('two textures, loaded twice', test_ctpk.BASE + ['cfull'], 2 * 2)):
        got = answers(ops + ['rltoldlists'], what)[-1]
        c.check(got == '%d lists, 0 with no words of ours, 0 empty screen screen' % (count + screens), '%s: %s' % (what, got))

    # the lists in a model file and the lighting tables' file, as the loader leaves them: in main memory and in the GPU's
    hook = KINDS % (5, 5, 5, 5, 5, 27, 9)
    for what, flag, vram in (('in main memory', '0 0', 0), ('in the GPU\'s', '1 0', 1)):
        got = answers(test_bch_file.MGR + test_bch_file.models(test_bch_file.HOOK, flag=flag) + ['rltoldlists', 'rltoldfiles'], what)
        c.check(got == ['%d lists, 0 with no words of ours, 0 empty screen screen' % (3 * 60 + 25 + 27 + 9 + screens), "3 files, %d in the GPU's memory: " % vram + hook],
                'three models %s: %r' % (what, got))
    # one taken out of the GPU's memory is told at its new places; what was told of the old ones stays till that memory is handed out again
    got = answers(neighbor.MODELS + neighbor.there(neighbor.BOOMERANG) + ['rltoldlists', 'rltoldfiles', 'nleave 6', 'rltoldlists', 'rltoldfiles'], 'a file moved')
    rest = ' 0 empty render-fixed render-state render-depth render-mask screen screen'
    c.check(len(got) == 4 and got[0].endswith(' lists, 0 with no words of ours,' + rest) and
            got[2] == '%d lists, 8 with no words of ours,' % (int(got[0].split()[0]) + 8) + rest and
            [got[1], got[3]] == ["3 files, %d in the GPU's memory: " % n + KINDS % (1, 1, 1, 1, 1, 27, 3) for n in (1, 0)], 'a file moved: %r' % got)

    # a block of lights with its fixed list, which nothing in the game asks for, with its blend and without
    for blend in (0, 1):
        got = answers(test_lights.BASE + [test_lights.buf(commands=1, blend=blend), 'rltoldlists'], 'the lights')[-1]
        c.check(re.fullmatch(r'\d+ lists, 0 with no words of ours, 0 empty render-fixed render-state render-depth render-mask screen screen lights', got),
                'the lights\' list: %s' % got)

    # where each light is for the left eye and for the right, a list for each eye of each row; the second light of a row says nothing of its direction
    row = lambda i: ['rlent %x 1 30%x0400 3c004%x00 5%x003e00 1fff0%x01 10020fff 7%x 1ffe 1 1' % ((i,) + (i + 1,) * 5),
                     'rlent %x 6 %x 38003c00 44004200 1 2 3 4 1 0' % (i, 0x3C00 + i)]
    got = answers(test_lights.BASE + [test_lights.buf(0, 2, 0, 0)] + row(0) + row(1) + ['rltoldlists', 'rltab 0', 'rltoldlists', 'rltab 1', 'rltoldlists'], 'each eye\'s lights')
    counts = [int(g.split()[0]) for g in got]
    c.check(len({g.partition(' ')[2] for g in got}) == 1 and ', 0 with no words of ours, ' in got[0] and [n - counts[0] for n in counts] == [0, 4, 8],
            'each eye\'s lights: %r' % got)

    # the screen's buffers and the state every frame starts from, given to the GPU by the display itself; a target that is as it was says nothing
    got = answers(['rltoldfrom', 'main', 'rltoldstate'], 'the framework made')
    c.check(got[-1].startswith('color 180bb880.3 depth 183ce480.18.1 size f0.190 test 1.5.1 calls 0.0 '), 'the framework made: %r' % got)
    ops = ['run', 'mpause 0', 'fdblock 0', 'rltoldfrom', 'fdlayer 6', 'rltoldstate', 'fdset 1 40 100', 'fdset 1 4 2', 'rltoldfrom', 'fdlayer 6', 'rltoldstate']
    got = answers(ops, 'a target changed')
    c.check(got == ['-', NOTHING, '-', 'color 180bb880.2 depth 183ce480.18.1 size 100.190 - calls 0.0 settings 3'], 'a target changed: %r' % got)

    # what is told where it isn't all told: a mesh whose list is changed before every call, and told then, and the effects' two leave nothing behind and no list
    fresco = instances.BASE + instances.fresco() + ['mbb18 3 5']
    for what, before, made in (('a changed list', fresco, instances.T2), ('the effects', ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0'], 'esys')):
        got = answers(before + ['rltoldlists', 'rltoldfrom', made, 'rltoldstate', 'rltoldlists'], what)
        c.check(len(got) == 4 and got[2] == NOTHING and got[3] == got[0], '%s: %r' % (what, got))

    # a viewport's list in the GPU's memory and in the heap
    got = [g.partition(' ')[::2] for g in answers(UI + ['rltoldlists', 'rvp 6 1', 'rltoldlists', 'rvp 9 0', 'rltoldlists'], 'viewports')]
    c.check(len(got) == 3 and len({rest for _, rest in got}) == 1 and got[0][1].startswith('lists, 0 with no words of ours, 0 empty ') and
            [int(n) for n, _ in got] == [int(got[0][0]) + i for i in range(3)], 'the viewports\' lists: %r' % got)

    # a view with a picture of its own, set up while a frame is being drawn: the picture drawn into, the picture as a texture and the viewport are three
    # lists for later, and nothing of them is set in the frame
    ops = eye_views.START + ['eyheap 0 100000', 'eyheap 1 10000', 'eynew 2 1', 'rltoldlists', 'rltoldfrom', 'eyset 2 f0 190 1 0 1 0', 'rltoldstate', 'rltoldlists']
    got = answers(ops, 'a view set up')
    c.check(len(got) == 4 and got[2] == NOTHING and got[3].partition(' ')[::2] == (str(int(got[0].split()[0]) + 3), got[0].partition(' ')[2]) and
            ' lists, 0 with no words of ours, 0 empty ' in got[0], 'a view set up: %r' % got)

    # lists called ("open": how many of the calls the game hasn't closed): a recorded one whole, and one in pieces, which the GPU is given by a
    # record of its own; the views' with the framework's words and with their own list; the shape renderer's program and its quad's vertices
    keep = lambda *steps: UI + ['fdkeep 0 ' + s for s in steps] + ['rltoldfrom', 'fdkeep 0 6 0', 'rltoldstate']
    quad = 'fdquad 0 ' + ' '.join(['3f800000'] * 13)
    views = scene_steps.START + ['lywords 0 5', 'lywords 1 20', 'lyviews 0 0']
    screen = 'color 180bb880.3 depth 183ce480.18.1 size f0.190 -'
    for what, ops, want in (
            ('a list played', keep('1 0', '2 4', '4 0'), '- - - - calls 1.0 settings 0'),
            ('a list played in pieces', keep('1 0', '3 8', '2 1', '4 0'), '- - - - calls 1.0 settings 0'),
            ('the views', views + ['rltoldfrom', 'lydraw 0', 'rltoldstate'], screen + ' calls 2.0 settings 1c'),
            ('the views without their list', views + ['lyput commands 0', 'rltoldfrom', 'lydraw 0', 'rltoldstate'], screen + ' calls 1.0 settings 3'),
            ('two quads', test_frame_draw.FADERS + ['rltoldfrom', 'fdbegin', quad, quad, 'rltoldstate'], '- - - - open 2 calls 2.0 settings 52')):
        got = answers(ops, what)
        c.check(got[-1] == want, '%s: %s, not %s' % (what, got[-1], want))

    # what is told waits until the game closes its commands
    drawn = test_frame_draw.FADERS + ['fdset 1 40 100', 'rltoldfrom', 'fdlayer 6', 'fdbegin', quad, 'fdend']
    for what, ops, want in (('still open', drawn, 'color 180bb880.3 depth 183ce480.18.1 size 100.190 -'), ('closed', drawn + ['fdends 0'], '- - - -')):
        got = answers(ops + ['rltolddone', 'rltoldstate'], what)
        c.check(got[-1].partition(' calls ')[0].partition(' open ')[0] == want, '%s: %s, not %s' % (what, got[-1], want))

    # memory let go: what was told of a list or of bytes there is forgotten, so a list made there and not told is missed and not taken for the old
    # one; the list beside it stays
    for how, want in (('kept', 'played played played played beside played, bytes'), ('free', 'missed missed missed missed beside played, no bytes, told so'),
                      ('emptied', 'missed missed missed missed beside missed, no bytes, told so'), ('frame', 'missed missed missed missed beside missed, no bytes, told so'),
                      ('destroyed', 'missed missed missed missed beside missed, no bytes, told so'), ('cut', 'played missed played played beside played, bytes'),
                      ('front', 'missed missed missed missed beside played, no bytes, told so'),
                      ('vram', 'missed missed beside played, no bytes, told so'), ('vramB', 'missed missed beside played, no bytes, told so'),
                      ('untold', 'missed missed missed missed beside played, bytes')):
        got = answers(UI + ['rltoldfreed ' + how], how)[-1]
        c.check(got == want, 'memory let go, %s: %s, not %s' % (how, got, want))

    got = answers(test_layout_told.GAME_BASE + ['rltoldagain %x' % test_layout_told.GAME], 'made again')
    c.check(got == ['kept new new'], 'a pane and a text made again in the same place: %r' % got)
